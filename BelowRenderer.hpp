#pragma once
#include "Shift.hpp"
#include "Model3D.hpp"
#include "ShadowMaps.hpp"
#include "SmilerRenderer.hpp"
#include <glm/gtc/type_ptr.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <iterator>
#include <future>
#include <chrono>
#include <stdexcept>

namespace gps {
class BelowRenderer {
    enum Part { Cabin, Screen, Halls, Lights, Beacon, Phone, PhoneLamp, PhoneGlass,
                Tree, Balloon, Pills, Brick, Arcade, Lamp, Oak, Iron, Black,
                Spine, Arm, Leg, Shin, Extra, Landing, Count };
    Model3D parts[Count];
    Shader shader{};
    SmilerRenderer apparition;
    GLint viewLoc,projectionLoc,modelLoc,mode,depth,time,power,torch,phoneFlash,floorLoc;
    GLint rippleLoc;
    void put(Part id) {
        glUniform1i(mode,int(id));
        parts[id].Draw(shader);
    }
    void prop(Part id,glm::vec3 position,float angle=0.f,glm::vec3 axis={0,1,0}) {
        const auto m=glm::rotate(glm::translate(glm::mat4(1.f),position),angle,axis);
        glUniformMatrix4fv(modelLoc,1,GL_FALSE,glm::value_ptr(m));
        put(id);
    }
    template<class Place> void props(const Shift& s,Place place) {
        // Pivot the string about its knot on the corner of desk A.
        const auto& a=Quest07::desks[0];
        const auto& b=Quest07::desks[1];
        const float sway=.052f*std::sin(s.time*1.37f)+.022f*std::sin(s.time*.79f);
        place(Balloon,{a.x+.928f,1.045f,a.z+.19f},sway-.05f,{0,0,1});
        const glm::vec3 deskB{b.x,0.f,b.z};
        for(int i=0;i<2;++i)
            if(!s.picked[i]) place(Pills,deskB+b6::bottles[i],b6::bottleYaw[i]);

    }
    // Identical articulated pose in the light and camera passes.
    template<class Draw> void creature(const Shift& s,Draw draw) {
        const auto& h=s.hunter;
        if(!h.active) return;
        using V=glm::vec3;
        const V X(1,0,0),Y(0,1,0);
        const float swing=std::sin(h.stride);
        // Duck below the lift header. Solve the knee angles for a planted foot.
        const float duck=.085f*(1.f-glm::smoothstep(.2f,1.3f,std::abs(h.pos.z-8.76f)));
        const float bob=-.058f+.022f*std::cos(2*h.stride)-duck;
        auto root=glm::rotate(glm::translate(glm::mat4(1),h.pos),h.yaw,Y);
        auto body=glm::rotate(glm::translate(root,V(0,bob,0)),.11f*swing,Y);
        draw(Spine,body);
        for(float side:{-1.f,1.f}) {
            auto mirror=V(side,1,1);
            auto shoulder=glm::translate(body,V(side*.226f,1.982f,-.044f));
            float reach=h.visible?1.f-glm::smoothstep(.72f,2.4f,h.distance):0.f;
            draw(Arm,glm::scale(glm::rotate(shoulder,.31f*side*swing-.16f-1.10f*reach,X),mirror));
            auto hip=glm::translate(root,V(side*.096f,1.16f+bob,-.01f));
            const float stride=.326f*side*swing;
            const float lift=.134f*glm::max(0.f,side*std::cos(h.stride));
            const float height=1.16f+bob-lift;
            const float dist=std::sqrt(height*height+stride*stride);
            const float aim=std::atan2(-stride,height);
            const float a=.5686f,b=.591f;
            const float knee=std::acos(glm::clamp((a*a+dist*dist-b*b)/(2*a*dist),-1.f,1.f));
            const float bend=std::acos(glm::clamp((dist*dist-a*a-b*b)/(2*a*b),-1.f,1.f));
            auto thigh=glm::scale(glm::rotate(hip,aim-knee+.1128f,X),mirror);
            draw(Leg,thigh);
            draw(Shin,glm::rotate(glm::translate(thigh,V(0,-.565f,.064f)),bend-.1128f,X));
        }
    }
public:
    GLuint program() const { return shader.shaderProgram; }
    void casters(ShadowMaps& maps,const Shift& s) {
        using S=ShadowMaps;
        const glm::mat4 m(1.f);
        maps.add(parts[Cabin],m,S::Interior);
        if(!s.lift.below || s.lift.phase==Descent::Travel) return;
        if(s.lift.extraFloor) {
            maps.add(parts[Extra],m,S::Interior);
            maps.add(parts[Landing],m,S::Interior);
            return;
        }
        if(s.lift.brick) {
            for(auto id:{Brick,Arcade,Oak,Iron,Black}) maps.add(parts[id],m,S::Interior);
            return;
        }
        creature(s,[&](Part id,const glm::mat4& pose){maps.add(parts[id],pose,S::Interior);});
        maps.add(parts[Halls],m,S::Interior);
        maps.add(parts[Phone],glm::translate(m,b6::phoneMount),S::Interior);
        maps.add(parts[Tree],glm::translate(m,b6::treeBase),S::Interior,S::Pine);
        props(s,[&](Part id,glm::vec3 p,float angle,glm::vec3 axis=glm::vec3(0,1,0)) {
            maps.add(parts[id],glm::rotate(glm::translate(m,p),angle,axis),S::Interior);
        });
    }
    static void shadows(ShadowMaps& maps,glm::vec3 feet,bool powered,bool brick,int extraFloor) {
        if(extraFloor) {
            maps.down(0,{20.31f,2.52f,8.05f},144.f,4.2f,ShadowMaps::Interior);
            maps.down(1,{20.31f,2.67f,2.3f},144.f,5.5f,ShadowMaps::Interior);
            maps.down(2,{20.31f,2.67f,-4.f},144.f,5.5f,ShadowMaps::Interior);
            return;
        }
        if(brick) {
            maps.down(0,{17.18f,2.74f,.87f},137.f,3.2f,ShadowMaps::Interior);
            maps.down(1,{22.58f,2.74f,.87f},137.f,3.2f,ShadowMaps::Interior);
            maps.down(2,{20.31f,2.84f,6.745f},137.f,3.2f,ShadowMaps::Interior);
            return;
        }
        // First seven fixtures are the emergency circuit. Once power returns,
        // use the eight closest panels from tubes.obj in the existing layers.
        glm::vec2 panels[std::size(b6::panels)];
        std::copy(std::begin(b6::panels),std::end(b6::panels),panels);
        if(powered) {
            const glm::vec2 center(feet.x,feet.z);
            std::partial_sort(std::begin(panels),panels+8,std::end(panels),
                [center](glm::vec2 a,glm::vec2 b) {
                    a-=center;b-=center;
                    return glm::dot(a,a)<glm::dot(b,b);
                });
            // Keep the same cache slots when only the distance order changed.
            std::sort(panels,panels+8,[](glm::vec2 a,glm::vec2 b) {
                return a.x==b.x ? a.y<b.y : a.x<b.x;
            });
        }
        for(int i=0;i<(powered?8:7);i++)
            maps.down(i,{panels[i].x,2.84f,panels[i].y},132.f,3.2f,ShadowMaps::Interior);
        for(int i=0;i<3;i++) {
            auto d=Quest07::desks[i];
            maps.down(8+i,{d.x-.752f,1.30f,d.z-.178f},148.f,1.6f,ShadowMaps::Interior);
        }
    }
    ~BelowRenderer() { if(shader.shaderProgram) glDeleteProgram(shader.shaderProgram); }
private:
    std::string directory;
    int resident=0,nextPart=Count;
    std::future<Model3D::Pending> reading;
    Model3D::Pending uploading;
    static constexpr const char* names[Count]={"lift","screen","halls","tubes","signal",
                                  "phone","phone_lamp","phone_glass","tree","balloon","pills",
                                  "../brick/room","../brick/arc0","../brick/lamp","../brick/oak",
                                  "../brick/iron","../brick/black","hollow_spine","hollow_arm",
                                  "hollow_leg","hollow_shin"};
public:
    // The closed cabin hides loading. Direct level changes (including a
    // checkpoint restore) must have every part ready before the first draw.
    void syncFloor(const Descent& lift,ShadowMaps& maps) {
        const bool travelling=lift.phase==Descent::Travel ||
                              (lift.phase==Descent::Closing && !lift.below);
        const int wanted=travelling?lift.destination:lift.currentFloor();
        if(resident!=wanted) {
            // The worker captures a path, never a renderer or GL object.
            reading={};
            uploading.reset();
            for(int i=Halls;i<Landing;++i) parts[i].release();
            resident=wanted;
            nextPart=Descent::extra(wanted)?Extra:wanted?Halls:Count;
            maps.invalidate();
        }
        while(nextPart<(Descent::extra(resident)?Landing:Extra)) {
            if(nextPart!=Extra && (nextPart>=Brick && nextPart<=Black)!=(resident==Descent::Brick)) {
                ++nextPart;
                continue;
            }
            if(!uploading) {
                if(!reading.valid()) {
                    auto path=nextPart==Extra ? Descent::folder(resident)+"scene.bin" : directory+names[nextPart]+".obj";
                    if(travelling) reading=std::async(std::launch::async,Model3D::prepare,path);
                    else uploading=Model3D::prepare(path);
                }
                if(reading.valid()) {
                    if(travelling && reading.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
                        return;
                    uploading=reading.get();
                }
            }
            bool done=parts[nextPart].upload(*uploading,travelling);
            // The larger imported floors have many small material batches.
            if(nextPart==Extra && travelling)
                for(int batch=1;batch<6 && !done;++batch) done=parts[nextPart].upload(*uploading,true);
            if(done) {
                uploading.reset();
                ++nextPart;
            }
            if(travelling) return;
        }
    }
    void load(const std::string& dir) {
        directory=dir;
        for(int i=Cabin;i<=Screen;i++) parts[i].LoadModel(dir+names[i]+".obj");
        parts[Landing].LoadModel("models/floors/landing.obj");
        apparition.load(dir);
        shader.loadShader("shaders/basic.vert","shaders/below.frag");
        auto loc=[&](const char* key) {
            GLint id=glGetUniformLocation(shader.shaderProgram,key);
            if(id<0) throw std::runtime_error(std::string("06: below.frag / ")+key);
            return id;
        };
        viewLoc=loc("view");projectionLoc=loc("projection");modelLoc=loc("model");
        mode=loc("part");depth=loc("drop");time=loc("clockSec");
        power=loc("powered");torch=loc("torchOn");
        phoneFlash=loc("phoneFlash");
        floorLoc=loc("extraFloor");
        rippleLoc=loc("footRipples[0]");
        int index=0;
        auto sendPad=[&](const Descent::Platform& pad,float floor) {
            const auto key="servicePads["+std::to_string(index++)+"]";
            glProgramUniform4f(shader.shaderProgram,loc(key.c_str()),pad.x,pad.z,pad.y,floor);
        };
        for(const auto& route:Descent::routes) {
            sendPad(route.upper,float(route.floor));
            sendPad(route.lower,-float(route.floor));
        }
        glProgramUniform3fv(shader.shaderProgram,loc("phoneMount"),1,glm::value_ptr(b6::phoneMount));
        glProgramUniform3fv(shader.shaderProgram,loc("treeBase"),1,glm::value_ptr(b6::treeBase));
    }
    void draw(const Shift& s,const glm::mat4& view,const glm::mat4& projection,int level,const RenderView& camera) {
        if(level<station::firstLevel) return;
        shader.useShaderProgram();
        auto v=glm::translate(view,glm::vec3(0,-s.lift.depth,0));
        glm::mat4 m(1.f);
        glUniformMatrix4fv(modelLoc,1,GL_FALSE,glm::value_ptr(m));
        glUniformMatrix4fv(viewLoc,1,GL_FALSE,glm::value_ptr(v));
        glUniformMatrix4fv(projectionLoc,1,GL_FALSE,glm::value_ptr(projection));
        glUniform1i(torch,s.beamOn());glUniform1i(power,s.lift.power);
        glUniform1i(phoneFlash,s.phoneFlash());
        glUniform1f(time,s.time);glUniform1f(depth,s.lift.depth);
        glUniform1i(floorLoc,s.lift.extraFloor);
        if(s.lift.extraFloor==Descent::Pool)
            glUniform4fv(rippleLoc,3,glm::value_ptr(s.feet.ripples[0]));
        put(Cabin);put(Screen);
        if(s.lift.below && s.lift.phase!=Descent::Travel) {
            // Unele parti ale GLB-ului sunt plane vizibile din ambele sensuri.
            GLboolean cull=glIsEnabled(GL_CULL_FACE);
            glDisable(GL_CULL_FACE);
            if(s.lift.extraFloor) {
                glUniform1i(mode,int(Extra));
                parts[Extra].drawVisible(shader,camera.frustum);
                put(Landing);
                if(cull) glEnable(GL_CULL_FACE);
                return;
            }
            if(s.lift.brick) {
                for(auto id:{Brick,Arcade,Lamp,Oak,Iron,Black}) {
                    glUniform1i(mode,int(id));
                    parts[id].drawVisible(shader,camera.frustum);
                }
                if(cull) glEnable(GL_CULL_FACE);
                return;
            }
            glUniform1i(mode,int(Halls));
            parts[Halls].drawVisible(shader,camera.frustum);
            put(Lights);put(Beacon);
            creature(s,[&](Part id,const glm::mat4& pose) {
                glUniformMatrix4fv(modelLoc,1,GL_FALSE,glm::value_ptr(pose));
                put(id);
            });
            // Avoid drawing the dense foliage when it is behind the camera.
            if(camera.visible(parts[Tree].bounds().transformed(glm::translate(m,b6::treeBase))))
                prop(Tree,b6::treeBase);
            if(cull) glEnable(GL_CULL_FACE);

            props(s,[&](Part id,glm::vec3 p,float angle,glm::vec3 axis=glm::vec3(0,1,0)) {
                prop(id,p,angle,axis);
            });
            m=glm::translate(m,b6::phoneMount);
            glUniformMatrix4fv(modelLoc,1,GL_FALSE,glm::value_ptr(m));
            put(Phone);put(PhoneLamp);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glDepthMask(GL_FALSE);
            put(PhoneGlass);
            glDepthMask(GL_TRUE);
            glBlendFunc(GL_ONE,GL_ZERO);
            glDisable(GL_BLEND);
        }
    }
    // The full-screen blackout needs filled triangles even in wireframe.
    void drawScare(const Shift& s,const glm::mat4& view,const glm::mat4& projection,int level) {
        if(level>=station::firstLevel && s.lift.inB6() && s.lift.phase!=Descent::Travel)
            apparition.draw(s.smiler,glm::translate(view,glm::vec3(0,-s.lift.depth,0)),projection);
    }
};
}
