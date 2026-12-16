#version 410 core
#include "wind.glsl"
uniform int material;
layout(location=0) in vec3 position;
layout(location=2) in vec2 uv;
uniform mat4 lightVP,model;
out vec3 world;
out vec2 st;
void main() {
    world=(model*vec4(position,1.)).xyz;
    if(material>=3) world+=sway(world,position.y,material-2);
    gl_Position=lightVP*vec4(world,1.);
    st=uv;
}
