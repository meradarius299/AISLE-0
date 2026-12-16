#pragma once
#include <algorithm>
#include <cmath>

namespace gps {
// Wheel input changes optical magnification, leaving the saved FOV intact.
struct CameraZoom {
    float target=0,steps=0;
    void scroll(double delta) {
        target=std::clamp(target+float(delta),-4.f,9.f);
    }
    bool advance(float dt) {
        if(steps==target || dt<=0) return false;
        steps+=(target-steps)*(1.f-std::exp(-15.f*dt));
        if(std::abs(steps-target)<.001f) steps=target;
        return true;
    }
    float fov(int base) const {
        if(steps==0) return float(base);
        constexpr float halfRad=.00872664626f;
        const float tangent=std::tan(base*halfRad)*std::exp2(-steps/5.f);
        return std::clamp(std::atan(tangent)/halfRad,14.f,110.f);
    }
    float sensitivity(int base) const {
        constexpr float halfRad=.00872664626f;
        return std::min(1.f,std::tan(fov(base)*halfRad)/std::tan(base*halfRad));
    }
};
}
