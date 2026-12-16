#version 410 core
#include "shadows.glsl"
#include "sceneView.glsl"
in vec3 fPosition;
in vec3 fWorld;
in vec3 fNormal;
in vec2 fTexCoords;
out vec4 fColor;
uniform mat4 view, model;
uniform sampler2D diffuseTexture, normalMap, roughMap;
uniform samplerCube environment;
uniform bool glassReflections;
uniform vec4 reflectedCars[6]; // XZ, direction along the street, brake
uniform vec4 reflectedLamps[6]; // Longitudinal offset and height, front and rear
uniform int surface;  // 0 structura, 1 firme si tuburi, 2 geam, 3 mobilier, 4 gresie
uniform vec3 fogColor;
uniform vec4 climate;
uniform vec3 sunDirection;
uniform bool wetReflections;
uniform float fogDensity;

float grain(vec2 p) {
    vec3 a=fract(vec3(p.xyx)*.1031);
    a+=dot(a,a.yzx+33.33);
    return fract((a.x+a.y)*a.z);
}
float gap(vec2 p,vec2 size) {
    return length(max(abs(p)-size,vec2(0.)));
}
// Rosturile se estompeaza cand devin mai mici de un pixel.
float grid(vec2 p, float w) {
    vec2 d=abs(fract(p+.5)-.5);
    vec2 px=max(fwidth(p),vec2(.0001));
    vec2 a=1.-smoothstep(vec2(w),vec2(w)+px,d);
    a*=1.-smoothstep(vec2(.012),vec2(.18),px);
    return max(a.x,a.y);
}
// Centrele celor 11 corpuri din tavan, masurate dupa transformarea modelului.
uniform vec2 lamps[11];
uniform vec4 circuit=vec4(0.,0.,0.,1.);
float tubeGain(vec2 pos) {
    vec2 d=abs(pos-circuit.xy);
    d.y=max(0.,d.y-1.05);
    return 1.-circuit.z*(1.-smoothstep(.24,.55,length(d)));
}
// Intersect the reflected ray with the street lanes or the shop ceiling.
// Both are usually behind the camera and absent from the screen depth buffer.
vec3 glassEnvironment(vec3 p,vec3 r) {
    if(r.x<0.) {
        vec3 sky=mix(texture(environment,r).rgb,fogColor,climate.x+climate.y);
        sky+=climate.w*vec3(.28,.34,.45);
        vec3 col=mix(vec3(.026,.043,.062),sky,smoothstep(-.16,.22,r.y));
        if(r.x<-.27) {
            for(int i=0;i<6;i++) {
                vec4 car=reflectedCars[i];
                vec3 hit=p+r*((car.x-p.x)/r.x);
                vec2 d=vec2((hit.z-car.y)*car.z,hit.y);
                if(abs(d.x)>3.2 || d.y>1.6) continue;
                float rear=1.-smoothstep(.07,.37,length(d-reflectedLamps[i].zw));
                float front=1.-smoothstep(.08,.38,length(d-reflectedLamps[i].xy));
                col+=vec3(.95,.018,.009)*rear*(.55+1.6*car.w)+vec3(1.,.92,.74)*front;
            }
        }
        return col;
    }
    vec3 col=vec3(.067,.093,.11)*circuit.w;
    if(r.y>.08) {
        vec2 pos=p.xz+(3.335-p.y)*r.xz/r.y;
        for(int i=0;i<11;i++) {
            vec2 d=abs(pos-lamps[i]);
            d.y=max(0.,d.y-1.05);
            float strip=1.-smoothstep(.035,.135,length(d));
            col+=vec3(1.32,1.25,1.09)*strip*tubeGain(lamps[i])*circuit.w;
        }
    }
    return col;
}
// 05 | In spatiul camerei, privirea este mereu pe -Z.
uniform bool torchOn;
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
void main() {
    vec3 p=fWorld;
    // 05 | Deschidem doar peretele si vechiul decor fix din 04B.
    if ((surface==0 || surface==1) && p.z>8.31 && p.z<8.90 &&
        abs(p.x-20.31)<1.02 && p.y<2.77) discard;
    vec3 eye=(view*vec4(p,1.)).xyz;
    if(sceneView!=0) {
        fColor=inspectSurface(eye,mat3(view)*fNormal);
        if(surface==2 && sceneView!=WIRE && sceneView!=POINTS) fColor.a=.22;
        return;
    }
    vec3 v=normalize(transpose(mat3(view))*(-eye));
    vec3 n=normalize(fNormal);
    vec3 base=texturesOff ? vec3(.45) : texture(diffuseTexture,fTexCoords).rgb;
    float gloss=.5;
    if(surface==4 && !texturesOff) {
        // U merge spre -Z, V spre -X. Datele liniare au originea sus in imagine.
        vec2 st=vec2(fTexCoords.x,1.-fTexCoords.y);
        vec3 t=texture(normalMap,st).rgb*2.-1.;
        n=normalize(vec3(-t.y,t.z,-t.x));
        gloss=1.-texture(roughMap,st).r;
    }
    float alpha=1.;
    vec3 lit;
    bool indoor=p.x>14.34 && p.x<22.56 && abs(p.z)<8.69 && p.y<3.51;
    float fog=length(eye)*(indoor && fogDensity>0.?.036*.72:fogDensity);
    float visibility=exp(-fog*fog);
    if(surface==1) {
        lit=base*1.65;
        if(indoor && p.y>3.14) lit*=tubeGain(p.xz);
        // Firma exterioara, sigla de la casa si tuburile de pe tavan.
        if (p.y<3.14 && indoor) lit*=.84;
    } else if(surface==2) {
        float fringe=pow(1.-min(1.,abs(dot(v,n))),4.);
        vec3 r=reflect(-v,n);
        float stripe=pow(abs(cos(8.*r.z+3.*r.y)),32.);
        lit=mix(vec3(.042,.073,.105),vec3(.28,.39,.51),.33+.6*fringe)
            +vec3(.21,.29,.26)*stripe*smoothstep(.03,.6,r.y);
        alpha=.078+.41*fringe;
        if(glassReflections) {
            lit=glassEnvironment(p,r)+vec3(.024,.043,.052);
            alpha=.125+.58*fringe;
        }
    } else {
        vec3 light;
        vec3 tint;
        float brightness;
        if(indoor) {
            // Aproximare pentru reflexia speculara. Difuzul foloseste lista intreaga.
            float x=p.x<16.0?15.28:(p.x<18.14?16.97:(p.x<20.33?19.33:21.30));
            float z=x<16.0?.83:(x<18.14?2.83:(x<20.33?-2.20:-.35));
            float spacing=x<18.14?6.28:5.86;
            float dz=clamp(round((p.z-z)/spacing),-1.,1.);
            light=vec3(x,3.30,z+dz*spacing);
            tint=vec3(1.,.945,.84);
            brightness=.28;
        } else {
            // Spoturi calde montate sub firma, orientate spre trotuar.
            float z=clamp(round((p.z-.055)/1.566-.5),-6.,5.)*1.566+.838;
            light=vec3(13.88,3.54,z);
            float pool=1.-smoothstep(.0,6.8,abs(p.x-13.53));
            tint=mix(vec3(.59,.72,1.),vec3(1.,.79,.56),pool);
            brightness=.106+.23*pool;
        }
        vec3 d=light-p;
        vec3 l=normalize(d);
        float diffuse=max(dot(l,n),0.);
        float spec=pow(max(0.,dot(normalize(l+v),n)),38.);
        float power=(indoor?1.75:1.55)/(1.+.085*dot(d,d));
        if(indoor) {
            diffuse=0.;
            for (int i=0;i<11;++i) {
                vec2 offset=lamps[i]-p.xz;
                // Tub lung de 2,10 m. Alegem punctul cel mai apropiat de pe el.
                offset.y-=clamp(offset.y,-1.05,1.05);
                vec3 ray=vec3(offset.x,3.335-p.y,offset.y);
                float r2=max(.01,dot(ray,ray));
                float a=max(dot(n,ray)*inversesqrt(r2),0.);
                float shadow=1.;
                if(a>0. && r2<45.) shadow=mix(visibilityAt(i,p),1.,smoothstep(32.,45.,r2));
                float gain=circuit.z>0.?tubeGain(lamps[i]):1.;
                diffuse+=gain*(.04+a*shadow)*1.14/(1.+.39*r2);
            }
            power=1.;
            spec*=.31;
        } else {
            if(p.x<14.34 && p.y<3.5) {
                float side=smoothstep(1.3,4.3,abs(p.z));
                float shade=mix(visibilityAt(19,p),visibilityAt(p.z<0.?18:20,p),side);
                power*=.12+.88*shade;
            }
            power*=.08+.92*(1.-smoothstep(2.,6.25,abs(p.x-14.04)));
            if (p.y>3.64 || p.x>14.5) power*=.14;
        }
        float occlusion=.61+.39*smoothstep(.17,1.13,p.y);
        if(n.y>.9 && p.y<.201 && (surface==0 || surface==4)) {
            vec2 q=p.xz;
            occlusion=1.;
            if(indoor && p.y>.186) {
                // Distanta fata de raftul cel mai apropiat si fata de casa.
                float row=clamp(round((q.y-1.0546)/2.61365),-2.,2.);
                float racks=gap(q-vec2(18.2972,1.0546+2.61365*row),vec2(2.151,.382));
                float edge=min(min(8.63-abs(q.y),22.08-q.x),q.x-14.34);
                float pos=gap(q-vec2(16.21,-7.81),vec2(1.69,.88));
                occlusion=.26+.74*smoothstep(-.13,.65,min(min(racks,edge),pos));
                base*=.59;
                vec3 r=reflect(-v,n);
                vec2 mirror=p.xz+(3.35-p.y)*r.xz/max(.01,r.y);
                float line=10.;
                for(int i=0;i<11;++i) {
                    vec2 dc=abs(mirror-lamps[i]);
                    line=min(line,length(vec2(dc.x,max(0.,dc.y-1.02))));
                }
                spec=spec*(.4+gloss)+4.8*gloss*exp(-5.4*line)*tubeGain(mirror);
            } else if(p.y<.18) {
                float parked=gap(q-vec2(9.71,6.26),vec2(2.14,.90));
                float stop=gap(vec2(q.x-12.12,min(abs(abs(q.y)-3.18),abs(abs(q.y)-6.26))),vec2(.1,.76));
                occlusion=.17+.83*smoothstep(-.075,.52,min(parked,stop));
                base*=(q.x<12.45?.37:1.04)+.09*grain(floor(q*145.))-.16*grid(q/2.4,.0016);
                if (q.x<12.45 && p.y>.170) base*=2.6;
                spec*=.45;
            }
        }
        if(indoor && n.y<-.9 && p.y>3.44) {
            base*=1.24-.36*grid(p.xz/vec2(1.37,.757),.006);
        }
        if(surface==3) {
            if ((p.x>16.12 && p.x<20.48 && p.z> -5.0) || p.x>22.03) {
                float h=fract((p.y-.41)/.479);
                occlusion*=.72+.28*smoothstep(0.,.20,h)*(1.-smoothstep(.77,1.,h));
            }
        }
        lit=occlusion*tint*(base*(brightness+power*diffuse)+.103*spec*power);
        if (indoor && surface==0 && p.x>22.42 && p.y>2.25 && p.y<3.41) {
            // Evitam efectul moire al sipcilor foarte subtiri la distanta.
            lit=mix(lit,vec3(.17,.133,.085),.95*smoothstep(2.6,6.3,length(eye)));
        }
        if(indoor && surface==3) {
            // Compresie blanda a zonelor foarte luminoase de pe ambalaje.
            lit=lit/(1.+.33*lit);
            if(p.z< -6.86 && p.x<18.) lit+=vec3(.016,.011,.009);
        }
        if(!indoor) {
            if(p.x>14.22 && p.x<14.42 && p.y>2.57) {
                float glow=exp(-2.2*abs(p.y-3.27));
                lit+=glow*(.86*exp(-1.6*max(0.,abs(p.z+6.32)-1.75))*vec3(.072,.014,.006)
                  +exp(-1.45*abs(p.z-7.9))*vec3(.056,.026,.008));
            }
            if(p.x>14.23 && p.x<14.44 && p.y<3.5) {
                lit+=vec3(.045,.033,.019)*pow(max(0.,1.-abs(p.z-light.z)),2.)*exp(-.90*abs(p.y-3.35));
            }
            float strip=exp(-1.36*abs(p.x-14.14)-1.4*abs(p.y-3.1));
            lit+=base*vec3(.70,.20,.09)*strip;
            if(n.y>.9 && p.y<.18) {
                float spread=exp(-.50*abs(p.x-13.56));
                lit+=spread*vec3(.042,.025,.014);
            }
        }
    }
    if(!indoor && surface!=1 && surface!=2) {
        float daytime=climate.x+climate.y;
        vec3 diffuse=vec3(.32,.39,.48)*climate.x+vec3(.24,.153,.156)*climate.y;
        if(daytime>0.) {
            vec3 tint=vec3(.96,.93,.84)*climate.x+vec3(1.,.47,.19)*climate.y;
            diffuse+=tint*max(0.,dot(n,sunDirection))*visibilityAt(21,p)*(1.-.65*climate.z);
        }
        lit+=base*(diffuse+climate.w*vec3(.53,.61,.8));
        if(p.x<12.45 && p.y<.18 && n.y>.9 && climate.z>0.) {
            lit*=1.-.35*climate.z;
            if(wetReflections) {
                vec3 r=reflect(-v,n);
                float rough=grain(floor(p.xz*82.));
                lit+=climate.z*(.04+.18*rough)*fogColor;
                if(r.x>.08) {
                    vec2 wall=p.zy+(14.3-p.x)*r.zy/r.x;
                    float facade=exp(-2.2*abs(wall.y-3.3))*exp(-1.9*max(0.,abs(wall.x+6.32)-1.75));
                    lit+=vec3(.66,.079,.024)*facade*climate.z*(.28+rough);
                }
            }
        }
    }
    if(indoor && surface!=2) lit*=circuit.w;
    if(surface!=1 && surface!=2) {
        float shadow=playerShade(p);
        lit*=shadow;
        if(torchOn) lit+=beam(eye,mat3(view)*n,base)*visibilityAt(17,p)*mix(1.,shadow,.55);
    }
    fColor=vec4(mix(indoor?vec3(.037,.065,.112):fogColor,lit,visibility),alpha);
}
