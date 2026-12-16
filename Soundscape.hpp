#pragma once
#include "Shift.hpp"
#include <random>

namespace gps::sound {
using V=glm::vec3;
enum Surface { Street, Tile, Carpet, Metal, Brick, Wood };
inline Surface surface(const Descent& lift,V ear) {
    if(lift.inCabin || lift.busy()) return Metal;
    switch(lift.extraFloor) {
        case Descent::Garage:case Descent::Metro:return Street;
        case Descent::Factory:case Descent::Venator:return Metal;
        case Descent::Hospital:case Descent::Pool:return Tile;
        case Descent::Sewer:return Brick;
        case Descent::Mansion:return Wood;
    }
    if(lift.inB6()) return Carpet;
    if(lift.brick && lift.below) {
        // Floor footprint of the rug in room.obj.
        return ear.x>19.057f && ear.x<21.512f && ear.z>.020f && ear.z<3.572f ? Carpet:Brick;
    }
    if(ear.x>14.405f && ear.x<15.405f && std::abs(ear.z)<1.18f) return Carpet;
    return ear.x>=station::doorX && ear.x<22.6f && std::abs(ear.z)<8.8f ? Tile:Street;
}

// Each material has three shoe recordings. Avoid repeating the last take.
struct StepVariation {
    std::minstd_rand random{301};
    int take=0;
    int next() { return take=(take+1+int(random()%2))%3; }
    float pitch() { return std::uniform_real_distribution<float>(.94f,1.055f)(random); }
};

struct RainMix {
    float urban,roof,drips,exposure;
};

inline RainMix rainMix(V ear,float door,bool shop,bool stockroom,float wet,float volume) {
    if(wet<=0.f || volume<=0.f) return {};
    // Blend only through the open sliding entrance, never through the facade.
    float indoor=shop || stockroom ? 1.f:0.f;
    if(std::abs(ear.z)<station::leafWidth && std::abs(ear.x-station::doorX)<1.f) {
        const float blend=glm::smoothstep(station::doorX-1.f,station::doorX+1.f,ear.x);
        indoor=glm::mix(indoor,blend,door);
    }
    const float outside=.22f*wet*volume*std::sqrt(1.f-indoor);
    const float drips=(stockroom?.055f:.16f)*wet*volume*std::sqrt(indoor);
    const float exposure=volume*(stockroom?.08f:glm::mix(1.f,.24f,indoor));
    return {wet<1.f?outside:0.f,wet>=1.f?outside:0.f,drips,exposure};
}

struct Stereo {
    float left,right,cutoff;
};
// XAudio2 uses a two-channel master. Use listener space for equal-power
// panning, distance rolloff and high-frequency loss behind the head.
inline Stereo spatial(V relative,float range,float panOffset=0.f) {
    const float d2=glm::dot(relative,relative);
    const V direction=relative/std::sqrt(.01f+d2);
    const float rear=glm::max(0.f,direction.z);
    const float gain=(1.f-.18f*rear)/(1.f+d2/(range*range));
    const float pan=glm::clamp(.95f*direction.x+panOffset,-.98f,.98f);
    const float cutoff=(1.f-.65f*rear)/(1.f+.045f*std::sqrt(d2));
    return {gain*std::sqrt(.5f-.5f*pan),gain*std::sqrt(.5f+.5f*pan),cutoff};
}

inline float breathIntensity(float stamina) {
    constexpr float threshold=20.f;
    return stamina<threshold ? 1.f-.5f*stamina/threshold : 0.f;
}

struct Atmosphere {
    enum Event { None, Gasp, Whisper, FalseStep, Knock };
    std::minstd_rand rng{713};
    float tension=0, delay=3.6f;
    bool struck=false;
    int remaining=0, sequence=0;
    V source{},approach{};

    // World positions use the same floor-local coordinates as the room meshes.
    Event advance(const Shift& s,float dt,V ear,V forward) {
        if(s.paused() || dt<=0.f) return None;
        const bool scare=s.smiler.active() && s.smiler.elapsed>=Smiler::impact;
        const float pressure=s.hunter.pressure();
        const float alert=s.hunter.chasing()?.36f:s.hunter.active && s.hunter.state!=Pursuit::State::Patrol?.15f:0.f;
        const float goal=s.lift.power?0.f:scare?1.f:glm::max(.22f*s.fear*.01f,alert+.64f*pressure);
        tension+=(goal-tension)*(1.f-std::exp(-dt*(goal>tension?3.f:1.55f)));
        if(scare && !struck) {
            struck=true;
            return Gasp;
        }
        struck=scare;
        const bool halls=s.lift.inB6() && !s.lift.power && s.call==Shift::Call::Finished;
        if(!s.lift.below || s.lift.busy() || s.lift.inCabin || s.smiler.active() ||
           (!s.lift.brick && !halls) || pressure>.5f) {
            remaining=0;
            delay=glm::max(3.6f,delay);
            return None;
        }
        delay-=dt;
        if(delay>0.f) return None;
        auto random=[&](float a,float b){return std::uniform_real_distribution<float>(a,b)(rng);};
        if(!remaining) {
            forward.y=0.f;
            forward=glm::length(forward)>.001f?glm::normalize(forward):V(0,0,-1);
            const V side(-forward.z,0,forward.x);
            const float sign=(rng()%2)?1.f:-1.f;
            delay=random(8.f,16.f);
            switch(sequence++%3) {
                case 0:
                    source=ear-forward*1.35f+sign*side*1.1f;
                    return Whisper;
                case 1:
                    source=ear-forward*4.6f+sign*side*1.2f;
                    source.y=station::floorY;
                    approach=forward*.73f;
                    remaining=3;
                    break;
                default:
                    source=ear+sign*side*random(6.f,10.f)+forward*random(-4.f,5.f);
                    return Knock;
            }
        } else source+=approach;
        delay=--remaining?random(.38f,.54f):random(8.f,16.f);
        return FalseStep;
    }
};
}
