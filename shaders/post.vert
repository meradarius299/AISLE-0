#version 410 core
out vec2 uv;
void main() {
    // A single oversized triangle covers the viewport without a diagonal seam.
    uv=vec2((gl_VertexID<<1)&2,gl_VertexID&2);
    gl_Position=vec4(uv*2.-1.,0.,1.);
}
