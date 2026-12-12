#ifndef MODEL_LOADER_H
#define MODEL_LOADER_H

#include "studio_types.h"
#include "mdl_parser.h"
#include "vvd_parser.h"
#include "vtx_parser.h"
#include "vtf_decoder.h"
#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <unordered_map>
#include <mutex>
#include <future>
#include <filesystem>

class ModelLoader {
public:
    struct TextureInfo {
        uint32_t glTextureId;
        int width;
        int height;
    };

    struct TextureData {
        std::string name;
        int width = 0;
        int height = 0;
        std::vector<uint8_t> rgbaData;
        // Phase-B compressed direct upload: when the source VTF is S3TC and the
        // mip0 payload is not zlib-wrapped, keep the raw file bytes plus the
        // locate view instead of 4x-expanding to RGBA here. `view` offsets
        // index into `fileBytes`; rgbaData stays empty in that case.
        std::vector<uint8_t> fileBytes;
        vtf::VtfDecoder::CompressedView view;
        bool compressed = false;
        // Only set for transcoded entries (B5, synthetic DXT5 payload): lets the
        // no-S3TC-driver fallback re-read + decode the ORIGINAL VTF, since
        // fileBytes no longer carries a VTF header.
        std::filesystem::path sourcePath;
        bool hasCompressed() const {
            return compressed && !fileBytes.empty() && !view.mips.empty();
        }
    };

    struct BodyPartInfo {
        std::string name;
        int numModels;
        int baseIndex;
        std::vector<std::string> modelNames;
    };

    struct LoadedModel {
        std::string name;
        std::string displayName;
        std::string author;
        float modelScale;
        
        std::vector<MeshData> meshes;
        std::vector<MeshData> lodMeshes1;
        std::vector<MeshData> lodMeshes2;
        std::vector<MeshData> lodMeshes3;
        std::vector<TextureInfo> textures;
        std::vector<TextureData> textureData;
        std::unordered_map<int, int> meshTextureMap;

        std::vector<std::string> includeModelPaths;
        std::vector<BodyPartInfo> bodyParts;
        int numSkinRef;
        int numSkinFamilies;
        std::vector<int32_t> skinTable;

        bool hasSkinData;
        float minZ;
        uint32_t fallbackTexture;
        std::string cacheKey;

        // Skeletal bind data, authoritative on the C++ (Source-engine-native) side.
        // invBindPose[i] = inverse of bone i's bind (pose-to-bone) matrix, used by the
        // CPU vertex skinning path. Exposed to Java via GmodNativeBridge so both the
        // native renderer and the Java fallback use identical bone deltas.
        std::vector<Matrix4x4> boneInvBindPose;
        std::vector<int32_t> boneParent;
        std::vector<std::string> boneNames;

        // GPU resources (textures/VAOs) have been created on the render thread.
        // ModelLoader threads must NOT create GL objects because the GL context is
        // only current on the render thread; uploads happen lazily in the first
        // render call instead.
        bool gpuReady;
        
        const std::vector<MeshData>& getMeshesForLod(int lod) const {
            if (lod <= 0 || lod > 3) return meshes;
            if (lod == 1 && !lodMeshes1.empty()) return lodMeshes1;
            if (lod == 2 && !lodMeshes2.empty()) return lodMeshes2;
            if (lod == 3 && !lodMeshes3.empty()) return lodMeshes3;
            return meshes;
        }

        ~LoadedModel();
    };

    static std::unique_ptr<LoadedModel> loadFromDirectory(
        const std::string& baseDir, 
        const std::string& modelName
    );

    // SMD fallback loader
    static std::unique_ptr<LoadedModel> loadFromSmd(
        const std::filesystem::path& pkgDir,
        const std::filesystem::path& smdPath,
        const std::filesystem::path& materialsDir
    );

    static std::vector<MeshData> buildMeshes(
        const MdlParser::ParsedMdl& mdl,
        const VvdParser::ParsedVvd& vvd,
        const VtxParser::ParsedVtx& vtx,
        int lodLevel = 0,
        const std::vector<int>& bodyGroupChoices = {}
    );

    static void clearTextureCache();
    static size_t getTextureCacheBytes();

    // Parallel file loading
    struct FileData {
        std::filesystem::path path;
        std::vector<uint8_t> data;
    };

private:
    static float computeMinZ(const std::vector<MeshData>& meshes);
    static std::vector<FileData> loadFilesParallel(const std::vector<std::filesystem::path>& paths);

    // Optimized string utilities
    static std::string toLower(std::string_view s);
    static void toLowerInPlace(std::string& s);

public:
    // Memory-mapped file reading (fs::path so non-ASCII (e.g. Chinese) paths work)
    static std::vector<uint8_t> readFileMapped(const std::filesystem::path& path);

    // Static texture cache shared across model loads
    struct CachedTexture {
        std::vector<uint8_t> rgbaData;
        // Compressed-cache entries own a whole VTF file + locate view instead
        // of rgbaData (see TextureData).
        std::vector<uint8_t> fileBytes;
        vtf::VtfDecoder::CompressedView view;
        bool compressed = false;
        std::filesystem::path sourcePath;
        int width = 0;
        int height = 0;
    };
    static std::unordered_map<std::string, CachedTexture> s_textureCache;
    static std::mutex s_cacheMutex;
};

// ----- ModelManager静态接口 -----
#include "model_manager.h"

#endif // MODEL_LOADER_H
