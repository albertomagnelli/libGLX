// Data-only model loading: glTF/GLB (cgltf), FBX (ufbx) and OBJ (tinyobj).
#include <GLX/Material.hpp>
#include <GLX/MeshVertex.hpp>
#include <GLX/Model.hpp>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

static int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition))                                                         \
        {                                                                         \
            std::fprintf(stderr, "FEHLER: %s (Zeile %d)\n", #condition, __LINE__); \
            ++failures;                                                            \
        }                                                                         \
    } while (false)

int main()
{
#ifndef GLX_MODEL_GLB_PATH
#error "GLX_MODEL_GLB_PATH not defined"
#endif
#ifndef GLX_MODEL_FBX_PATH
#error "GLX_MODEL_FBX_PATH not defined"
#endif

    // glTF/GLB with embedded buffers, images, nodes and materials.
    const auto glb = glx::ModelIO::Load(GLX_MODEL_GLB_PATH);
    CHECK(glb.has_value());
    if (glb)
    {
        const glx::Model& model = *glb;
        CHECK(model.isValid());
        CHECK(!model.getMeshes().empty());
        CHECK(!model.getNodes().empty());
        if (!model.getMeshes().empty())
        {
            const glx::Mesh& mesh = model.getMeshes().front();
            CHECK(!mesh.getVertices().empty());
            CHECK(!mesh.getIndices().empty());
            CHECK(mesh.getMaterial() != nullptr);
            if (mesh.getMaterial())
                CHECK(mesh.getMaterial()->isValid());
            std::printf("GLB: %zu meshes, %zu nodes, first mesh %zu vertices / %zu indices\n",
                        model.getMeshes().size(), model.getNodes().size(),
                        mesh.getVertices().size(), mesh.getIndices().size());
        }
    }
    else
    {
        std::fprintf(stderr, "GLB: %s\n", glb.error().what());
    }

    // FBX via ufbx: a mesh-bearing file and an animation-only clip.
    const auto fbx = glx::ModelIO::Load(GLX_MODEL_MESH_FBX_PATH);
    CHECK(fbx.has_value());
    if (fbx)
    {
        CHECK(!fbx->getMeshes().empty());
        CHECK(!fbx->getNodes().empty());
        std::printf("FBX: %zu meshes, %zu nodes\n",
                    fbx->getMeshes().size(), fbx->getNodes().size());
    }
    else
    {
        std::fprintf(stderr, "FBX: %s\n", fbx.error().what());
    }

    // walk.fbx contains only a skeleton + clip: the loader reports that
    // explicitly, while ModelAnimationIO still reads the animation.
    const auto clip = glx::ModelIO::Load(GLX_MODEL_FBX_PATH);
    CHECK(!clip.has_value());

    const auto animations = glx::ModelAnimationIO::Load(GLX_MODEL_FBX_PATH);
    CHECK(animations.has_value());
    if (animations)
        std::printf("FBX animations: %zu\n", animations->size());

    // Small OBJ + MTL written at runtime (no huge asset in the repository).
    const std::filesystem::path objPath =
        std::filesystem::temp_directory_path() / "glx_model_test.obj";
    const std::filesystem::path mtlPath =
        std::filesystem::temp_directory_path() / "glx_model_test.mtl";
    {
        std::ofstream mtl(mtlPath);
        mtl << "newmtl Red\nKd 0.8 0.2 0.2\n";
        std::ofstream obj(objPath);
        obj << "mtllib glx_model_test.mtl\n"
            << "o Triangle\n"
            << "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
            << "vt 0 0\nvt 1 0\nvt 0 1\n"
            << "vn 0 0 1\n"
            << "usemtl Red\n"
            << "f 1/1/1 2/2/1 3/3/1\n";
    }
    const auto obj = glx::ModelIO::Load(objPath);
    CHECK(obj.has_value());
    if (obj)
    {
        CHECK(!obj->getMeshes().empty());
        if (!obj->getMeshes().empty())
        {
            const glx::Mesh& mesh = obj->getMeshes().front();
            CHECK(mesh.getVertices().size() == 3);
            CHECK(mesh.getIndices().size() == 3);
            CHECK(mesh.getVertices().front().getNormal().z == 1.f);
            CHECK(mesh.getMaterial() != nullptr);
            std::printf("OBJ: %zu vertices, %zu indices\n",
                        mesh.getVertices().size(), mesh.getIndices().size());
        }
    }
    else
    {
        std::fprintf(stderr, "OBJ: %s\n", obj.error().what());
    }
    std::filesystem::remove(objPath);
    std::filesystem::remove(mtlPath);

    // Data-only guarantee: no GL headers or calls in these classes.
    glx::MeshVertex vertex;
    vertex.setPosition(vec3{1.f, 2.f, 3.f});
    CHECK(vertex.getPosition().x == 1.f);
    CHECK(vertex.getInfluenceCount() == 0);

    glx::Material material;
    CHECK(material.isValid());
    material.setMetallic(1.f);
    CHECK(material.getMetallicValue() == 1.f);

    std::printf("Ergebnis: %d Fehler\n", failures);
    return failures ? 1 : 0;
}
