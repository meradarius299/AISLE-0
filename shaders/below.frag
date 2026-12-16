#version 410 core
#include "shadows.glsl"
#include "sceneView.glsl"
in vec3 fPosition;
in vec3 fWorld;
in vec3 fNormal;
in vec2 fTexCoords;
out vec4 fColor;
uniform mat4 view,model;
uniform vec3 phoneMount,treeBase;
uniform int part;
uniform int extraFloor;
uniform vec4 servicePads[10];
uniform vec4 footRipples[3];
const int EXTRA=21,LANDING=22;
const int PHONE=5, PHONE_LAMP=6, PHONE_GLASS=7;
const int TREE=8, BALLOON=9, PILLS=10;
const int BRICK=11, ARCADE=12, LAMP=13, OAK=14, IRON=15, BLACK=16, SPINE=17;
uniform float clockSec,drop;
uniform vec4 circuit=vec4(0.,0.,0.,1.);
uniform bool powered,torchOn,phoneFlash;
uniform sampler2D diffuseTexture;
// Only these ceiling panels in tubes.obj still have emergency power.
float distance2(vec2 a,vec2 b) { vec2 d=a-b; return dot(d,d); }
float emergencyLight(vec2 p) {
    float d=min(distance2(p,vec2(18.92,4.65)),distance2(p,vec2(29.18,4.65)));
    d=min(d,distance2(p,vec2(22.34,.09)));
    d=min(d,distance2(p,vec2(12.09,-4.47)));
    d=min(d,distance2(p,vec2(25.76,-4.47)));
    d=min(d,distance2(p,vec2(15.51,-10.17)));
    d=min(d,distance2(p,vec2(29.18,-10.17)));
    if(part==3) return 1.-step(1.,d);
    return 1.-smoothstep(.85,3.8,sqrt(d));
}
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
vec3 poolWater(vec3 p,vec3 eye) {
    float t=clockSec;
    vec2 q=p.xz;
    vec2 slope=vec2(.036,.024)*cos(dot(q,vec2(3.9,2.6))+t*1.35)
              +vec2(-.024,.039)*cos(dot(q,vec2(-5.4,8.7))-t*1.81)
              +vec2(.017,-.008)*sin(dot(q,vec2(16.1,-7.7))+t*2.7+sin(q.y*3.));
    for(int i=0;i<3;i++) {
        vec4 wave=footRipples[i];
        if(wave.w<=0. || wave.z>1.8) continue;
        vec2 delta=q-wave.xy;
        float r=length(delta);
        float d=r-.09-1.42*wave.z;
        float ring=exp(-d*d*11.-wave.z*1.6)*wave.w;
        slope+=.22*ring*cos(28.*d)*delta/max(.01,r);
    }
    vec3 n=normalize(vec3(-slope.x,1.,-slope.y));
    vec3 v=normalize(transpose(mat3(view))*(-eye));
    vec3 r=reflect(-v,n);
    float fresnel=pow(1.-clamp(dot(n,v),0.,1.),4.);
    vec3 body=vec3(.105,.005,.009)*(.85+.15*sin(dot(q,vec2(2.4,1.8))+t));
    vec3 reflected=vec3(.19,.084,.063)*(.65+.35*cos(r.x*17.+r.y*8.));
    // Break the reflected ceiling strips up along the moving wave normals.
    vec2 ceiling=q+r.xz*5.1/max(r.y,.08);
    vec2 cell=abs(fract((ceiling-vec2(1.7,.45))/vec2(7.,5.8))-.5);
    float strip=(1.-smoothstep(.012,.065,cell.x))*(1.-smoothstep(.16,.27,cell.y));
    reflected+=vec3(.91,.67,.46)*strip*smoothstep(.04,.32,r.y);
    vec3 col=body*(1.-.72*fresnel)+reflected*(.15+.72*fresnel);
    if(torchOn) {
        float cone=smoothstep(.84,.966,normalize(-eye).z);
        float spec=pow(max(dot(r,v),0.),46.);
        col+=cone*visibilityAt(17,p)*(vec3(.37,.022,.028)*max(.12,dot(n,v))+
             vec3(.91,.75,.6)*spec)/(1.+.045*dot(eye,eye));
    }
    return col*playerShade(p);
}
float floorDigit(vec2 q,int digit) {
    const int bits[11]=int[11](63,6,91,79,102,109,125,7,127,111,124);
    int mask=bits[digit];
    float d=1.;
    for(int k=0;k<7;k++) {
        if((mask & (1<<k))==0) continue;
        bool horizontal=k==0 || k==3 || k==6;
        vec2 center=horizontal?vec2(0.,k==0?.33:k==3?-.33:0.):
                              vec2(k<3?.18:-.18,k==1 || k==5?.165:-.165);
        vec2 size=horizontal?vec2(.15,.021):vec2(.021,.132);
        vec2 b=abs(q-center)-size;
        d=min(d,max(b.x,b.y));
    }
    return 1.-smoothstep(.0,.018,d);
}
void main() {
    vec3 p=fWorld;
    vec3 eye=(view*vec4(p,1.)).xyz;
    if(sceneView!=0) {
        if(part==TREE && fTexCoords.x>-.5 && texture(diffuseTexture,fTexCoords).a<.32) discard;
        fColor=inspectSurface(eye,mat3(view)*mat3(model)*fNormal);
        if(part==PHONE_GLASS && sceneView!=WIRE && sceneView!=POINTS) fColor.a=.25;
        return;
    }
    vec3 n=normalize(mat3(view)*mat3(model)*fNormal);
    if(!gl_FrontFacing) n=-n;
    vec2 uv=fTexCoords;
    // Mirror unlit strips of the concrete atlas across the old window beams.
    // This preserves the grain without pre-painted sunlight under the boards.
    if(part==BRICK && p.y<.191) {
        uv.y=.151+abs(uv.y-.151);
        float side=.49-.265*smoothstep(.382,.448,uv.x);
        uv.y=side-abs(uv.y-side);
    }
    // Keep the original display on G through B6, then extend it with LED digits.
    int floorNumber=clamp(int(round(drop/3.)),0,10);
    if(part==1 && floorNumber>6) {
        vec2 q=vec2(20.72-p.x,p.y-1.129)/.278;
        float ink=floorDigit(q+vec2(floorNumber==10?.57:.32,0.),10);
        if(floorNumber==10) ink+=floorDigit(q,1);
        ink+=floorDigit(q-vec2(floorNumber==10?.57:.32,0.),floorNumber%10);
        fColor=vec4(vec3(.006,.014,.017)+ink*vec3(.21,1.42,1.08),1.);
        return;
    }
    if(part==1) uv.y-=288./2048.*min(6.,round(drop/3.));
    // Keep cutouts and transparent glass intact with material textures disabled.
    vec4 texel=vec4(.45,.45,.45,1.);
    if(!texturesOff) texel=texture(diffuseTexture,uv);
    else if(part==TREE || part==PHONE_GLASS) texel.a=texture(diffuseTexture,uv).a;
    vec3 base=texel.rgb;
    if(part==EXTRA || part==LANDING) {
        const vec3 tint[11]=vec3[11](vec3(1.),vec3(.89,.79,.64),vec3(.99,.68,.38),
            vec3(.64,.94,.87),vec3(.81,.85,1.),vec3(1.),vec3(1.),vec3(1.,.72,.47),
            vec3(.56,.81,.62),vec3(1.,.42,.37),vec3(.68,.81,1.));
        if(part==LANDING) {
            if(uv.x>1.5) {fColor=vec4(.13,2.1,1.18,1.);return;}
            vec2 wall=vec2(p.x+p.z,p.y);
            vec2 seam=abs(fract(wall*vec2(.87,.41))-.5);
            base=vec3(.14,.16,.17)*(.64+.36*step(max(seam.x,seam.y),.494));
            if(abs(p.x-20.31)<.78 || p.y<.35) base=vec3(.052,.073,.087);
        }
        float overhead=.5+.5*dot(n,mat3(view)*normalize(vec3(.43,.88,.29)));
        float bands=.5+.5*cos(1.17*p.x)*cos(.94*p.z);
        vec3 col=base*tint[extraFloor]*(.19+.44*overhead+.14*bands);
        if(extraFloor==4 && part==EXTRA) col=base*1.6;
        // The added bulkheads, steps and thresholds use steel panels.
        bool pool=extraFloor==9 && part==EXTRA && uv.x< -1999.;
        if(part==EXTRA && uv.x< -999. && !pool) {
            vec3 normal=abs(normalize(fNormal));
            vec2 tile=normal.y>.7?p.xz:vec2(normal.x>.7?p.z:p.x,p.y);
            tile*=vec2(.8,1.42);
            vec2 edge=abs(fract(tile)-.5);
            float seam=smoothstep(.479,.497,max(edge.x,edge.y));
            float bolt=1.-smoothstep(.007,.018,length(edge-vec2(.45,.43)));
            float grain=fract(sin(dot(floor(tile*112.),vec2(12.991,78.233)))*43758.54);
            base=mix(vec3(.20,.225,.23),vec3(.30,.27,.215),float(extraFloor==8));
            base*=.88+.12*grain-.58*seam+.32*bolt;
            col=base*tint[extraFloor]*(.19+.44*overhead+.14*bands);
        }
        if(extraFloor==8 && part==EXTRA) {
            for(int i=0;i<10;i++) {
                vec4 pad=servicePads[i];
                if(abs(pad.w)!=float(extraFloor)) continue;
                float height=abs(p.y-pad.z);
                vec2 q=p.xz-pad.xy;
                float r=length(q);
                if(height>1.6 || r>2.2) continue;
                vec3 glow=pad.w>0.?vec3(1.,.51,.07):vec3(.09,1.,.79);
                col+=glow*.52/(1.+3.*(r*r+height*height));
                if(height<.08 && r<.49) {
                    float ring=1.-smoothstep(.017,.029,abs(r-.425));
                    float chevron=abs((pad.w>0.?q.y:-q.y)+abs(q.x)-.12);
                    float mark=(1.-smoothstep(.028,.04,chevron))*step(abs(q.x),.23);
                    col+=glow*max(ring,mark)*(2.2+.4*sin(3.*clockSec));
                }
            }
        }
        if(extraFloor==7 && part==EXTRA) {
            // Warm pools on the library stairs, upper stacks and east study.
            vec3 warm=vec3(1.,.72,.41);
            if(p.x<12.2 && p.y>4.5 && p.z>-13.) {
                vec3 d=vec3(-1.49,10.6,.89)-p;
                col+=warm*base*(.19+1.65/(1.+.063*dot(d,d)));
            } else if(p.x>55. && p.z<-33. && p.z>-38.) {
                vec3 d=vec3(58.25,3.54,-35.52)-p;
                col+=warm*base*(.27+1.38/(1.+.24*dot(d,d)));
            }
        }
        for(int i=0;i<3;i++) {
            vec3 d=shadowLight[i]-p;
            float diffuse=max(0.,dot(n,mat3(view)*normalize(d)));
            vec3 light=i==0?vec3(.32,1.,.79):tint[extraFloor];
            col+=light*base*(.16+1.6*diffuse)*(.15+.85*visibilityAt(i,p))/(1.+.22*dot(d,d));
        }
        col*=playerShade(p);
        if(torchOn) col+=beam(eye,n,base)*visibilityAt(17,p);
        if(pool) col=poolWater(p,eye);
        float visibility=exp(-.0019*dot(eye,eye));
        fColor=vec4(mix(vec3(.013,.015,.022)*tint[extraFloor],col,visibility),1.);
        return;
    }
    if(part>=SPINE) {
        float porcelain=float(uv.x>.5 && uv.x<1.5);
        float rim=pow(max(0.,1.-abs(dot(n,normalize(eye)))),2.);
        float key=max(0.,dot(n,normalize(mat3(view)*vec3(.57,1.,.43))));
        float marks=.79+.045*sin(113.*fPosition.y+8.*sin(91.*fPosition.x+53.*fPosition.z));
        vec3 skin=mix(vec3(.019,.013,.016),vec3(.59,.53,.42),porcelain)*marks;
        vec3 lit=skin*(.26+.54*key)+vec3(.09,.074,.054)*rim;
        lit+=skin*pow(max(0.,dot(n,normalize(vec3(.4,.55,1)))),18.)*.32;
        if(torchOn) lit+=beam(eye,n,skin)*.69;
        fColor=vec4(lit*exp(-.0038*dot(eye,eye)),1.);
        return;
    }
    if(part>=BRICK) {
        if(part==LAMP) { fColor=vec4(1.,.91,.68,1.);return; }
        if(part==OAK) {
            float along=p.x+p.z;
            float grain=33.*uv.y+.9*sin(4.*along+uv.y)+.65*sin(17.*uv.y+uv.x);
            float stain=.71+.19*sin(3.*along+uv.y)+.1*sin(17.*along+3.*uv.y);
            base=vec3(.185,.090,.042)*stain*(.86+.15*sin(grain)+.11*sin(grain*3.86)+.05*sin(grain*11.));
        }
        if(part==IRON) base=vec3(.11,.104,.089);
        if(part==BLACK) base=vec3(.002);
        // The gramophone atlas has a printed record. Give the empty platter a ribbed mat.
        if(part==BRICK && abs(p.y-1.35611)<.0005) {
            float radius=length(p.xz-vec2(22.95487,-1.17227));
            if(radius<.144) {
                base=vec3(.065,.059,.053)*(.92+.26*cos(radius*410.));
                if(radius<.006 || radius>.138) base=vec3(.39,.25,.105);
            }
        }
        vec3 col=base*vec3(.12,.115,.119);
        for(int i=0;i<3;i++) {
            vec3 delta=shadowLight[i]-p;
            float diffuse=max(0.,dot(n,mat3(view)*normalize(delta)));
            vec3 tint=i==0?vec3(.48,.74,.96):vec3(1.,.71,.41);
            col+=base*tint*(.16+1.47*diffuse)*(.19+.81*visibilityAt(i,p))/(1.+.118*dot(delta,delta));
        }
        if(torchOn) col+=beam(eye,n,base)*visibilityAt(17,p);
        col*=playerShade(p);
        if(part==ARCADE) col+=base*.66;
        if(part==BRICK && p.y<.202) {
            vec2 d=p.xz-vec2(16.12,-1.47);
            col+=vec3(.008,.075,.09)*exp(-1.48*dot(d,d));
        }
        fColor=vec4(col,1.);
        return;
    }
    // The branch cards use the original alpha texture. Solid decorations
    // use negative U indices for wood, tinsel, ornaments, bulbs and the star.
    int finish=part==TREE?max(0,int(round(-uv.x))):0;
    if(part==TREE) {
        const vec3 paint[10]=vec3[10](vec3(0.),vec3(.18,.065,.016),vec3(.94,.49,.09),
            vec3(.64,.013,.008),vec3(.77,.74,.58),vec3(.012,.29,.19),
            vec3(1.,.51,.10),vec3(1.,.035,.004),vec3(.14,.66,.42),vec3(1.,.52,.092));
        if(finish==0) {
            if(texel.a<.32) discard;
            base=texel.rgb*vec3(1.05,1.35,1.05);
        } else base=paint[finish];
    }
    float alpha=1.;
    float dist=length(eye);
    vec3 col=base;
    if(part==1) col*=1.6;
    if(part==0) col*=(.56+.38*max(0.,fNormal.y))*(.45+.55*visibilityAt(16,p));
    if(part>=2) {
        // Attenuate the baked lighting between the remaining live fixtures.
        float supply=circuit.w;
        if(circuit.z>0.) {
            float radius=part==3?1.5:3.75;
            supply*=1.-circuit.z*(1.-smoothstep(.9,radius,length(p.xz-circuit.xy)));
        }
        float emergency=powered?0.:emergencyLight(p.xz);
        float light=(powered?.80:.045+.14*emergency)*supply;
        col=base*light*vec3(1.13,1.08,.94)+vec3(.0016,.0012,.0007);
        if(part==3) col=vec3(1.52,1.33,.68)*(powered?.80:.007+.32*emergency)*supply;
        vec3 led=powered?vec3(.08,1.,.51):vec3(1.,.036,.01);
        vec3 r=p-vec3(24.31,2.218,-15.959);
        if(part==4) col=led;
        if(part==2) col+=led*.33/(1.+12.*dot(r,r));
        if(part==PHONE) {
            vec3 l=normalize(mat3(view)*vec3(.45,1.,-.25));
            col*=.58+.76*max(dot(n,l),0.);
            col+=.062*light*pow(max(dot(n,normalize(l-normalize(eye))),0.),32.);
        }
        if(part==PHONE_LAMP) col=phoneFlash ? base*2.+vec3(.75,.085,.018) : col*.38;
        if(phoneFlash && (part==PHONE || part==2)) {
            vec3 delta=p-phoneMount-vec3(.14,.36,-.076);
            col+=vec3(.48,.025,.005)/(1.+105.*dot(delta,delta));
        }
        if(part==PHONE_GLASS) {
            float rim=pow(1.-clamp(dot(n,-normalize(eye)),0.,1.),4.);
            alpha=texel.a+.42*rim;
        }
        if(part==TREE || part==BALLOON || part==PILLS) {
            vec3 key=normalize(mat3(view)*vec3(-.6,.86,.54));
            float spec=pow(max(0.,dot(n,normalize(key-normalize(eye)))),32.);
            float rim=pow(1.-clamp(dot(n,-normalize(eye)),0.,1.),3.);
            float fill=part==TREE?.19:.42;
            col=base*vec3(1.,.88,.70)*(.48+.62*max(0.,dot(n,key)))*(fill+light*.69);
            if(part==TREE && finish>=6) {
                col=base*(1.15+.32*sin(2.6*clockSec+uv.y*15.));
            } else if(part!=TREE || finish>=2) {
                col+=vec3(1.,.89,.63)*spec*(part==PILLS?.13:.49);
                col+=base*rim*(part==BALLOON?.95:.23);
            }
        }
    }
    if(part==2 || part==PHONE || (part>=TREE && finish<6)) {
        col*=localShadow(p,powered?8:7);
        // The small desk lamps remain on during the outage.
        if(part==2 || part==PILLS) {
            for(int i=8;i<11;i++) {
                vec3 d=deskLights[i-8]-p;
                float r2=dot(d,d);
                if(r2<6.25 && d.y>0.) {
                    float warmth=visibilityAt(i,p)*(1.-smoothstep(2.,6.25,r2));
                    col+=base*vec3(1.,.69,.29)*warmth*.45/(1.+3.*r2);
                }
            }
        }
    }
    if(part==0 || part==2 || part==PHONE || (part>=TREE && finish<6)) {
        float shadow=playerShade(p);
        col*=shadow;
        if(torchOn && -eye.z>.848*dist) {
            vec3 lit=beam(eye,n,base);
            if(part==PHONE) lit/=1.+2.*lit;
            if(part>=TREE) lit/=1.+lit;
            col+=lit*visibilityAt(17,p)*mix(1.,shadow,.55);
        }
    }
    // Contact shadow behind the wall-mounted case.
    if(part==2 && abs(p.x-phoneMount.x)<.01) {
        vec2 edge=abs(p.zy-phoneMount.zy+vec2(.01,.025))-vec2(.182,.304);
        col*=.52+.48*smoothstep(0.,.09,length(max(edge,0.)));
    }
    if(part==2) {
        vec3 delta=p-treeBase;
        float radius=length(delta.xz);
        col+=vec3(.052,.019,.004)*(1.-smoothstep(.15,2.,radius))*
             (1.-smoothstep(.55,1.6,abs(delta.y-1.1)));
        if(delta.y<.03) col*=.24+.76*smoothstep(.39,1.03,radius);
    }
    if(part>=2) {
        float haze=1.-exp(-(powered?.0010:.0035)*dist*dist);
        vec3 fog=powered?vec3(.06,.046,.017):vec3(.003,.003,.002);
        col=mix(col,fog,(powered?.68:.88)*haze);
        col*=.76+.24*smoothstep(.55,1.,-eye.z/max(.001,dist));
    }
    fColor=vec4(col,alpha);
}
