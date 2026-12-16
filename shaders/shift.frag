#version 410 core
#include "shadows.glsl"
#include "sceneView.glsl"
in vec3 fPosition;
in vec3 fNormal;
in vec2 fTexCoords;
out vec4 fColor;
uniform mat4 view,model;
uniform vec3 fogColor;
uniform float fogDensity,emphasis;
uniform int mode;
uniform sampler2D diffuseTexture;
// 05 | The camera looks along -Z in eye space.
uniform bool torchOn, cabinOnly;
uniform float ride;
uniform vec4 circuit=vec4(0.,0.,0.,1.);
uniform vec4 bottles;
vec3 beam(vec3 eyePos, vec3 eyeNormal, vec3 albedo) {
    float d2=max(dot(eyePos,eyePos),.0001);
    vec3 incoming=-eyePos*inversesqrt(d2);
    float cone=smoothstep(.8480,.9613,incoming.z); // Full intensity to 16 degrees, fading out at 32.
    float diffuse=max(dot(eyeNormal,incoming),0.);
    float strength=3.4/(1.+.031*d2);
    vec3 light=vec3(1.,.945,.84)*cone*(.15+diffuse)*(albedo+.036)*strength;
    // Keep detail on bright surfaces close to the flashlight.
    float peak=max(light.r,max(light.g,light.b));
    return light/(1.+max(0.,peak-.65));
}
// The clock mesh stores the digit column and segment number in each face's UV.
vec3 clockDisplay(float seconds) {
    int column=int(round(fTexCoords.x));
    if(column<0) return vec3(.009,.011,.014);
    int elapsed=(23*3600+30*60+int(seconds))%86400;
    bool on=elapsed%2==0;
    if(column<6) {
        int pair=column<2?elapsed/3600:column<4?(elapsed/60)%60:elapsed%60;
        int digit=column%2==0?pair/10:pair%10;
        const int masks[10]=int[10](63,6,91,79,102,109,125,7,127,111);
        on=(masks[digit] & (1<<int(round(fTexCoords.y))))!=0;
    }
    return on?vec3(3.2,.058,.018):vec3(.055,.007,.004);
}
void main() {
    if(mode==4 && sceneView==0) {
        fColor=vec4(clockDisplay(emphasis),1.);
        return;
    }
    vec3 p=(model*vec4(fPosition,1.)).xyz;
    if(cabinOnly && mode==1 && p.z<0.) discard;
    vec3 eye=(view*vec4(p,1.)).xyz;
    if(sceneView!=0) {
        fColor=inspectSurface(eye,mat3(view)*mat3(model)*fNormal);
        return;
    }
    vec3 base=texturesOff ? vec3(.45) : texture(diffuseTexture,fTexCoords).rgb;
    vec3 n=normalize(mat3(model)*fNormal);
    vec3 v=normalize(transpose(mat3(view))*(-eye));
    vec3 l=normalize(vec3(.4,.83,.3));
    float brightness=.62;
    if(p.z>8.0) {
        l=normalize(vec3(20.31,2.77,p.z<10.20?9.34:11.09)-p);
        brightness=.27;
    }
    if(mode==2) { brightness=.78; l=normalize(vec3(-.25,1.,.55)); }
    float gloss=pow(max(0.,dot(normalize(l+v),n)),34.);
    vec3 lit=base*(brightness+max(0.,dot(n,l))*.79)+gloss*.155;
    // Mode 1 hides surface screens below ground. Mode 3 keeps B6 signs and LEDs visible.
    if(mode==1 || mode==3) lit=base*1.35;
    if(p.z<8.5 && mode!=2 && mode!=3) {
        float nearTube=1.-smoothstep(.35,3.55,length(p.xz-circuit.xy));
        lit*=circuit.w*(1.-.61*circuit.z*nearTube);
    }
    if(ride>0. && mode!=2)
        lit*=1.-.84*smoothstep(.15,.55,ride)*(1.-smoothstep(3.35,3.98,ride));
    if(mode==0) {
        if(p.z>8.5) lit*=.45+.55*visibilityAt(16,p);
        else if(ride==0.) lit*=localShadow(p,cabinOnly?7:11);
        float shadow=playerShade(p);
        lit*=shadow;
        if(torchOn) lit+=beam(eye,mat3(view)*n,base)*visibilityAt(17,p)*mix(1.,shadow,.55);
        lit+=emphasis*(.047+.5*pow(1.-clamp(dot(n,v),0.,1.),2.))*vec3(1.,.60,.15);
        if(n.y>.9 && p.y<.20) {
            vec2 tile=fract(p.xz*1.6);
            lit*=.76+.24*smoothstep(.0,.021,min(tile.x,tile.y));
        }
    }
    // 07 | Apply local desk lighting in basement OBJ space.
    if(cabinOnly && p.z<8. && mode==0) {
        lit*=vec3(.69,.61,.45);
        for(int i=0;i<3;i++) {
            // Illumination originates inside the shade, shadow rays just below it.
            vec3 delta=deskLights[i]+vec3(0.,.235,0.)-p;
            float d=dot(delta,delta);
            float light=max(0.,dot(n,normalize(delta)));
            lit+=vec3(1.,.79,.4)*(base+.022)*(.17+light*visibilityAt(8+i,p))*2.8/(1.+8.*d);
            if(d<.047 && base.r>.73) lit+=vec3(.85,.55,.13);
        }
        if(abs(p.y-1.045)<.004) {
            float contact=min(length(p.xz-bottles.xy),length(p.xz-bottles.zw));
            lit*=.33+.67*smoothstep(.04,.102,contact);
        }
    }
    float fog=length(eye)*fogDensity;
    fColor=vec4(mix(fogColor,lit,mode==2?1.:exp(-fog*fog)),1.);
}
