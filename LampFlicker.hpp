#pragma once
#include <glm/glm.hpp>

namespace gps::lamp {
// Three distinct dips, then a short pause before the ballast crackles.
inline constexpr float soundAt=1.12f;
inline float dimming(float age) {
    auto dip=[age](float start,float low,float recover,float end) {
        return glm::smoothstep(start,low,age)*(1.f-glm::smoothstep(recover,end,age));
    };
    return .94f*dip(0.f,.06f,.15f,.23f)
          +.79f*dip(.35f,.40f,.48f,.56f)
          +.97f*dip(.73f,.80f,.94f,1.05f);
}
}
