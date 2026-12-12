#ifndef GL_RENDERER_H
#define GL_RENDERER_H

#include "studio_types.h"
#include "vtf_decoder.h"
#include <cstdint>
#include <string>
#include <vector>
#include <unordered_map>

class GlRenderer {
public:
    struct GlMesh {
        uint32_t vao;
        uint32_t vbo;
        uint32_t ebo;
        int indexCount;
        uint32_t textureId;
        bool valid;
    };

    static bool initialize();

    static uint32_t buildMesh(const std::vector<MeshVertex>& vertices, const std::vector<uint32_t>& indices);
    static void destroyMesh(uint32_t vao);

    static uint32_t uploadTexture(const std::vector<uint8_t>& rgbaData, int width, int height);
    // Phase-B: upload an S3TC VTF's compressed bytes directly (no RGBA decode,
    // no glGenerateMipmap - the file already carries the mip chain). Returns 0
    // when compressed upload is unavailable so the caller can fall back to
    // decode()+uploadTexture().
    static uint32_t uploadCompressedTexture(const std::vector<uint8_t>& fileBytes,
                                            const vtf::VtfDecoder::CompressedView& view);
    static void destroyTexture(uint32_t textureId);

    static void renderMesh(uint32_t vao, int indexCount, uint32_t textureId,
                           const float* modelMatrix, int packedLight,
                           const float* colorTint = nullptr,
                           RenderMode mode = RenderMode::BASE);

    // Runtime diagnostics ("face empty" investigation): sample the current
    // GL pipeline state at draw time, and read back a texture's level-0 RGBA
    // alpha distribution to prove/disprove a bad GPU-side upload.
    static std::string dumpDrawState();
    static std::string dumpTextureAlphaStats(uint32_t textureId, const char* tag);

    static void setCameraPosition(float x, float y, float z);
    static void setPhongBoost(float boost);
    // View*Projection matrix in column-major order; combined with the per-mesh
    // model matrix inside renderMesh to build u_modelViewProjection.
    static void setViewProjection(const float* viewProjection);

    static void shutdown();

private:
    static const char* VERTEX_SHADER_SOURCE;
    static const char* FRAGMENT_SHADER_SOURCE;
    static const char* FRAGMENT_SHADER_UNLIT;
    static const char* FRAGMENT_SHADER_EYE;
    static uint32_t s_programBase;
    static uint32_t s_programUnlit;
    static uint32_t s_programEye;
    static bool s_initialized;
    static float s_cameraPos[3];
    static float s_phongBoost;
    static float s_viewProjection[16];

    static uint32_t compileShader(uint32_t type, const char* source);
    static uint32_t linkProgram(uint32_t vs, uint32_t fs);
};

#endif // GL_RENDERER_H
