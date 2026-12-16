#version 410 core
#include "shadows.glsl"
#include "sceneView.glsl"
uniform mat4 view;
in vec3 world;
in float blade;
in float variation;
uniform vec3 eye,fogColor;
uniform float fogDensity;
uniform vec4 climate;
out vec4 color;
void main() {
    if(sceneView!=0) {
        // Procedural blades have no stored vertex normals.
        color=inspectSurface((view*vec4(world,1.)).xyz,vec3(0.));
        return;
    }
    vec3 green=mix(vec3(.042,.091,.028),vec3(.218,.302,.072),variation);
    vec3 light=vec3(.118,.17,.22)+climate.w*.7;
    if(climate.x+climate.y>0.) {
        light+=climate.x*vec3(.92,.89,.76)*(.29+.71*visibilityAt(21,world));
        light+=climate.y*vec3(.66,.34,.15)*(.48+.52*visibilityAt(21,world));
    }
    float f=distance(eye,world)*fogDensity;
    vec3 lit=green*light*(.32+.81*blade)*playerShade(world);
    color=vec4(mix(fogColor,lit,exp(-f*f)),1.);
}
