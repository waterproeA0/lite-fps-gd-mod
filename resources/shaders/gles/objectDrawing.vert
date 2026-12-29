// GLES 3.0 attribute-based fallback. No SSBO or compute-shader requirement.
#version 300 es
precision mediump float;
layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_texCoord;
layout(location = 2) in vec4 a_color;
uniform mat4 u_mvp;
out vec2 t_texCoord;
out vec4 t_color;
void main() {
    gl_Position = u_mvp * vec4(a_position, 0.0, 1.0);
    t_texCoord = a_texCoord;
    t_color = a_color;
}
