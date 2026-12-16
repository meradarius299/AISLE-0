#version 410 core
// Instantiere: patru halouri pentru fiecare masina, fara modele suplimentare.
uniform mat4 view, projection;
uniform vec4 carPose[6], carSize[6], carLights[6];
uniform float fogDensity, tailReach[6];
out vec2 uv;
out vec3 tint;
const vec2 corners[6]=vec2[6](vec2(-1,-1),vec2(1,-1),vec2(1,1),
                             vec2(-1,-1),vec2(1,1),vec2(-1,1));
void main() {
    int id=gl_InstanceID/4;
    int part=gl_InstanceID%4;
    bool front=part<2;
    vec2 f=carPose[id].zw;
    vec2 r=vec2(-f.y,f.x);
    vec2 center=carPose[id].xy+f*(front?carLights[id].x:-tailReach[id]);
    center+=r*(part%2==0?1.:-1.)*(front?carSize[id].z:carLights[id].z);
    vec3 pos=(view*vec4(center.x,front?carSize[id].w:carLights[id].w,center.y,1.)).xyz;
    vec3 axis=mat3(view)*vec3(f.x,0.,f.y)*(front?1.:-1.);
    float d=max(.001,length(pos));
    float face=smoothstep(.03,.93,dot(axis,-pos/d));
    float haze=mix(.48,1.,clamp(fogDensity/.036,0.,1.));
    float power=face*haze*exp(-d*d*fogDensity*fogDensity)*smoothstep(.15,.8,-pos.z);
    tint=(front?vec3(.75,.87,1.):vec3(.98,.024,.002)*(.29+.78*carLights[id].y))*power;
    uv=corners[gl_VertexID];
    pos-=.11*pos/d;
    pos.xy+=uv*vec2(1.46,1.)*(front?.94:.61);
    gl_Position=projection*vec4(pos,1.);
}
