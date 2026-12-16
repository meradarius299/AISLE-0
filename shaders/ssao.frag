#version 410 core
in vec2 uv;
out vec2 result;
uniform sampler2D depthMap;
uniform mat4 projection;
uniform int samples;

vec3 positionAt(vec2 st) {
    vec2 size=vec2(textureSize(depthMap,0));
    st=(floor(st*size)+.5)/size;
    float z=texture(depthMap,st).r*2.-1.;
    float depth=projection[3][2]/(z+projection[2][2]);
    return vec3((st*2.-1.)/vec2(projection[0][0],projection[1][1]),-1.)*depth;
}

// Choose the neighbor on the same side of a depth discontinuity.
vec3 tangentAt(vec3 p,vec2 offset) {
    vec3 a=positionAt(uv+offset)-p,b=p-positionAt(uv-offset);
    return abs(a.z)<abs(b.z)?a:b;
}
void main() {
    vec3 p=positionAt(uv);
    result=vec2(0.,-p.z);
    if(-p.z>24. || -p.z<.15) return;
    vec2 pixel=1./vec2(textureSize(depthMap,0));
    vec3 dx=tangentAt(p,vec2(pixel.x,0.)),dy=tangentAt(p,vec2(0.,pixel.y));
    vec3 n=cross(dx,dy);
    n*=inversesqrt(max(1.e-16,dot(n,n)));
    if(dot(n,p)>0.) n=-n;

    const float radius=.68;
    float size=min(96.,radius*.5*projection[1][1]/(-p.z*pixel.y));
    // Rotate a spiral per pixel. The pattern stays fixed while paused.
    float angle=6.2831853*fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.00584))));
    vec2 axis=vec2(cos(angle),sin(angle));
    mat2 turn=mat2(-.73737,.67549,-.67549,-.73737);
    float occlusion=0.;
    for(int i=0;i<samples;++i) {
        float t=(float(i)+.5)/float(samples);
        vec2 st=uv+axis*pixel*(1.5+size*t*t);
        axis=turn*axis;
        if(any(lessThan(st,vec2(0))) || any(greaterThan(st,vec2(1)))) continue;
        vec3 delta=positionAt(st)-p;
        float d2=max(dot(delta,delta),1.e-6);
        float horizon=max(0.,(dot(n,delta)-.006)*inversesqrt(d2)-.075);
        occlusion+=horizon*max(0.,1.-d2/(radius*radius));
    }
    result.x=min(.56,2.1*occlusion/float(samples))*(1.-smoothstep(14.,24.,-p.z));
}
