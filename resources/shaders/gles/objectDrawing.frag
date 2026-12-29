// GLES 3.0 sprite shader: exactly one texture sample and one color modulation.
#version 300 es
precision mediump float;
in vec2 t_texCoord;
in vec4 t_color;
uniform sampler2D u_spriteSheetTexture;
out vec4 FragColor;
void main() { FragColor = texture(u_spriteSheetTexture, t_texCoord) * t_color; }
