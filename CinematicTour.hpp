#pragma once
#include "Shift.hpp"
#include "Weather.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <iterator>

namespace gps {
// The tour owns its props, traffic and weather. It never advances the player's
// quest, collision state, phone or inventory, even when started mid-shift.
struct CinematicTour {
    using V=glm::vec3;
    using D=Descent;
    struct Shot {
        int floor;
        const char* title;
        const char* detail;
        V from,control,to,lookFrom,lookTo;
    };
    inline static constexpr Shot shots[]={
        {D::Ground,"Night shift","Local lights, moving traffic and a night skybox",
         {-5.6f,3.8f,-9.f},{-5.2f,2.4f,-4.f},{-5.1f,1.65f,.4f},
         {1.f,1.5f,3.f},{14.18f,2.2f,0.f}},
        {D::Ground,"The entrance","Depth testing, transparent glass and automatic doors",
         {5.4f,1.6f,2.7f},{10.4f,1.45f,-.5f},{15.38f,1.69f,-.12f},
         {14.18f,2.35f,0.f},{20.5f,1.4f,-.3f}},
        {D::Ground,"Aisle zero","Instanced shelves, distance-based detail and frustum culling",
         {15.48f,1.33f,-.27f},{17.53f,1.46f,-.21f},{20.86f,1.84f,-.27f},
         {19.5f,1.43f,-.12f},{21.26f,1.6f,3.7f}},
        {D::Ground,"Freight 013","Animated door transforms and dynamic shadow maps",
         {21.21f,1.7f,3.9f},{21.42f,1.55f,7.44f},{20.31f,1.63f,9.79f},
         {20.8f,1.52f,8.7f},{20.31f,1.62f,11.76f}},
        {D::Halls,"The call","Perspective shadow mapping from the flashlight",
         {20.31f,1.66f,8.01f},{20.56f,1.8f,5.49f},{19.63f,1.59f,4.27f},
         {19.12f,1.47f,3.52f},{18.62f,1.62f,4.9f}},
        {D::Brick,"The record","Local model rotation about the turntable spindle",
         {20.42f,2.02f,2.31f},{21.78f,1.81f,.89f},{23.27f,1.65f,.13f},
         {22.81f,1.38f,-1.13f},{22.95f,1.39f,-1.17f}},
        {D::Pool,"Below the surface","Procedural water shading and view-dependent reflections",
         {20.31f,1.47f,-8.25f},{20.31f,.83f,-10.65f},{20.31f,1.1f,-13.1f},
         {20.31f,.77f,-15.f},{20.31f,1.43f,-20.f}},
        {D::Mansion,"The last landing","Indexed meshes and interpolated vertex normals",
         {20.31f,1.75f,7.43f},{20.31f,2.f,4.92f},{20.31f,2.46f,2.45f},
         {20.31f,1.91f,-5.f},{20.31f,4.05f,-5.f}}
    };
    static constexpr int count=int(std::size(shots));
    static constexpr float seconds=8.f;
    bool active=false,paused=false,notes=true;
    int index=0;
    float elapsed=0;
    Shift state;
    Traffic traffic;
    station::Entrance entrance;
    WeatherState weather;
    V eye{};
    glm::mat4 view{1.f};

    const Shot& shot() const { return shots[index]; }
    float progress() const { return (index+elapsed/seconds)/count; }
    float fade() const {
        return 1.f-glm::smoothstep(0.f,.67f,glm::min(elapsed,seconds-elapsed));
    }
    void start() {
        *this=CinematicTour{};
        active=true;
        state.hasCard=state.hasTorch=state.recordPlaced=true;
        sample(0);
    }
    void seek(int direction) {
        index=(index+direction+count)%count;
        elapsed=paused?seconds*.5f:.68f;
        entrance={};
        sample(0);
    }
    void pause(bool value) {
        paused=value;
        // A paused demonstration should never be stuck on a black cut.
        if(paused) elapsed=glm::clamp(elapsed,.68f,seconds-.68f);
        sample(0);
    }
    void advance(float dt) {
        if(!active || paused) return;
        elapsed+=dt;
        while(elapsed>=seconds) {
            elapsed-=seconds;
            if(index==count-1) { active=false; return; }
            ++index;
        }
        sample(dt);
    }
private:
    void sample(float dt) {
        const auto& s=shot();
        const float u=glm::smoothstep(0.f,seconds,elapsed);
        auto& lift=state.lift;
        lift.below=s.floor!=D::Ground;
        lift.brick=s.floor==D::Brick;
        lift.extraFloor=D::extra(s.floor)?s.floor:0;
        lift.depth=D::floorDepth(s.floor);
        lift.power=lift.below && !lift.inB6();
        state.lit=lift.inB6();
        state.call=lift.inB6()?Shift::Call::Ringing:Shift::Call::Silent;
        state.ringTime=std::fmod(elapsed,Shift::ringPeriod);
        state.time=seconds*index+elapsed;
        state.slide=lift.below?1.f:index==3?glm::smoothstep(2.f,3.6f,elapsed):0.f;
        lift.holdOpen=state.slide>0.f?D::openSeconds:0.f;
        // Quadratic Bezier in floor-local space, then a single camera transform.
        const V drop(0,lift.depth,0);
        eye=glm::mix(glm::mix(s.from,s.control,u),glm::mix(s.control,s.to,u),u)-drop;
        view=glm::lookAt(eye,glm::mix(s.lookFrom,s.lookTo,u)-drop,V(0,1,0));
        if(!lift.below) {
            entrance.update(dt,eye,3);
            traffic.update(dt,V(1000,0,1000),0.f);
        }
    }
};
}
