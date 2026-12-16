#pragma once
#include "Model3D.hpp"
#include "PlayerShadow.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <array>
#include <stdexcept>

namespace gps {
// Each layer is a downward spot or the handheld light. B6 reuses the
// supermarket layers because the two floors are never visible together.
class ShadowMaps {
    using M=glm::mat4;
    using V=glm::vec3;
    static constexpr int count=22;
    int size=0;
public:
    enum Material { Opaque, ShopWall, Pine, Tree, Shrub };
    enum Group { Street=1, Shop=2, Interior=4, Entrance=8, All=15 };
    struct Preview {
        int layer=-1,playerSlot=-1;
        float nearPlane=0,farPlane=0;
    };
private:
    Preview preview;
    float nearest=0;
    struct Caster {
        Model3D *mesh;
        M model;
        Material material;
        int group;
        Bounds3 bounds;
        bool operator==(const Caster& rhs) const {
            return mesh==rhs.mesh && model==rhs.model && material==rhs.material;
        }
    };
    struct Receiver { GLuint id; GLint matrices,lights,bodyLayers,bodyWeights; };
    PlayerShadow body;
    std::vector<Receiver> receivers;
    std::vector<Caster> scene,visible;
    std::array<std::vector<Caster>,count> cached;
    std::array<M,count> matrices{};
    std::array<glm::vec3,count> lights{};
    std::array<bool,count> valid{};
    Shader depth{};
    GLuint fbo=0,texture=0;
    GLint matrixLoc,modelLoc,materialLoc,windLoc;
    glm::vec2 lastWind{};
    GLint viewport[4]{},previousFbo=0;
    GLboolean cull=GL_FALSE;
    bool drawing=false;

    void beginDepth() {
        if(!drawing) {
            glGetIntegerv(GL_VIEWPORT,viewport);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&previousFbo);
            cull=glIsEnabled(GL_CULL_FACE);
            glDisable(GL_CULL_FACE); // thin walls and double-sided leaves
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(2.f,3.f);
            glViewport(0,0,size,size);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,fbo);
            depth.useShaderProgram();
            drawing=true;
        }
    }

    void layer(int index,const M& vp,int groups) {
        visible.clear();
        const Frustum frustum(vp);
        for(const auto& item:scene)
            if((item.group&groups) && frustum.intersects(item.bounds)) visible.push_back(item);
        // Keep static light maps until a caster moves, appears or disappears.
        if(valid[index] && matrices[index]==vp && visible==cached[index]) return;
        beginDepth();
        glFramebufferTextureLayer(GL_DRAW_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,texture,0,index);
        glClear(GL_DEPTH_BUFFER_BIT);
        glUniformMatrix4fv(matrixLoc,1,GL_FALSE,glm::value_ptr(vp));
        for(auto& c:visible) {
            glUniformMatrix4fv(modelLoc,1,GL_FALSE,glm::value_ptr(c.model));
            glUniform1i(materialLoc,c.material);
            if(c.material==Pine) c.mesh->Draw(depth);
            else c.mesh->drawDepth();
        }
        matrices[index]=vp;
        cached[index]=visible;
        valid[index]=true;
    }

public:
    ShadowMaps()=default;
    ShadowMaps(const ShadowMaps&)=delete;
    ShadowMaps& operator=(const ShadowMaps&)=delete;
    ~ShadowMaps() {
        if(fbo) glDeleteFramebuffers(1,&fbo);
        if(texture) glDeleteTextures(1,&texture);
        if(depth.shaderProgram) glDeleteProgram(depth.shaderProgram);
    }

    void invalidate() { valid.fill(false); }
    void setResolution(int resolution) {
        if(size==resolution) return;
        size=resolution;
        valid.fill(false);
        glBindTexture(GL_TEXTURE_2D_ARRAY,texture);
        glTexImage3D(GL_TEXTURE_2D_ARRAY,0,GL_DEPTH_COMPONENT24,size,size,count,0,
                     GL_DEPTH_COMPONENT,GL_UNSIGNED_INT,nullptr);
        glBindTexture(GL_TEXTURE_2D_ARRAY,0);
    }

    void load(std::initializer_list<GLuint> programs,int resolution=1024) {
        for(auto id:programs) {
            const GLint enabled=glGetUniformLocation(id,"shadowsOn");
            const GLint matricesLoc=glGetUniformLocation(id,"shadowVP[0]");
            const GLint layers=glGetUniformLocation(id,"playerLayers");
            const GLint weights=glGetUniformLocation(id,"playerWeights");
            if(enabled<0 || matricesLoc<0 || layers<0 || weights<0)
                throw std::runtime_error("Missing shadow uniforms");
            glProgramUniform1i(id,enabled,GL_TRUE);
            receivers.push_back({id,matricesLoc,glGetUniformLocation(id,"shadowLight[0]"),layers,weights});
        }
        body.load();
        depth.loadShader("shaders/depth.vert","shaders/depth.frag");
        matrixLoc=glGetUniformLocation(depth.shaderProgram,"lightVP");
        modelLoc=glGetUniformLocation(depth.shaderProgram,"model");
        materialLoc=glGetUniformLocation(depth.shaderProgram,"material");
        windLoc=glGetUniformLocation(depth.shaderProgram,"wind");
        if(matrixLoc<0 || modelLoc<0 || materialLoc<0) throw std::runtime_error("Depth shader failed");
        glGenTextures(1,&texture);
        setResolution(resolution);
        glBindTexture(GL_TEXTURE_2D_ARRAY,texture);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MIN_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_MODE,GL_COMPARE_REF_TO_TEXTURE);
        glTexParameteri(GL_TEXTURE_2D_ARRAY,GL_TEXTURE_COMPARE_FUNC,GL_LEQUAL);
        glBindTexture(GL_TEXTURE_2D_ARRAY,0);
        glGenFramebuffers(1,&fbo);
        glBindFramebuffer(GL_FRAMEBUFFER,fbo);
        glFramebufferTextureLayer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,texture,0,0);
        glDrawBuffer(GL_NONE);
        glReadBuffer(GL_NONE);
        bool ready=glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
        glBindFramebuffer(GL_FRAMEBUFFER,0);
        if(!ready) throw std::runtime_error("Incomplete shadow framebuffer");
    }
    void add(Model3D& obj,const M& m,int group,Material material=Opaque) {
        scene.push_back({&obj,m,material,group,obj.bounds().transformed(m)});
        if(material==Tree || material==Shrub) scene.back().bounds.half+=V(.36f);
    }
    void wind(glm::vec2 value) {
        // Only refresh cached layers containing foliage, at up to 20 Hz.
        value.x=value.y>0?std::floor(value.x*20.f)/20.f:0.f;
        if(value==lastWind) return;
        lastWind=value;
        glProgramUniform2fv(depth.shaderProgram,windLoc,1,glm::value_ptr(value));
        for(int i=0;i<count;i++) if(valid[i])
            for(const auto& item:cached[i]) if(item.material>=Tree) {valid[i]=false;break;}
    }
    void sunlight(V eye,V direction,float power) {
        const V center(0,1.5f,std::round(eye.z/6.f)*6.f);
        const auto vp=glm::ortho(-24.f,24.f,-22.f,22.f,.15f,150.f)*
                      glm::lookAt(center+direction*75.f,center,V(0,1,0));
        body.consider(21,body.feet+V(0,8,0),power);
        // Prefer sunlight in the open, and local fixtures under a roof.
        if(preview.layer<0 || nearest>25.f) {
            preview={21,-1,.15f,150.f};
            nearest=25.f;
        }
        layer(21,vp,Street|Entrance);
    }
    void player(V feet,V facing,float eyeHeight,bool jumping,bool torchHeld,float dt) {
        body.feet=feet;
        body.pose.update(feet,facing,eyeHeight,jumping,torchHeld,dt);
    }
    void spectator(V position) {
        body.feet=position;
        body.pose.count=0;
    }
    void down(int index,V p,float fov,float range,int groups,float power=1.f) {
        lights[index]=p;
        const auto delta=p-body.feet;
        const float distance2=delta.x*delta.x+delta.z*delta.z;
        if(power>0 && (preview.layer<0 || distance2<nearest)) {
            preview={index,-1,.10f,range};
            nearest=distance2;
        }
        if(power>0.f && p.y>2.f) body.consider(index,p,power);
        layer(index,glm::perspective(glm::radians(fov),1.f,.10f,range)*
                    glm::lookAt(p,p+V(0,-1,0),V(0,0,-1)),groups);
    }
    void torch(const M& view) {
        // Keep the handheld light within the player's 25 cm collision radius.
        const M lamp=glm::translate(M(1.f),V(-.20f,.13f,0))*view;
        preview={17,-1,.055f,38.f};
        layer(17,glm::perspective(glm::radians(94.f),1.f,.055f,38.f)*lamp,All);
    }
    Preview finish() {
        beginDepth();
        body.draw(matrices.data());
        glBindVertexArray(0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER,previousFbo);
        glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
        glDisable(GL_POLYGON_OFFSET_FILL);
        if(cull) glEnable(GL_CULL_FACE);
        drawing=false;
        glActiveTexture(GL_TEXTURE7);
        glBindTexture(GL_TEXTURE_2D_ARRAY,texture);
        glActiveTexture(GL_TEXTURE0);
        for(const auto& p:receivers) {
            glProgramUniform4iv(p.id,p.bodyLayers,1,glm::value_ptr(body.layers));
            glProgramUniform4fv(p.id,p.bodyWeights,1,glm::value_ptr(body.weights));
            glProgramUniformMatrix4fv(p.id,p.matrices,count,GL_FALSE,glm::value_ptr(matrices[0]));
            if(p.lights>=0) glProgramUniform3fv(p.id,p.lights,11,glm::value_ptr(lights[0]));
        }
        scene.clear();
        // Pick from lights submitted this frame, including cached layers.
        // A previous floor can still have valid yet inactive depth textures.
        auto result=preview;
        preview={};
        for(int i=0;i<4;++i)
            if(body.weights[i]>0.f && body.layers[i]==result.layer) result.playerSlot=i;
        return result;
    }
};
}
