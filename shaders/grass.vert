#version 410 core
layout(location=0) in vec4 root;
uniform mat4 view,projection;
uniform vec2 wind;
uniform vec3 eye;
out vec3 world;
out float blade;
out float variation;
void main() {
    float t=float(gl_VertexID/2)*.5;
    float side=float(gl_VertexID&1)*2.-1.;
    float index=float(gl_InstanceID%3);
    float angle=root.z+index*2.0944;
    vec2 axis=vec2(cos(angle),sin(angle));
    vec2 base=root.xy+vec2(-axis.y,axis.x)*.028;
    float gust=sin(1.59*wind.x-.49*base.x-.28*base.y)+.54*sin(3.76*wind.x-base.y);
    float windBend=wind.y*(.31+.32*gust);
    float height=root.w*(1.-.14*index)*(1.-smoothstep(13.,24.,distance(eye.xz,base)));
    vec2 p=base+axis*side*.015*(1.-.96*t);
    p+=(vec2(-axis.y,axis.x)*.31+vec2(1.,.42)*windBend)*(t*t*height);
    world=vec3(p.x,.147+t*height*(1.-.22*abs(windBend)*t),p.y);
    blade=t;
    variation=fract(angle*7.);
    gl_Position=projection*view*vec4(world,1.);
}
