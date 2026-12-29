// GLES 3.0 compatible vertex shader for object drawing
// Replaces SSBO-based vertex fetching with standard vertex attributes
// Fallback for devices without compute shader support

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
