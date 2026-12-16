#version 410 core
in vec2 local;
in vec4 tint;
out vec4 color;
void main() {
    float r2=dot(local,local);
    float falloff=max(0.,1.-r2);
    color=vec4(tint.rgb,tint.a*falloff*falloff);
}
