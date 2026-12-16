#version 410 core

in vec2 uv;
in float brightness;
out vec4 fColor;

void main() {
    float r2 = dot(uv, uv);
    float core = exp(-85.0 * r2);
    float haze = exp(-7.0 * r2);
    vec3 glow = vec3(1.0, 0.55, 0.20) * (0.50 * core + 0.17 * haze);
    fColor = vec4(glow * brightness, 0.0);
}
