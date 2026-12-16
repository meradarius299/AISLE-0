#include "Player.hpp"

namespace gps {

void Player::updateHeight(const PlayerInput& input, float deltaTime, float groundY, float ceilingY) {
    constexpr float jumpSpeed = 5.5f;
    constexpr float gravity = 15.0f;

    if (input.jumpPressed && !airborne && !input.crouch) {
        verticalSpeed = jumpSpeed;
        airborne = true;
    }

    // Keep the jump in world space when crossing the curb in midair.
    if (airborne) {
        feetY += verticalSpeed * deltaTime - 0.5f * gravity * deltaTime * deltaTime;
        verticalSpeed -= gravity * deltaTime;
        if (verticalSpeed <= 0.0f && feetY <= groundY) {
            airborne = false;
        }
    }
    if (!airborne) {
        feetY = groundY;
        verticalSpeed = 0.0f;
    }

    const float targetOffset = input.crouch ? -0.65f : 0.0f;
    const float maxStep = 3.25f * deltaTime;
    heightOffset += glm::clamp(targetOffset - heightOffset, -maxStep, maxStep);
    // 06 | Capul si planul apropiat al camerei raman sub plafon.
    const float maxFeet = ceilingY - .20f - eyeHeight - heightOffset;
    if (feetY > maxFeet) {
        feetY = glm::max(groundY, maxFeet);
        verticalSpeed = glm::min(verticalSpeed, 0.f);
    }
    camera.moveVertically(feetY + eyeHeight + heightOffset - camera.getPosition().y);
}

void Player::moveHorizontally(const PlayerInput& input, float deltaTime) {
    constexpr float walkSpeed = 2.5f;
    constexpr float sprintSpeed = 5.0f;
    constexpr float crouchSpeed = 1.2f;
    constexpr float drainRate = 20.0f * 0.08f; // 1.6 stamina per second
    constexpr float regenRate = 15.0f * 0.06f; // 0.9 stamina per second

    bool moving = input.forward != 0.0f || input.right != 0.0f;
    bool sprinting = moving && input.sprint && !input.crouch && !exhausted;
    float speed = input.crouch ? crouchSpeed : walkSpeed;
    float distance = speed * deltaTime;

    // Drain or recover stamina.
    if (sprinting) {
        float runTime = glm::min(deltaTime, stamina / drainRate);
        distance = sprintSpeed * runTime + walkSpeed * (deltaTime - runTime);
        stamina -= drainRate * runTime;
        regenDelay = 1.0f;

        if (stamina < 0.001f) {
            stamina = 0.0f;
            exhausted = true;
        }
    } else {
        float recoveryTime = glm::max(0.0f, deltaTime - regenDelay);
        regenDelay = glm::max(0.0f, regenDelay - deltaTime);
        stamina = glm::min(100.0f, stamina + regenRate * recoveryTime);

        if (!input.sprint && stamina >= 25.0f) {
            exhausted = false;
        }
    }

    camera.moveOnGround(input.forward, input.right, distance);
}

}
