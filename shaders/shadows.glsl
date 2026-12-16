// 0..10 local lighting, 11..15 street, 16 lift, 17 flashlight, 18..20 forecourt.
uniform bool shadowsOn;
uniform sampler2DArrayShadow shadowMaps;
uniform sampler2DArrayShadow playerMaps;
uniform ivec4 playerLayers;
uniform vec4 playerWeights;
uniform mat4 shadowVP[22]; // 21 is the directional sun
uniform vec3 shadowLight[11];
const vec3 deskLights[3]=vec3[3](vec3(24.558,1.30,2.472),
    vec3(13.508,1.30,-6.028),vec3(27.558,1.30,-15.738));

float visibilityAt(int layer,vec3 p) {
    if(!shadowsOn) return 1.;
    vec4 clip=shadowVP[layer]*vec4(p,1.);
    if(clip.w<=0.) return 1.;
    vec3 q=clip.xyz/clip.w;
    float edge=max(abs(q.x),abs(q.y));
    if(edge>=1. || abs(q.z)>=1.) return 1.;
    q=q*.5+.5;
    // Four bilinear depth comparisons for a soft PCF kernel.
    vec2 h=vec2(.54)/vec2(textureSize(shadowMaps,0).xy);
    float z=q.z-(layer==21?.00036:.000022);
    // Use the hardware 2x2 filter alone on the many fluorescent lights.
    if(layer<11 && shadowLight[layer].y>3.)
        return mix(texture(shadowMaps,vec4(q.xy,layer,z)),1.,smoothstep(.85,1.,edge));
    float sum=texture(shadowMaps,vec4(q.xy+h,layer,z))
             +texture(shadowMaps,vec4(q.xy-h,layer,z))
             +texture(shadowMaps,vec4(q.xy+vec2(h.x,-h.y),layer,z))
             +texture(shadowMaps,vec4(q.xy+vec2(-h.x,h.y),layer,z));
    return mix(sum*.25,1.,smoothstep(.85,1.,edge));
}

// Project the body only from nearby overhead sources. Test the environment
// too so a wall between the lamp and the player cannot cast a second shadow.
float playerShade(vec3 p) {
    float blocked=0.;
    for(int i=0;i<4;i++) {
        if(playerWeights[i]<=blocked) break;
        int layer=playerLayers[i];
        vec4 clip=shadowVP[layer]*vec4(p,1.);
        if(clip.w<=0.) continue;
        vec3 q=clip.xyz/clip.w;
        float edge=max(abs(q.x),abs(q.y));
        if(edge>=1. || abs(q.z)>=1.) continue;
        q=q*.5+.5;
        vec2 h=vec2(.6)/vec2(textureSize(playerMaps,0).xy);
        float visible=texture(playerMaps,vec4(q.xy+h,i,q.z))
                     +texture(playerMaps,vec4(q.xy-h,i,q.z))
                     +texture(playerMaps,vec4(q.xy+vec2(h.x,-h.y),i,q.z))
                     +texture(playerMaps,vec4(q.xy+vec2(-h.x,h.y),i,q.z));
        if(visible>=4.) continue;
        float amount=(1.-.25*visible)*playerWeights[i]*(1.-smoothstep(.82,1.,edge));
        if(amount<=blocked) continue;
        blocked=max(blocked,amount*visibilityAt(layer,p));
    }
    return 1.-.88*blocked;
}

// Blend the contribution from nearby fixtures instead of switching
// abruptly at the boundary between two pools of light.
float localShadow(vec3 p,int count) {
    if(!shadowsOn) return 1.;
    float total=.12,blocked=0.;
    for(int i=0;i<count;i++) {
        vec2 delta=p.xz-shadowLight[i].xz;
        float d2=dot(delta,delta);
        if(d2>=25.) continue;
        float weight=(1.-smoothstep(6.,25.,d2))/(1.+.45*d2);
        total+=weight;
        blocked+=weight*(1.-visibilityAt(i,p));
    }
    return 1.-.77*blocked/total;
}
