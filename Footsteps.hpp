#pragma once
#include <glm/glm.hpp>
#include <cmath>

namespace gps {
// Advance by ground distance after collision resolution. Vertical elevator
// motion, jumping and pushing against a wall do not generate footsteps.
struct Footsteps {
    float phase=0, noiseRadius=0;
    bool running=false, crouched=false, landed=false, airborne=false;
    unsigned count=0;
    float water=0;
    bool splash=false;
    glm::vec4 ripples[3]{}; // XZ, age and strength
    unsigned nextRipple=0;

    void updateWater(float dt,float depth,glm::vec3 eye,bool stepped) {
        for(auto& ring:ripples) ring.z+=dt;
        splash=depth>.025f && (water<=.025f || stepped || landed);
        water=depth;
        if(splash) {
            ripples[nextRipple]={eye.x,eye.z,0.f,landed?1.f:.46f+.5f*depth};
            nextRipple=(nextRipple+1)%3;
        }
    }

    void advance(float dt,glm::vec3 displacement,bool grounded,bool crouch,float speedFactor=1.f) {
        noiseRadius=0;
        landed=false;
        if(dt<=0) return;
        const float distance=grounded ? glm::length(glm::vec2(displacement.x,displacement.z)) : 0.f;
        const float speed=distance/dt;
        landed=airborne && grounded;
        airborne=!grounded;
        crouched=crouch;
        running=!crouch && speed>3.1f*speedFactor;
        const float stride=(crouch?.79f:running?1.46f:1.16f)*(.45f+.55f*speedFactor);
        if(landed) noiseRadius=crouch?2.f:7.f;
        phase+=distance/stride;
        if(phase>=1.f) {
            ++count;
            phase-=1.f;
            if(running) noiseRadius=13.f;
            else if(!landed) noiseRadius=crouch?1.2f:4.f;
        }
    }
};
}
