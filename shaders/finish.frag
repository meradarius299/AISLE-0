#version 410 core
in vec2 uv;
out vec4 color;
uniform sampler2D imageMap;
uniform bool fxaa;
uniform float frame;
uniform vec4 optics; // base vignette, heartbeat, chromatic aberration, grain

float luma(vec3 c) {
    return sqrt(max(0.,dot(c,vec3(.299,.587,.114))));
}

// FXAA uses local perceptual contrast to follow the edge. Restrict the
// wider filter to the range of the surrounding pixels to protect detail.
vec3 smoothEdge(vec3 center,vec2 pixel) {
    float nw=luma(texture(imageMap,uv+pixel*vec2(-1, 1)).rgb);
    float ne=luma(texture(imageMap,uv+pixel*vec2( 1, 1)).rgb);
    float sw=luma(texture(imageMap,uv+pixel*vec2(-1,-1)).rgb);
    float se=luma(texture(imageMap,uv+pixel*vec2( 1,-1)).rgb);
    float low=min(luma(center),min(min(nw,ne),min(sw,se)));
    float high=max(luma(center),max(max(nw,ne),max(sw,se)));
    if(high-low<max(.042,.128*high)) return center;
    vec2 dir=vec2(sw+se-nw-ne,ne+se-nw-sw);
    float reduce=max((nw+ne+sw+se)/32.,1./128.);
    dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+reduce),vec2(-6.),vec2(6.))*pixel;
    vec3 a=.5*(texture(imageMap,uv-dir/6.).rgb+texture(imageMap,uv+dir/6.).rgb);
    vec3 b=.5*a+.25*(texture(imageMap,uv-.5*dir).rgb+texture(imageMap,uv+.5*dir).rgb);
    float y=luma(b);
    return mix(center,y<low || y>high?a:b,.70);
}

// Permute integer pixel coordinates so the grain has no visible lattice.
float grain() {
    uint seed=uint(gl_FragCoord.x)+uint(gl_FragCoord.y)*65537u+uint(frame)*747796405u;
    seed=seed*747796405u+2891336453u;
    uint h=((seed>>((seed>>28u)+4u))^seed)*277803737u;
    return float((h>>22u)^h)/4294967296.-.5;
}

void main() {
    vec2 pixel=1./vec2(textureSize(imageMap,0));
    vec3 center=texture(imageMap,uv).rgb;
    vec3 c=fxaa?smoothEdge(center,pixel):center;
    vec2 p=uv*2.-1.;
    float radius=dot(p,p);
    float edge=smoothstep(.22,1.9,radius);
    float pulse=optics.y;
    if(optics.z>0. && edge>0.) {
        vec2 shift=p*edge*pixel*optics.z*(1.+pulse);
        c.r=mix(c.r,texture(imageMap,uv+shift).r,.58);
        c.b=mix(c.b,texture(imageMap,uv-shift).b,.58);
    }
    c*=1.-edge*optics.x;
    float tunnel=smoothstep(.21-.2*pulse,1.56-.55*pulse,radius);
    c=mix(c,vec3(.026,.0009,.001),tunnel*pulse);
    if(optics.w>0.) {
        // Add zero-mean grain in approximate display space after antialiasing.
        float noise=grain();
        float y=luma(c);
        float envelope=smoothstep(.008,.13,y)*(1.-smoothstep(.72,1.,y));
        vec3 film=max(vec3(0.),sqrt(max(c,vec3(0.)))+noise*optics.w*envelope);
        c=film*film;
    }
    color=vec4(c,1.);
}
