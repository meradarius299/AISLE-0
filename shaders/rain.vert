#version 410 core
uniform mat4 view,projection;
uniform vec3 eye;
uniform vec4 climate;
uniform float seconds;
uniform bool store;
out vec2 uv;
out vec4 tint;
flat out int splash;

vec3 hash(float id) {
    vec3 n=fract((id+1.)*vec3(.1031,.11369,.13787));
    n+=dot(n,n.yzx+19.19);
    return fract((n.xxy+n.yzz)*n.zyx);
}
void main() {
    vec3 seed=hash(float(gl_InstanceID));
    float speed=7.6+3.1*seed.x;
    vec2 drift=vec2(1.48,.61)*(.48+climate.z)+vec2(.34,.18)*sin(seconds*1.7);
    // Each drop keeps its impact point until it respawns at cloud height.
    float fall=seconds*speed/13.+seed.y;
    float phase=fract(fall);
    vec2 impact=seed.xz*32.+hash(floor(fall)-(phase<.067?1.:0.)+seed.z*137.).xy*29.;
    impact=eye.xz+mod(impact-eye.xz+16.,32.)-16.;
    float h=13.*(1.-phase);
    vec2 xz=impact-drift*h/speed;
    splash=phase<.067?1:0;
    if(splash==1) xz=impact;
    bool road=abs(xz.x)<3.5;
    bool lot=store && xz.x>7.23 && xz.x<12.45 && abs(xz.y)<9.4;
    float floorY=road?0.:lot?.17:.15;
    vec3 p=vec3(xz.x,floorY+h,xz.y);
    // Keep the entire shop, cabin and covered front sidewalk dry.
    bool covered=store && xz.x>13.68 && xz.x<22.95 && abs(xz.y)<9.1;
    covered=covered || (store && abs(xz.x-20.31)<2.3 && abs(xz.y-10.3)<1.9);
    uv=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;
    if(covered || (splash==1 && !(road || lot))) {
        gl_Position=vec4(2.,2.,2.,1.);tint=vec4(0);return;
    }
    float alpha;
    if(splash==1) {
        float t=phase/.067;
        p=vec3(xz.x,floorY+.006,xz.y);
        p.xz+=uv*(.014+.085*t);
        alpha=.28*(1.-t);
    } else {
        vec3 axis=normalize(vec3(drift.x,-speed,drift.y));
        vec3 right=normalize(cross(axis,eye-p)+vec3(.00001,0,0));
        float width=clamp(.0011*length(p-eye),.003,.016);
        p+=axis*uv.y*(.048+.073*seed.z)+right*uv.x*width;
        alpha=(.19+.23*seed.x)*min(1.,.005/width);
    }
    float d=distance(eye,p);
    float fade=smoothstep(.35,1.34,d)*(1.-smoothstep(8.,15.4,d));
    vec3 col=mix(vec3(.33,.44,.60),vec3(.71,.81,.94),climate.x);
    col=mix(col,vec3(.84,.59,.43),climate.y);
    tint=vec4(col+climate.w*.45,alpha*fade);
    gl_Position=projection*view*vec4(p,1.);
}
