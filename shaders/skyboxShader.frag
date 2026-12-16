#version 410 core

in vec3 direction;
out vec4 fColor;
uniform samplerCube skybox;
uniform vec3 fogColor;
uniform float fogDensity;
uniform float eyeHeight;
uniform vec4 climate;
uniform vec3 sun;
uniform vec2 strike;
uniform float seconds;

float hash(vec2 p) {
    vec3 a=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float noise(vec2 p) {
    vec2 i=floor(p),f=fract(p);
    f=f*f*(3.-2.*f);
    return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),
               mix(hash(i+vec2(0,1)),hash(i+vec2(1)),f.x),f.y);
}
float clouds(vec2 p) {
    float n=0.,w=.52;
    for(int i=0;i<5;i++) {
        n+=w*noise(p);
        p=mat2(1.69,1.22,-1.22,1.69)*p+13.8;
        w*=.49;
    }
    return n;
}
float zigzag(float h,float seed) {
    return .135*(noise(vec2(h*9.,seed))-.5)+.055*(noise(vec2(h*34.,seed))-.5)
          +.018*(noise(vec2(h*142.,seed))-.5)+.008*(noise(vec2(h*280.,seed))-.5);
}
float bolt(vec3 ray) {
    float facing=dot(ray.xz,strike);
    if(facing<.48) return 0.;
    float h=ray.y/facing;
    float x=dot(ray.xz,vec2(-strike.y,strike.x))/facing;
    float seed=strike.x*145.;
    float path=zigzag(h,seed)+.12*h;
    float dist=abs(x-path);
    float branch=zigzag(.57,seed)+.12*.57+.44*(.57-h)+
                 .65*(zigzag(h,seed+1.)-zigzag(.57,seed+1.));
    float fork=exp(-430.*abs(x-branch))*smoothstep(.26,.51,h)*step(h,.57);
    return (3.4*exp(-390.*dist)+.58*exp(-34.*dist)+1.4*fork)*(1.-smoothstep(.83,1.28,h));
}

void main() {
    vec3 ray = normalize(direction);
    vec3 sky = texture(skybox, ray).rgb;
    float day=climate.x,dusk=climate.y,rain=climate.z;
    float y=max(0.,ray.y);
    float disk=length(ray-sun);
    if(day+dusk+rain>0.) {
        vec2 p=ray.xz/(y+.095)*2.1-vec2(1.,.34)*seconds*(.021+.042*rain);
        float field=clouds(p);
        float cover=smoothstep(.43-.31*rain,.72-.18*rain,field);
        float height=smoothstep(0.,.85,y);
        vec3 blue=mix(vec3(.64,.79,.96),vec3(.065,.275,.69),sqrt(y));
        vec3 orange=mix(vec3(1.,.315,.096),vec3(.046,.065,.197),smoothstep(.01,.53,y));
        orange+=vec3(.91,.303,.11)*exp(-3.5*disk);
        sky=mix(sky,day*blue+dusk*orange,day+dusk);
        sky=mix(sky,fogColor*.86,rain*(day+dusk));
        vec3 cloudColor=mix(vec3(.066,.093,.149),vec3(.97,.98,1.),day);
        cloudColor=mix(cloudColor,mix(vec3(.91,.375,.235),vec3(.165,.095,.193),min(1.,height*1.6)),dusk);
        cloudColor=mix(cloudColor,vec3(.056,.076,.106)*(1.+day*3.+dusk),rain*.89);
        cloudColor*=1.35-.89*field;
        sky=mix(sky,cloudColor,cover);
        vec3 solar=mix(vec3(1.,.94,.76),vec3(1.,.46,.125),dusk);
        sky+=solar*(day+dusk)*(1.-rain)*(1.-.86*cover)*
             (4.8*(1.-smoothstep(.022,.025,disk))+1.05*exp(-11.*disk));
        sky=mix(fogColor,sky,smoothstep(-.04,.13,ray.y));
        if(climate.w>0.) {
            float glow=pow(max(0.,dot(ray.xz,strike)),5.);
            sky+=vec3(.69,.78,1.)*climate.w*(.14+.66*field*glow+bolt(ray));
        }
    }

    // Below the horizon, estimate the ray intersection with the ground at Y = 0.
    // This fills the distant background beside the road.
    if (ray.y < 0.0) {
        float distanceToGround = eyeHeight / max(-ray.y, 0.0001);
        float opticalDepth = fogDensity * distanceToGround;
        float visibility = exp(-opticalDepth * opticalDepth);
        sky = mix(fogColor, sky, visibility);
    }
    fColor = vec4(sky, 1.0);
}
