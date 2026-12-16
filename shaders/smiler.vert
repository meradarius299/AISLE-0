#version 410 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
uniform mat4 projection,pose;
uniform bool veil;
uniform float jaw;
out vec2 st;
out vec3 n;
flat out int surface;
void main() {
    if(veil) {
        vec2 corner=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
        st=2.*corner-1.;
        gl_Position=vec4(st,0.,1.);
        return;
    }
    // UV tiles identify the skull, hinged mandible and both sets of teeth.
    surface=int(uv.x*.5);
    st=vec2(uv.x-2.*surface,uv.y);
    vec3 p=position;
    vec3 norm=normal;
    if(surface==1 || surface==3) {
        mat2 hinge=mat2(cos(jaw),sin(jaw),-sin(jaw),cos(jaw));
        vec2 pivot=vec2(.045,-.18);
        p.yz=hinge*(p.yz-pivot)+pivot;
        p.y-=.20*jaw;
        norm.yz=hinge*norm.yz;
    }
    n=mat3(pose)*norm;
    gl_Position=projection*pose*vec4(p,1.);
}
