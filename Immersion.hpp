#pragma once
#include "Shift.hpp"
#include "LampFlicker.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <iterator>
#include <optional>

namespace gps {
// Visual power transients are separate from fuse progress and flashlight charge.
struct IndoorLighting {
    enum Zone { Off, Store, Emergency, Restored };
    Zone zone=Off;
    std::minstd_rand random{137};
    glm::vec2 fixture{};
    float delay=0, age=0;
    int burstsLeft=0;
    bool outage=false;
    std::optional<glm::vec3> crackle;
    // XY is the fixture position in floor space, Z its dimming, W the circuit gain.
    glm::vec4 light{0,0,0,1};

    float range(float a,float b) { return std::uniform_real_distribution<float>(a,b)(random); }

    void advance(const Shift& s,glm::vec3 eye,float dt,bool enabled) {
        crackle.reset();
        Zone next=Off;
        if(enabled && !s.lift.busy() && !s.lift.inCabin && !s.smiler.active()) {
            if(s.lift.surface() && eye.x>=station::doorX && eye.x<22.6f && std::abs(eye.z)<8.8f)
                next=Store;
            if(s.lift.inB6() && (s.lift.power || s.call==Shift::Call::Finished))
                next=s.lift.power?Restored:Emergency;
        }
        light={0,0,0,1};
        if(next!=zone) {
            zone=next;
            delay=range(1.8f,3.2f);
            burstsLeft=3;
            age=0;
            outage=false;
        }
        if(zone==Off) return;
        if(delay>0) {
            delay-=dt;
            if(delay>0) return;
            age=-delay;
            outage=burstsLeft==0 && zone!=Restored;
            if(outage) burstsLeft=std::uniform_int_distribution<int>(3,5)(random);
            else {
                if(burstsLeft>0) --burstsLeft;
                // Pick a nearby live tube, and hold it for the full event.
                const auto* lamps=zone==Store?station::tubes:b6::panels;
                const int count=zone==Store?int(std::size(station::tubes)):
                                zone==Emergency?7:int(std::size(b6::panels));
                const glm::vec2 target(eye.x+range(-1.9f,1.9f),eye.z+range(-2.f,2.f));
                float best=1e6f;
                for(int i=0;i<count;++i) {
                    const auto d=lamps[i]-target;
                    if(glm::dot(d,d)<best) { best=glm::dot(d,d);fixture=lamps[i]; }
                }
            }
        } else age+=dt;

        if(outage) {
            light.w=1.f-.955f*glm::smoothstep(0.f,.14f,age)*(1.f-glm::smoothstep(1.12f,1.64f,age));
            if(age>=1.64f) delay=range(6.f,10.f);
        } else {
            light=glm::vec4(fixture,lamp::dimming(age),1.f);
            if(age>=lamp::soundAt) {
                crackle=glm::vec3(fixture.x,zone==Store?3.335f:2.84f,fixture.y);
                delay=range(2.5f,4.2f);
            }
        }
    }
};

// Ephemeral camera and screen effects. Reset them on a new shift or a checkpoint.
struct Immersion {
    IndoorLighting lighting;
    struct Pickup {
        float progress=1.f;
        glm::mat4 from{1.f};
    };
    Pickup pickups[Shift::EndTargets];
    float start=0, stride=0, landing=0, panic=0, heartbeat=0;
    void advance(const Shift& s,glm::vec3 eye,const glm::mat4& view,float dt,bool flicker) {
        if(s.paused()) return;
        start=glm::min(1.f,start+dt);
        lighting.advance(s,eye,dt,flicker);
        for(auto& item:pickups) item.progress=glm::min(1.f,item.progress+dt/.61f);
        if(s.recordPlaced) pickups[Shift::Vinyl].progress=1.f;
        if(s.pickup!=Shift::Nothing) {
            const auto pose=glm::translate(view,glm::vec3(0,-s.lift.depth,0))*s.pickupPose;
            pickups[s.pickup]={0.f,pose};
        }
    }

    glm::mat4 camera(const Shift& s,glm::mat4 base,float dt,float distance,int motion) {
        const auto& feet=s.feet;
        const float amount=motion*.01f;
        const float walking=feet.airborne || dt<=0 ? 0.f :
            glm::smoothstep(.08f,1.1f,distance/dt)*(feet.crouched?.4f:feet.running?1.52f:1.f);
        stride+=(walking-stride)*(1.f-std::exp(-13.f*dt));
        if(feet.landed) landing=.30f;
        else landing=glm::max(0.f,landing-dt);

        const float threat=s.hunter.chasing()?.42f+.58f*s.hunter.pressure():s.hunter.pressure();
        const float danger=s.lift.inB6() && !s.lift.power ?
            glm::max(glm::smoothstep(27.f,98.f,s.fear),threat):0.f;
        panic+=(danger-panic)*(1.f-std::exp(-(danger>panic?5.f:2.4f)*dt));
        heartbeat=std::fmod(heartbeat+dt*(1.1f+1.18f*panic),1.f);
        if(!motion) return base;

        const float pi=3.14159265f;
        const float phase=pi*(float(feet.count%2)+feet.phase);
        const float sway=stride*std::sin(phase);
        const float impact=s.smiler.elapsed-Smiler::impact;
        const float kick=impact<0.f?0.f:std::exp(-5.f*impact);
        const float t=s.time;
        const float tremor=panic*.0035f+kick*.042f;
        float lift=0;
        if(s.lift.phase==Descent::Travel) {
            const float u=s.lift.elapsed/Descent::seconds;
            lift=(s.lift.ascending()?1.f:-1.f)*(.038f*std::sin(2*pi*u)+.005f*std::sin(16*pi*u));
        }
        // Full step vertically, alternating left/right over two steps.
        float y=.021f*stride*std::cos(2*phase)+.048f*std::sin(pi*landing/.30f)+lift;
        glm::mat4 pose=glm::translate(glm::mat4(1),amount*glm::vec3(.014f*sway,y,0));
        pose=glm::rotate(pose,amount*(.005f*sway+tremor*std::sin(26*t)),glm::vec3(0,0,1));
        pose=glm::rotate(pose,amount*(tremor*std::sin(39*t)+.003f*panic*std::sin(2*pi*heartbeat)),glm::vec3(1,0,0));
        pose=glm::rotate(pose,amount*tremor*std::cos(32*t),glm::vec3(0,1,0));
        return pose*base;
    }

    float edge() const {
        const float beat=std::sin(3.14159265f*heartbeat);
        return panic*(.32f+.24f*std::exp(-10.f*beat*beat));
    }
    float fade(const Shift& s) const {
        if(s.hunter.caught) return glm::smoothstep(1.43f,1.97f,s.deathTime);
        if(s.lift.phase==Descent::Travel) {
            const float t=s.lift.elapsed/Descent::seconds;
            return glm::smoothstep(.23f,.47f,t)*(1.f-glm::smoothstep(.53f,.78f,t));
        }
        return 1.f-glm::smoothstep(0.f,.72f,start);
    }
};
}
