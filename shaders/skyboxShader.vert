#version 410 core

layout(location = 0) in vec3 vertexPosition;
out vec3 direction;
uniform mat4 view;
uniform mat4 projection;

void main() {
    direction = vertexPosition;
    vec4 clip = projection * view * vec4(vertexPosition, 1.0);
    // After perspective division, z/w = 1 puts the sky at the far clipping plane.
    gl_Position = clip.xyww;
}
