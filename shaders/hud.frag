#version 410 core
in vec2 uv;
in vec4 tint;
out vec4 color;
uniform sampler2D atlas;
uniform sampler2DArray sceneDepth,bodyDepth;

void main() {
    // UVs in [2,3] select the F7 panel. Its tint carries the scene layer,
    // optional player layer and the near/far planes of the light.
    if(uv.x>1.5) {
        vec2 st=uv-vec2(2.,0.);
        float depth=texture(sceneDepth,vec3(st,tint.x)).r;
        if(tint.y>-.5) depth=min(depth,texture(bodyDepth,vec3(st,tint.y)).r);
        float shade;
        if(tint.x>20.5) {
            // Orthographic sunlight is centred on the street.
            shade=clamp((depth-.4)*5.,0.,1.);
        } else {
            float z=tint.z*tint.w/(tint.w-depth*(tint.w-tint.z));
            // Compress the long flashlight range to preserve nearby detail.
            shade=tint.w>30. ? z/(z+5.)*1.13 : z/tint.w;
        }
        color=vec4(vec3(pow(clamp(shade,0.,1.),2.2)),1.);
        return;
    }
    // Soft peripheral pulse behind the gameplay HUD.
    if(uv.x< -2.5) {
        vec2 p=uv+vec2(4.,0.);
        float edge=smoothstep(.22,1.55,dot(p,p));
        color=vec4(tint.rgb,tint.a*edge);
        return;
    }
    if(uv.x<-.5) {
        vec2 p=uv+vec2(2.,0.);
        float noise=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.00584))+floor(tint.z*16.)*.017));
        float edge=1.-smoothstep(.0,.45,min(p.y,1.-p.y));
        float shade=1.-smoothstep(tint.x-.2,tint.x+.32,p.x);
        float a=mix(.075+.53*edge,.975,shade);
        vec3 blue=vec3(.003,.0075,.011);
        vec3 glow=vec3(.083,.043,.012)*exp(-6.*length(p-vec2(.74,.52)));
        color=vec4(blue+glow*tint.y+.002*noise,mix(a,1.,tint.y));
        return;
    }
    // GL_R8 contine acoperirea literei. La margini avem valori intermediare.
    float coverage = texture(atlas, uv, -.32).r;
    coverage=smoothstep(.10,.90,coverage);
    color = vec4(tint.rgb, tint.a * coverage);
}
