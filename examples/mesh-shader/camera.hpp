#pragma once

#include <glm/glm.hpp>

#include <array>

namespace ms {

// Simple orbit camera: the eye sits on a sphere around `target`.
struct Camera {
    float yaw      = 0.65f;    // radians, around +Y
    float pitch    = 0.50f;    // radians, 0 = level, positive = above
    float distance = 13.0f;
    glm::vec3 target{0.0f, -0.60f, 0.0f};  // aim a bit below the field centre

    [[nodiscard]] glm::vec3 position() const;
    [[nodiscard]] glm::mat4 view() const;
    [[nodiscard]] glm::mat4 projection(float aspect) const;
    [[nodiscard]] glm::mat4 viewProjection(float aspect) const;
};

// Six world-space planes (n.xyz, d) extracted from a view-projection matrix:
// a point is inside when dot(n, p) + d >= 0. Used by the task shader and by
// the CPU reference path so both cull exactly the same clusters.
std::array<glm::vec4, 6> extractFrustumPlanes(const glm::mat4& viewProjection);

}  // namespace ms
