// GLES 3.0 overdraw visualization shader.
// Replaces chained color-ramp mix operations with direct channel equations.
// The mapping remains piecewise-identical over the original 0..255 input range.
#version 300 es
precision mediump float;

in vec2 t_texCoord;
uniform sampler2D u_texture;
out vec4 FragColor;

void main() {
    float value = max(texture(u_texture, t_texCoord).r * 255.0, 0.0);

    // Blue -> green: 0..3; green -> yellow: 3..7.
    // Yellow -> orange -> red: 7..17. Each channel is a clamped linear ramp.
    float blue = 1.0 - clamp(value / 3.0, 0.0, 1.0);
    float red = clamp((value - 3.0) * 0.25, 0.0, 1.0);
    float greenRise = clamp(value / 3.0, 0.0, 1.0);
    float greenFall = clamp(1.7 - value * 0.1, 0.0, 1.0);
    float green = min(greenRise, greenFall);

    FragColor = vec4(red, green, blue, 0.6);
}
