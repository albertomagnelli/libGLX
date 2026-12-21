#pragma once

#include <glad/gl.h>

#include <cstdint>
#include <vector>

namespace ms {

// Reference renderer without mesh shaders: one static grid of (u, v) parameters
// plus one instance per cluster. Visible clusters are culled on the CPU and
// written into the instance buffer every frame - the same work the task shader
// does on the GPU in the mesh path.
class ClassicPath {
public:
    void init();
    void destroy();

    void draw(const std::vector<uint32_t>& visibleClusters) const;

private:
    GLuint vao_         = 0;
    GLuint paramVbo_    = 0;
    GLuint indexBuffer_ = 0;
    GLuint instanceVbo_ = 0;
    GLsizei indexCount_ = 0;
};

}  // namespace ms
