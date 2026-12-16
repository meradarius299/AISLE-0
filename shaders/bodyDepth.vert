#version 410 core
layout(location=0) in vec3 position;
uniform mat4 lightVP, bones[24];
void main() {
    gl_Position=lightVP*bones[gl_InstanceID]*vec4(position,1.);
}
