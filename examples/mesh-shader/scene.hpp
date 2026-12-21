#pragma once

// Scene layout constants. These mirror the constants in
// assets/shaders/common.glsl - both must be changed together.

namespace scene {

inline constexpr int   kClusterCountX = 32;
inline constexpr int   kClusterCountZ = 32;
inline constexpr int   kClusterCount  = kClusterCountX * kClusterCountZ;

inline constexpr int   kStacks        = 10;   // latitude steps per blob
inline constexpr int   kSegments      = 12;   // longitude steps per blob
inline constexpr int   kVertexCount   = (kStacks + 1) * (kSegments + 1);   // 143
inline constexpr int   kTriangleCount = kStacks * kSegments * 2;           // 240
inline constexpr float kSpacing       = 2.4f;
inline constexpr float kBaseRadius    = 0.85f;

// One task workgroup per cluster: the task shader culls, the mesh shader builds.
inline constexpr int   kTaskGroupSize  = 1;
inline constexpr int   kTaskGroupCount = kClusterCount / kTaskGroupSize;

}  // namespace scene
