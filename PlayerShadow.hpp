#pragma once
#include "PlayerPose.hpp"
#include "Shader.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <stdexcept>

namespace gps {
// A separate depth array lets the moving player cast shadows without
// invalidating the cached environment maps every time a foot moves.
class PlayerShadow {
    static constexpr int slots=4,resolution=768;
    struct Light { int layer=0; float weight=0; };
    std::array<Light,slots+1> candidates{};
    Shader depth{};
    GLuint vao=0,vbo=0,texture=0;
    GLint matrixLoc=-1,bonesLoc=-1;
    GLsizei vertices=0;
    std::array<glm::mat4,slots> previousVP{};
    std::array<bool,slots> valid{};
    PlayerPose previousPose;
public:
    PlayerPose pose;
    glm::vec3 feet{};
    glm::ivec4 layers{};
    glm::vec4 weights{};
    PlayerShadow()=default;
    PlayerShadow(const PlayerShadow&)=delete;
    PlayerShadow& operator=(const PlayerShadow&)=delete;
    ~PlayerShadow() {
        if(vao) glDeleteVertexArrays(1,&vao);
        if(vbo) glDeleteBuffers(1,&vbo);
        if(texture) glDeleteTextures(1,&texture);
        if(depth.shaderProgram) glDeleteProgram(depth.shaderProgram);
    }

    void load() {
        depth.loadShader("shaders/bodyDepth.vert","shaders/bodyDepth.frag");
        matrixLoc=glGetUniformLocation(depth.shaderProgram,"lightVP");
        bonesLoc=glGetUniformLocation(depth.shaderProgram,"bones[0]");
        if(matrixLoc<0 || bonesLoc<0) throw std::runtime_error("Player shadow depth shader failed");

        // One indexed-by-instance sphere for every segment of the pose.
        std::vector<glm::vec3> sphere;
        auto point=[](int u,int v) {
            const float a=u*6.2831853f/12.f, b=v*3.14159265f/8.f;
            return glm::vec3(std::sin(b)*std::cos(a),std::cos(b),std::sin(b)*std::sin(a));
        };
        for(int v=0;v<8;++v) for(int u=0;u<12;++u) {
            auto a=point(u,v),b=point(u+1,v),c=point(u,v+1),d=point(u+1,v+1);
            sphere.insert(sphere.end(),{a,b,c,c,b,d});
        }
        vertices=GLsizei(sphere.size());
        glGenVertexArrays(1,&vao);
        glBindVertexArray(vao);
        glGenBuffers(1,&vbo);
        glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER,sphere.size()*sizeof(glm::vec3),sphere.data(),GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(glm::vec3),nullptr);
        glBindBuffer(GL_ARRAY_BUFFER,0);
        glBindVertexArray(0);

        glGenTextures(1,&texture);
        glBindTexture(GL_TEXTURE_2D_ARRAY,texture);
        glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_DEPTH_COMPONENT24,resolution,resolution,slots,
                     0,GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
        glBindTexture(GL_TEXTURE_2D_ARRAY,0);
    }

    void consider(int layer,glm::vec3 light,float power) {
        const glm::vec2 delta(light.x-feet.x,light.z-feet.z);
        const float distance=glm::length(delta);
        const float reach=light.y>5.f?9.5f:light.y>3.f?5.8f:4.7f;
        const float weight=power*(1.f-glm::smoothstep(reach*.49f,reach,distance))/
                           (1.f+(light.y>5.f?.013f:.084f)*distance*distance);
        Light item{layer,weight};
        for(auto& best:candidates)
            if(item.weight>best.weight) std::swap(item,best);
    }

    void draw(const glm::mat4* matrices) {
        bool moved=pose.count!=previousPose.count;
        for(int i=0;i<pose.count && !moved;i++)
            moved=pose.bones[i]!=previousPose.bones[i];
        if(moved) {
            valid.fill(false);
            previousPose=pose;
        }
        glViewport(0,0,resolution,resolution);
        glDisable(GL_POLYGON_OFFSET_FILL);
        depth.useShaderProgram();
        glUniformMatrix4fv(bonesLoc,pose.count,GL_FALSE,glm::value_ptr(pose.bones[0]));
        glBindVertexArray(vao);
        for(int i=0;i<slots;i++) {
            const auto& light=candidates[i];
            layers[i]=light.layer;
            // Fade out ties at the edge of the selected set.
            weights[i]=pose.count==0 ? 0.f : light.weight*glm::smoothstep(0.f,.10f,light.weight-candidates.back().weight);
            if(weights[i]<=0.f) continue;
            if(valid[i] && previousVP[i]==matrices[light.layer]) continue;
            previousVP[i]=matrices[light.layer];
            valid[i]=true;
            glFramebufferTextureLayer(GL_DRAW_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,texture,0,i);
            glClear(GL_DEPTH_BUFFER_BIT);
            glUniformMatrix4fv(matrixLoc,1,GL_FALSE,glm::value_ptr(matrices[light.layer]));
            glDrawArraysInstanced(GL_TRIANGLES,0,vertices,pose.count);
        }
        candidates={};
        glActiveTexture(GL_TEXTURE8);
        glBindTexture(GL_TEXTURE_2D_ARRAY,texture);
        glActiveTexture(GL_TEXTURE0);
    }
};
}
