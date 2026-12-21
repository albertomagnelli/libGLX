// Shared scene definition for every stage of the demo.
//
// This file is pulled into the shaders by the C++ loader's #include expansion
// (GLSL itself has no include directive). It is the single place where the
// cluster layout and the blob shape are defined, so the task/mesh path and the
// classic instancing path produce literally the same geometry.

const int   kClusterCountX = 32;
const int   kClusterCountZ = 32;
const int   kClusterCount  = kClusterCountX * kClusterCountZ;

const int   kStacks        = 10;   // latitude steps per blob
const int   kSegments      = 12;   // longitude steps per blob
const int   kVertexCount   = (kStacks + 1) * (kSegments + 1);   // 143
const int   kTriangleCount = kStacks * kSegments * 2;           // 240
const float kSpacing       = 2.4;
const float kBaseRadius    = 0.85;

uint hashUint(uint x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float hash01(uint x) {
    return float(hashUint(x) & 0x00ffffffu) / float(0x00ffffffu);
}

// Cluster centre on the XZ plane, grid centred around the origin.
vec3 clusterCenter(uint id) {
    uint cx = id % uint(kClusterCountX);
    uint cz = id / uint(kClusterCountX);
    vec2 p = vec2(float(cx), float(cz))
           - 0.5 * vec2(float(kClusterCountX - 1), float(kClusterCountZ - 1));
    // small vertical offset per cluster so the field is not perfectly flat
    return vec3(p.x * kSpacing, (hash01(id * 13u + 5u) - 0.5) * 0.9, p.y * kSpacing);
}

// Cosine palette (Inigo Quilez) - cheap and always in range.
vec3 palette(float t) {
    vec3 a = vec3(0.50, 0.52, 0.58);
    vec3 b = vec3(0.45, 0.42, 0.40);
    vec3 c = vec3(1.00, 1.00, 1.00);
    vec3 d = vec3(0.00, 0.33, 0.67);
    return a + b * cos(6.28318530718 * (c * t + d));
}

vec3 clusterColor(uint id) {
    return palette(hash01(id * 7u + 3u) * 0.75 + 0.10) * 0.9;
}

// Parametric blob: u = 0..1 from the north to the south pole, v = 0..1 around.
// The radius wobble is animated, so a still frame still shows a shaped surface.
vec3 blobPoint(vec3 center, float seed, float time, float u, float v) {
    float theta = u * 3.14159265359;
    float phi   = v * 6.28318530718;

    vec3 dir = vec3(sin(theta) * cos(phi), cos(theta), sin(theta) * sin(phi));

    // The phi-dependent terms are scaled by sin(theta), so they vanish at the
    // poles - otherwise the two pole rings get different radii and the blob
    // grows a visible pinch/spike on top.
    float wobble = 0.100 * sin(4.0 * theta + seed * 6.2831853)
                 + sin(theta) * (0.060 * sin(3.0 * phi + seed * 9.0 + time * 0.9)
                               + 0.035 * sin(6.0 * phi - time * 1.4 + seed * 4.0));

    return center + dir * (kBaseRadius * (1.0 + wobble));
}

// Normal from the two surface tangents (finite differences).
vec3 blobNormal(vec3 center, float seed, float time, float u, float v) {
    const float e = 0.004;
    vec3 p  = blobPoint(center, seed, time, u, v);
    vec3 pu = blobPoint(center, seed, time, u + e, v);
    vec3 pv = blobPoint(center, seed, time, u, v + e);

    // cross(pv, pu) points outwards for this parametrisation
    vec3 n = cross(pv - p, pu - p);
    float len = length(n);
    if (len < 1e-7) {
        return normalize(p - center + vec3(0.0, 1e-6, 0.0));
    }
    return n / len;
}
