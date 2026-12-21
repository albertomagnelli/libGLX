// Data handed from the task shader to the mesh shader workgroup it launches.
//
// GL_EXT_mesh_shader calls this the "task payload": it lives in workgroup
// shared memory and must be declared with an identical layout in both stages.
// vec4 members are used instead of vec3 so the struct has no padding surprises.

struct Payload {
    uint  cluster;   // which cluster this mesh workgroup builds
    float seed;      // per-cluster random value (wobble + colour)
    vec4  center;    // xyz = world centre
    vec4  color;     // rgb = base colour
};
