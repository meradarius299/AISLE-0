#version 410 core

uniform vec4 lampsEye[5];
uniform mat4 projection;
uniform float fogDensity;
out vec2 uv;
out float brightness;

// Two counterclockwise triangles face the camera.
const vec2 corners[6] = vec2[6](
    vec2(-1,-1), vec2(1,-1), vec2(1,1),
    vec2(-1,-1), vec2(1,1), vec2(-1,1)
);

void main() {
    vec4 lamp = lampsEye[gl_InstanceID];
    vec3 center = lamp.xyz;
    float d = length(center);
    uv = corners[gl_VertexID];
    float mist = clamp(fogDensity / 0.036, 0.0, 1.0);
    float radius = mix(0.90, 2.45, mist);
    float depth = d * fogDensity;
    brightness = lamp.w * mix(0.28, 1.0, mist) * exp(-depth * depth);
    brightness *= smoothstep(0.15, 1.8, -center.z);

    // Offset the glow slightly toward the camera to avoid overlap with the bulb.
    center -= 0.18 * center / max(d, 0.001);
    center.xy += radius * uv;
    gl_Position = projection * vec4(center, 1.0);
}
