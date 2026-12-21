#version 460 core
#extension GL_EXT_mesh_shader : require

// ---------------------------------------------------------------------------
// Mesh shader - generates the geometry of one blob without any vertex buffer.
//
// Every invocation produces a share of the vertices and a share of the
// triangles. The topology is implicit (a latitude/longitude grid), so the only
// input is the cluster id out of the task payload.
// ---------------------------------------------------------------------------

layout(local_size_x = 32) in;
layout(triangles, max_vertices = 256, max_primitives = 256) out;

#include "common.glsl"
#include "payload.glsl"

taskPayloadSharedEXT Payload payload;

uniform mat4  uViewProj;
uniform float uTime;

// Per-vertex outputs. In a mesh shader these are arrays indexed by the vertex
// id passed to SetMeshOutputsEXT(); the fragment stage sees them as scalars.
layout(location = 0) out vec3 vNormal[];
layout(location = 1) out vec3 vWorld[];
layout(location = 2) out vec3 vColor[];

void main() {
    // The payload arrives from the task workgroup that launched this one.
    const vec3  center = payload.center.xyz;
    const float seed   = payload.seed;
    const vec3  color  = payload.color.rgb;

    SetMeshOutputsEXT(uint(kVertexCount), uint(kTriangleCount));

    // ---- vertices -------------------------------------------------------
    for (int i = int(gl_LocalInvocationID.x); i < kVertexCount; i += int(gl_WorkGroupSize.x)) {
        int stack = i / (kSegments + 1);
        int seg   = i % (kSegments + 1);

        float u = float(stack) / float(kStacks);
        float v = float(seg) / float(kSegments);

        vec3 p = blobPoint(center, seed, uTime, u, v);
        vec3 n = blobNormal(center, seed, uTime, u, v);

        gl_MeshVerticesEXT[i].gl_Position = uViewProj * vec4(p, 1.0);
        vWorld[i]  = p;
        vNormal[i] = n;
        vColor[i]  = color;
    }

    // ---- triangles ------------------------------------------------------
    // Two counter-clockwise (seen from outside) triangles per grid quad.
    for (int t = int(gl_LocalInvocationID.x); t < kTriangleCount; t += int(gl_WorkGroupSize.x)) {
        int quad  = t >> 1;
        int stack = quad / kSegments;
        int seg   = quad % kSegments;

        int a = stack * (kSegments + 1) + seg;
        int b = a + 1;
        int c = a + (kSegments + 1);
        int d = c + 1;

        if ((t & 1) == 0) {
            gl_PrimitiveTriangleIndicesEXT[t] = uvec3(a, b, c);
        } else {
            gl_PrimitiveTriangleIndicesEXT[t] = uvec3(b, d, c);
        }
    }
}
