#pragma once
#include "Shader.hpp"
#include "GameSettings.hpp"
#include "Shift.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>

namespace gps {
// The scene stays in linear HDR through MSAA resolve and bloom. The final
// fullscreen draw converts to sRGB via the window framebuffer, before the HUD.
class PostProcess {
    using M=glm::mat4;
    struct Target {
        GLuint fbo=0,texture=0;
        int w=0,h=0;
        void bind() const {
            glBindFramebuffer(GL_FRAMEBUFFER,fbo);
            glViewport(0,0,w,h);
        }
        void release() {
            glDeleteFramebuffers(1,&fbo);
            glDeleteTextures(1,&texture);
            *this={};
        }
    };
    Target scene,glow[5],occlusion,tonemapped;
    GLuint vao=0,msaa=0,buffers[2]{},depth=0;
    int quality=-1,levels=0;
    Shader bloom,combine,dust,ssao,finalPass;
    GLint passLoc,bloomLoc,projectionLoc,worldLoc,stepsLoc,gradeLoc,enableAO,rainLoc;
    GLint aoProjection,aoSamples,opticsLoc,frameLoc,fxaaLoc;
    GLint dustView,dustProjection,dustTime,dustEye,dustAmbient,dustBeam;

    static GLint locate(const Shader& shader,const char* name) {
        GLint loc=glGetUniformLocation(shader.shaderProgram,name);
        if(loc<0) throw std::runtime_error(std::string("Post-processing uniform missing: ")+name);
        return loc;
    }
    static void attach(GLuint& id,int w,int h,GLenum format) {
        const bool isDepth=format==GL_DEPTH_COMPONENT24;
        const bool nearest=isDepth || format==GL_RG16F;
        glGenTextures(1,&id);
        glBindTexture(GL_TEXTURE_2D,id);
        glTexImage2D(GL_TEXTURE_2D,0,format,w,h,0,isDepth?GL_DEPTH_COMPONENT:GL_RGB,GL_FLOAT,nullptr);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,nearest?GL_NEAREST:GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,nearest?GL_NEAREST:GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER,isDepth?GL_DEPTH_ATTACHMENT:GL_COLOR_ATTACHMENT0,
                               GL_TEXTURE_2D,id,0);
    }
    static bool allocate(Target& target,int w,int h,GLuint* depthId=nullptr,GLenum format=GL_R11F_G11F_B10F) {
        target.w=w;
        target.h=h;
        glGenFramebuffers(1,&target.fbo);
        target.bind();
        attach(target.texture,w,h,format);
        if(depthId) attach(*depthId,w,h,GL_DEPTH_COMPONENT24);
        return glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE;
    }
    void releaseSamples() {
        glDeleteFramebuffers(1,&msaa);
        glDeleteRenderbuffers(2,buffers);
        msaa=buffers[0]=buffers[1]=0;
    }
    void releaseTargets() {
        releaseSamples();
        for(auto& level:glow) level.release();
        scene.release();
        occlusion.release();
        tonemapped.release();
        glDeleteTextures(1,&depth);
        depth=0;
    }
    bool resize(int w,int h,int preset) {
        releaseTargets();
        quality=preset;
        glActiveTexture(GL_TEXTURE0);
        if(!allocate(scene,w,h,&depth) || !allocate(tonemapped,w,h) ||
           !allocate(occlusion,(w+1)/2,(h+1)/2,nullptr,GL_RG16F)) return false;
        GLint limit=0;
        glGetIntegerv(GL_MAX_SAMPLES,&limit);
        int samples=std::min(limit,preset<2?2:4);
        if(samples>1) {
            glGenFramebuffers(1,&msaa);
            glBindFramebuffer(GL_FRAMEBUFFER,msaa);
            glGenRenderbuffers(2,buffers);
            for(int i=0;i<2;++i) {
                glBindRenderbuffer(GL_RENDERBUFFER,buffers[i]);
                glRenderbufferStorageMultisample(GL_RENDERBUFFER,samples,
                        i?GL_DEPTH_COMPONENT24:GL_R11F_G11F_B10F,w,h);
                glFramebufferRenderbuffer(GL_FRAMEBUFFER,i?GL_DEPTH_ATTACHMENT:GL_COLOR_ATTACHMENT0,
                                          GL_RENDERBUFFER,buffers[i]);
            }
            glBindRenderbuffer(GL_RENDERBUFFER,0);
            // Some drivers expose fewer samples for floating-point color.
            if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) releaseSamples();
        }
        levels=quality==0?3:quality==3?5:4;
        if(quality<2) { w=(w+1)/2; h=(h+1)/2; }
        for(int i=0;i<levels;i++) {
            w=(w+1)/2; h=(h+1)/2;
            if(!allocate(glow[i],w,h)) return false;
        }
        glBindTexture(GL_TEXTURE_2D,0);
        return true;
    }
    static glm::vec4 roomGrade(const Descent& lift,glm::vec3 eye,bool storeVisible,int timeOfDay) {
        // RGB gains and saturation. Blend through the glass and lift thresholds.
        const glm::vec4 exterior=timeOfDay==GameSettings::Day?glm::vec4(1.f,1.f,1.025f,1.02f):
            timeOfDay==GameSettings::Sunset?glm::vec4(1.07f,.974f,.96f,1.03f):glm::vec4(.91f,.988f,1.095f,.94f);
        const glm::vec4 shop(1.025f,1.04f,.966f,.96f);
        const glm::vec4 cabin(.91f,1.005f,1.06f,.78f),brick(1.11f,.975f,.88f,.93f);
        const glm::vec4 halls=lift.power?glm::vec4(1.018f,1.025f,.935f,.91f):
                                         glm::vec4(.986f,1.052f,.835f,.83f);
        if(lift.phase==Descent::Travel) return cabin;
        const float entrance=storeVisible?glm::smoothstep(13.45f,15.f,eye.x)*
            (1.f-glm::smoothstep(22.25f,22.95f,eye.x))*
            (1.f-glm::smoothstep(8.65f,9.25f,std::abs(eye.z))):0.f;
        const glm::vec4 zone=lift.extraFloor?glm::vec4(1.f,1.f,1.f,.94f):
            lift.below?(lift.brick?brick:halls):glm::mix(exterior,shop,entrance);
        const bool atLift=storeVisible && std::abs(eye.x-20.31f)<2.06f && eye.z<11.85f;
        return glm::mix(zone,cabin,atLift?glm::smoothstep(8.12f,9.28f,eye.z):0.f);
    }
    void drawDust(const Shift& s,const M& view,const M& projection,float supply) {
        if(s.smiler.active() || s.lift.busy()) return;
        const auto local=glm::translate(view,glm::vec3(0,-s.lift.depth,0));
        const auto eye=glm::vec3(glm::inverse(local)[3]);
        const bool inside=eye.x>station::doorX && eye.x<22.6f && std::abs(eye.z)<8.8f;
        const float ambient=s.lift.inB6()?(s.lift.power?.09f:.013f):
                            s.lift.extraFloor?.06f:s.lift.brick?.09f:inside?.11f:.026f;
        dust.useShaderProgram();
        glUniformMatrix4fv(dustView,1,GL_FALSE,glm::value_ptr(local));
        glUniformMatrix4fv(dustProjection,1,GL_FALSE,glm::value_ptr(projection));
        glUniform3fv(dustEye,1,glm::value_ptr(eye));
        glUniform1f(dustTime,s.time);
        glUniform1f(dustAmbient,ambient*supply);
        glUniform1i(dustBeam,s.beamOn());
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,320+quality*240);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    }
    void diffuseBloom() {
        bloom.useShaderProgram();
        GLuint source=scene.texture;
        for(int i=0;i<levels;i++) {
            glow[i].bind();
            glBindTexture(GL_TEXTURE_2D,source);
            glUniform1i(passLoc,i==0?0:1);
            glDrawArrays(GL_TRIANGLES,0,3);
            source=glow[i].texture;
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE);
        glUniform1i(passLoc,2);
        for(int i=levels-1;i>0;--i) {
            glow[i-1].bind();
            glBindTexture(GL_TEXTURE_2D,glow[i].texture);
            glDrawArrays(GL_TRIANGLES,0,3);
        }
        glDisable(GL_BLEND);
    }
public:
    PostProcess()=default;
    PostProcess(const PostProcess&)=delete;
    PostProcess& operator=(const PostProcess&)=delete;
    ~PostProcess() {
        releaseTargets();
        glDeleteVertexArrays(1,&vao);
        for(auto id:{bloom.shaderProgram,combine.shaderProgram,dust.shaderProgram,
                     ssao.shaderProgram,finalPass.shaderProgram})
            if(id) glDeleteProgram(id);
    }
    void load() {
        glGenVertexArrays(1,&vao);
        bloom.loadShader("shaders/post.vert","shaders/bloom.frag");
        combine.loadShader("shaders/post.vert","shaders/post.frag");
        ssao.loadShader("shaders/post.vert","shaders/ssao.frag");
        finalPass.loadShader("shaders/post.vert","shaders/finish.frag");
        dust.loadShader("shaders/dust.vert","shaders/dust.frag");
        passLoc=locate(bloom,"pass");
        glProgramUniform1i(combine.shaderProgram,locate(combine,"halo"),1);
        glProgramUniform1i(combine.shaderProgram,locate(combine,"depthMap"),2);
        glProgramUniform1i(combine.shaderProgram,locate(combine,"occlusionMap"),3);
        enableAO=locate(combine,"useAO");
        gradeLoc=locate(combine,"grade");
        rainLoc=locate(combine,"rain");
        aoProjection=locate(ssao,"projection");
        aoSamples=locate(ssao,"samples");
        opticsLoc=locate(finalPass,"optics");
        frameLoc=locate(finalPass,"frame");
        fxaaLoc=locate(finalPass,"fxaa");
        projectionLoc=locate(combine,"projection");
        worldLoc=locate(combine,"eyeToWorld");
        stepsLoc=locate(combine,"steps");
        bloomLoc=locate(combine,"bloomStrength");
        dustView=locate(dust,"view");
        dustProjection=locate(dust,"projection");
        dustTime=locate(dust,"time");
        dustEye=locate(dust,"eye");
        dustAmbient=locate(dust,"ambient");
        dustBeam=locate(dust,"torchOn");
    }
    bool begin(int width,int height,const GameSettings& options) {
        if(!options.postProcessing) {
            if(scene.fbo) releaseTargets();
            return false;
        }
        if(width<=0 || height<=0) return false;
        if(width!=scene.w || height!=scene.h || quality!=options.quality) {
            if(!resize(width,height,options.quality)) {
                glBindFramebuffer(GL_FRAMEBUFFER,0);
                glViewport(0,0,width,height);
                releaseTargets();
                throw std::runtime_error("Incomplete HDR framebuffer");
            }
        }
        glBindFramebuffer(GL_FRAMEBUFFER,msaa?msaa:scene.fbo);
        glViewport(0,0,width,height);
        return true;
    }
    void finish(const GameSettings& options,const Shift& s,const M& view,const M& projection,
                bool storeVisible,float supply,float pulse=0.f,float rain=0.f) {
        glBindVertexArray(vao);
        glDisable(GL_CULL_FACE);
        const auto eye=glm::inverse(view);
        const bool inside=eye[3].x>14.34f && eye[3].x<22.56f && std::abs(eye[3].z)<8.7f;
        if(options.dust && (rain==0.f || inside)) drawDust(s,view,projection,supply);
        const bool ao=options.ssao && !s.smiler.obscured();
        const bool floor=options.reflections && s.lift.surface() && ((storeVisible && inside) || rain>0.f);
        if(msaa) {
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER,scene.fbo);
            glBlitFramebuffer(0,0,scene.w,scene.h,0,0,scene.w,scene.h,
                              GL_COLOR_BUFFER_BIT|((floor || ao)?GL_DEPTH_BUFFER_BIT:0),GL_NEAREST);
        }
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glActiveTexture(GL_TEXTURE0);
        if(ao) {
            occlusion.bind();
            ssao.useShaderProgram();
            glUniformMatrix4fv(aoProjection,1,GL_FALSE,glm::value_ptr(projection));
            glUniform1i(aoSamples,8+4*quality);
            glBindTexture(GL_TEXTURE_2D,depth);
            glDrawArrays(GL_TRIANGLES,0,3);
        }
        if(options.bloom) diffuseBloom();
        tonemapped.bind();
        combine.useShaderProgram();
        glUniform1i(enableAO,ao);
        const auto grade=options.colorGrading?roomGrade(s.lift,glm::vec3(eye[3]),storeVisible,options.timeOfDay):glm::vec4(1);
        glUniform1f(rainLoc,rain);
        glUniform4fv(gradeLoc,1,glm::value_ptr(grade));
        glUniform1f(bloomLoc,.009f*options.bloom);
        glUniformMatrix4fv(projectionLoc,1,GL_FALSE,glm::value_ptr(projection));
        glUniformMatrix4fv(worldLoc,1,GL_FALSE,glm::value_ptr(eye));
        glUniform1i(stepsLoc,floor?10+quality*6:0);
        glBindTexture(GL_TEXTURE_2D,scene.texture);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D,glow[0].texture);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D,depth);
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D,occlusion.texture);
        glDrawArrays(GL_TRIANGLES,0,3);

        glBindFramebuffer(GL_FRAMEBUFFER,0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D,tonemapped.texture);
        finalPass.useShaderProgram();
        const float panic=s.smiler.obscured()?0.f:pulse*glm::min(1.f,options.vignette/35.f);
        glUniform4f(opticsLoc,.007f*options.vignette,panic,.031f*options.aberration,.0009f*options.filmGrain);
        glUniform1f(frameLoc,std::floor(s.time*24.f));
        glUniform1i(fxaaLoc,options.fxaa);
        glDrawArrays(GL_TRIANGLES,0,3);
        for(int i=3;i>=0;--i) {
            glActiveTexture(GL_TEXTURE0+i);
            glBindTexture(GL_TEXTURE_2D,0);
        }
        glBindVertexArray(0);
        glBlendFunc(GL_ONE,GL_ZERO);
        glEnable(GL_CULL_FACE);
        glDepthMask(GL_TRUE);
        glEnable(GL_DEPTH_TEST);
    }
};
}
