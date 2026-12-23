#version 460
// Positions come ready for the screen, from -1 to 1.
layout(location = 0) in vec4 aPosition;
layout(location = 1) in vec2 aTexel;
layout(location = 2) in vec4 aColor;
layout(location = 0) out vec2 vTexel;
layout(location = 1) out vec4 vColor;
void main() {
    gl_Position = aPosition;
    vTexel = aTexel;
    vColor = aColor;
}
