#pragma once
#include <glm/glm.hpp>

namespace gps {
// The first silhouette stays in the room. After the blackout the attack
// is staged in eye space, without changing the player's actual orientation.
struct Smiler {
    static constexpr float lightsOut=.15f, blackout=1.04f, rush=1.36f, impact=1.54f;
    static constexpr float vanish=2.10f, recovery=2.78f, duration=4.2f;
    bool seen=false;
    float elapsed=-1.f;
    glm::vec3 origin{};
    bool active() const { return elapsed>=0.f; }
    bool obscured() const { return elapsed>=lightsOut && elapsed<recovery-.28f; }

    void stop() {
        elapsed=-1.f;
    }

    void advance(float dt) {
        elapsed+=dt;
        if(elapsed>=impact) seen=true;
        if(elapsed>=duration) stop();
    }
};
}
