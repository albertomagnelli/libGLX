#include "camera.hpp"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

namespace ms {

glm::vec3 Camera::position() const {
    const float cp = std::cos(pitch);
    return target + distance * glm::vec3(cp * std::sin(yaw), std::sin(pitch), cp * std::cos(yaw));
}

glm::mat4 Camera::view() const {
    return glm::lookAt(position(), target, glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 Camera::projection(float aspect) const {
    return glm::perspective(glm::radians(45.0f), aspect, 0.1f, 200.0f);
}

glm::mat4 Camera::viewProjection(float aspect) const {
    return projection(aspect) * view();
}

std::array<glm::vec4, 6> extractFrustumPlanes(const glm::mat4& vp) {
    // Gribb/Hartmann: rows of the matrix, then normalised.
    const glm::vec4 row0{vp[0][0], vp[1][0], vp[2][0], vp[3][0]};
    const glm::vec4 row1{vp[0][1], vp[1][1], vp[2][1], vp[3][1]};
    const glm::vec4 row2{vp[0][2], vp[1][2], vp[2][2], vp[3][2]};
    const glm::vec4 row3{vp[0][3], vp[1][3], vp[2][3], vp[3][3]};

    std::array<glm::vec4, 6> planes{
            row3 + row0,   // left
            row3 - row0,   // right
            row3 + row1,   // bottom
            row3 - row1,   // top
            row3 + row2,   // near
            row3 - row2};  // far

    for (glm::vec4& p : planes) {
        const float len = glm::length(glm::vec3(p));
        if (len > 1e-8f) {
            p /= len;
        }
    }
    return planes;
}

}  // namespace ms
