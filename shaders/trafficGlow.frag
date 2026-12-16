#version 410 core
in vec2 uv;
in vec3 tint;
out vec4 fColor;
void main(){
    float r=dot(uv,uv);
    float halo=.44*exp(-44.*r)+.13*exp(-6.5*r);
    float streak=.19*exp(-210.*uv.y*uv.y-4.*uv.x*uv.x);
    fColor=vec4((halo+streak)*tint,0.);
}
