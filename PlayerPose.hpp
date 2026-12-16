#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <array>
#include <cmath>

namespace gps {
// Ellipsoids in the same unshifted coordinates as the room meshes.
// Local forward follows yaw only, so looking down never tips the whole body.
class PlayerPose {
    using V=glm::vec3;
    using M=glm::mat4;
    V previous{},stride{};
    float phase=0.f;
    bool started=false;

    void oval(V center,V right,V up,V forward) {
        bones[count++]=M(glm::vec4(right,0),glm::vec4(up,0),
                          glm::vec4(forward,0),glm::vec4(center,1));
    }
    void limb(V a,V b,float width,float depth,V right) {
        const V axis=glm::normalize(b-a);
        V front=glm::normalize(glm::cross(axis,right));
        oval((a+b)*.5f,glm::cross(front,axis)*width,(b-a)*.5f+.051f*axis,front*depth);
    }
public:
    std::array<M,24> bones{};
    int count=0;

    void update(V feet,V facing,float height,bool airborne,bool torch,float dt) {
        const V up(0,1,0);
        const V horizontal(facing.x,0,facing.z);
        const V f=glm::dot(horizontal,horizontal)>1e-10f?glm::normalize(horizontal):V(0,0,-1);
        const V r=glm::cross(f,up);
        const float crouch=glm::clamp((1.65f-height)/.65f,0.f,1.f);
        V travel=feet-previous;
        travel.y=0.f;
        const float distance=glm::length(travel);
        // Use resolved motion, including strafing, rather than raw key presses.
        if(!started || distance>.7f) { phase=0.f;stride=V(0); }
        else if(dt>0.f && !airborne) {
            const float speed=distance/dt;
            const float run=glm::smoothstep(2.5f,5.f,speed);
            phase=std::fmod(phase+distance*3.141593f/(.71f+.33f*run-.26f*crouch),6.283186f);
            V step=distance>.00001f?travel/distance*glm::min(speed/1.2f,1.f):V(0);
            stride=glm::mix(stride,step*(1.f+.26f*run),1.f-std::exp(-18.f*dt));
        }
        started=true;
        previous=feet;
        count=0;
        const float swing=std::sin(phase);
        const float pace=glm::length(stride);
        const float jump=airborne?1.f:0.f;
        const float bob=.024f*pace*swing*swing;
        const V head=feet+up*(height-.022f)-f*.042f;
        const V shoulders=feet+up*(height-.231f-bob*.35f)-f*(.066f+.025f*crouch);
        const V hips=feet+up*(.925f-.505f*crouch-bob)-f*(.078f+.185f*crouch);
        oval(head,r*.103f,up*.143f,f*.119f);
        oval(head+f*.092f-up*.024f,r*.064f,up*.072f,f*.046f);
        limb(head-up*.057f,shoulders,.073f,.079f,r);
        oval(shoulders-up*.015f,r*.235f,up*.133f,f*.138f);
        limb(shoulders+up*.022f,glm::mix(shoulders,hips,.69f),.196f,.139f,r);
        limb(glm::mix(shoulders,hips,.42f),hips,.165f,.123f,r);
        oval(hips,r*.182f,up*.15f,f*.144f);

        for(float side:{-1.f,1.f}) {
            float lift=glm::max(0.f,side*std::cos(phase))*pace*.123f;
            V ankle=feet+r*(side*.112f)+up*(.09f+(airborne?.13f+.07f*side:lift))
                    -f*.062f+stride*(side*swing*(.298f-.16f*crouch));
            if(airborne) ankle+=f*(side*.16f);
            V hip=hips+r*(side*.095f);
            // Bend the knees forward while keeping the planted foot on the floor.
            V axis=glm::normalize(ankle-hip);
            V bend=glm::normalize(f-axis*glm::dot(f,axis));
            float halfLength=.5f*glm::length(ankle-hip);
            V knee=.5f*(ankle+hip)+bend*std::sqrt(glm::max(.0004f,.423f*.423f-halfLength*halfLength));
            limb(hip,knee,.094f,.106f,r);
            limb(knee,ankle,.067f,.077f,r);
            oval(ankle+f*.059f-up*.033f,r*.065f,up*.060f,f*.15f);

            const V shoulder=shoulders+r*(side*.188f)-up*.026f;
            const float swingArm=-side*swing*pace;
            const bool raised=side>0.f && torch;
            V elbow=shoulder+r*(side*(.061f+.095f*jump))+up*(-.289f+.063f*jump)
                      +f*(.13f*swingArm-.024f);
            V hand=elbow+up*(-.287f+.17f*crouch+.099f*jump)+f*(.068f+.158f*swingArm);
            if(raised) {
                elbow=shoulder+r*.092f+f*.15f-up*.207f;
                hand=elbow+f*.20f+up*.203f-r*.078f;
            }
            oval(shoulder,r*.076f,up*.084f,f*.085f);
            limb(shoulder,elbow,.073f,.084f,r);
            limb(elbow,hand,.055f,.061f,r);
            oval(hand,r*.044f,up*.081f,f*.054f);
        }
    }
};
}
