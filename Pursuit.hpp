#pragma once
#include "B6Navigation.hpp"

namespace gps {
struct Pursuit {
    using V=glm::vec3;
    enum class State { Patrol, Investigate, Chase, Search };
    State state=State::Patrol;
    bool active=false, caught=false, visible=false;
    V pos{20.31f,station::floorY,10.44f};
    float yaw=3.14159f, stride=0, rethink=0, grace=0;
    float distance=100.f;

    // Patrol through the lift room, the maintenance aisles and the breaker.
    inline static const V patrol[]={
        {20.31f,.19f,5.25f},{24.f,.19f,3.8f},{30.8f,.19f,.8f},
        {30.7f,.19f,-11.f},{28.3f,.19f,-14.1f},{24.31f,.19f,-14.12f},
        {12.55f,.19f,-14.45f},{13.f,.19f,-4.55f},{19.75f,.19f,-1.3f}
    };
    int patrolIndex=0;
    V destination=patrol[0],lastKnown=destination,waypoint=pos;
    std::vector<V> path;
    float unseen=0,searchTime=0,scanYaw=0,stalled=0;
    static constexpr float searchDuration=5.5f;

    bool chasing() const { return active && state==State::Chase; }
    float pressure() const {
        if(!active) return 0.f;
        const float proximity=1.f-glm::smoothstep(1.f,11.f,distance);
        return proximity*(chasing()?1.f:state==State::Patrol?.12f:.32f);
    }

    bool sees(V player,float door,bool crouched,bool light) const {
        player.y=pos.y;
        const V v=player-pos;
        const float d=glm::length(v);
        const float range=(light?16.f:crouched?4.5f:10.5f)+(chasing()?1.5f:0.f);
        if(d>range) return false;
        const float ahead=std::sin(yaw)*v.x+std::cos(yaw)*v.z;
        if(d>(crouched?1.f:1.55f) && ahead<d*(chasing()?.15f:.5f)) return false;
        return B6Navigation::clear(pos,player,door,0.f,!crouched);
    }

    // Sound and the initial disturbance only provide a fixed location.
    void investigate(V source) {
        source.y=station::floorY;
        state=State::Investigate;
        destination=lastKnown=source;
        rethink=unseen=stalled=0;
        path.clear();
    }

    bool hear(V source,float radius,float door) {
        if(!active || caught || grace>0.f || radius<7.f) return false;
        source.y=pos.y;
        const float d=glm::length(source-pos);
        if(d>radius || (d>radius*.45f && !B6Navigation::clear(pos,source,door,0.f))) return false;
        if(chasing()) {
            lastKnown=destination=source;
            rethink=0;
        } else investigate(source);
        return true;
    }

    void update(float dt,V player,float door,bool crouched=false,bool light=false) {
        if(!active || caught || dt<=0) return;
        player.y=station::floorY;
        distance=glm::length(pos-player);
        if(grace>0) { grace=glm::max(0.f,grace-dt);return; }

        visible=sees(player,door,crouched,light);
        if(visible) {
            if(!chasing()) { path.clear(); rethink=stalled=0; }
            state=State::Chase;
            unseen=0;
            lastKnown=destination=player;
        } else if(chasing()) {
            // Continue toward the last sighting, never home in through a wall.
            unseen+=dt;
            if(unseen>=.9f) investigate(lastKnown);
        }

        if(state==State::Search) {
            searchTime+=dt;
            if(searchTime>=searchDuration) resumePatrol();
            else if(searchTime<1.6f || glm::length(destination-pos)<.18f) {
                turn(scanYaw+2.35f*std::sin(searchTime*2.15f),dt);
            } else walk(dt,door);
        } else if(!chasing() && glm::length(destination-pos)<.23f) {
            if(state==State::Investigate) search();
            else nextPatrol();
        } else walk(dt,door);

        distance=glm::length(pos-player);
        if(distance<.72f && B6Navigation::clear(pos,player,door,.08f)) caught=true;
    }

private:
    void turn(float angle,float dt) {
        const float diff=angle-yaw;
        yaw+=std::atan2(std::sin(diff),std::cos(diff))*(1.f-std::exp(-12.f*dt));
    }
    void search() {
        state=State::Search;
        path.clear();
        searchTime=rethink=stalled=0;
        scanYaw=yaw;
        destination=pos;
        // Look both ways, take a few steps into a clear aisle and look again.
        for(float offset:{.45f,-1.35f,1.35f,3.14f}) {
            float angle=yaw+offset;
            V probe=pos+V(std::sin(angle),0,std::cos(angle))*1.85f;
            if(B6Navigation::clear(pos,probe,0.f,.24f)) {
                destination=probe;
                break;
            }
        }
    }
    void nextPatrol() {
        state=State::Patrol;
        patrolIndex=(patrolIndex+1)%int(std::size(patrol));
        destination=patrol[patrolIndex];
        path.clear();
        rethink=stalled=0;
    }
    void resumePatrol() {
        float nearest=1e6f;
        int closest=0;
        for(int i=0;i<int(std::size(patrol));++i) {
            const float d=glm::length(patrol[i]-pos);
            if(d<nearest) { nearest=d;closest=i; }
        }
        patrolIndex=nearest<1.f?closest:closest-1;
        nextPatrol();
    }
    void plan() {
        // Keep the A* route while heading to a fixed clue. Skip grid points
        // only if the entire shortcut has clearance for the body.
        if(path.empty() || glm::length(path.front()-destination)>.42f) {
            if(!B6Navigation::grid().route(pos,destination,path)) {
                waypoint=pos;
                return;
            }
        }
        while(!path.empty() && glm::length(path.back()-pos)<.10f) path.pop_back();
        while(path.size()>1 && glm::length(path[path.size()-2]-pos)<3.5f &&
              B6Navigation::clear(pos,path[path.size()-2],1.f,.18f))
            path.pop_back();
        waypoint=path.empty()?destination:path.back();
    }
    void walk(float dt,float door) {
        rethink-=dt;
        if(rethink<=0 || glm::length(waypoint-pos)<.05f) {
            plan();
            rethink=.18f;
        }
        const V delta=waypoint-pos;
        const float gap=glm::length(delta);
        const float speed=chasing()?1.63f+.86f*glm::smoothstep(4.f,14.f,glm::length(destination-pos)):
                          state==State::Investigate?2.16f:state==State::Search?1.f:1.45f;
        float travel=0;
        if(gap>.001f) {
            const auto next=pos+delta*(glm::min(speed*dt,gap)/gap);
            const auto moved=Descent::move(pos,next,door,.17f);
            travel=glm::length(moved-pos);
            stride+=travel*3.2f;
            pos=moved;
            turn(std::atan2(delta.x,delta.z),dt);
        }
        stalled=travel<dt*.12f?stalled+dt:0.f;
        if(stalled>.45f) {
            path.clear();
            rethink=0;
            if(stalled>1.5f && !chasing()) {
                if(state==State::Patrol) nextPatrol();
                else if(state==State::Investigate) search();
            }
        }
    }
};
}
