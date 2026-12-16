#include "Immersion.hpp"
#include <cassert>
#include <iostream>

using namespace gps;
using V=glm::vec3;
using M=glm::mat4;

static void checkBursts(int fps,bool below,bool powered) {
    Shift s;
    s.lift.below=below;
    s.lift.power=powered;
    s.call=Shift::Call::Finished;
    const V eye=below?V(19,-16.16f,4):V(15,1.84f,-1);
    IndoorLighting lights;
    const float dt=1.f/fps;
    int dips=0,sounds=0;
    bool dim=false;
    glm::vec2 source{};
    float previous=0;
    for(int i=1;i<=fps*18;i++) {
        lights.advance(s,eye,dt,true);
        const bool low=lights.light.z>.35f;
        if(low && !dim) {
            if(!dips) source=lights.fixture;
            assert(source==lights.fixture);
            ++dips;
        }
        dim=low;
        if(lights.crackle) {
            assert(dips==3 && !dim && lights.light.z==0);
            assert(*lights.crackle==V(source.x,below?2.84f:3.335f,source.y));
            const float interval=i*dt-previous;
            assert(interval<5.55f && interval>2.8f);
            previous=i*dt;
            dips=0;
            if(++sounds==3) break;
        }
    }
    assert(sounds==3);
    lights.advance(s,eye,dt,true);
    assert(!lights.crackle);
    for(int i=0;i<18*fps && lights.light.z<.35f;i++) lights.advance(s,eye,dt,true);
    assert(lights.light.z>=.35f);
    for(int i=0;i<fps*3;i++) {
        lights.advance(s,eye,dt,false);
        assert(!lights.crackle && lights.light==glm::vec4(0,0,0,1));
    }
}

int main() {
    const V eye(15.18f,1.84f,-1.89f);
    const M view=glm::lookAt(eye,Shift::bounds(Shift::Torch).center,V(0,1,0));
    for(int fps:{10,30,60,144,240}) {
        checkBursts(fps,false,false);
        checkBursts(fps,true,false);
        checkBursts(fps,true,true);
        const float dt=1.f/fps;
        Shift s;
        Immersion fx;
        station::Entrance entrance;
        assert(fx.fade(s)==1);
        s.usePressed=true;
        s.update(dt,eye,view,entrance,3);
        assert(s.pickup==Shift::Torch && s.hasTorch);
        fx.advance(s,eye,view,dt,true);
        const auto& item=fx.pickups[Shift::Torch];
        assert(item.progress==0 && item.from[3].z<0);
        s.toggleJournal();
        const float remaining=fx.lighting.delay;
        fx.advance(s,eye,view,.5f,true);
        assert(fx.lighting.delay==remaining && item.progress==0);
        s.toggleJournal();
        s.toggleInventory();
        for(int i=0;i<fps;i++) {
            s.update(dt,eye,view,entrance,3);
            fx.advance(s,eye,view,dt,true);
            assert(s.pickup==Shift::Nothing);
            if((i+1)*dt<.60f) assert(item.progress<1.f);
        }
        assert(item.progress==1.f && fx.fade(s)==0.f);
        s.toggleInventory();
        for(int i=0;i<fps;i++) {
            s.feet.advance(dt,V(2.5f*dt,0,0),true,false);
            fx.camera(s,view,dt,2.5f*dt,75);
        }
        assert(fx.stride>.99f);
        for(int i=0;i<fps;i++) {
            s.feet.advance(dt,V(0),true,false);
            fx.camera(s,view,dt,0,75);
        }
        assert(fx.stride<.001f);
        s.lift.phase=Descent::Travel;
        s.lift.elapsed=Descent::seconds*.5f;
        assert(fx.fade(s)==1);
        s.lift.elapsed=Descent::seconds;
        assert(fx.fade(s)==0);
        s.lift.phase=Descent::Idle;
        int dips=0;
        float dark=0;
        for(int i=0;i<30*fps;i++) {
            fx.lighting.advance(s,eye,dt,true);
            const auto light=fx.lighting.light;
            if(light.z>.3f) ++dips;
            if(light.w<.15f) dark+=dt;
        }
        assert(dips>0 && dark>.8f && dark<1.6f);
        assert(!s.lift.power && s.quest.installed==0);
        fx.lighting.advance(s,eye,dt,false);
        assert(fx.lighting.light==glm::vec4(0,0,0,1));
        s.lift.below=true;
        s.call=Shift::Call::Answered;
        for(int i=0;i<10*fps;i++) {
            fx.lighting.advance(s,eye,dt,true);
            assert(fx.lighting.light==glm::vec4(0,0,0,1));
        }
        s.call=Shift::Call::Finished;
        s.hunter.active=true;
        s.hunter.state=Pursuit::State::Chase;
        s.hunter.distance=14.f;
        for(int i=0;i<fps;i++) fx.camera(s,view,dt,0,0);
        assert(fx.edge()>.1f);
        s.hunter={};
        s.fear=100;
        for(int i=0;i<fps;i++) {
            fx.camera(s,view,dt,0,75);
            fx.lighting.advance(s,eye,dt,true);
        }
        assert(fx.edge()>.3f && fx.lighting.zone==IndoorLighting::Emergency);
        assert(fx.camera(s,view,dt,0,0)==view);
        s.lift.power=true;
        for(int i=0;i<60*fps;i++) {
            fx.camera(s,view,dt,0,0);
            fx.lighting.advance(s,eye,dt,true);
            assert(fx.lighting.light.w==1.f);
        }
        assert(fx.edge()<.001f);
        s.hunter.caught=true;
        s.deathTime=1.99f;
        assert(fx.fade(s)==1);
        std::cout<<fps<<" FPS OK\n";
    }
}
