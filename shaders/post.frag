#version 410 core
in vec2 uv;
out vec4 color;
uniform sampler2D scene,halo,depthMap;
uniform sampler2D occlusionMap;
uniform bool useAO;
uniform float bloomStrength;
uniform vec4 grade; // white balance and saturation
uniform mat4 projection,eyeToWorld;
uniform int steps;
uniform float rain;

float viewDepth(vec2 at) {
    float z=texture(depthMap,at).x*2.-1.;
    return projection[3][2]/(z+projection[2][2]);
}
vec2 project(vec3 p) {
    return .5-.5*vec2(projection[0][0],projection[1][1])*p.xy/p.z;
}

// Trace visible tiles and wet pavement. Analytic light reflections remain
// available for offscreen sources and when a ray misses the depth buffer.
vec3 reflections(vec3 base) {
    float depth=viewDepth(uv);
    if(depth>19.) return base;
    vec3 p=vec3((uv*2.-1.)/vec2(projection[0][0],projection[1][1]),-1.)*depth;
    vec3 world=(eyeToWorld*vec4(p,1.)).xyz;
    bool tile=abs(world.y-.19001)<.003 && world.x>14.343 && world.x<22.555 && abs(world.z)<8.68;
    bool street=abs(world.y)<.004 && abs(world.x)<3.51;
    bool lot=abs(world.y-.1695)<.004 && world.x>7.22 && world.x<12.45 && abs(world.z)<9.43;
    if(!tile && (rain<=0. || !(street || lot))) return base;
    vec3 normal=transpose(mat3(eyeToWorld))*vec3(0,1,0);
    vec3 ray=reflect(normalize(p),normal);
    float incidence=dot(ray,normal);
    if(incidence<.08) return base;
    float previous=.035;
    for(int i=1;i<=steps;i++) {
        float t=float(i)/float(steps);
        float distance=.035+1.5*t+6.*t*t;
        vec3 q=p+ray*distance;
        if(q.z>-.11) break;
        vec2 st=project(q);
        vec2 edge=min(st,1.-st);
        if(min(edge.x,edge.y)<=0.) break;
        float gap=-q.z-viewDepth(st);
        if(gap>=0.) {
            float lo=previous,hi=distance;
            for(int j=0;j<6;j++) {
                float mid=(lo+hi)*.5;
                vec3 probe=p+ray*mid;
                if(-probe.z<viewDepth(project(probe))) lo=mid;
                else hi=mid;
            }
            q=p+ray*hi;
            st=project(q);
            // Reject foreground silhouettes that cross the projected ray.
            if(abs(viewDepth(st)+q.z)>.085+.014*depth) break;
            float fade=smoothstep(.0,.07,min(edge.x,edge.y))*(1.-smoothstep(3.,7.5,hi));
            // Spread the reflection over a larger footprint as the ray travels.
            vec2 blur=vec2(.0013+.00095*hi)/vec2(textureSize(scene,0));
            if(!tile) blur*=vec2(1.4,2.4);
            blur*=float(textureSize(scene,0).y);
            vec2 a=blur*vec2(.93,.38), b=blur*vec2(-.38,.93);
            vec2 u=(a+b)*.37, v=(a-b)*.37;
            vec3 outer=texture(scene,st+a).rgb+texture(scene,st-a).rgb+
                       texture(scene,st+b).rgb+texture(scene,st-b).rgb;
            vec3 inner=texture(scene,st+u).rgb+texture(scene,st-u).rgb+
                       texture(scene,st+v).rgb+texture(scene,st-v).rgb;
            vec3 reflected=(outer+2.*inner+3.*texture(scene,st).rgb)/15.;
            float fresnel=.084+.24*pow(1.-clamp(incidence,0.,1.),3.);
            if(!tile) fresnel*=rain*(1.28+.32*sin(world.x*3.+world.z)*sin(world.z*4.));
            return mix(base,min(reflected,vec3(1.6)),fresnel*fade*(1.-.36*smoothstep(1.,4.,hi)));
        }
        previous=distance;
    }
    return base;
}
// Bilateral reconstruction keeps half-resolution AO from leaking across
// silhouettes. Depth is stored in metres alongside the obscurance.
float ambientVisibility() {
    float z=viewDepth(uv);
    if(z>24.) return 1.;
    vec2 size=vec2(textureSize(occlusionMap,0));
    vec2 center=uv*size;
    float sum=0.,total=.0001;
    for(int y=-1;y<=1;++y) for(int x=-1;x<=1;++x) {
        vec2 at=floor(center)+vec2(x,y)+.5;
        vec2 sampleAO=texture(occlusionMap,at/size).rg;
        vec2 offset=at-center;
        float dz=(sampleAO.y-z)/(.025+.016*z);
        float w=exp2(-dot(offset,offset)-dz*dz);
        sum+=sampleAO.x*w;
        total+=w;
    }
    return 1.-sum/total;
}
void main() {
    vec3 c=texture(scene,uv).rgb;
    if(useAO) {
        float ao=ambientVisibility();
        c*=mix(ao,1.,smoothstep(.38,1.05,max(c.r,max(c.g,c.b))));
    }
    if(steps>0) c=reflections(c);
    if(bloomStrength>0.) c+=texture(halo,uv).rgb*bloomStrength;
    float luminance=dot(c,vec3(.2126,.7152,.0722));
    c=max(vec3(0.),mix(vec3(luminance),c,grade.w))*grade.rgb;
    // Compress only the shoulder. Keep dark hallways and the black point intact.
    vec3 high=max(c-.72,vec3(0));
    c=min(c,vec3(.72))+.28*high/(.28+high);
    color=vec4(c,1.);
}
