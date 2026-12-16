#version 410 core
in vec2 uv;
in vec4 tint;
flat in int splash;
out vec4 color;
void main() {
    float shape=splash==1?1.-smoothstep(.06,.24,abs(length(uv)-.72)):
        (1.-abs(uv.x))*(1.-uv.y*uv.y);
    color=vec4(tint.rgb,tint.a*shape);
}
