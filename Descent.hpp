#pragma once
#include "BelowLayout.hpp"
#include "Quest07.hpp"
#include "FloorNavigation.hpp"
#include <cmath>
#include <fstream>
#include <string>
#include <stdexcept>
#include <vector>

namespace gps {
struct Descent {
    enum Floor { Ground=0, Garage, Factory, Hospital, Metro, Brick, Halls, Mansion, Sewer, Pool, Venator, Last=Venator };
    inline static constexpr const char* labels[]={"G","B1","B2","B3","B4","B5","B6","B7","B8","B9","B10"};
    inline static constexpr const char* names[]={"Store","Old garage","Factory","Hospital","Metro station",
        "Brick room","Backrooms","Mansion","Sewer","Blood pool","Venator"};
    static bool extra(int floor) { return floor>Ground && floor<=Last && floor!=Brick && floor!=Halls; }
    static std::string folder(int floor) { return "models/floors/"+std::to_string(floor)+"/"; }
    int extraFloor=0;
    static bool layered(int floor) { return extra(floor); }
    floorNav::Layer support=floorNav::landing;
    // In the pool the surface supports floating pickups. The walking height
    // follows the submerged bank, including the stairs back out of the water.
    static constexpr float poolLevel=.203f;
    float waterDepth() const {
        if(extraFloor!=Pool || busy() || inCabin || std::abs(support.surface-poolLevel)>.001f)
            return 0.f;
        return std::max(0.f,poolLevel-support.walk);
    }
    float speedFactor() const {
        return 1.f-.48f*glm::smoothstep(0.f,.72f,waterDepth());
    }
    struct Platform { float x,z,y; };
    struct ServiceRoute { int floor; Platform upper,lower; };
    inline static constexpr ServiceRoute routes[]={
        {Pool,{57.99f,-50.72f,.11f},{57.99f,-50.72f,-8.13f}},
        {Pool,{58.07f,-93.52f,-8.13f},{58.07f,-93.52f,-21.89f}},
        {Pool,{105.83f,-82.88f,-44.93f},{105.83f,-82.88f,-89.09f}},
        {Sewer,{29.03f,-23.76f,.225f},{29.03f,-23.76f,-8.175f}},
        {Sewer,{32.79f,-77.52f,-.135f},{-6.73f,-82.64f,-8.375f}}
    };
    const Platform* serviceDestination(glm::vec3 eye) const {
        if((extraFloor!=Pool && extraFloor!=Sewer) || busy()) return nullptr;
        auto onPad=[&](const Platform& pad) {
            return std::abs(eye.x-pad.x)<.61f && std::abs(eye.z-pad.z)<.55f &&
                   std::abs(support.surface-pad.y)<.25f;
        };
        for(const auto& route:routes) if(route.floor==extraFloor) {
            if(onPad(route.upper)) return &route.lower;
            if(onPad(route.lower)) return &route.upper;
        }
        return nullptr;
    }
    bool servicePending=false;
    bool transfer(glm::vec3& eye) {
        servicePending=false;
        const auto* pad=serviceDestination(eye);
        if(!pad) return false;
        const glm::vec3 center(pad->x,pad->y,pad->z);
        const auto* next=floorNav::at(extraFloor,center,pad->y);
        if(!next) return false;
        eye={pad->x,eye.y+next->walk-support.walk,pad->z};
        support=*next;
        return true;
    }
    enum Phase { Idle, Closing, Travel, Opening };
    Phase phase=Idle;
    bool below=false, power=false, returned=false;
    bool brick=false, visitedBrick=false;
    bool inB6() const { return below && !brick && !extraFloor; }
    static constexpr float floorDepth(int floor) { return floor*3.f; }
    static constexpr float drop=18.f, seconds=4.f, openSeconds=4.f;
    int currentFloor() const { return !below?Ground:brick?Brick:extraFloor?extraFloor:Halls; }
    int destination=Ground;
    int selection=-1;
    bool panelOpen() const { return selection>=0; }
    bool ascending() const { return destination<currentFloor(); }
    float depth=0, elapsed=0;
    bool busy() const { return phase!=Idle; }
    bool surface() const { return !below && phase!=Travel; }
    bool inCabin=false, exiting=false;
    float holdOpen=0.f;
    static constexpr float sensorRange=1.35f;
    float b6Range=sensorRange;
    bool unlocked() const { return inCabin || holdOpen>0.f; }
    void scanCard() { holdOpen=openSeconds; }
    bool needsScan() const { return !below && exiting && returned && !visitedBrick; }
    bool available(int floor,bool danger) const {
        if(!inCabin || busy() || floor==currentFloor() || needsScan()) return false;
        if(inB6() && !power && danger) return false;
        return floor==Ground || floor==Halls || (power && returned && (floor==Brick || (extra(floor) && visitedBrick)));
    }
    bool start(int floor,bool danger) {
        if(!available(floor,danger)) return false;
        selection=-1;
        destination=floor;
        exiting=false;
        phase=Closing;
        holdOpen=0.f;
        return true;
    }

    // A single scan admits one player. Switch sides only after the player
    // has cleared the door at Z = 8.76 m by more than the collision radius.
    void autoDoor(float dt,glm::vec3 eye,float& door) {
        if(busy()) return;
        const bool aligned=eye.x>18.35f && eye.x<22.25f && eye.z<11.85f;
        const bool crossing=aligned && eye.z>8.45f && eye.z<=9.15f;
        if(!crossing) {
            const bool inside=aligned && eye.z>9.15f && (below || unlocked());
            if(inside!=inCabin) holdOpen=0.f;
            inCabin=inside;
            if(!inCabin) exiting=false;
        }

        if(below) {
            // The B6 sensor covers both sides of the threshold.
            const auto frame=station::service(0.f);
            const float distance=std::abs(eye.z-frame.z);
            // Wait for movement toward the door when arriving inside the trigger.
            if(b6Range==0.f) b6Range=glm::clamp(distance-.05f,.4f,sensorRange);
            if(distance<b6Range || distance>sensorRange) b6Range=sensorRange;
            const bool nearby=std::abs(eye.x-frame.x)<1.15f && distance<b6Range;
            holdOpen=nearby ? .35f : glm::max(0.f,holdOpen-dt);
        } else if(exiting && inCabin && eye.z<9.60f && std::abs(eye.x-20.31f)<1.15f) {
            // A late exit is possible even after the four-second hold expires.
            holdOpen=glm::max(.35f,holdOpen-dt);
        } else if(crossing) {
            // Keep the current scan valid while crossing the threshold.
            if(inCabin) holdOpen=glm::max(holdOpen,.2f);
        } else {
            holdOpen=glm::max(0.f,holdOpen-dt);
        }
        door=glm::clamp(door+(holdOpen>0.f?1.25f:-1.25f)*dt,0.f,1.f);
    }

    // Switch scenes only with the door closed.
    void advance(float dt,float& door) {
        switch(phase) {
            case Idle: break;
            case Closing:
                door=glm::max(0.f,door-1.25f*dt);
                if(door<=0.f) { elapsed=0; phase=Travel; }
                break;
            case Travel: {
                elapsed=glm::min(seconds,elapsed+dt);
                float t=elapsed/seconds;
                float u=t*t*(3.f-2.f*t);
                depth=glm::mix(floorDepth(currentFloor()),floorDepth(destination),u);
                if(t>=1.f) {
                    below=destination!=Ground;
                    brick=destination==Brick;
                    extraFloor=extra(destination)?destination:0;
                    support=floorNav::landing;
                    if(!below && power) returned=true;
                    if(brick) visitedBrick=true;
                    // Basement landings use the same proximity sensor.
                    if(below) b6Range=0.f;
                    phase=below ? Idle : Opening;
                }
                break;
            }
            case Opening:
                door=glm::min(1.f,door+1.25f*dt);
                if(door>=1.f) { phase=Idle; holdOpen=openSeconds; exiting=true; }
                break;
        }
    }
    float ceiling(glm::vec3 p,int level,float radius) const {
        if(layered(extraFloor) && !busy()) {
            const float top=p.z>floorNav::threshold-radius?
                std::min(support.ceiling,floorNav::landing.ceiling):support.ceiling;
            return top-depth;
        }
        if(surface() && level>=station::firstLevel && touches(p,station::entranceHeader,radius))
            return station::entranceClearance;
        // Rezervam loc si sub grinda din usa si sub corpurile de iluminat.
        if(level>=station::firstLevel && p.x>18.f && p.x<22.6f && p.z>8.08f && p.z<12.15f)
            return 2.60f-depth;
        return below?2.84f-depth:1e6f;
    }
    static bool touches(glm::vec3 p,station::Rect b,float r) {
        float x=glm::max(0.f,std::abs(p.x-b.x)-b.hx);
        float z=glm::max(0.f,std::abs(p.z-b.z)-b.hz);
        return x*x+z*z<r*r;
    }
    static bool freeAt(glm::vec3 p,float door,float radius,bool brickRoom=false,int extraFloor=0) {
        if(extraFloor) {
            if(p.z<=floorNav::threshold && !floorNav::at(extraFloor,p,p.y,1.9f)) return false;
            if(p.z>floorNav::threshold-radius && p.z<9.12f &&
               std::abs(p.x-floorNav::doorCenter)>floorNav::doorHalfWidth-radius) return false;
            if(p.z>=9.12f && (p.x<18.25f || p.x>22.35f || p.z>11.84f)) return false;
            if(p.z<floorNav::threshold-radius) return true;
        } else if(brickRoom) {
            // T-shaped brick room, four boarded windows and three solid props.
            constexpr station::Rect walls[]={
                {20.2f,-2.16f,5.4f,.06f},{14.82f,1.43f,.07f,3.6f},{25.57f,1.43f,.07f,3.6f},
                {16.21f,5.02f,1.38f,.06f},{24.3f,5.02f,1.27f,.06f},
                {17.48f,6.76f,.06f,1.82f},{23.14f,6.76f,.06f,1.82f},
                {18.58f,8.58f,1.06f,.06f},{22.04f,8.58f,1.08f,.06f},
                {17.12f,-2.04f,.93f,.09f},{20.43f,-2.04f,.93f,.09f},
                {14.95f,2.78f,.09f,.93f},{25.44f,1.04f,.09f,.93f},
                {16.12f,-1.47f,.48f,.49f},{22.86f,-1.17f,.82f,.52f},{22.7f,5.51f,.23f,.23f}
            };
            for(auto b:walls) if(touches(p,b,radius)) return false;
        } else {
            for(auto b:Quest07::desks) if(touches(p,b,radius)) return false;
            if(touches(p,b6::tree,radius)) return false;
            if(touches(p,b6::phone,radius)) return false;
            for(auto b:b6::walls) if(touches(p,b,radius)) return false;
        }
        // Test the stockroom walls, crates and sliding panel.
        for(auto b:station::shell) if(b.z>8.5f && touches(p,b,radius)) return false;
        for(int i=2;i<=3;++i) if(touches(p,station::cases[i],radius)) return false;
        return !touches(p,station::service(door),radius);
    }
    glm::vec3 moveLayered(glm::vec3 from,glm::vec3 to,float door,float radius) {
        const auto delta=to-from;
        const int steps=std::max(1,int(std::ceil(glm::length(delta)/.035f)));
        const auto step=delta/float(steps);
        auto tryMove=[&](glm::vec3 p) {
            const auto* layer=floorNav::at(extraFloor,p,support.surface);
            if(!layer) return;
            if(p.z>=floorNav::threshold-radius &&
               !freeAt({p.x,layer->surface,p.z},door,radius,false,extraFloor)) return;
            support=*layer;
            from=p;
        };
        for(int i=0;i<steps;++i) {
            tryMove(from+glm::vec3(step.x,0,0));
            tryMove(from+glm::vec3(0,0,step.z));
        }
        return from;
    }
    static glm::vec3 move(glm::vec3 a,glm::vec3 b,float door,float radius,bool brickRoom=false,int extraFloor=0) {
        glm::vec3 d=b-a;
        int n=glm::max(1,int(std::ceil(glm::length(d)/.05f)));
        d/=float(n);
        for(int j=0;j<n;j++) {
            auto q=a; q.x+=d.x; if(freeAt(q,door,radius,brickRoom,extraFloor)) a=q;
            q=a; q.z+=d.z; if(freeAt(q,door,radius,brickRoom,extraFloor)) a=q;
        }
        return a;
    }
};
}
