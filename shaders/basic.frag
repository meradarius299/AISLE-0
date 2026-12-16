#version 410 core
#include "shadows.glsl"
#include "sceneView.glsl"

in vec3 fPosition;
in vec3 fWorld;
in vec3 fNormal;
in vec2 fTexCoords;
out vec4 fColor;

uniform mat4 model;
uniform mat4 view;
uniform mat3 normalMatrix;
uniform vec3 lightDir;
uniform vec3 lightColor;
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform bool hasDiffuse = true;
uniform bool hasSpecular = true;

uniform vec3 fogColor;
uniform float fogDensity;
uniform vec4 climate;
uniform float weatherTime;
uniform bool wetReflections;

// Each lamp has an eye-space position in xyz and power in w.
uniform vec4 lampsEye[5];
uniform int lampCount;
uniform float glassPower = -1.0;

const vec3 warm = vec3(1.0, 0.48, 0.15);

// N, L and V all use eye space.
vec3 phong(vec3 N, vec3 L, vec3 V, vec3 base, vec3 shine) {
    float diffuse = max(dot(N, L), 0.0);
    if (diffuse <= 0.0) return vec3(0.0);
    vec3 reflected = reflect(-L, N);
    float specular = pow(max(dot(V, reflected), 0.0), 32.0);
    return diffuse * base + 0.5 * specular * shine;
}

vec3 pointLight(vec4 lamp, vec3 positionEye, vec3 N, vec3 V,
                vec3 base, vec3 shine) {
    vec3 delta = lamp.xyz - positionEye;
    float d = max(length(delta), 0.001);
    vec3 L = delta / d;
    // Lab 8 attenuation coefficients for an approximate range of 20 m.
    float attenuation = 1.0 / (1.0 + 0.22 * d + 0.20 * d * d);
    // Fade out small contributions from distant lights.
    float rangeFade = 1.0 - smoothstep(7.5, 13.5, d);
    vec3 color = 12.0 * lamp.w * warm;
    return color * attenuation * rangeFade * phong(N, L, V, base, shine);
}

// 03.6 | XZ in coordonate globale. carPart = 0 scene, 1..6 traffic, -1 wheels, -2/-3 parked.
const int CAR_COUNT = 6;
uniform vec4 carPose[CAR_COUNT];   // X, Z, directia X, directia Z
uniform vec4 carSize[CAR_COUNT];   // semilatime, semilungime, X si Y ale farului
uniform vec4 carLights[CAR_COUNT]; // distanta farului de centru, frana, X si Y ale stopului
uniform int carPart = 0;

vec3 trafficLighting(vec3 world, vec3 base, vec3 N, vec3 lit,vec3 mirror,float wet) {
    // Conurile de lumina si umbra simplificata de contact actioneaza pe sol.
    if (world.y > 2.4 || abs(world.x)>22.0) return lit;
    for (int i=0; i<CAR_COUNT; ++i) {
        vec2 delta = world.xz-carPose[i].xy;
        if (dot(delta,delta)>400.0) continue;
        vec2 f = carPose[i].zw;
        float z = dot(delta,f);
        float x = abs(dot(delta,vec2(-f.y,f.x)));
        vec4 size = carSize[i];
        if(world.y<0.18) {
            vec2 q=vec2(x,abs(z))-size.xy*vec2(.72,.80);
            float shadow=1.0-smoothstep(-.05,.47,length(max(q,vec2(0))));
            lit*=1.0-.82*shadow;
        }
        float ahead=z-carLights[i].x;
        if(ahead>.02 && ahead<16.0) {
            // Doua fascicule albe, fiecare orientat usor in jos.
            for(int j=0;j<2;++j) {
                vec2 bulb=carPose[i].xy+f*carLights[i].x+
                    vec2(-f.y,f.x)*size.z*(j==0 ? -1.0:1.0);
                vec3 ray=world-vec3(bulb.x,size.w,bulb.y);
                vec3 axis=normalize(vec3(f.x,-.14,f.y));
                float cone=smoothstep(.892,.982,dot(normalize(ray),axis));
                float diffuse=max(0.,dot(N,normalize(mat3(view)*(-ray))));
                float fade=1.0-smoothstep(10.,16.,ahead);
                lit+=vec3(.87,.94,1.)*base*cone*fade*(.085+diffuse)*12.*(1.-.81*climate.x)/(1.+.07*dot(ray,ray));
                if(wet>0.) {
                    float alignment=max(0.,dot(mirror,-normalize(ray)));
                    lit+=vec3(.82,.93,1.)*wet*cone*fade*pow(alignment,95.)*1.35;
                }
            }
        }
        float behind=-z-size.y;
        if(behind>-.65 && behind<3.6 && world.y<.2) {
            float glow=exp(-1.3*max(behind,0.)-2.0*pow(abs(x-carLights[i].z),2.));
            glow*=smoothstep(-.65,.23,behind)*(1.-.84*climate.x);
            lit+=vec3(1.,.017,.008)*glow*(.018+.12*carLights[i].y);
        }
    }
    return lit;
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
float asphalt(vec2 pos) {
    vec3 q=fract(vec3(pos.xyx)*.1031);
    q+=dot(q,q.yzx+33.33);
    return fract((q.x+q.y)*q.z);
}
void main() {
    vec3 world = fWorld;
    vec3 pos = (view * vec4(world, 1.0)).xyz;
    if(sceneView!=0) {
        fColor=inspectSurface(pos,normalMatrix*fNormal);
        return;
    }
    float visibility = exp(-pow(length(pos) * fogDensity, 2.0));

    vec3 lit;
    if (glassPower >= 0.0) {
        lit = vec3(0.055, 0.061, 0.069) + glassPower * vec3(5.5, 3.0, 1.15)*(1.-.96*climate.x);
    } else {
        vec3 N = normalize(normalMatrix * fNormal);
        vec3 V = normalize(-pos);
        vec3 base = hasDiffuse && !texturesOff ? texture(diffuseTexture, fTexCoords).rgb : vec3(0.45);
        vec3 shine = hasSpecular && !texturesOff ? texture(specularTexture, fTexCoords).rgb : vec3(0.15);

        // The directional light and five local lamps share a linear HDR scene.
        vec3 L = normalize(mat3(view) * lightDir);
        float day=climate.x,dusk=climate.y;
        float shade=day+dusk>0.?visibilityAt(21,world):1.;
        vec3 ambient=mix(.24*lightColor,vec3(.40,.47,.56),day);
        ambient=mix(ambient,vec3(.235,.158,.185),dusk);
        ambient+=climate.w*vec3(.56,.66,.85);
        lit=ambient*base+lightColor*shade*phong(N,L,V,base,shine);
        float wet=0.;
        vec3 mirror=vec3(0.);
        if(climate.z>0. && carPart==0 && abs(world.y)<.012 && abs(world.x)<3.54) {
            vec2 p=world.xz;
            float fleck=asphalt(floor(p*53.))-.5;
            float patchiness=.5+.24*sin(p.x*2.7+p.y)*sin(p.y*1.65)+.18*fleck;
            wet=climate.z*(.54+.54*patchiness);
            lit*=1.-.43*wet;
            if(wetReflections) {
                vec2 slope=.023*vec2(sin(29.*p.y+weatherTime*2.),cos(37.*p.x-weatherTime*1.8))+.067*fleck;
                vec3 normal=normalize(vec3(slope.x,1.,slope.y));
                vec3 incident=transpose(mat3(view))*(-V);
                mirror=reflect(incident,normal);
                float grazing=pow(max(0.,1.-abs(dot(normal,incident))),3.);
                lit+=wet*(.061+.33*grazing)*fogColor;
                lit+=wet*lightColor*shade*pow(max(0.,dot(mirror,normalize(lightDir))),125.)*.91;
            } else wet=0.;
        }
        for (int i = 0; i < lampCount; ++i) {
            vec3 lamp=pointLight(lampsEye[i], pos, N, V, base, shine);
            if(wet>0.) {
                vec3 d=lampsEye[i].xyz-pos;
                float a=max(0.,dot(mat3(view)*mirror,normalize(d)));
                lamp+=warm*lampsEye[i].w*wet*4.5*pow(a,86.)/(1.+.035*dot(d,d));
            }
            if(dot(lamp,lamp)>0.) lit+=lamp*visibilityAt(11+i,world);
        }
        if (carPart==0) {
            lit=trafficLighting(world,base,N,lit,mirror,wet);
        } else {
            // Integer U offsets preserve the original repeating textures and identify
            // paint, glass, headlamps, tail lamps and unlit lenses respectively.
            int material=int(floor(.5*fTexCoords.x+.25));
            float fresnel=pow(1.-clamp(dot(N,V),0.,1.),3.);
            vec3 R=transpose(mat3(view))*reflect(-V,N);
            float sky=smoothstep(-.1,.4,R.y);
            vec3 reflection=mix(vec3(.026,.023,.02),vec3(.15,.23,.36),sky);
            reflection=mix(reflection,fogColor*(.38+.62*sky),day+dusk);
            if(carPart>0 && material==2) {
                lit=vec3(.88,.96,1.08)*(.49+1.65*base)*(1.-.56*day);
            } else if(carPart>0 && material==3) {
                float brake=carLights[carPart-1].y;
                lit=vec3(1.,.026,.009)*(.22+base.r*1.04)*(.56+2.7*brake);
            } else if(material==1) {
                // Reflexie stilizata a cerului si a celor cinci lampi.
                lit=.10*lit+reflection*(.14+.38*fresnel);
                for(int l=0;l<lampCount;++l) {
                    vec3 d=lampsEye[l].xyz-pos;
                    float a=clamp(dot(reflect(-V,N),normalize(d)),0.,1.);
                    lit+=lampsEye[l].w*vec3(1.,.6,.24)*pow(a,72.)/(1.+.04*dot(d,d));
                }
            } else if(carPart==-1 || carPart==-3) {
                lit+=base*.08;
            } else if(material==0) {
                lit+=base*.14+reflection*(.055+.31*fresnel);
                lit*=.64+.36*smoothstep(.15,.94,fPosition.y);
            } else {
                lit+=base*.22+reflection*.12;
            }
            if(carPart<=-2) {
                vec3 d=vec3(13.88,3.54,6.26)-world;
                float light=max(0.,dot(N,mat3(view)*normalize(d)));
                lit+=base*vec3(1.,.81,.61)*light*visibilityAt(20,world)*3.2/(1.+.09*dot(d,d));
            }
        }
        if (torchOn) lit+=beam(pos,N,base)*visibilityAt(17,world);
        if(carPart<=0) {
            float shadow=playerShade(world);
            // Preserve the silhouette on overbright lane markings.
            lit=mix(min(lit,vec3(1.)),lit,shadow*shadow)*shadow;
        }
    }
    fColor = vec4(mix(fogColor, lit, visibility), 1.0);
}
