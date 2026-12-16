#pragma once
#include "Camera.hpp"

namespace gps {

struct PlayerInput {
    float forward = 0.0f;
    float right = 0.0f;
    bool sprint = false;
    bool crouch = false;
    bool jumpPressed = false;
};

class Player {
public:
    explicit Player(Camera& cam) : camera(cam), feetY(cam.getPosition().y - eyeHeight) {}

    void moveHorizontally(const PlayerInput& input, float deltaTime);
    void updateHeight(const PlayerInput& input, float deltaTime, float groundY, float ceilingY=1e6f);
    bool grounded() const { return !airborne; }
    float feetHeight() const { return feetY; }
    float getStamina() const { return stamina; }
    void reset() {
        stamina=100.f;
        regenDelay=heightOffset=verticalSpeed=0.f;
        exhausted=airborne=false;
        feetY=camera.getPosition().y-eyeHeight;
    }

private:
    static constexpr float eyeHeight = 1.65f;
    Camera& camera;
    float feetY;
    float stamina = 100.0f;
    float regenDelay = 0.0f;
    float heightOffset = 0.0f;
    float verticalSpeed = 0.0f;
    bool airborne = false;
    bool exhausted = false;
};

}
