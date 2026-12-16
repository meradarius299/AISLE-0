#version 410 core
in vec2 fTexCoords;
in vec3 fNormal;
in vec3 fPosition;
out vec4 fColor;
uniform mat4 view;
uniform sampler2D diffuseTexture;
uniform bool baked;
uniform bool demo;
uniform int sceneId;

// Distanta fata de banda de neon cea mai apropiata, doar pentru magazinul de proba.
vec2 ceilingDistance(vec2 xz) {
    vec2 d = abs(mod(xz + vec2(1.2, 1.22 + 1.725), vec2(2.4, 3.45)) - vec2(1.2, 1.725));
    return max(d - vec2(0.17, 1.24), vec2(0.0));
}

vec3 demoColor(vec3 p, vec3 base, vec3 normal) {
    vec2 d = ceilingDistance(p.xz);
    float local = exp(-1.6 * dot(d,d));
    float height = smoothstep(0.0,2.1,p.y);
    float light = 0.19 + 0.29 * local + 0.22 * height;
    light *= 0.76 + 0.24 * abs(normal.y);
    vec3 tint = mix(vec3(0.67,0.83,0.95),vec3(1.0,1.0,0.81),local);
    vec3 color = base * light * tint;

    // Benzi fluorescente si panou de iesire.
    if (p.y > 3.49 && p.y < 3.56 && base.g > 0.68) color = base * 2.4;
    if (abs(p.x) < 0.65 && p.y > 2.45 && p.y < 2.78 && p.z < -9.43)
        color = base * 1.55;

    if (p.y < 0.012) {
        // Umbra de contact estimata in dreptul rafturilor fixe.
        float side = min(abs(abs(p.x) - 2.01), abs(abs(p.x) - 5.47));
        vec2 delta = max(vec2(side-0.60, abs(p.z+5.23)-2.89), vec2(0.0));
        float ao = 1.0 - 0.91 * exp(-4.3*length(delta));
        color *= ao;
        // Reflexie aproximativa a neoanelor pe gresie.
        vec3 eye = -(transpose(mat3(view)) * view[3].xyz);
        vec3 r = reflect(normalize(p-eye), vec3(0,1,0));
        if (r.y > 0.02) {
            vec2 hit = p.xz + r.xz * (3.53/r.y);
            vec2 gap = ceilingDistance(hit);
            float weight = exp(-5.4*dot(gap,gap));
            color += vec3(0.11,0.135,0.105) * ao * weight;
        }
    }
    return color;
}

// Iluminare pentru aleea separata din Street. Coordonate locale, in metri.
vec3 alleyLight(vec3 p, vec3 base, vec3 n, float distanceToEye) {
    vec3 surface = max(base, vec3(0.018, 0.021, 0.028));
    // Planul aflat sub trotuarele cu transparente este foarte deschis.
    if (p.y < -1.02) surface *= 0.15;
    vec3 light = vec3(0.087, 0.125, 0.22) * (0.8 + 0.2 * abs(n.y));
    float spec = 0.0;
    for (int i = 0; i < 6; ++i) {
        float side = (i % 2 == 0) ? -1.0 : 1.0;
        vec3 bulb = vec3(1.40 * side, 2.15, 2.2 - 5.3 * float(i));
        vec3 delta = bulb - p;
        float power = 1.0 / (1.0 + dot(delta, delta));
        float angle = max(dot(n, normalize(delta)),0.0);
        light += vec3(1.40, 0.91, 0.47) * power * (0.35 + angle);
        spec += power * power;
    }
    vec3 color = surface * light;
    // Accent pentru reclamele luminoase si o reflexie stilizata pe asfalt.
    float sat = max(base.r, max(base.g,base.b)) - min(base.r,min(base.g,base.b));
    float glowing = smoothstep(0.225,0.52,sat) + smoothstep(0.55,0.93,base.g);
    if (p.y > 1.0 && p.y < 4.7) color += base * glowing * 1.22;
    if (p.y < 0.09 && p.y > -0.02) {
        color += vec3(0.31,0.19,0.064) * spec;
        float band = abs(p.x + 0.97);
        color += vec3(.064,.014,.006) * exp(-band * 6.0 - 0.075 * p.z * p.z);
    }
    float visibility = exp(-0.0021 * distanceToEye * distanceToEye);
    return mix(vec3(0.035,0.055,0.09), color, visibility);
}

// Lumina orientata cu privirea pentru cele doua decoruri intunecate.
vec3 inspectionLight(vec3 eyePos, vec3 base, vec3 n, bool tunnel) {
    float d = max(length(eyePos), 0.001);
    vec3 dir = eyePos/d;
    float cone = smoothstep(0.83,0.988,-dir.z);
    float diffuse = abs(dot(mat3(view) * n, dir));
    vec3 ambient = tunnel ? vec3(0.043,0.077,0.094) : vec3(0.19,0.23,0.31);
    vec3 light = vec3(1.0,0.94,0.76) * (0.14 + 1.85*cone) * (0.25 + 0.75*diffuse)
                 / (1.0 + 0.045*d*d);
    return mix(vec3(0.015,0.024,0.034), base*(ambient+light), exp(-0.002*d*d));
}

void main() {
    vec4 texel = texture(diffuseTexture, fTexCoords);
    if (sceneId == 0 && !gl_FrontFacing) discard;
    if ((sceneId == 0 && texel.a < 0.09) || (sceneId == 5 && texel.a < 0.45)) discard;
    vec3 base = texel.rgb;
    vec3 n = normalize(fNormal);
    vec3 l = normalize(vec3(0.35, 1.0, 0.25));
    // Pentru texturi cu lumina deja calculata, pastram culoarea originala.
    float brightness = baked ? 1.0 : 0.48 + 0.52 * abs(dot(n, l));
    vec3 color = demo ? demoColor(fPosition, base, n) : base * brightness;
    vec3 eyePos = (view * vec4(fPosition,1.0)).xyz;
    if (sceneId == 0) color = alleyLight(fPosition,base,n,length(eyePos));
    if (sceneId == 3 || sceneId == 5) color = inspectionLight(eyePos,base,n,sceneId == 3);
    fColor = vec4(color, 1.0);
}
