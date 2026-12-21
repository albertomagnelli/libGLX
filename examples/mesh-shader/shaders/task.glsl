#version 460 core
#extension GL_EXT_mesh_shader : require

// ---------------------------------------------------------------------------
// Task shader - the coarse culling stage.
//
// One workgroup (one invocation, so the payload stays trivially uniform)
// handles one cluster. If the cluster's bounding sphere is outside the view
// frustum, EmitMeshTasksEXT(0, ...) launches no mesh workgroup at all: the
// geometry of that cluster never costs a thread. Otherwise it fills the task
// payload and launches exactly one mesh workgroup.
//
// A production renderer would pack many meshlets into one task workgroup (32
// or 64 invocations, one cluster each) to amortise the launch, keeping a
// compacted cluster list in the payload - but every cluster then needs its own
// mesh workgroup, so the 1:1 shape here is the honest minimal version.
// ---------------------------------------------------------------------------

layout(local_size_x = 1) in;

#include "common.glsl"
#include "payload.glsl"

taskPayloadSharedEXT Payload payload;

uniform vec4 uFrustum[6];      // world-space planes: dot(n, p) + d >= 0 is inside
uniform int  uCullEnable;

// Debug counters (read back by the host to prove that culling happens).
layout(std430, binding = 0) buffer Counters {
    uint uEmitted;
    uint uCulled;
};

void main() {
    const uint cluster = gl_WorkGroupID.x;

    const vec3  center = clusterCenter(cluster);
    const float seed   = hash01(cluster * 31u + 17u);
    const vec3  color  = clusterColor(cluster);

    bool visible = true;
    if (uCullEnable != 0) {
        // Conservative bounding sphere: base radius plus wobble and the
        // vertical offset of clusterCenter().
        const float radius = kBaseRadius * 1.30 + 0.60;
        for (int i = 0; i < 6; ++i) {
            if (dot(uFrustum[i].xyz, center) + uFrustum[i].w < -radius) {
                visible = false;
                break;
            }
        }
    }

    payload.cluster = cluster;
    payload.seed    = seed;
    payload.center  = vec4(center, 0.0);
    payload.color   = vec4(color, 1.0);

    atomicAdd(uEmitted, visible ? 1u : 0u);
    atomicAdd(uCulled,  visible ? 0u : 1u);

    EmitMeshTasksEXT(visible ? 1u : 0u, 1u, 1u);
}
