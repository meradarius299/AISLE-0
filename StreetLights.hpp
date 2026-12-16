#pragma once

#include "Model3D.hpp"
#include "LampFlicker.hpp"
#include "ShadowMaps.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <array>
#include <fstream>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>

namespace gps {

// Render the same mesh at several locations.
// StreetLights stays in runGameLoop while the OpenGL context is active.
class StreetLights {
public:
    StreetLights() = default;
    StreetLights(const StreetLights&) = delete;
    StreetLights& operator=(const StreetLights&) = delete;

    ~StreetLights() {
        if (glowVAO != 0) glDeleteVertexArrays(1, &glowVAO);
        if (glow.shaderProgram != 0) glDeleteProgram(glow.shaderProgram);
    }

    // 03.5 | Aceleasi pozitii pentru model, lumina si coliziune.
    static const auto& positions() { return bases; }
    static constexpr float poleRadius = 0.15f;

    static bool blocks(float x, float z) {
        constexpr float clearance = poleRadius + 0.25f;
        for (const auto& base : bases) {
            const float dx = x - base.x;
            const float dz = z - base.z;
            if (dx * dx + dz * dz < clearance * clearance) return true;
        }
        return false;
    }

    void load(GLuint program) {
        // Check the paths before loading OBJ files.
        const char* paths[] = {
            "models/lamp/lamp.obj", "models/lamp/lamp.mtl",
            "models/lamp/glass.obj", "models/lamp/glass.mtl",
            "models/lamp/paint.png", "models/lamp/gloss.png"
        };
        for (const char* path : paths) {
            if (!std::ifstream(path, std::ios::binary)) {
                throw std::runtime_error(std::string("Cannot read ") + path);
            }
        }

        lightsLoc = glGetUniformLocation(program, "lampsEye[0]");
        countLoc = glGetUniformLocation(program, "lampCount");
        glassLoc = glGetUniformLocation(program, "glassPower");
        if (lightsLoc < 0 || countLoc < 0 || glassLoc < 0) {
            throw std::runtime_error("Check lamp uniforms in shaders/basic.frag and the GLSL log.");
        }

        pole.LoadModel("models/lamp/lamp.obj");
        glass.LoadModel("models/lamp/glass.obj");

        for (int i = 0; i < lampCount; ++i) {
            // The arm points toward -X. Rotate it toward the road on the left sidewalk.
            glm::mat4 m = glm::translate(glm::mat4(1.0f), bases[i]);
            if (bases[i].x < 0.0f) {
                m = glm::rotate(m, glm::radians(180.0f), glm::vec3(0, 1, 0));
            }
            transforms[i] = m;
            // Center of the bulb in local coordinates, in meters.
            bulbWorld[i] = m * glm::vec4(-1.85f, 5.29f, 0.0f, 1.0f);
        }
    }

    std::optional<glm::vec3> advance(float dt,bool active) {
        if(!active) age=-1.5f;
        else age+=dt;
        if(age<lamp::soundAt) return {};
        age=-pause(generator);
        return glm::vec3(bulbWorld[0]);
    }

    // Call this before drawing the street, with myBasicShader active.
    void update(const glm::mat4& view,bool enabled) {
        lightsOn = enabled;
        const float firstPower=1.f-lamp::dimming(age);
        for (int i = 0; i < lampCount; ++i) {
            glm::vec3 posEye = glm::vec3(view * bulbWorld[i]);
            float power = (i == 0) ? firstPower : 1.0f;
            lampsEye[i] = glm::vec4(posEye, enabled ? power : 0.0f);
        }

        // xyz is the eye-space position. w is the relative intensity from 0 to 1.
        glUniform1i(countLoc, enabled ? lampCount : 0);
        glUniform4fv(lightsLoc, lampCount, glm::value_ptr(lampsEye[0]));
        glUniform1f(glassLoc, -1.0f); // Use the standard road material.
    }

    void casters(ShadowMaps& maps) {
        for(auto& m:transforms) maps.add(pole,m,ShadowMaps::Street);
    }
    void shadows(ShadowMaps& maps) const {
        for(int i=0;i<lampCount;++i)
            maps.down(11+i,glm::vec3(bulbWorld[i]),138.f,7.f,ShadowMaps::Street,lampsEye[i].w);
    }
    void draw(Shader& shader, const glm::mat4& view,
              GLint modelLoc, GLint normalMatrixLoc,const RenderView& camera) {
        shader.useShaderProgram();
        for (int i = 0; i < lampCount; ++i) {
            const glm::mat4& m = transforms[i];
            if(!camera.visible(pole.bounds().transformed(m)) &&
               !camera.visible(glass.bounds().transformed(m))) continue;
            glm::mat3 normal = glm::inverseTranspose(glm::mat3(view * m));
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(m));
            glUniformMatrix3fv(normalMatrixLoc, 1, GL_FALSE, glm::value_ptr(normal));

            glUniform1f(glassLoc, -1.0f);
            pole.Draw(shader);
            glUniform1f(glassLoc, lampsEye[i].w);
            glass.Draw(shader);
        }
        // Reset the emissive material before drawing other objects.
        glUniform1f(glassLoc, -1.0f);
    }

    // Optional halo pass. The street lights work independently of this pass.
    void loadGlow() {
        glow.loadShader("shaders/lampGlow.vert", "shaders/lampGlow.frag");
        GLint linked = GL_FALSE;
        glGetProgramiv(glow.shaderProgram, GL_LINK_STATUS, &linked);
        if (!linked) {
            throw std::runtime_error("Check shaders/lampGlow.vert and shaders/lampGlow.frag.");
        }
        glowLightsLoc = glGetUniformLocation(glow.shaderProgram, "lampsEye[0]");
        glowProjectionLoc = glGetUniformLocation(glow.shaderProgram, "projection");
        glowFogLoc = glGetUniformLocation(glow.shaderProgram, "fogDensity");
        if (glowLightsLoc < 0 || glowProjectionLoc < 0 || glowFogLoc < 0) {
            throw std::runtime_error("Missing uniforms in the halo shader.");
        }
        glGenVertexArrays(1, &glowVAO);
    }

    // Call after sky.Draw(). OpenGL Core needs a VAO even when using gl_VertexID.
    void drawGlow(const glm::mat4& projection, float density) {
        if (glowVAO == 0 || !lightsOn) return;
        glow.useShaderProgram();
        glUniform4fv(glowLightsLoc, lampCount, glm::value_ptr(lampsEye[0]));
        glUniform1f(glowFogLoc, density);
        glUniformMatrix4fv(glowProjectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

        // Add the halo color while keeping the depth test enabled.
        glDepthMask(GL_FALSE);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glBindVertexArray(glowVAO);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, lampCount);
        glBindVertexArray(0);
        glBlendFunc(GL_ONE, GL_ZERO);
        glDisable(GL_BLEND);
        glDepthMask(GL_TRUE);
    }

private:
    // Use one lamp for a simpler exercise. The shader supports up to five.
    static constexpr int lampCount = 5;
    static_assert(lampCount >= 1 && lampCount <= 5, "Choose between 1 and 5 lamps");
    inline static const std::array<glm::vec3, lampCount> bases = {{
        { 3.98f, 0.15f,  -3.2f}, // Only this lamp at the crosswalk can flicker.
        {-3.98f, 0.15f, -19.2f},
        { 3.98f, 0.15f, -35.2f},
        {-3.98f, 0.15f,  12.8f},
        { 3.98f, 0.15f,  28.8f}
    }};
    Shader glow{};
    bool lightsOn = false;
    GLuint glowVAO = 0;
    GLint glowLightsLoc = -1, glowProjectionLoc = -1, glowFogLoc = -1;
    Model3D pole;
    Model3D glass;
    std::array<glm::mat4, lampCount> transforms{};
    std::array<glm::vec4, lampCount> bulbWorld{};
    std::array<glm::vec4, lampCount> lampsEye{};
    GLint lightsLoc = -1, countLoc = -1, glassLoc = -1;

    // Negative time is the quiet interval between bursts.
    std::mt19937 generator{247u};
    std::uniform_real_distribution<float> pause{1.8f,3.8f};
    float age=-1.5f;
};

}
