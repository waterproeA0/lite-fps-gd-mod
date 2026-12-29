// GLES 3.0 minimal solid-color fragment shader: one uniform, no texture fetch.
#version 300 es
precision mediump float;
uniform vec4 u_color;
out vec4 FragColor;
void main() { FragColor = u_color; }
