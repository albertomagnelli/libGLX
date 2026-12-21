#version 450 core

// Fragment stage shared by the mesh-shader path and the classic instancing
// path - the two images then differ only in how the geometry was produced.

layout(location = 0) in vec3 vNormal;
layout(location = 1) in vec3 vWorld;
layout(location = 2) in vec3 vColor;

out vec4 fragColor;

uniform vec3  uCameraPos;
uniform vec3  uLightDir;        // direction towards the key light
uniform vec3  uFogColor;
uniform float uFogDensity;

void main() {
    vec3 n = normalize(vNormal);
    vec3 v = normalize(uCameraPos - vWorld);
    if (!gl_FrontFacing) {
        n = -n;
    }

    float ndl  = max(dot(n, uLightDir), 0.0);
    float fill = max(dot(n, normalize(vec3(-0.45, 0.30, -0.85))), 0.0) * 0.30;

    vec3  h    = normalize(uLightDir + v);
    float spec = pow(max(dot(n, h), 0.0), 56.0) * 0.40;
    float rim  = pow(1.0 - max(dot(n, v), 0.0), 3.0) * 0.55;

    vec3 sky    = vec3(0.10, 0.13, 0.20);
    vec3 ground = vec3(0.04, 0.045, 0.06);
    vec3 ambient = mix(ground, sky, n.y * 0.5 + 0.5);

    vec3 color = vColor * (ambient + ndl * vec3(1.00, 0.94, 0.86) + fill);
    color += spec + rim * vec3(0.35, 0.55, 0.95);

    color = color / (color + 1.0);                       // tonemap
    color = pow(color, vec3(1.0 / 2.2));                 // gamma

    float dist = length(uCameraPos - vWorld);
    float fog  = 1.0 - exp(-uFogDensity * max(dist - 6.0, 0.0));
    color = mix(color, uFogColor, clamp(fog, 0.0, 0.85));

    fragColor = vec4(color, 1.0);
}
