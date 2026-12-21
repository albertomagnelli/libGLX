#include "classic_path.hpp"

#include "scene.hpp"

#include <glm/glm.hpp>

#include <cstddef>

namespace ms {

void ClassicPath::init() {
    std::vector<glm::vec2> params;
    params.reserve(scene::kVertexCount);
    for (int stack = 0; stack <= scene::kStacks; ++stack) {
        for (int seg = 0; seg <= scene::kSegments; ++seg) {
            params.emplace_back(static_cast<float>(stack) / static_cast<float>(scene::kStacks),
                                static_cast<float>(seg) / static_cast<float>(scene::kSegments));
        }
    }

    std::vector<uint32_t> indices;
    indices.reserve(static_cast<size_t>(scene::kTriangleCount) * 3u);
    for (int stack = 0; stack < scene::kStacks; ++stack) {
        for (int seg = 0; seg < scene::kSegments; ++seg) {
            const uint32_t a = static_cast<uint32_t>(stack * (scene::kSegments + 1) + seg);
            const uint32_t b = a + 1u;
            const uint32_t c = a + static_cast<uint32_t>(scene::kSegments + 1);
            const uint32_t d = c + 1u;
            indices.insert(indices.end(), {a, b, c});
            indices.insert(indices.end(), {b, d, c});
        }
    }
    indexCount_ = static_cast<GLsizei>(indices.size());

    glCreateVertexArrays(1, &vao_);
    glCreateBuffers(1, &paramVbo_);
    glCreateBuffers(1, &indexBuffer_);
    glCreateBuffers(1, &instanceVbo_);

    glNamedBufferData(paramVbo_, static_cast<GLsizeiptr>(params.size() * sizeof(glm::vec2)),
                      params.data(), GL_STATIC_DRAW);
    glNamedBufferData(indexBuffer_, static_cast<GLsizeiptr>(indices.size() * sizeof(uint32_t)),
                      indices.data(), GL_STATIC_DRAW);
    glNamedBufferData(instanceVbo_, static_cast<GLsizeiptr>(scene::kClusterCount * sizeof(uint32_t)),
                      nullptr, GL_DYNAMIC_DRAW);

    glVertexArrayVertexBuffer(vao_, 0, paramVbo_, 0, sizeof(glm::vec2));
    glEnableVertexArrayAttrib(vao_, 0);
    glVertexArrayAttribFormat(vao_, 0, 2, GL_FLOAT, GL_FALSE, 0);
    glVertexArrayAttribBinding(vao_, 0, 0);

    glVertexArrayVertexBuffer(vao_, 1, instanceVbo_, 0, sizeof(uint32_t));
    glEnableVertexArrayAttrib(vao_, 1);
    glVertexArrayAttribIFormat(vao_, 1, 1, GL_UNSIGNED_INT, 0);  // integer attribute
    glVertexArrayAttribBinding(vao_, 1, 1);
    glVertexArrayBindingDivisor(vao_, 1, 1);

    glVertexArrayElementBuffer(vao_, indexBuffer_);
}

void ClassicPath::destroy() {
    if (instanceVbo_ != 0) glDeleteBuffers(1, &instanceVbo_);
    if (indexBuffer_ != 0) glDeleteBuffers(1, &indexBuffer_);
    if (paramVbo_ != 0) glDeleteBuffers(1, &paramVbo_);
    if (vao_ != 0) glDeleteVertexArrays(1, &vao_);
    instanceVbo_ = indexBuffer_ = paramVbo_ = vao_ = 0;
}

void ClassicPath::draw(const std::vector<uint32_t>& visibleClusters) const {
    if (visibleClusters.empty() || vao_ == 0) {
        return;
    }
    glNamedBufferSubData(instanceVbo_, 0,
                         static_cast<GLsizeiptr>(visibleClusters.size() * sizeof(uint32_t)),
                         visibleClusters.data());
    glBindVertexArray(vao_);
    glDrawElementsInstanced(GL_TRIANGLES, indexCount_, GL_UNSIGNED_INT, nullptr,
                            static_cast<GLsizei>(visibleClusters.size()));
}

}  // namespace ms
