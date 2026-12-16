#version 410 core
layout(location=0) in vec2 position;
layout(location=1) in vec2 tex;
layout(location=2) in vec4 color;
uniform vec2 size;
out vec2 uv;
out vec4 tint;

void main() {
    // De la coordonate logice cu originea sus-stanga la intervalul [0,1].
    vec2 p = position / size;
    // OpenGL are Y pozitiv in sus. Coltul stanga-sus este (-1, 1).
    gl_Position = vec4(2.0*p.x - 1.0, 1.0 - 2.0*p.y, 0.0, 1.0);
    uv = tex;
    tint = color;
}
