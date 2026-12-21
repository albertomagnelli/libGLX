#version 450 core

// ---------------------------------------------------------------------------
// Classic reference path: the same blob geometry built from a static vertex
// buffer and instanced per cluster. Culling happens on the CPU, exactly like a
// pre-mesh-shader renderer. Both paths must produce the same image.
// ---------------------------------------------------------------------------

#include "common.glsl"

layout(location = 0) in vec2  aParam;      // (u, v) of the grid vertex
layout(location = 1) in uint  aCluster;    // per-instance cluster id

uniform mat4  uViewProj;
uniform float uTime;

layout(location = 0) out vec3 vNormal;
layout(location = 1) out vec3 vWorld;
layout(location = 2) out vec3 vColor;

void main() {
    vec3 center = clusterCenter(aCluster);
    float seed  = hash01(aCluster * 31u + 17u);

    vec3 p = blobPoint(center, seed, uTime, aParam.x, aParam.y);
    vec3 n = blobNormal(center, seed, uTime, aParam.x, aParam.y);

    vWorld  = p;
    vNormal = n;
    vColor  = clusterColor(aCluster);

    gl_Position = uViewProj * vec4(p, 1.0);
}
