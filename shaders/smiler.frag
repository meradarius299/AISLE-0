#version 410 core
uniform bool veil;
uniform float energy,opacity,clockSec;
uniform sampler2D diffuseTexture;
in vec2 st;
in vec3 n;
flat in int surface;
out vec4 color;

void main() {
    vec3 seed=fract(vec3(gl_FragCoord.xy,floor(clockSec*36.))*.1031);
    seed+=dot(seed,seed.yzx+33.33);
    float grain=fract((seed.x+seed.y)*seed.z);
    if(veil) {
        float edge=smoothstep(.04,1.58,dot(st,st));
        float shade=mix(energy*(.76+.22*edge),1.,opacity);
        color=vec4(vec3(.0026,.0012,.0014)*grain,shade);
        return;
    }
    vec3 N=normalize(n);
    float glint=pow(max(0.,dot(N,normalize(vec3(-.32,.37,1.)))),21.);
    vec3 radiance;
    float mask=1.;
    if(surface>=2) {
        float t=st.x/.85;
        vec3 enamel=mix(vec3(.59,.53,.42),vec3(.70,.80,.95),t);
        radiance=enamel*st.y*(.054+.69*max(0.,N.z))+.51*glint;
        radiance*=smoothstep(0.,.42,t);
        radiance+=vec3(.14,.011,.004)*(1.-smoothstep(.0,.66,t))*max(0.,N.z);
        mask=smoothstep(.35,.68,energy);
    } else {
        vec2 uv=st/.87890625;
        float r=length((uv-vec2(.5,.50))*vec2(2.07,1.95));
        mask=1.-smoothstep(.51,1.,r);
        vec3 tex=texture(diffuseTexture,st+vec2(0.,.12109375)).rgb;
        float luma=dot(tex,vec3(.28,.50,.22));
        mask=max(mask,smoothstep(.03,.25,luma));
        mask*=smoothstep(.0,.06,min(min(uv.x,1.-uv.x),min(uv.y,1.-uv.y)));
        // Keep the colored fringes from the supplied model around the white eyes.
        radiance=mix(vec3(luma)*vec3(.88,.96,1.08),tex,.42);
        float x=2.*uv.x-1.;
        float grin=.763-.436*pow(abs(x),2.1)-.062*x;
        float mouth=1.-smoothstep(.131,.178,abs(1.-uv.y-grin));
        if(surface==1) mouth=1.;
        radiance*=1.-mouth*smoothstep(.35,.68,energy);
        radiance+=glint*vec3(.004,.006,.009);
    }
    if(mask<.01) discard;
    color=vec4(radiance*energy*(.89+.21*grain),mask*opacity);
}
