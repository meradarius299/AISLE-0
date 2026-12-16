#pragma once
#include "Traffic.hpp"
#include "StationLayout.hpp"
#include "ShadowMaps.hpp"
#include "Model3D.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
#include <string>

namespace gps {
// Resurse GPU locale in runGameLoop. Nicio citire de pe disc in bucla de desenare.
class TrafficRenderer {
    Model3D bodies[Traffic::modelCount], wheels[Traffic::modelCount], turnaround;
    GLint poseLoc=-1, dimsLoc=-1, lightsLoc=-1, modeLoc=-1, specLoc=-1;
    Shader glow{};
    GLuint vao=0;
    GLint glowPos=-1, glowSizes=-1, glowLights=-1, viewLoc=-1, projLoc=-1, fogLoc=-1;
    GLint glowTail=-1;
    float tailReach[Traffic::count];
    glm::vec4 pos[Traffic::count], sizes[Traffic::count], lamps[Traffic::count];
public:
    ~TrafficRenderer() {
        if (vao) glDeleteVertexArrays(1,&vao);
        if (glow.shaderProgram) glDeleteProgram(glow.shaderProgram);
    }
    void load(GLuint program) {
        const std::string dir="models/traffic/";
        for(int i=0;i<Traffic::modelCount;++i) {
            const std::string path=dir+"passenger/"+Traffic::specs[i].name;
            bodies[i].LoadModel(path+".obj");
            wheels[i].LoadModel(path+"_wheel.obj");
        }
        turnaround.LoadModel(dir+"turn.obj");
        poseLoc=glGetUniformLocation(program,"carPose[0]");
        dimsLoc=glGetUniformLocation(program,"carSize[0]");
        lightsLoc=glGetUniformLocation(program,"carLights[0]");
        modeLoc=glGetUniformLocation(program,"carPart");
        specLoc=glGetUniformLocation(program,"hasSpecular");
        if(poseLoc<0 || dimsLoc<0 || lightsLoc<0 || modeLoc<0 || specLoc<0)
            throw std::runtime_error("03.6: check shaders/basic.frag and the GLSL log.");
        glow.loadShader("shaders/trafficGlow.vert","shaders/trafficGlow.frag");
        GLuint id=glow.shaderProgram;
        glowPos=glGetUniformLocation(id,"carPose[0]");
        glowSizes=glGetUniformLocation(id,"carSize[0]");
        glowLights=glGetUniformLocation(id,"carLights[0]");
        glowTail=glGetUniformLocation(id,"tailReach[0]");
        viewLoc=glGetUniformLocation(id,"view");
        projLoc=glGetUniformLocation(id,"projection");
        fogLoc=glGetUniformLocation(id,"fogDensity");
        if(glowTail<0 || glowPos<0 || glowSizes<0 || glowLights<0 || viewLoc<0 || projLoc<0 || fogLoc<0)
            throw std::runtime_error("03.6: check shaders/trafficGlow.vert and .frag");
        glGenVertexArrays(1,&vao);
    }
    // Trimitem farurile INAINTE de renderScene, pentru ca asfaltul sa primeasca lumina.
    void sendLights(Shader& shader, const Traffic& t) {
        shader.useShaderProgram();
        for(int i=0;i<Traffic::count;++i) {
            const auto pose=Traffic::pose(t.cars[i].s);
            const auto& d=t.spec(i);
            pos[i]={pose.pos.x,pose.pos.y,pose.forward.x,pose.forward.y};
            sizes[i]={d.halfWidth,d.halfLength,d.lampX,d.lampY};
            tailReach[i]=d.tailReach;
            lamps[i]={d.lampReach,t.cars[i].braking?1.f:0.f,d.tailX,d.tailY};
        }
        glUniform4fv(poseLoc,Traffic::count,glm::value_ptr(pos[0]));
        glUniform4fv(dimsLoc,Traffic::count,glm::value_ptr(sizes[0]));
        glUniform4fv(lightsLoc,Traffic::count,glm::value_ptr(lamps[0]));
        glUniform1i(modeLoc,0);
    }
    void casters(ShadowMaps& maps,const Traffic& t,int level) {
        visit(t,level,[&](Model3D& mesh,const glm::mat4& m,int part) {
            maps.add(mesh,m,part<=-2 ? ShadowMaps::Street|ShadowMaps::Entrance|ShadowMaps::Shop : ShadowMaps::Street);
        });
    }
    void draw(Shader& shader, const Traffic& t, const glm::mat4& view,
              GLint modelLoc, GLint normalLoc,const RenderView& camera,int level) {
        shader.useShaderProgram();
        visit(t,level,[&](Model3D& mesh,const glm::mat4& m,int part){
            if(!camera.visible(mesh.bounds().transformed(m))) return;
            glUniform1i(specLoc,part==0);
            // Toate transformarile sunt rigide, fara scalare neuniforma.
            const glm::mat3 normal(view*m);
            glUniformMatrix4fv(modelLoc,1,GL_FALSE,glm::value_ptr(m));
            glUniformMatrix3fv(normalLoc,1,GL_FALSE,glm::value_ptr(normal));
            glUniform1i(modeLoc,part);
            mesh.Draw(shader);
        });
        glUniform1i(modeLoc,0);
        glUniform1i(specLoc,GL_TRUE);
    }
private:
    // Positive parts are moving bodies. -1 is a moving wheel, -2/-3 the parked pair.
    template<class Draw> void visit(const Traffic& t,int level,Draw drawPart) {
        const glm::vec3 y(0,1,0), x(1,0,0);
        const glm::mat4 identity(1.f);
        drawPart(turnaround,identity,0);
        drawPart(turnaround,glm::rotate(identity,Traffic::pi,y),0);
        auto vehicle=[&](int id,int part,const glm::mat4& m,float angle,float spin,float rearSpin) {
            const auto& d=Traffic::specs[id];
            drawPart(bodies[id],m,part);
            for(int j=0;j<4;++j) {
                const bool front=j<2, left=(j%2)==1;
                const float scale=front?1.f:d.rearScale;
                glm::mat4 w=glm::translate(m,glm::vec3(left?-d.wheelX:d.wheelX,
                           d.wheelRadius*scale,front?d.frontZ:d.rearZ));
                if(front) w=glm::rotate(w,angle,y);
                w=glm::rotate(w,front?-spin:-rearSpin,x);
                if(left) w=glm::rotate(w,Traffic::pi,y);
                if(scale!=1.f) w=glm::scale(w,glm::vec3(scale));
                drawPart(wheels[id],w,part>0?-1:-3);
            }
        };
        if(level>=station::firstLevel) {
            const auto bay=station::parkedCar;
            auto parked=glm::translate(identity,{bay.x,.17f,bay.z});
            vehicle(Traffic::parked,-2,glm::rotate(parked,-Traffic::pi*.5f,y),0,0,0);
        }
        for(int i=0;i<Traffic::count;++i) {
            const auto& car=t.cars[i];
            const auto p=Traffic::pose(car.s);
            const float yaw=std::atan2(-p.forward.x,-p.forward.y);
            const glm::mat4 m=glm::rotate(glm::translate(identity,
                    glm::vec3(p.pos.x,0.f,p.pos.y)),yaw,y);
            vehicle(t.lineup[i],i+1,m,Traffic::steering(car.s,t.spec(i)),car.spin,car.rearSpin);
        }
    }
public:
    // Ultima trecere 3D: blending aditiv, fara scriere in bufferul de adancime.
    void drawGlow(const glm::mat4& view,const glm::mat4& projection,float density) {
        glow.useShaderProgram();
        glUniform1fv(glowTail,Traffic::count,tailReach);
        glUniform4fv(glowPos,Traffic::count,glm::value_ptr(pos[0]));
        glUniform4fv(glowSizes,Traffic::count,glm::value_ptr(sizes[0]));
        glUniform4fv(glowLights,Traffic::count,glm::value_ptr(lamps[0]));
        glUniformMatrix4fv(viewLoc,1,GL_FALSE,glm::value_ptr(view));
        glUniformMatrix4fv(projLoc,1,GL_FALSE,glm::value_ptr(projection));
        glUniform1f(fogLoc,density);
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE);
        glBindVertexArray(vao);
        glDrawArraysInstanced(GL_TRIANGLES,0,6,Traffic::count*4);
        glBindVertexArray(0);
        glBlendFunc(GL_ONE,GL_ZERO);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    }
};
} // namespace gps
