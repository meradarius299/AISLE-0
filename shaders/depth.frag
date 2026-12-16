#version 410 core
in vec3 world;
in vec2 st;
uniform int material;
uniform sampler2D diffuseTexture;
void main() {
    // Match the opening cut in the old stockroom wall in station.frag.
    if(material==1 && world.z>8.31 && world.z<8.90 &&
       abs(world.x-20.31)<1.02 && world.y<2.77) discard;
    if(material==2 && st.x>=0. && texture(diffuseTexture,st).a<.32) discard;
}
