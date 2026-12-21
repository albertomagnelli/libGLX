#version 450 core

in vec2 vNdc;
out vec4 fragColor;

uniform vec3 uLightDir;
uniform vec3 uFogColor;

void main() {
    float h = clamp(vNdc.y * 0.5 + 0.5, 0.0, 1.0);          // 0 bottom, 1 top
    vec3 zenith  = vec3(0.035, 0.060, 0.120);
    vec3 horizon = uFogColor;
    vec3 color = mix(horizon, zenith, pow(h, 0.65));

    // faint glow around the key light direction
    vec3 dir = normalize(vec3(vNdc, 1.0));
    float glow = pow(max(dot(dir, normalize(uLightDir)), 0.0), 8.0);
    color += glow * vec3(0.20, 0.16, 0.10);

    color = pow(color, vec3(1.0 / 2.2));
    fragColor = vec4(color, 1.0);
}
