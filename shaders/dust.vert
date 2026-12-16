#version 410 core
uniform mat4 view,projection;
uniform vec3 eye;
uniform float time,ambient;
uniform bool torchOn;
out vec2 local;
out vec4 tint;

vec3 hash(float id) {
    vec3 a=fract((id+1.)*vec3(.1031,.11369,.13787));
    a+=dot(a,a.yzx+19.19);
    return fract((a.xxy+a.yzz)*a.zyx);
}
void main() {
    // A repeating field in world space. Wrap only outside the visible radius.
    vec3 seed=hash(float(gl_InstanceID));
    float phase=seed.x*45.+time*(.34+.52*seed.y);
    vec3 p=seed*vec3(12.,2.8,12.);
    p.xz+=.17*vec2(sin(phase),cos(phase*.81));
    p.xz=eye.xz+mod(p.xz-eye.xz+6.,12.)-6.;
    p.y=.19+mod(p.y-time*(.025+.055*seed.z)+.058*sin(phase*1.41),2.8);
    vec3 pos=(view*vec4(p,1.)).xyz;
    float dist=max(.01,length(pos));
    float fade=smoothstep(.22,.74,dist)*(1.-smoothstep(3.6,5.9,dist));
    fade*=smoothstep(.19,.42,p.y)*(1.-smoothstep(2.68,2.99,p.y));
    float beam=torchOn?smoothstep(.848,.961,-pos.z/dist):0.;
    float light=ambient+.48*beam/(1.+.13*dist*dist);
    tint=vec4(mix(vec3(.71,.81,1.),vec3(1.,.90,.69),beam),fade*light*(.4+.6*seed.x));
    local=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;
    float radius=(.0028+.004*seed.y)*max(1.,.55*dist);
    pos.xy+=local*radius;
    gl_Position=projection*vec4(pos,1.);
}
