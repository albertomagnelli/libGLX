// Mesh-shader example for libGLX: GL_EXT_mesh_shader in OpenGL 4.6.
//
// The 8x8 blob field exists only on the GPU: a task shader culls clusters
// against the view frustum, a mesh shader builds each surviving cluster and a
// fragment shader shades it. The classic instancing path (C) renders the very
// same geometry from a vertex buffer so both images can be compared.
//
// Window, context, glad and input come from libGLX; only the camera math uses
// GLM. Shaders are compiled by glx::Shader, including its #include expansion
// and EXT-mesh-shader stage support.

#include <GLX/Glx.hpp>
#include <GLX/Shader.hpp>
#include <GLX/backend/glx.h>
#include <glad/gl.h>

#include "camera.hpp"
#include "classic_path.hpp"
#include "scene.hpp"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

// ---------------------------------------------------------------- options ---
struct Options {
    int width = 1280;
    int height = 720;
    std::string shotPath;
    int shotFrames = 8;
    bool classic = false;
    bool cull = true;
    bool hidden = false;
    bool forceMesh = false;
    bool linkOnly = false;
    std::string dumpDir;
    float time = 1.5f;
    float distance = 0.0f;
    float yaw = 0.0f;
    bool hasYaw = false;
};

std::string shaderPath(const std::string& name) {
#ifdef MESH_SHADER_DIR
    return std::string(MESH_SHADER_DIR) + "/" + name;
#else
    return "examples/mesh-shader/shaders/" + name;
#endif
}

Options parseArgs(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](const char* what) -> std::string {
            if (i + 1 >= argc) throw std::runtime_error(std::string("missing value after ") + what);
            return argv[++i];
        };
        if (a == "--shot") o.shotPath = next("--shot");
        else if (a == "--frames") o.shotFrames = std::stoi(next("--frames"));
        else if (a == "--classic") o.classic = true;
        else if (a == "--force-mesh") o.forceMesh = true;
        else if (a == "--link-only") o.linkOnly = true;
        else if (a == "--dump-shaders") o.dumpDir = next("--dump-shaders");
        else if (a == "--no-cull") o.cull = false;
        else if (a == "--hidden") o.hidden = true;
        else if (a == "--time") o.time = std::stof(next("--time"));
        else if (a == "--distance") o.distance = std::stof(next("--distance"));
        else if (a == "--yaw") { o.yaw = std::stof(next("--yaw")); o.hasYaw = true; }
        else if (a == "--size") {
            const std::string s = next("--size");
            const auto x = s.find('x');
            if (x == std::string::npos) throw std::runtime_error("--size expects WxH");
            o.width = std::stoi(s.substr(0, x));
            o.height = std::stoi(s.substr(x + 1));
        } else if (a == "--help" || a == "-h") {
            std::printf(
                "usage: mesh-shader [options]\n"
                "  --size WxH       window size (default 1280x720)\n"
                "  --classic        start with the vertex-buffer reference path\n"
                "  --no-cull        disable cluster culling\n"
                "  --shot FILE      render a fixed frame, write FILE (PPM), exit\n"
                "  --frames N       frames before the screenshot (default 8)\n"
                "  --time T         fixed animation time for the shot (default 1.5)\n"
                "  --distance D     camera distance (default 13)\n"
                "  --yaw R          camera yaw in radians\n"
                "  --hidden         create the window hidden\n"
                "  --force-mesh     dispatch mesh shaders even on a known-bad driver\n"
                "  --link-only      compile/link every program, then exit\n"
                "  --dump-shaders D write expanded shader sources to D\n"
                "\n"
                "keys: C classic/mesh, X culling, F pause, R reset camera,\n"
                "      mouse drag orbit, wheel zoom, ESC quit\n");
            std::exit(0);
        } else {
            throw std::runtime_error("unknown argument: " + a);
        }
    }
    return o;
}

// ----------------------------------------------------------- GL / shaders ---

const char* glString(GLenum name) {
    const auto* s = reinterpret_cast<const char*>(glGetString(name));
    return s != nullptr ? s : "?";
}

void printCapabilities() {
    std::printf("GL_VENDOR   : %s\n", glString(GL_VENDOR));
    std::printf("GL_RENDERER : %s\n", glString(GL_RENDERER));
    std::printf("GL_VERSION  : %s\n", glString(GL_VERSION));
    std::printf("GLSL        : %s\n", glString(GL_SHADING_LANGUAGE_VERSION));
    std::printf("GL_EXT_mesh_shader: %s\n", GLAD_GL_EXT_mesh_shader ? "yes" : "no");
    if (GLAD_GL_EXT_mesh_shader) {
        GLint maxVertices = 0, maxPrimitives = 0;
        GLint maxMeshGroup[3] = {0, 0, 0};
        GLint maxTaskGroup[3] = {0, 0, 0};
        glGetIntegerv(GL_MAX_MESH_OUTPUT_VERTICES_EXT, &maxVertices);
        glGetIntegerv(GL_MAX_MESH_OUTPUT_PRIMITIVES_EXT, &maxPrimitives);
        for (int i = 0; i < 3; ++i) {
            glGetIntegeri_v(GL_MAX_MESH_WORK_GROUP_SIZE_EXT, i, &maxMeshGroup[i]);
            glGetIntegeri_v(GL_MAX_TASK_WORK_GROUP_SIZE_EXT, i, &maxTaskGroup[i]);
        }
        std::printf("mesh output limits : %d vertices, %d primitives per workgroup\n",
                    maxVertices, maxPrimitives);
        std::printf("workgroup limits   : task %dx%dx%d, mesh %dx%dx%d\n",
                    maxTaskGroup[0], maxTaskGroup[1], maxTaskGroup[2],
                    maxMeshGroup[0], maxMeshGroup[1], maxMeshGroup[2]);
        if (maxVertices < scene::kVertexCount || maxPrimitives < scene::kTriangleCount) {
            throw std::runtime_error("driver mesh output limits are too small for this demo");
        }
    }
}

std::string readFile(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read " + path.string());
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

glx::StageSource makeStage(const glx::ShaderStage stage, const std::string& name) {
    const std::filesystem::path path = shaderPath(name);
    return glx::StageSource{stage, readFile(path), path.parent_path(), path.string(), path};
}

// Expands all #include lines through the libGLX shader loader.
void dumpShaders(const std::string& dir) {
    const std::array<std::pair<glx::ShaderStage, const char*>, 6> files{{
        {glx::ShaderStage::Task, "task.glsl"},
        {glx::ShaderStage::Mesh, "mesh.glsl"},
        {glx::ShaderStage::Fragment, "frag.glsl"},
        {glx::ShaderStage::Vertex, "classic.vert"},
        {glx::ShaderStage::Vertex, "sky.vert"},
        {glx::ShaderStage::Fragment, "sky.frag"}
    }};
    std::filesystem::create_directories(dir);
    for (const auto& [stage, name] : files) {
        const glx::StageSource source = makeStage(stage, name);
        const glx::ResolvedSource resolved = glx::ResolveSource(
            source.source, source.baseDir, {}, source.debugName, stage);
        const std::filesystem::path outPath = std::filesystem::path(dir) / name;
        std::ofstream out(outPath, std::ios::binary);
        if (!out) throw std::runtime_error("cannot write " + outPath.string());
        out << resolved.getText();
        std::printf("wrote %s (%zu bytes)\n", outPath.string().c_str(),
                    resolved.getText().size());
    }
}

// Mirrors hashUint()/hash01()/clusterCenter() from shaders/common.glsl.
uint32_t hashUint(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7feb352du;
    x ^= x >> 15;
    x *= 0x846ca68bu;
    x ^= x >> 16;
    return x;
}

float hash01(uint32_t x) {
    return static_cast<float>(hashUint(x) & 0x00ffffffu) / static_cast<float>(0x00ffffffu);
}

glm::vec3 clusterCenter(uint32_t id) {
    const uint32_t cx = id % static_cast<uint32_t>(scene::kClusterCountX);
    const uint32_t cz = id / static_cast<uint32_t>(scene::kClusterCountX);
    const glm::vec2 p{static_cast<float>(cx) - 0.5f * static_cast<float>(scene::kClusterCountX - 1),
                      static_cast<float>(cz) - 0.5f * static_cast<float>(scene::kClusterCountZ - 1)};
    return {p.x * scene::kSpacing, (hash01(id * 13u + 5u) - 0.5f) * 0.9f, p.y * scene::kSpacing};
}

bool clusterVisible(const glm::vec3& center, const std::array<glm::vec4, 6>& planes) {
    const float radius = scene::kBaseRadius * 1.30f + 0.60f;
    for (const glm::vec4& plane : planes) {
        if (glm::dot(glm::vec3(plane), center) + plane.w < -radius) return false;
    }
    return true;
}

void writePpm(const std::string& path, int width, int height, const std::vector<uint8_t>& rgb) {
    std::ofstream out(path, std::ios::binary);
    if (!out) throw std::runtime_error("cannot write screenshot: " + path);
    out << "P6\n" << width << ' ' << height << "\n255\n";
    for (int y = height - 1; y >= 0; --y) {
        out.write(reinterpret_cast<const char*>(rgb.data() + static_cast<size_t>(y) * width * 3u),
                  static_cast<std::streamsize>(width) * 3);
    }
}

bool knownBrokenMeshDriver(const std::string& renderer, const std::string& version) {
    return renderer.find("radeonsi") != std::string::npos &&
           version.find("Mesa 26.0.0-devel") != std::string::npos;
}

}  // namespace

int main(int argc, char** argv) {
    Options options;
    try {
        options = parseArgs(argc, argv);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 2;
    }

    if (!options.dumpDir.empty()) {
        try {
            dumpShaders(options.dumpDir);
        } catch (const std::exception& e) {
            std::fprintf(stderr, "error: %s\n", e.what());
            return 1;
        }
        return 0;
    }

    const bool shotMode = !options.shotPath.empty();

    // Window, context, current state and the GL 4.6 loader all come from libGLX.
    glx::GlxInitHints hints;
    hints.width = options.width;
    hints.height = options.height;
    hints.title = "Mesh Shader Example (libGLX, GL_EXT_mesh_shader)";
    hints.visible = !options.hidden && !shotMode;
    hints.majorVersion = 4;
    hints.minorVersion = 6;
    hints.samples = 4;
    hints.profile = glx::GlxProfile::Core;

    auto init = glx::InitGLX(hints);
    if (!init) {  // 4.5 keeps the classic path alive on software rasterisers
        hints.minorVersion = 5;
        init = glx::InitGLX(hints);
    }
    if (!init) {
        std::fprintf(stderr, "InitGLX failed: %s\n", init.error().c_str());
        return 1;
    }
    GLXwindow* const window = glx::GetGlxWindow();

    try {
        printCapabilities();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }

    bool classicPath = options.classic;
    bool culling = options.cull;
    bool paused = shotMode;
    const bool meshAvailable = glx::Shader::IsMeshShaderSupported();
    if (!meshAvailable) {
        std::fprintf(stderr, "warning: GL_EXT_mesh_shader missing - classic path only\n");
        classicPath = true;
    }

    const std::string renderer = glString(GL_RENDERER);
    const std::string version = glString(GL_VERSION);
    if (meshAvailable && !classicPath && !options.forceMesh &&
        knownBrokenMeshDriver(renderer, version)) {
        std::fprintf(stderr,
                     "!! Known-bad mesh driver (radeonsi / Mesa 26.0.0-devel): using the classic\n"
                     "!! path. Pass --force-mesh to try the mesh pipeline anyway.\n");
        classicPath = true;
    }

    // ------------------------------------------------------------- shaders ---
    try {
        glx::Shader meshProgram;
        if (meshAvailable) {
            meshProgram = glx::Shader::FromSources({
                makeStage(glx::ShaderStage::Task, "task.glsl"),
                makeStage(glx::ShaderStage::Mesh, "mesh.glsl"),
                makeStage(glx::ShaderStage::Fragment, "frag.glsl")});
            std::printf("linked mesh pipeline: task.glsl + mesh.glsl + frag.glsl\n");
        }

        glx::Shader classicProgram = glx::Shader::FromSources({
            makeStage(glx::ShaderStage::Vertex, "classic.vert"),
            makeStage(glx::ShaderStage::Fragment, "frag.glsl")});
        std::printf("linked classic pipeline: classic.vert + frag.glsl\n");

        glx::Shader skyProgram = glx::Shader::FromSources({
            makeStage(glx::ShaderStage::Vertex, "sky.vert"),
            makeStage(glx::ShaderStage::Fragment, "sky.frag")});

        if (options.linkOnly) {
            std::printf("all programs compiled and linked\n");
            std::fflush(stdout);
            return 0;
        }

        ms::ClassicPath classicPathDrawer;
        classicPathDrawer.init();

        GLuint emptyVao = 0;
        glCreateVertexArrays(1, &emptyVao);

        // Counters written atomically by the task shader: measurable proof that
        // culling really runs on the GPU.
        GLuint counterBuffer = 0;
        glCreateBuffers(1, &counterBuffer);
        glNamedBufferData(counterBuffer, 2 * sizeof(uint32_t), nullptr, GL_DYNAMIC_DRAW);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, counterBuffer);

        const glm::vec3 lightDir = glm::normalize(glm::vec3(0.55f, 0.72f, 0.42f));
        const glm::vec3 fogColor = glm::vec3(0.030f, 0.045f, 0.080f);

        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glEnable(GL_CULL_FACE);
        glCullFace(GL_BACK);
        glFrontFace(GL_CCW);

        ms::Camera camera;
        if (options.distance > 0.0f) camera.distance = options.distance;
        if (options.hasYaw) camera.yaw = options.yaw;

        float animTime = shotMode ? options.time : 0.0f;
        int frame = 0;
        uint32_t emitted = 0;
        uint32_t culled = 0;
        double cpuFrameMs = 0.0;
        bool dragging = false;

        using Clock = std::chrono::steady_clock;
        auto lastTime = Clock::now();

        while (!glx::WindowShouldClose()) {
            const auto frameStart = Clock::now();
            const float dt = static_cast<float>(
                std::min(std::chrono::duration<double>(frameStart - lastTime).count(), 0.1));
            lastTime = frameStart;

            // One libGLX event poll per frame; raylib-style edge queries.
            glx::BeginFrame();
            if (glx::IsKeyPressed(GLX_KEY_C)) classicPath = !classicPath;
            if (glx::IsKeyPressed(GLX_KEY_X)) culling = !culling;
            if (glx::IsKeyPressed(GLX_KEY_F)) paused = !paused;
            if (glx::IsKeyPressed(GLX_KEY_R)) camera = ms::Camera{};

            if (glx::IsMouseButtonPressed(GLX_MOUSE_BUTTON_LEFT)) dragging = true;
            if (glx::IsMouseButtonReleased(GLX_MOUSE_BUTTON_LEFT)) dragging = false;
            if (dragging) {
                const ivec2 delta = glx::GetMouseDelta();
                camera.yaw -= static_cast<float>(delta.x) * 0.006f;
                camera.pitch = std::clamp(camera.pitch + static_cast<float>(delta.y) * 0.005f,
                                          -0.15f, 1.35f);
            }
            const ivec2 scroll = glx::GetMouseScroll();
            camera.distance = std::clamp(camera.distance - static_cast<float>(scroll.y) * 1.2f,
                                         4.0f, 45.0f);

            if (!paused) {
                animTime += dt;
                if (!shotMode) camera.yaw += dt * 0.10f;
            }
            if (shotMode) {
                animTime = options.time;
                camera.yaw = options.hasYaw ? options.yaw : 0.65f + options.time * 0.10f;
            }

            const int fbWidth = glx::GetRenderWidth();
            const int fbHeight = glx::GetRenderHeight();
            if (fbWidth <= 0 || fbHeight <= 0) continue;
            const float aspect = static_cast<float>(fbWidth) / static_cast<float>(fbHeight);
            const glm::mat4 viewProj = camera.viewProjection(aspect);
            const glm::vec3 eye = camera.position();
            const auto planes = ms::extractFrustumPlanes(viewProj);

            glViewport(0, 0, fbWidth, fbHeight);
            glClearColor(fogColor.r, fogColor.g, fogColor.b, 1.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

            // Background: fullscreen triangle from gl_VertexID, no VBO.
            glDisable(GL_DEPTH_TEST);
            glDepthMask(GL_FALSE);
            skyProgram.use();
            skyProgram.setUniform("uLightDir", lightDir);
            skyProgram.setUniform("uFogColor", fogColor);
            glBindVertexArray(emptyVao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glDepthMask(GL_TRUE);
            glEnable(GL_DEPTH_TEST);

            uint32_t drawn = 0;
            if (!classicPath && meshAvailable) {
                const uint32_t zeros[2] = {0u, 0u};
                glClearNamedBufferSubData(counterBuffer, GL_R32UI, 0, 2 * sizeof(uint32_t),
                                          GL_RED_INTEGER, GL_UNSIGNED_INT, zeros);

                meshProgram.use();
                meshProgram.setUniform("uViewProj", viewProj);
                meshProgram.setUniform("uTime", animTime);
                meshProgram.setUniform("uCameraPos", eye);
                meshProgram.setUniform("uLightDir", lightDir);
                meshProgram.setUniform("uFogColor", fogColor);
                meshProgram.setUniform("uFogDensity", 0.022f);
                meshProgram.setUniform("uFrustum", planes.data(), 6);
                meshProgram.setUniform("uCullEnable", culling ? 1 : 0);

                glBindVertexArray(emptyVao);
                meshProgram.dispatchMeshTasks(static_cast<uint32_t>(scene::kTaskGroupCount), 1, 1);

                glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
                uint32_t counters[2] = {0u, 0u};
                glGetNamedBufferSubData(counterBuffer, 0, sizeof(counters), counters);
                emitted = counters[0];
                culled = counters[1];
                drawn = emitted;
            } else {
                std::vector<uint32_t> visible;
                visible.reserve(scene::kClusterCount);
                for (uint32_t cluster = 0; cluster < static_cast<uint32_t>(scene::kClusterCount); ++cluster) {
                    if (!culling || clusterVisible(clusterCenter(cluster), planes))
                        visible.push_back(cluster);
                }
                drawn = static_cast<uint32_t>(visible.size());
                emitted = drawn;
                culled = static_cast<uint32_t>(scene::kClusterCount) - drawn;

                classicProgram.use();
                classicProgram.setUniform("uViewProj", viewProj);
                classicProgram.setUniform("uTime", animTime);
                classicProgram.setUniform("uCameraPos", eye);
                classicProgram.setUniform("uLightDir", lightDir);
                classicProgram.setUniform("uFogColor", fogColor);
                classicProgram.setUniform("uFogDensity", 0.022f);
                classicPathDrawer.draw(visible);
            }

            frame += 1;
            const double frameMs =
                std::chrono::duration<double>(Clock::now() - frameStart).count() * 1000.0;
            cpuFrameMs = cpuFrameMs == 0.0 ? frameMs : cpuFrameMs * 0.9 + frameMs * 0.1;

            if (!shotMode && frame % 60 == 0) {
                std::printf("t=%5.1fs  %-7s  drawn %2u/%d clusters (%u culled)  %.2f ms\n",
                            static_cast<double>(animTime), classicPath ? "classic" : "mesh",
                            drawn, scene::kClusterCount, culled, cpuFrameMs);
                std::fflush(stdout);
            }

            glx::DrawFPS();
            if (shotMode && frame >= options.shotFrames) {
                std::vector<uint8_t> pixels(static_cast<size_t>(fbWidth) * fbHeight * 3u);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadBuffer(GL_BACK);
                glReadPixels(0, 0, fbWidth, fbHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
                writePpm(options.shotPath, fbWidth, fbHeight, pixels);
                std::printf("[shot] %s %dx%d path=%s culling=%d time=%.2f clusters drawn=%u culled=%u\n",
                            options.shotPath.c_str(), fbWidth, fbHeight,
                            classicPath ? "classic" : "mesh", culling ? 1 : 0,
                            static_cast<double>(animTime), drawn, culled);
                break;
            }

            glxSwapBuffers(window);
        }

        const GLenum lastError = glGetError();
        classicPathDrawer.destroy();
        glDeleteBuffers(1, &counterBuffer);
        glDeleteVertexArrays(1, &emptyVao);
        if (lastError != GL_NO_ERROR)
            std::fprintf(stderr, "note: GL error 0x%04x was reported\n", lastError);
    } catch (const glx::ShaderError& e) {
        std::fprintf(stderr, "shader error: %s\n", e.what());
        return 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 1;
    }

    // Shaders are destroyed here, while the context is still current; libGLX's
    // runtime closes window, audio device and GLX when main() returns.
    return 0;
}
