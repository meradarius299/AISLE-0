#version 410 core
in vec2 uv;
out vec4 color;
uniform sampler2D source;
uniform int pass; // 0 bright pass, 1 reduce, 2 expand

vec3 tap(vec2 offset) {
    vec3 c=texture(source,uv+offset).rgb;
    if(pass!=0) return c;
    // Keep colored emitters. A soft knee avoids popping at the threshold.
    float peak=max(max(c.r,c.g),c.b);
    return min(c,vec3(5.))*smoothstep(.68,1.35,peak)*max(0.,1.-.56/max(.001,peak));
}
void main() {
    vec2 d=(pass==2?.85:.5)/vec2(textureSize(source,0));
    vec3 diagonal=tap(d)+tap(-d)+tap(vec2(d.x,-d.y))+tap(vec2(-d.x,d.y));
    if(pass==2) {
        vec3 axis=tap(vec2(d.x,0))+tap(vec2(-d.x,0))+tap(vec2(0,d.y))+tap(vec2(0,-d.y));
        // Add a wider, lower energy lobe to the next finer level.
        color=vec4((diagonal+2.*axis+4.*tap(vec2(0)))*(.74/16.),1.);
    } else color=vec4(.25*diagonal,1.);
}
