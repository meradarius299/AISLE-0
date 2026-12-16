#include "Camera.hpp"
#include <cmath>

namespace gps {

    //Camera constructor
    Camera::Camera(glm::vec3 cameraPosition, glm::vec3 cameraTarget, glm::vec3 cameraUp) {
        //TODO
        this->cameraPosition = cameraPosition;
        this->cameraTarget = cameraTarget;
        this->cameraUpDirection = cameraUp;

    }

    //return the view matrix, using the glm::lookAt() function
    glm::mat4 Camera::getViewMatrix() {
        //TODO

        return glm::lookAt(cameraPosition, cameraTarget, this->cameraUpDirection);
    }

    //update the camera internal parameters following a camera move event
    void Camera::move(MOVE_DIRECTION direction, float speed) {
        glm::vec3 forward = glm::normalize(cameraTarget - cameraPosition);
        glm::vec3 right = glm::normalize(glm::cross(forward, cameraUpDirection));

        glm::vec3 offset(0.0f);
        switch (direction) {
        case MOVE_FORWARD:  offset = forward * speed; break;
        case MOVE_BACKWARD: offset = -forward * speed; break;
        case MOVE_LEFT:     offset = -right * speed; break;
        case MOVE_RIGHT:    offset = right * speed; break;
        }
        cameraPosition += offset;
        cameraTarget += offset;
    }

    //update the camera internal parameters following a camera rotate event
    //yaw - camera rotation around the y axis
    //pitch - camera rotation around the x axis
    void Camera::moveOnGround(float forwardInput, float rightInput, float distance) {
        if (forwardInput == 0.0f && rightInput == 0.0f) return;

        glm::vec3 forward = cameraTarget - cameraPosition;
        forward.y = 0.0f;
        forward = glm::normalize(forward);

        glm::vec3 right = glm::normalize(glm::cross(forward, cameraUpDirection));
        glm::vec3 direction = forwardInput * forward + rightInput * right;
        glm::vec3 offset = glm::normalize(direction) * distance;

        cameraPosition += offset;
        cameraTarget += offset;
    }

    void Camera::moveVertically(float dy) {
        cameraPosition.y += dy;
        cameraTarget.y += dy;
    }

    void Camera::rotate(float pitch, float yaw) {
        glm::vec3 direction = glm::normalize(cameraTarget - cameraPosition);
        float currentPitch = glm::degrees(asin(glm::clamp(direction.y, -1.0f, 1.0f)));
        float currentYaw = glm::degrees(atan2(direction.z, direction.x));

        currentYaw += yaw;
        currentPitch = glm::clamp(currentPitch + pitch, -89.0f, 89.0f);

        float pitchRadians = glm::radians(currentPitch);
        float yawRadians = glm::radians(currentYaw);
        glm::vec3 newDirection(
            cos(pitchRadians) * cos(yawRadians),
            sin(pitchRadians),
            cos(pitchRadians) * sin(yawRadians));
        cameraTarget = cameraPosition + glm::normalize(newDirection);
    }
}
