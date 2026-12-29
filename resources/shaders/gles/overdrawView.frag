// GLES 3.0 compatible overdraw visualization shader.
// Branchless piecewise ramp avoids fragment-dependent control flow on mobile GPUs.
#version 300 es

precision mediump float;

in vec2 t_texCoord;

uniform sampler2D u_texture;

out vec4 FragColor;

vec3 getColorForValue(float value) {
    float v = max(value, 0.0);
    vec3 blueToGreen = mix(vec3(0.0, 0.0, 1.0), vec3(0.0, 1.0, 0.0), clamp(v / 3.0, 0.0, 1.0));
    vec3 greenToYellow = mix(vec3(0.0, 1.0, 0.0), vec3(1.0, 1.0, 0.0), clamp((v - 3.0) / 4.0, 0.0, 1.0));
    vec3 yellowToOrange = mix(vec3(1.0, 1.0, 0.0), vec3(1.0, 0.5, 0.0), clamp((v - 7.0) / 5.0, 0.0, 1.0));
    vec3 orangeToRed = mix(vec3(1.0, 0.5, 0.0), vec3(1.0, 0.0, 0.0), clamp((v - 12.0) / 5.0, 0.0, 1.0));

    // Neighboring ramps meet at identical endpoint colors, so selecting either
    // side at 3, 7, or 12 preserves the original piecewise color result.
    vec3 lower = mix(blueToGreen, greenToYellow, step(3.0, v));
    vec3 upper = mix(yellowToOrange, orangeToRed, step(12.0, v));
    return mix(lower, upper, step(7.0, v));
}

void main() {
    float overdraw = texture(u_texture, t_texCoord).r * 255.0;
    FragColor = vec4(getColorForValue(overdraw), 0.6);
}
