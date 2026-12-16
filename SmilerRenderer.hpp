#pragma once
#include "Smiler.hpp"
#include "Model3D.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <stdexcept>

namespace gps {
class SmilerRenderer {
    Model3D face;
    Shader shader{};
    GLuint screen=0;
    GLint pose,projectionLoc,veil,energy,jaw,opacity,clockSec;

public:
    ~SmilerRenderer() {
        if(screen) glDeleteVertexArrays(1,&screen);
        if(shader.shaderProgram) glDeleteProgram(shader.shaderProgram);
    }

    void load(const std::string& dir) {
        face.LoadModel(dir+"smiler.obj");
        shader.loadShader("shaders/smiler.vert","shaders/smiler.frag");
        auto loc=[&](const char* key) {
            GLint v=glGetUniformLocation(shader.shaderProgram,key);
            if(v<0) throw std::runtime_error(std::string("smiler shader / ")+key);
            return v;
        };
        pose=loc("pose");projectionLoc=loc("projection");
        energy=loc("energy");veil=loc("veil");opacity=loc("opacity");
        jaw=loc("jaw");clockSec=loc("clockSec");
        glGenVertexArrays(1,&screen);
    }

    void draw(const Smiler& s,const glm::mat4& view,const glm::mat4& projection) {
        using S=Smiler;
        using V=glm::vec3;
        const float t=s.elapsed;
        if(!s.active() || t>=S::recovery) return;
        auto ramp=[t](float a,float b){return glm::smoothstep(a,b,t);};
        const float dark=ramp(.72f,S::blackout)*(1.f-ramp(S::vanish+.13f,S::recovery));
        const float tension=ramp(0.f,.67f)*(1.f-ramp(S::vanish,S::recovery));
        const bool rush=t>=S::rush;
        const float strike=ramp(S::rush,S::impact);
        const float hit=glm::max(0.f,t-S::impact);
        const float tremor=strike*std::exp(-hit*4.f);
        const float visible=rush?ramp(S::rush,S::rush+.07f)*(1.f-ramp(S::vanish-.045f,S::vanish))
                                :ramp(.18f,.54f)*(1.f-ramp(.78f,.94f));
        shader.useShaderProgram();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        glDisable(GL_DEPTH_TEST);
        glUniform1f(clockSec,t);
        glUniform1f(energy,tension);
        glUniform1f(opacity,dark);
        glUniform1i(veil,1);
        glBindVertexArray(screen);
        glDrawArrays(GL_TRIANGLES,0,3);
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        if(visible>0.f) {
            glm::mat4 m(1.f);
            float angle=0.f;
            if(!rush) {
                // A fixed point in the hall, with regular occlusion by walls.
                V eye(view*glm::vec4(s.origin,1.f));
                eye.y+=.047f*std::sin(5.f*t);
                m=glm::translate(m,eye);
                angle=-.23f*ramp(.41f,.59f);
            } else {
                // Start behind the blackout, lunge towards the lens, recoil and bite.
                const float speed=1.f-strike;
                const float bite=ramp(1.82f,1.94f);
                float dist=.70f+2.9f*speed*speed+.10f*std::sin(8.f*hit)-.014f*bite;
                dist/=glm::min(1.f,.94f*projection[1][1]/projection[0][0]);
                m=glm::translate(m,V(.35f*speed+.022f*tremor*std::sin(95.f*t),
                                   .096f-.12f*speed+.020f*tremor*std::cos(82.f*t),-dist));
                angle=.31f*speed-.115f+.22f*bite+.064f*tremor*std::sin(76.f*t);
                m=glm::rotate(m,.12f*std::sin(16.f*hit)-.20f*speed,V(0,1,0));
                // Keep the near pass in front even if the player turned into a wall.
                glDepthRange(0.,.01);
            }
            m=glm::rotate(m,angle,V(0,0,1));
            glUniform1i(veil,0);glUniform1f(opacity,visible);
            glUniform1f(energy,rush?.70f+.30f*tremor:.21f);
            glUniform1f(jaw,strike*(.34f+.058f*std::sin(39.f*hit)-.29f*ramp(1.82f,1.96f)));
            glUniformMatrix4fv(pose,1,GL_FALSE,glm::value_ptr(m));
            glUniformMatrix4fv(projectionLoc,1,GL_FALSE,glm::value_ptr(projection));
            face.Draw(shader);
            if(rush) glDepthRange(0.,1.);
        }
        glBlendFunc(GL_ONE,GL_ZERO);
        glDisable(GL_BLEND);
    }
};
}
