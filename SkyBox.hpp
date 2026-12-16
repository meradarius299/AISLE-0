#pragma once

// Adapted from the SkyBox example in Lab 10, CGIS, 16.12.2016.
#include "Shader.hpp"
#include "Weather.hpp"
#include <glm/glm.hpp>
#include <array>

namespace gps {

class SkyBox {
public:
    SkyBox() = default;
    ~SkyBox();

    // One object owns the OpenGL resources.
    SkyBox(const SkyBox&) = delete;
    SkyBox& operator=(const SkyBox&) = delete;

    void Load(const std::array<const char*, 6>& faces, const glm::vec3& fogColor);
    void Draw(const glm::mat4& view, const glm::mat4& projection,
              float eyeHeight,const WeatherState& weather) const;
    GLuint environment() const { return cubemap; }

private:
    Shader shader{};
    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint cubemap = 0;
    GLint viewLoc = -1;
    GLint projectionLoc = -1;
    GLint eyeHeightLoc = -1;
    GLint fogDensityLoc = -1;
    GLint tintLoc=-1,skyLoc=-1,sunLoc=-1,timeLoc=-1,strikeLoc=-1;
};

}
