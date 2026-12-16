// Adapted from SkyBox.cpp in Lab 10 (Cubemaps).
// Created by CGIS on 16/12/2016.
// Copyright © 2016 CGIS. All rights reserved.

#include "SkyBox.hpp"
#include "stb_image.h"
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>

namespace gps {

SkyBox::~SkyBox() {
    glDeleteTextures(1, &cubemap);
    glDeleteBuffers(1, &vbo);
    glDeleteVertexArrays(1, &vao);
    if (shader.shaderProgram != 0) {
        glDeleteProgram(shader.shaderProgram);
    }
}

void SkyBox::Load(const std::array<const char*, 6>& faces, const glm::vec3& fogColor) {
    if (cubemap != 0) {
        throw std::logic_error("Call SkyBox::Load only once.");
    }

    shader.loadShader("shaders/skyboxShader.vert", "shaders/skyboxShader.frag");
    GLint linked = GL_FALSE;
    glGetProgramiv(shader.shaderProgram, GL_LINK_STATUS, &linked);
    if (!linked) {
        throw std::runtime_error("Check shaders/skyboxShader.vert and shaders/skyboxShader.frag");
    }

    shader.useShaderProgram();
    viewLoc = glGetUniformLocation(shader.shaderProgram, "view");
    projectionLoc = glGetUniformLocation(shader.shaderProgram, "projection");
    eyeHeightLoc = glGetUniformLocation(shader.shaderProgram, "eyeHeight");
    fogDensityLoc = glGetUniformLocation(shader.shaderProgram, "fogDensity");
    tintLoc=glGetUniformLocation(shader.shaderProgram,"fogColor");
    skyLoc=glGetUniformLocation(shader.shaderProgram,"climate");
    sunLoc=glGetUniformLocation(shader.shaderProgram,"sun");
    timeLoc=glGetUniformLocation(shader.shaderProgram,"seconds");
    strikeLoc=glGetUniformLocation(shader.shaderProgram,"strike");
    glUniform3fv(tintLoc,1,glm::value_ptr(fogColor));
    glUniform1i(glGetUniformLocation(shader.shaderProgram, "skybox"), 0);

    glGenTextures(1, &cubemap);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemap);

    // Cubemap faces in +X, -X, +Y, -Y, +Z, -Z order.
    // The images already use the OpenGL cubemap orientation.
    int side = 0;
    for (GLuint i = 0; i < faces.size(); ++i) {
        int w = 0, h = 0;
        unsigned char* pixels = stbi_load(faces[i], &w, &h, nullptr, 4);
        if (!pixels) {
            throw std::runtime_error(std::string("Cannot read cubemap face: ") + faces[i]);
        }
        if (w != h || (i > 0 && w != side)) {
            stbi_image_free(pixels);
            throw std::runtime_error(std::string("Invalid cubemap dimensions: ") + faces[i]);
        }
        side = w;
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_SRGB8,
                     w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
        stbi_image_free(pixels);
    }

    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);

    // Two inward-facing triangles per side of the cube.
    const GLfloat vertices[] = {
        -1, 1,-1,  -1,-1,-1,   1,-1,-1,   1,-1,-1,   1, 1,-1,  -1, 1,-1,
        -1,-1, 1,  -1,-1,-1,  -1, 1,-1,  -1, 1,-1,  -1, 1, 1,  -1,-1, 1,
         1,-1,-1,   1,-1, 1,   1, 1, 1,   1, 1, 1,   1, 1,-1,   1,-1,-1,
        -1,-1, 1,  -1, 1, 1,   1, 1, 1,   1, 1, 1,   1,-1, 1,  -1,-1, 1,
        -1, 1,-1,   1, 1,-1,   1, 1, 1,   1, 1, 1,  -1, 1, 1,  -1, 1,-1,
        -1,-1,-1,  -1,-1, 1,   1,-1,-1,   1,-1,-1,  -1,-1, 1,   1,-1, 1
    };

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(GLfloat), nullptr);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void SkyBox::Draw(const glm::mat4& view, const glm::mat4& projection,
                  float eyeHeight,const WeatherState& weather) const {
    // Remove translation so the sky follows the camera.
    const glm::mat4 rotation = glm::mat4(glm::mat3(view));
    glUseProgram(shader.shaderProgram);
    glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(rotation));
    glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));
    glUniform1f(eyeHeightLoc, eyeHeight);
    glUniform1f(fogDensityLoc, weather.density);
    glUniform3fv(tintLoc,1,glm::value_ptr(weather.fog));
    glUniform4fv(skyLoc,1,glm::value_ptr(weather.sky));
    glUniform3fv(sunLoc,1,glm::value_ptr(weather.sun));
    glUniform1f(timeLoc,weather.time);
    glUniform2fv(strikeLoc,1,glm::value_ptr(weather.strike));

    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, cubemap);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
}

}
