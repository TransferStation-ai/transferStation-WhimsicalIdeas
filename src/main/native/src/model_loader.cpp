#include "model_loader.h"
#include "vtf_encoder.h"
#include "skinning.h"
#include <fstream>
#include <iostream>
#include <filesystem>
#include <algorithm>
#include <map>
#include <sstream>
#include <cstring>
#include <atomic>
#include <future>
#include <mutex>
#include <thread>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <propidl.h>
#include <gdiplus.h>
#endif

namespace fs = std::filesystem;

// Static members
std::unordered_map<std::string, ModelLoader::CachedTexture> ModelLoader::s_textureCache;
std::mutex ModelLoader::s_cacheMutex;

// JNI GetStringUTFChars hands us UTF-8 bytes as a std::string. On Windows the
// narrow (ANSI "char") path API corrupts non-ASCII paths (e.g. Chinese folder
// names), so every filesystem entry point must go through a UTF-8 aware
// fs::path. fs::path(const char8_t*) keeps the UTF-8 bytes verbatim.
static fs::path utf8ToPath(const std::string& s) {
    return fs::path(std::u8string(
        reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

#ifdef _WIN32
static std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int wlen = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return std::wstring();
    std::wstring w(wlen - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], wlen);
    return w;
}
#endif

// Safe unaligned reads
static inline uint16_t readUint16(const uint8_t* buf, int offset) {
    uint16_t v; memcpy(&v, buf + offset, sizeof(uint16_t)); return v;
}

// VMT material info
struct VmtInfo {
    std::string shaderName;  // VMT 第一行 shader 名，如 "UnlitGeneric"
    bool selfIllum = false;  // $selfillum
    bool envmap = false;     // $envmap 键存在
    std::string baseTexture;
    std::string bumpMap;
    std::string lightwarptexture;
    bool noCull = false;
    bool translucent = false;
    bool alphaTest = false;
    bool phong = false;
    bool halfLambert = false;
    float phongBoost = 0.0f;
    float colorTint[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    bool hasColorTint = false;
};

static VmtInfo parseVmtMaterial(const fs::path& vmtPath) {
    VmtInfo info;
    std::ifstream file(vmtPath);
    if (!file) return info;

    auto extractValue = [](const std::string& line, const std::string& key) -> std::string {
        auto pos = line.find(key);
        if (pos == std::string::npos) return "";
        std::string rest = line.substr(pos + key.length());
        auto eq = rest.find('=');
        if (eq != std::string::npos) rest = rest.substr(eq + 1);
        size_t start = rest.find_first_not_of(" \t\"");
        if (start == std::string::npos) return "";
        rest = rest.substr(start);
        auto end = rest.find_first_of(" \t\"\n\r");
        if (end != std::string::npos) rest = rest.substr(0, end);
        return rest;
    };

    auto boolVal = [](const std::string& s) -> bool {
        return s == "1" || s == "true" || s == "True";
    };

    std::string line;
    while (std::getline(file, line)) {
        size_t start = line.find_first_not_of(" \t\r");
        if (start == std::string::npos) continue;
        line = line.substr(start);

        if (info.shaderName.empty() && !line.empty()
            && line[0] != '{' && line[0] != '}' && line[0] != '/') {
            std::string token = line;
            size_t tokStart = token.find_first_not_of(" \t\"");
            if (tokStart != std::string::npos) token = token.substr(tokStart);
            size_t tokEnd = token.find_first_of(" \t\r\"");
            if (tokEnd != std::string::npos) token = token.substr(0, tokEnd);
            if (!token.empty()) info.shaderName = token;
        }

        if (info.baseTexture.empty()) {
            info.baseTexture = extractValue(line, "$basetexture");
            if (info.baseTexture.empty()) info.baseTexture = extractValue(line, "$BaseTexture");
        }
        if (info.bumpMap.empty()) info.bumpMap = extractValue(line, "$bumpmap");
        if (info.lightwarptexture.empty()) info.lightwarptexture = extractValue(line, "$lightwarptexture");

        std::string nc = extractValue(line, "$nocull");
        if (!nc.empty()) info.noCull = boolVal(nc);
        std::string tr = extractValue(line, "$translucent");
        if (!tr.empty()) info.translucent = boolVal(tr);
        std::string at = extractValue(line, "$alphatest");
        if (!at.empty()) info.alphaTest = boolVal(at);

        std::string si = extractValue(line, "$selfillum");
        if (!si.empty()) info.selfIllum = boolVal(si);
        if (info.envmap == false && !extractValue(line, "$envmap").empty()) {
            info.envmap = true;
        }
        std::string ph = extractValue(line, "$phong");
        if (!ph.empty()) info.phong = boolVal(ph);
        std::string hl = extractValue(line, "$halflambert");
        if (!hl.empty()) info.halfLambert = boolVal(hl);

        std::string pb = extractValue(line, "$phongboost");
        if (!pb.empty()) {
            try { info.phongBoost = std::stof(pb); } catch (...) {}
        }

        if (!info.hasColorTint) {
            auto parseColor = [&info](const std::string& val) {
                if (val.empty()) return;
                std::string s = val;
                if (!s.empty() && s.front() == '[') s = s.substr(1);
                if (!s.empty() && s.back() == ']') s.pop_back();
                std::istringstream iss(s);
                float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
                iss >> r >> g >> b;
                if (iss.good()) iss >> a;
                if (r > 1.0f || g > 1.0f || b > 1.0f) {
                    r /= 255.0f; g /= 255.0f; b /= 255.0f; a /= 255.0f;
                }
                info.colorTint[0] = std::max(0.0f, std::min(1.0f, r));
                info.colorTint[1] = std::max(0.0f, std::min(1.0f, g));
                info.colorTint[2] = std::max(0.0f, std::min(1.0f, b));
                info.colorTint[3] = std::max(0.0f, std::min(1.0f, a));
                info.hasColorTint = true;
            };
            std::string c2 = extractValue(line, "$color2");
            if (!c2.empty()) { parseColor(c2); }
            else {
                std::string c = extractValue(line, "$color");
                if (!c.empty()) parseColor(c);
            }
        }
    }
    return info;
}

// 与 ModelLoader::toLower 同语义（该成员为 private，文件级函数无法访问）
static std::string toLowerString(const std::string& s) {
    std::string r = s;
    std::transform(r.begin(), r.end(), r.begin(), ::tolower);
    return r;
}

static RenderMode inferRenderMode(const VmtInfo& info) {
    std::string s = toLowerString(info.shaderName);
    if (s.find("unlitgeneric") != std::string::npos || info.selfIllum) {
        return RenderMode::UNLIT;
    }
    if (s.find("eyerefract") != std::string::npos) {
        return RenderMode::EYE;
    }
    if (s.find("skybox") != std::string::npos
        || s.find("tooltexture") != std::string::npos
        || s.find("tools/tool") != std::string::npos) {
        return RenderMode::SKIP;
    }
    return RenderMode::BASE;
}

void ModelLoader::toLowerInPlace(std::string& s) {
    std::transform(s.begin(), s.end(), s.begin(), ::tolower);
}

std::string ModelLoader::toLower(std::string_view s) {
    std::string r(s);
    toLowerInPlace(r);
    return r;
}

// Memory-mapped file reading for large files. path is an fs::path so non-ASCII
// (e.g. Chinese) folder names work on Windows: CreateFileW + wide string.
std::vector<uint8_t> ModelLoader::readFileMapped(const fs::path& path) {
#ifdef _WIN32
    std::wstring wpath = path.wstring();
    HANDLE hFile = CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        throw std::runtime_error("Cannot open file: " + path.string());
    }

    LARGE_INTEGER liSize;
    GetFileSizeEx(hFile, &liSize);
    size_t fileSize = static_cast<size_t>(liSize.QuadPart);

    if (fileSize > 512ULL * 1024 * 1024) {
        CloseHandle(hFile);
        throw std::runtime_error("File too large: " + path.string());
    }

    HANDLE hMapping = CreateFileMappingW(hFile, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (!hMapping) {
        CloseHandle(hFile);
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file) throw std::runtime_error("Cannot open file: " + path.string());
        fileSize = static_cast<size_t>(file.tellg());
        file.seekg(0);
        std::vector<uint8_t> data(fileSize);
        file.read(reinterpret_cast<char*>(data.data()), fileSize);
        return data;
    }

    void* mapped = MapViewOfFile(hMapping, FILE_MAP_READ, 0, 0, fileSize);
    if (!mapped) {
        CloseHandle(hMapping);
        CloseHandle(hFile);
        std::ifstream file(path, std::ios::binary | std::ios::ate);
        if (!file) throw std::runtime_error("Cannot open file: " + path.string());
        fileSize = static_cast<size_t>(file.tellg());
        file.seekg(0);
        std::vector<uint8_t> data(fileSize);
        file.read(reinterpret_cast<char*>(data.data()), fileSize);
        return data;
    }

    std::vector<uint8_t> data(fileSize);
    memcpy(data.data(), mapped, fileSize);

    UnmapViewOfFile(mapped);
    CloseHandle(hMapping);
    CloseHandle(hFile);

    return data;
#else
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) throw std::runtime_error("Cannot open file: " + path.string());
    size_t fileSize = static_cast<size_t>(file.tellg());
    file.seekg(0);
    std::vector<uint8_t> data(fileSize);
    file.read(reinterpret_cast<char*>(data.data()), fileSize);
    return data;
#endif
}

// Parallel file loading
std::vector<ModelLoader::FileData> ModelLoader::loadFilesParallel(const std::vector<fs::path>& paths) {
    std::vector<std::future<FileData>> futures;
    futures.reserve(paths.size());

    for (const auto& path : paths) {
        futures.push_back(std::async(std::launch::async, [path]() -> FileData {
            return FileData{path, readFileMapped(path)};
        }));
    }

    std::vector<FileData> results;
    results.reserve(paths.size());
    for (auto& f : futures) {
        results.push_back(f.get());
    }
    return results;
}

// Load common image with GDI+ fallback. Takes an fs::path so non-ASCII
// (e.g. Chinese) folder names survive the GDI+ wide-char open.
static bool loadCommonImage(const fs::path& imagePath, std::vector<uint8_t>& outRgba, int& outW, int& outH) {
#ifdef _WIN32
    static bool gdiplusInitialized = false;
    static ULONG_PTR gdiplusToken = 0;

    if (!gdiplusInitialized) {
        Gdiplus::GdiplusStartupInput gdiplusStartupInput;
        Gdiplus::Status status = GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);
        gdiplusInitialized = (status == Gdiplus::Ok);
    }

    if (!gdiplusInitialized) return false;

    std::wstring widePath = imagePath.wstring();
    Gdiplus::Bitmap bitmap(widePath.c_str());
    if (bitmap.GetLastStatus() != Gdiplus::Ok) return false;

    outW = bitmap.GetWidth();
    outH = bitmap.GetHeight();
    if (outW <= 0 || outH <= 0) return false;

    outRgba.resize(static_cast<size_t>(outW) * outH * 4);
    Gdiplus::Rect rect(0, 0, outW, outH);
    Gdiplus::BitmapData bitmapData;
    bitmap.LockBits(&rect, Gdiplus::ImageLockModeRead, PixelFormat32bppARGB, &bitmapData);

    if (bitmapData.Scan0) {
        uint8_t* src = static_cast<uint8_t*>(bitmapData.Scan0);
        for (int y = 0; y < outH; y++) {
            for (int x = 0; x < outW; x++) {
                int srcOff = y * static_cast<int>(bitmapData.Stride) + x * 4;
                int dstOff = (y * outW + x) * 4;
                outRgba[dstOff + 0] = src[srcOff + 2];
                outRgba[dstOff + 1] = src[srcOff + 1];
                outRgba[dstOff + 2] = src[srcOff + 0];
                outRgba[dstOff + 3] = src[srcOff + 3];
            }
        }
        bitmap.UnlockBits(&bitmapData);
        return true;
    }
    return false;
#else
    (void)imagePath; (void)outRgba; (void)outW; (void)outH;
    return false;
#endif
}

static bool isCommonImageExt(const std::string& ext) {
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga";
}

// Thread-safe texture cache
static void cacheTexture(const std::string& key, std::vector<uint8_t>&& rgba, int w, int h) {
    std::lock_guard<std::mutex> lock(ModelLoader::s_cacheMutex);
    ModelLoader::CachedTexture ct;
    ct.rgbaData = std::move(rgba);
    ct.width = w;
    ct.height = h;
    ModelLoader::s_textureCache[key] = std::move(ct);
}

static bool getCachedTexture(const std::string& key, ModelLoader::CachedTexture& out) {
    std::lock_guard<std::mutex> lock(ModelLoader::s_cacheMutex);
    auto it = ModelLoader::s_textureCache.find(key);
    if (it != ModelLoader::s_textureCache.end()) {
        out = it->second;
        return true;
    }
    return false;
}

// Compressed-cache variant: stores the whole VTF file + locate view so a
// second consumer gets direct-upload bytes without touching the RGBA path.
// `sourcePath` is only meaningful for synthetic (transcoded) payloads.
static void cacheCompressedTexture(const std::string& key, std::vector<uint8_t>&& fileBytes,
                                   const vtf::VtfDecoder::CompressedView& view,
                                   const fs::path& sourcePath = {}) {
    std::lock_guard<std::mutex> lock(ModelLoader::s_cacheMutex);
    ModelLoader::CachedTexture ct;
    ct.fileBytes = std::move(fileBytes);
    ct.view = view;
    ct.compressed = true;
    ct.sourcePath = sourcePath;
    ct.width = view.width;
    ct.height = view.height;
    ModelLoader::s_textureCache[key] = std::move(ct);
}

void ModelLoader::clearTextureCache() {
    std::lock_guard<std::mutex> lock(s_cacheMutex);
    s_textureCache.clear();
}

size_t ModelLoader::getTextureCacheBytes() {
    std::lock_guard<std::mutex> lock(s_cacheMutex);
    size_t total = 0;
    for (auto& kv : s_textureCache) total += kv.second.rgbaData.size() + kv.second.fileBytes.size();
    return total;
}

// Decode one texture file on demand. Returns true when td.rgbaData holds pixels.
//
// This replaces the old eager "decode every VTF under materials/" pass: this
// package ships 38 VTFs (23 of them 4096x4096 = 64 MiB decoded each, 1.3 GiB
// total) while the model only ever selects ~14 sheets (728 MiB). Decoding the
// unused sheets pinned ~1.3 GiB of RGBA for the whole session.
//
// Thread safety: the cache is mutex-protected; the decode itself is not, so two
// concurrent loads of the same sheet may decode it twice (last insert wins).
// That only wastes work - each caller keeps its own copy - never corrupts data.
static bool ensureTextureDecoded(ModelLoader::TextureData& td, const fs::path& path) {
    if (td.compressed || !td.rgbaData.empty()) return true;

    ModelLoader::CachedTexture cached;
    if (getCachedTexture(td.name, cached)) {
        td.width = cached.width;
        td.height = cached.height;
        if (cached.compressed && !cached.fileBytes.empty()) {
            td.fileBytes = std::move(cached.fileBytes);
            td.view = std::move(cached.view);
            td.sourcePath = cached.sourcePath;
            td.compressed = true;
            return true;
        }
        // getCachedTexture handed us a private copy, so moving is safe.
        td.rgbaData = std::move(cached.rgbaData);
        return true;
    }

    std::string ext = path.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

    if (ext == ".vtf") {
        try {
            auto vtfData = ModelLoader::readFileMapped(path);

            // Phase-B direct-upload path: keep the S3TC bytes as-is when the
            // format is one glCompressedTexImage2D accepts and mip0 is not
            // zlib-wrapped (decode()'s 0x78 heuristic). view offsets index
            // into vtfData, which the slot then owns.
            try {
                auto cv = vtf::VtfDecoder::extractCompressed(vtfData.data(), vtfData.size());
                if (!cv.mip0Zlib && vtf::isS3tcFormat(cv.format)) {
                    td.width = cv.width;
                    td.height = cv.height;
                    cacheCompressedTexture(td.name, std::vector<uint8_t>(vtfData), cv);
                    td.fileBytes = std::move(vtfData);
                    td.view = std::move(cv);
                    td.compressed = true;
                    return true;
                }
            } catch (const std::exception&) {
                // fall through: decode() below rethrows the canonical error
            }

            // Phase-B5: non-S3TC sheet (RGBA8888/BGR888/...) - decode once,
            // transcode to a synthetic single-level DXT5 payload, and ride the
            // compressed path too (4096: 64 MiB RGBA -> 16 MiB blocks). On any
            // failure the plain RGBA path below still works.
            std::vector<uint8_t> rgba;
            int w = 0, h = 0;
            try {
                auto decoded = vtf::VtfDecoder::decode(vtfData);
                w = decoded.width;
                h = decoded.height;
                auto dxt = vtf::encodeDXT5(decoded.rgbaData.data(), w, h);
                if (!dxt.empty()) {
                    vtf::VtfDecoder::CompressedView cv{};
                    cv.width = w;
                    cv.height = h;
                    cv.format = vtf::FORMAT_DXT5;
                    cv.mipCount = 1;
                    cv.frames = 1;
                    cv.mips.resize(1);
                    cv.mips[0].width = w;
                    cv.mips[0].height = h;
                    cv.mips[0].offset = 0;
                    cv.mips[0].size = dxt.size();
                    td.width = w;
                    td.height = h;
                    // Original path: lets a no-S3TC driver re-read + decode.
                    td.sourcePath = path;
                    cacheCompressedTexture(td.name, std::vector<uint8_t>(dxt), cv, path);
                    td.fileBytes = std::move(dxt);
                    td.view = std::move(cv);
                    td.compressed = true;
                    return true;
                }
                rgba = std::move(decoded.rgbaData);
            } catch (const std::exception& e) {
                std::cerr << "[VTF] Failed to load " << path << ": " << e.what() << std::endl;
            }
            if (!rgba.empty()) {
                cacheTexture(td.name, std::vector<uint8_t>(rgba), w, h);
                td.width = w;
                td.height = h;
                td.rgbaData = std::move(rgba);
                return true;
            }
            // decode failed -> sidecar image probe below (same as before)
        } catch (const std::exception& e) {
            std::cerr << "[VTF] Failed to read " << path << ": " << e.what() << std::endl;
        }

        // Same sidecar-image probe the eager loader applied after a VTF error.
        fs::path parent = path.parent_path();
        std::string baseName = path.stem().string();
        const char* fallbackExts[] = {".png", ".jpg", ".jpeg", ".bmp", ".tga"};
        for (auto& fbExt : fallbackExts) {
            fs::path fbPath = parent / (baseName + fbExt);
            if (!fs::exists(fbPath)) continue;
            std::vector<uint8_t> rgba;
            int w = 0, h = 0;
            if (loadCommonImage(fbPath, rgba, w, h) && w > 0 && h > 0) {
                cacheTexture(td.name, std::vector<uint8_t>(rgba), w, h);
                td.width = w;
                td.height = h;
                td.rgbaData = std::move(rgba);
                return true;
            }
        }
        return false;
    }

    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    if (loadCommonImage(path, rgba, w, h) && w > 0 && h > 0) {
        cacheTexture(td.name, std::vector<uint8_t>(rgba), w, h);
        td.width = w;
        td.height = h;
        td.rgbaData = std::move(rgba);
        return true;
    }
    return false;
}

// Enumerate textures (VMT + every image file) WITHOUT decoding pixels.
// outTextureData entries carry only `name` (the lookup key the mesh/material
// matching below needs, so fuzzy matching sees exactly the same key set as
// before); outTexturePaths is the parallel decode source. Pixels are decoded
// later, only for slots a mesh actually selects - see ensureTextureDecoded().
static void discoverTextures(
    const fs::path& materialsDir,
    std::unordered_map<std::string, std::string>& materialToTexture,
    std::unordered_map<std::string, VmtInfo>& vmtInfoMap,
    std::string& defaultTexture,
    std::vector<ModelLoader::TextureData>& outTextureData,
    std::vector<fs::path>& outTexturePaths
) {
    if (!fs::exists(materialsDir)) return;

    std::vector<fs::path> vmtFiles, vtfFiles, commonImageFiles;

    for (auto& entry : fs::recursive_directory_iterator(materialsDir)) {
        if (!entry.is_regular_file()) continue;
        auto path = entry.path();
        auto ext = path.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);

        if (ext == ".vmt") vmtFiles.push_back(path);
        else if (ext == ".vtf") vtfFiles.push_back(path);
        else if (isCommonImageExt(ext)) commonImageFiles.push_back(path);
    }

    // Parse VMT files (fast, sequential)
    for (auto& path : vmtFiles) {
        VmtInfo vmtInfo = parseVmtMaterial(path);
        if (!vmtInfo.baseTexture.empty()) {
            fs::path relPath = fs::relative(path, materialsDir);
            std::string matName = relPath.generic_string();
            if (matName.size() >= 4) matName = matName.substr(0, matName.size() - 4);

            materialToTexture[matName] = vmtInfo.baseTexture;
            vmtInfoMap[matName] = vmtInfo;
            if (defaultTexture.empty()) defaultTexture = vmtInfo.baseTexture;
        }
    }

    // Name the image files exactly the way the eager decoder did, so every
    // texNameToIdx key (and therefore all exact/fuzzy matching) is unchanged.
    auto relKey = [&](const fs::path& p) {
        fs::path relPath = fs::relative(p, materialsDir);
        std::string key = relPath.generic_string();
        size_t dotPos = key.rfind('.');
        if (dotPos != std::string::npos) key = key.substr(0, dotPos);
        return key;
    };

    outTextureData.reserve(vtfFiles.size() + commonImageFiles.size());
    outTexturePaths.reserve(vtfFiles.size() + commonImageFiles.size());
    for (auto& path : vtfFiles) {
        ModelLoader::TextureData td;
        td.name = relKey(path);
        td.width = 0;
        td.height = 0;
        outTextureData.push_back(std::move(td));
        outTexturePaths.push_back(path);
    }
    for (auto& path : commonImageFiles) {
        ModelLoader::TextureData td;
        td.name = relKey(path);
        td.width = 0;
        td.height = 0;
        outTextureData.push_back(std::move(td));
        outTexturePaths.push_back(path);
    }
}

ModelLoader::LoadedModel::~LoadedModel() {}

std::unique_ptr<ModelLoader::LoadedModel> ModelLoader::loadFromDirectory(
    const std::string& baseDir,
    const std::string& modelName
) {
    auto model = std::make_unique<LoadedModel>();
    model->name = modelName;
    model->modelScale = 1.0f;
    model->hasSkinData = false;
    model->minZ = 0.0f;
    model->fallbackTexture = 0;
    model->numSkinRef = 0;
    model->numSkinFamilies = 0;
    model->cacheKey = baseDir + "|" + modelName;

    fs::path pkgDir = utf8ToPath(baseDir) / utf8ToPath(modelName);

    if (!fs::exists(pkgDir)) {
        throw std::runtime_error("Model directory not found: " + pkgDir.string());
    }

    // Collect file paths (fs::path so non-ASCII paths survive)
    fs::path mdlPath, vvdPath, vtxPath, smdPath;
    fs::path materialsDir;
    std::vector<fs::path> allFiles;
    std::vector<fs::path> luaPaths;

    // GMod model packs (e.g. 0v0NekoWork*) keep the player body under models/pm
    // or models/npc, first-person hands under models/arms and props under
    // models/shoes. GMod itself classifies models in Lua:
    //   player_manager.AddValidModel(name, "models/PM/x.mdl")       -> player body
    //   player_manager.AddValidHands(name, "models/arms/x.mdl", ...) -> hands
    //   list.Set("NPC", { Model = "models/NPC/x.mdl", ... })        -> NPC
    // and *_nopussy is just an alternate body of the same rig. We mirror that:
    // the AddValidModel path (matched case-insensitively against the on-disk
    // relative path) wins, falling back to a "pm"/"npc" folder-name heuristic.
    // Windows directory iteration is in on-disk order (visits "arms" before
    // "pm/npc" alphabetically), so grouping by directory and matching base names
    // keeps the MDL/VVD/VTX trio from a single folder and never mixes variants.
    struct DirFiles {
        std::vector<fs::path> mdls, vvds, vtxs;
    };
    std::map<std::string, DirFiles> filesByDir;
    // Canonical base name for trio pairing: lowercase and, for VTX files,
    // strip the trailing ".dx90" so "ChiffonGothicTacMaid.dx90.vtx" pairs with
    // "chiffongothictacmaid.mdl"/".vvd" (GMod packs mix casing freely). Mirrors
    // how model_diagnostics.cpp and the Source engine treat these as one base.
    auto canonicalBase = [](const fs::path& filePath) -> std::string {
        std::string name = filePath.stem().string();
        std::transform(name.begin(), name.end(), name.begin(), ::tolower);
        const std::string dx90 = ".dx90";
        if (name.size() > dx90.size() &&
            name.compare(name.size() - dx90.size(), dx90.size(), dx90) == 0) {
            name = name.substr(0, name.size() - dx90.size());
        }
        return name;
    };
    for (auto& entry : fs::recursive_directory_iterator(pkgDir)) {
        if (!entry.is_regular_file()) continue;
        std::string fileName = entry.path().filename().string();
        std::string lowerName = fileName;
        std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);

        if (lowerName.ends_with(".mdl") || lowerName.ends_with(".vvd") || lowerName.ends_with(".dx90.vtx")) {
            DirFiles& df = filesByDir[entry.path().parent_path().string()];
            if (lowerName.ends_with(".mdl")) df.mdls.push_back(entry.path());
            else if (lowerName.ends_with(".vvd")) df.vvds.push_back(entry.path());
            else if (lowerName.ends_with(".dx90.vtx")) df.vtxs.push_back(entry.path());
        } else if (lowerName.ends_with(".lua")) {
            luaPaths.push_back(entry.path());
        } else if (lowerName.ends_with(".smd")) {
            if (smdPath.empty()) smdPath = entry.path();
        }
    }

    // Parse the official GMod classification: collect every model path registered
    // as a PLAYER body via player_manager.AddValidModel(name, "models/..."). This
    // is GMod's canonical "this is the player model" signal and outranks any
    // folder-name heuristic. Paths are normalised to lower-case, matching what we
    // compare against the on-disk relative path (case-insensitive on Windows).
    std::vector<std::string> playerModelRefs;
    for (const auto& lp : luaPaths) {
        std::ifstream luaFile(lp);
        std::string line;
        while (std::getline(luaFile, line)) {
            size_t s = line.find("player_manager.AddValidModel");
            if (s == std::string::npos) continue;
            size_t open = line.find('(', s);
            if (open == std::string::npos) continue;
            // AddValidModel(name, "models/PM/x.mdl"): the SECOND string is the
            // model path. Extract the first quoted string that ends in *.mdl
            // (the name argument, e.g. "ChiffonGothicTacMaid", never matches).
            size_t quote = open;
            while ((quote = line.find('"', quote)) != std::string::npos) {
                size_t endQuote = line.find('"', quote + 1);
                if (endQuote == std::string::npos) break;
                std::string p = line.substr(quote + 1, endQuote - quote - 1);
                quote = endQuote + 1;
                if (p.find(".mdl") == std::string::npos) continue;
                std::string lowerP;
                lowerP.reserve(p.size());
                for (char ch : p) lowerP += (char)::tolower((unsigned char)ch);
                playerModelRefs.push_back(lowerP);
                break;
            }
        }
    }

    auto normRel = [](const fs::path& abs, const fs::path& root) -> std::string {
        std::string rel = fs::relative(abs, root).generic_string();
        std::transform(rel.begin(), rel.end(), rel.begin(), ::tolower);
        return rel;
    };

    // Elect the best matched MDL trio. Priority:
    //   3 = exact match on a player_manager.AddValidModel path (GMod official),
    //   2 = inside a "pm" folder, 1 = inside an "npc" folder, else 0,
    //   then shallower wins. Within a folder the trio is paired by base name, so
    //   a main body vs a "_nopussy" variant never get mixed together.
    int bestScore = -1, bestDepth = -1;
    for (const auto& kv : filesByDir) {
        const DirFiles& t = kv.second;
        if (t.mdls.empty() || t.vvds.empty() || t.vtxs.empty()) continue;
        fs::path dir(kv.first);
        std::string fold = dir.filename().string();
        std::transform(fold.begin(), fold.end(), fold.begin(), ::tolower);

        // Build the best (baseName) trio for this dir, honouring an AddValidModel
        // match as top priority.
        std::string bestBase;
        int dirBestScore = -1;
        for (const auto& mdl : t.mdls) {
            std::string mdlRel = normRel(mdl, pkgDir);
            // Is this exact mdl path registered as a GMod player model?
            bool isRegisteredPlayer =
                std::find(playerModelRefs.begin(), playerModelRefs.end(), mdlRel) != playerModelRefs.end();
            int sc = isRegisteredPlayer ? 3 : (fold == "pm") ? 2 : (fold == "npc") ? 1 : 0;
            if (sc > dirBestScore) {
                dirBestScore = sc;
                std::string base = mdl.stem().string();
                std::transform(base.begin(), base.end(), base.begin(), ::tolower);
                // Require a matching .vvd and .dx90.vtx for this base.
                bool hasVvd = false, hasVtx = false;
                for (const auto& v : t.vvds)
                    if (canonicalBase(v) == base) hasVvd = true;
                for (const auto& v : t.vtxs)
                    if (canonicalBase(v) == base) hasVtx = true;
                if (hasVvd && hasVtx) { bestBase = base; }
            }
        }
        if (bestBase.empty()) continue;

        int depth = 0;
        for (const auto& comp : fs::relative(dir, pkgDir)) { (void)comp; depth++; }
        auto findWithBase = [&](const std::vector<fs::path>& list, const std::string& base) -> fs::path {
            for (const auto& p : list)
                if (canonicalBase(p) == base) return p;
            return fs::path();
        };
        fs::path chosenMdl = findWithBase(t.mdls, bestBase);
        fs::path chosenVvd = findWithBase(t.vvds, bestBase);
        fs::path chosenVtx = findWithBase(t.vtxs, bestBase);
        if (chosenMdl.empty() || chosenVvd.empty() || chosenVtx.empty()) continue;

        if (dirBestScore > bestScore || (dirBestScore == bestScore && (bestDepth < 0 || depth < bestDepth))) {
            bestScore = dirBestScore; bestDepth = depth;
            mdlPath = chosenMdl; vvdPath = chosenVvd; vtxPath = chosenVtx;
        }
    }

    // If no MDL trio, try SMD
    if (mdlPath.empty() && !smdPath.empty()) {
        return loadFromSmd(pkgDir, smdPath, materialsDir);
    }

    // Load model files in parallel
    std::vector<fs::path> filesToLoad;
    if (!mdlPath.empty()) filesToLoad.push_back(mdlPath);
    if (!vvdPath.empty()) filesToLoad.push_back(vvdPath);
    if (!vtxPath.empty()) filesToLoad.push_back(vtxPath);

    auto loadedFiles = loadFilesParallel(filesToLoad);

    // Map loaded files back
    std::vector<uint8_t> mdlData, vvdData, vtxData;
    for (auto& f : loadedFiles) {
        if (f.path == mdlPath) mdlData = std::move(f.data);
        else if (f.path == vvdPath) vvdData = std::move(f.data);
        else if (f.path == vtxPath) vtxData = std::move(f.data);
    }

    // Parse Lua metadata
    for (const auto& lp : luaPaths) {
        std::ifstream luaFile(lp);
        std::string line;
        while (std::getline(luaFile, line)) {
            size_t s = line.find_first_not_of(" \t\r");
            if (s == std::string::npos) continue;
            line = line.substr(s);
            if (line.rfind("--", 0) == 0) continue;

            auto commentPos = line.find("--@");
            if (commentPos != std::string::npos) {
                std::string comment = line.substr(commentPos + 3);
                auto colonPos = comment.find(':');
                if (colonPos != std::string::npos) {
                    std::string field = comment.substr(0, colonPos);
                    std::string value = comment.substr(colonPos + 1);
                    value.erase(0, value.find_first_not_of(" \t"));
                    value.erase(value.find_last_not_of(" \t\r") + 1);

                    if (field == "DisplayName") model->displayName = value;
                    else if (field == "Author") model->author = value;
                    else if (field == "Scale") {
                        try { model->modelScale = std::stof(value); } catch (...) {}
                    }
                }
            }

            auto extractPath = [](const std::string& line, const std::string& func) -> std::string {
                auto pos = line.find(func + "(");
                if (pos == std::string::npos) {
                    pos = line.find(func + " (");
                    if (pos == std::string::npos) return "";
                }
                size_t start = pos + func.length() + 1;
                int parenD = 1;
                for (size_t i = start; i < line.length() && parenD > 0; i++) {
                    if (line[i] == '(') parenD++;
                    else if (line[i] == ')') parenD--;
                    else if (line[i] == ',' && parenD == 1) {
                        std::string rest = line.substr(i + 1);
                        rest.erase(0, rest.find_first_not_of(" \t"));
                        if (rest.empty()) return "";
                        if (rest[0] == '"') {
                            size_t eq = rest.find('"', 1);
                            if (eq != std::string::npos) {
                                std::string p = rest.substr(1, eq - 1);
                                if (!p.empty()) return p;
                            }
                        }
                        return "";
                    }
                }
                return "";
            };

            std::string modelRef = extractPath(line, "player_manager.AddValidModel");
            if (!modelRef.empty()) model->includeModelPaths.push_back(modelRef);
            modelRef = extractPath(line, "list.Set");
            if (!modelRef.empty()) model->includeModelPaths.push_back(modelRef);

            auto modelFieldPos = line.find("Model =");
            if (modelFieldPos == std::string::npos) modelFieldPos = line.find("Model=");
            if (modelFieldPos != std::string::npos) {
                std::string rest = line.substr(modelFieldPos + 6);
                rest.erase(0, rest.find_first_not_of(" \t"));
                if (!rest.empty() && rest[0] == '"') {
                    size_t eq = rest.find('"', 1);
                    if (eq != std::string::npos) {
                        std::string p = rest.substr(1, eq - 1);
                        if (!p.empty()) model->includeModelPaths.push_back(p);
                    }
                }
            }
        }
    }

    // Find materials directory (walk up to find shared materials folder)
    materialsDir = pkgDir / "materials";
    if (!fs::exists(materialsDir)) {
        fs::path ancestor = pkgDir.parent_path();
        while (!ancestor.empty()) {
            fs::path candidate = ancestor / "materials";
            if (fs::exists(candidate)) {
                materialsDir = candidate;
                break;
            }
            ancestor = ancestor.parent_path();
        }
    }

    if (model->displayName.empty()) model->displayName = modelName;

    // Parse MDL
    MdlParser::ParsedMdl parsedMdl;
    if (!mdlData.empty()) {
        parsedMdl = MdlParser::parse(mdlData);
    } else {
        throw std::runtime_error("No .mdl file found in " + pkgDir.string());
    }

    // Populate bodypart metadata
    size_t numBodyParts = parsedMdl.bodyParts.size();
    model->bodyParts.reserve(numBodyParts);
    for (size_t i = 0; i < numBodyParts; i++) {
        BodyPartInfo bpInfo;
        bpInfo.name = (i < parsedMdl.bodyPartNames.size()) ? parsedMdl.bodyPartNames[i] : "";
        bpInfo.numModels = parsedMdl.bodyParts[i].nummodels;
        bpInfo.baseIndex = parsedMdl.bodyParts[i].baseIndex;
        for (size_t mi = 0; mi < parsedMdl.modelBodyPartIndices.size(); mi++) {
            if (parsedMdl.modelBodyPartIndices[mi] == static_cast<int>(i)) {
                bpInfo.modelNames.push_back(std::string(parsedMdl.models[mi].name));
            }
        }
        model->bodyParts.push_back(std::move(bpInfo));
    }

    model->numSkinRef = parsedMdl.header.numskinref;
    model->numSkinFamilies = parsedMdl.header.numskinfamilies;
    model->skinTable = parsedMdl.skinTable;

    // Retain authoritative C++ bone data so the Java fallback renderer can fetch
    // identical invBindPose matrices via GmodNativeBridge. Without it the Java
    // skinning path lacks the invBind multiply and scatters rest-pose vertices.
    model->boneInvBindPose = parsedMdl.invBindPose;
    model->boneParent = parsedMdl.boneParent;
    model->boneNames = parsedMdl.boneNames;

    // Parse VVD
    VvdParser::ParsedVvd parsedVvd;
    if (!vvdData.empty()) {
        parsedVvd = VvdParser::parse(vvdData);
    } else {
        throw std::runtime_error("No .vvd file found in " + pkgDir.string());
    }

    // Parse VTX
    VtxParser::ParsedVtx parsedVtx;
    if (!vtxData.empty()) {
        parsedVtx = VtxParser::parse(vtxData);
    } else {
        throw std::runtime_error("No .dx90.vtx file found in " + pkgDir.string());
    }

    // Pre-allocate mesh vectors
    size_t estimatedMeshes = parsedMdl.meshes.size();
    if (estimatedMeshes > 0) {
        model->meshes.reserve(estimatedMeshes);
    }

    // Build meshes from parsed data
    model->meshes = buildMeshes(parsedMdl, parsedVvd, parsedVtx, 0);
    model->minZ = computeMinZ(model->meshes);

    // Build lower LOD meshes
    auto buildLodIfNeeded = [&](int lod, std::vector<MeshData>& target) {
        const auto& lodGroups = VtxParser::getStripGroupsForLod(parsedVtx, lod);
        if (&lodGroups != &parsedVtx.meshStripGroups) {
            auto lodMeshes = buildMeshes(parsedMdl, parsedVvd, parsedVtx, lod);
            if (!lodMeshes.empty()) {
                target = std::move(lodMeshes);
                for (auto& m : target) {
                    m.textureName.clear();
                }
            }
        }
    };
    buildLodIfNeeded(1, model->lodMeshes1);
    buildLodIfNeeded(2, model->lodMeshes2);
    buildLodIfNeeded(3, model->lodMeshes3);

    // Load textures
    if (!materialsDir.empty()) {
        std::unordered_map<std::string, std::string> matToTex;
        std::unordered_map<std::string, VmtInfo> vmtInfoMap;
        std::string defaultTexName;
        std::vector<TextureData> texDataList;
        std::vector<fs::path> texPaths;
        discoverTextures(materialsDir, matToTex, vmtInfoMap, defaultTexName, texDataList, texPaths);

        std::string cdPrefix;
        if (!parsedMdl.cdTextures.empty()) {
            cdPrefix = parsedMdl.cdTextures[0];
            std::replace(cdPrefix.begin(), cdPrefix.end(), '\\', '/');
            if (!cdPrefix.empty() && cdPrefix.back() != '/') cdPrefix += '/';
        }
        std::string cdPrefixLower = toLower(cdPrefix);

        // Build ordered lists
        std::vector<std::string> orderedBaseTexKeys;
        for (auto& [matPath, baseTex] : matToTex) {
            std::string baseLower = toLower(baseTex);
            if (cdPrefixLower.empty() || baseLower.find(cdPrefixLower) == 0) {
                orderedBaseTexKeys.push_back(std::move(baseLower));
            }
        }
        std::sort(orderedBaseTexKeys.begin(), orderedBaseTexKeys.end());

        std::vector<std::string> orderedTexKeys;
        orderedTexKeys.reserve(texDataList.size());
        for (auto& td : texDataList) {
            std::string lowerPath = toLower(td.name);
            if (cdPrefixLower.empty() || lowerPath.find(cdPrefixLower) == 0) {
                orderedTexKeys.push_back(td.name);
            }
        }
        std::sort(orderedTexKeys.begin(), orderedTexKeys.end());

        // Build index-based texture lookup for fast access
        std::unordered_map<std::string, int> texNameToIdx;
        texNameToIdx.reserve(texDataList.size());
        for (int i = 0; i < static_cast<int>(texDataList.size()); i++) {
            texNameToIdx[toLower(texDataList[i].name)] = i;
        }

        // Index model->textureData by the source texDataList slot. Several meshes
        // routinely share one material (e.g. mat9 is used by 11 meshes); the source
        // entry must not be std::move'd out, or every mesh after the first sees an
        // empty rgbaData and falls through to the white 1x1 fallback texture.
        // Reusing the slot also keeps one RGBA copy per texture instead of one per
        // mesh (a 4096x4096 sheet would otherwise be duplicated 11 times).
        std::unordered_map<int, int> texDataSlotToModelIdx;
        texDataSlotToModelIdx.reserve(texDataList.size());

        // Was the slot's texture already taken into the model (and therefore
        // moved out of texDataList)? Then it is usable by every later mesh too.
        auto slotConsumed = [&](int slot) {
            return texDataSlotToModelIdx.find(slot) != texDataSlotToModelIdx.end();
        };
        // Slot usable = pixels are present already, or decode them on demand.
        // Stands in for the old eager `!texDataList[i].rgbaData.empty()` test:
        // a decode failure still reports false, so callers fall through to the
        // next fallback exactly as before.
        auto slotUsable = [&](int slot) -> bool {
            if (slot < 0 || slot >= static_cast<int>(texDataList.size())) return false;
            if (slotConsumed(slot)) return true;
            return ensureTextureDecoded(texDataList[slot], texPaths[slot]);
        };

        auto addTexture = [&](int srcSlot) -> int {
            auto it = texDataSlotToModelIdx.find(srcSlot);
            if (it != texDataSlotToModelIdx.end()) return it->second;
            int idx = static_cast<int>(model->textureData.size());
            // Move, not copy: the load-time slot is done after this (its pixels
            // now live in the model), so a 64 MiB sheet is never held twice.
            model->textureData.push_back(std::move(texDataList[srcSlot]));
            model->textures.push_back({0, 0, 0});
            texDataSlotToModelIdx.emplace(srcSlot, idx);
            return idx;
        };

        // Map mesh textures
        int numMeshes = static_cast<int>(model->meshes.size());
        for (int meshIdx = 0; meshIdx < numMeshes; meshIdx++) {
            auto& mesh = model->meshes[meshIdx];

            int texIndex = 0;
            // Pair by the SOURCE MDL mesh index, not by the position in
            // model->meshes: buildMeshes drops shadowOnly bodygroup variants
            // (31 emitted vs 42 in the MDL), so the two index spaces desync
            // after the first skipped mesh and materials get shifted onto the
            // wrong meshes. srcMeshIdx is -1 on the SMD / fallback path.
            int srcMeshIdx = mesh.srcMeshIdx >= 0 ? mesh.srcMeshIdx : meshIdx;
            if (srcMeshIdx < static_cast<int>(parsedMdl.meshes.size())) {
                int materialIdx = parsedMdl.meshes[srcMeshIdx].material;
                texIndex = materialIdx;
                if (!parsedMdl.skinTable.empty() && parsedMdl.header.numskinref > 0) {
                    int wrapped = materialIdx % parsedMdl.header.numskinref;
                    if (wrapped >= 0 && wrapped < static_cast<int>(parsedMdl.skinTable.size())) {
                        texIndex = parsedMdl.skinTable[wrapped];
                    }
                }
            }

            bool textureFound = false;

            // Try matching by cdtexture-indexed material names from MDL texture list
            if (texIndex >= 0 && texIndex < static_cast<int>(parsedMdl.textureNames.size())) {
                std::string texName = toLower(parsedMdl.textureNames[texIndex]);
                std::replace(texName.begin(), texName.end(), '\\', '/');

                // Try exact match with cd prefix
                std::string fullTexName = cdPrefixLower + texName;
                auto texIt = texNameToIdx.find(fullTexName);
                if (texIt == texNameToIdx.end()) {
                    texIt = texNameToIdx.find(texName);
                }
                if (texIt == texNameToIdx.end()) {
                    // Partial match
                    for (auto& [k, vi] : texNameToIdx) {
                        if (k.find(texName) != std::string::npos || texName.find(k) != std::string::npos) {
                            texIt = texNameToIdx.find(k);
                            break;
                        }
                    }
                }

                if (texIt != texNameToIdx.end() && slotUsable(texIt->second)) {
                    int texDataIdx = addTexture(texIt->second);
                    model->meshTextureMap[meshIdx] = texDataIdx;
                    mesh.textureName = texName;

                    // Apply color tint and rendering flags from VMT
                    for (auto& [matKey, vmtInfo] : vmtInfoMap) {
                        std::string btLower = toLower(vmtInfo.baseTexture);
                        std::replace(btLower.begin(), btLower.end(), '\\', '/');
                        if (btLower == texName || toLower(texName).find(btLower) != std::string::npos) {
                            if (vmtInfo.hasColorTint) {
                                mesh.colorTint[0] = vmtInfo.colorTint[0];
                                mesh.colorTint[1] = vmtInfo.colorTint[1];
                                mesh.colorTint[2] = vmtInfo.colorTint[2];
                                mesh.colorTint[3] = vmtInfo.colorTint[3];
                            }
                            mesh.translucent = vmtInfo.translucent;
                            mesh.alphaTest = vmtInfo.alphaTest;
                            mesh.noCull = vmtInfo.noCull;
                            mesh.renderMode = inferRenderMode(vmtInfo);
                            break;
                        }
                    }
                    textureFound = true;
                }
            }

            // Fallback: Use cd-prefixed base texture keys
            if (!textureFound && !orderedBaseTexKeys.empty()) {
                int idx = texIndex >= 0 ? texIndex % static_cast<int>(orderedBaseTexKeys.size()) : 0;
                const std::string& btPath = orderedBaseTexKeys[idx];

                auto texIt = texNameToIdx.find(btPath);
                if (texIt == texNameToIdx.end()) {
                    for (auto& [k, vi] : texNameToIdx) {
                        if (k.find(btPath) != std::string::npos || btPath.find(k) != std::string::npos) {
                            texIt = texNameToIdx.find(k);
                            break;
                        }
                    }
                }

                if (texIt != texNameToIdx.end() && slotUsable(texIt->second)) {
                    int texDataIdx = addTexture(texIt->second);
                    model->meshTextureMap[meshIdx] = texDataIdx;
                    mesh.textureName = btPath;
                    textureFound = true;
                }
            }

            // Fallback: Use texture index to select Nth ordered texture
            if (!textureFound && !orderedTexKeys.empty()) {
                int idx = texIndex >= 0 ? texIndex % static_cast<int>(orderedTexKeys.size())
                                        : meshIdx % static_cast<int>(orderedTexKeys.size());
                const std::string& texKey = orderedTexKeys[idx];
                auto texIt = texNameToIdx.find(toLower(texKey));
                if (texIt != texNameToIdx.end() && slotUsable(texIt->second)) {
                    int texDataIdx = addTexture(texIt->second);
                    model->meshTextureMap[meshIdx] = texDataIdx;
                    mesh.textureName = texKey;
                }
            }
        }
    }

    return model;
}

// SMD fallback loader
std::unique_ptr<ModelLoader::LoadedModel> ModelLoader::loadFromSmd(
    const fs::path& pkgDir,
    const fs::path& smdPath,
    const fs::path& materialsDir)
{
    auto model = std::make_unique<LoadedModel>();
    model->name = smdPath.stem().string();
    model->modelScale = 1.0f;
    model->hasSkinData = false;
    model->minZ = 0.0f;
    model->fallbackTexture = 0;

    // Parse SMD file
    struct SmdBone { std::string name; int parent; };
    struct SmdVertex { float x, y, z, nx, ny, nz, u, v; int bone; };
    struct SmdTriangle { SmdVertex verts[3]; std::string material; };

    std::vector<SmdBone> smdBones;
    std::vector<SmdTriangle> smdTriangles;

    std::ifstream file(smdPath);
    if (!file) throw std::runtime_error("Cannot open SMD file: " + smdPath.string());

    std::string line;
    int section = 0;
    int version = 0;
    while (std::getline(file, line)) {
        auto trim = [](std::string& s) {
            s.erase(0, s.find_first_not_of(" \t\r"));
            s.erase(s.find_last_not_of(" \t\r") + 1);
        };
        trim(line);

        if (line.empty() || line[0] == '#') continue;

        if (line == "version 1") { version = 1; continue; }
        if (line == "nodes") { section = 1; continue; }
        if (line == "skeleton") { section = 2; continue; }
        if (line == "triangles") { section = 3; continue; }
        if (line == "end") { section = 0; continue; }

        if (section == 1) {
            // nodes: id parent "name"
            std::istringstream iss(line);
            int id, parent;
            std::string name;
            char quote;
            iss >> id >> parent >> quote;
            std::getline(iss, name, '"');
            if (!name.empty()) {
                if (static_cast<int>(smdBones.size()) <= id) smdBones.resize(id + 1);
                smdBones[id] = {name, parent};
            }
        } else if (section == 3) {
            // triangles: material
            std::string material = line;
            SmdTriangle tri;
            tri.material = material;
            for (int i = 0; i < 3; i++) {
                if (!std::getline(file, line)) break;
                trim(line);
                std::istringstream viss(line);
                SmdVertex& v = tri.verts[i];
                int boneRef;
                viss >> boneRef >> v.x >> v.y >> v.z >> v.nx >> v.ny >> v.nz >> v.u >> v.v;
                v.bone = boneRef;
            }
            smdTriangles.push_back(std::move(tri));
        }
    }

    if (smdTriangles.empty())
        throw std::runtime_error("SMD file has no triangles: " + smdPath.string());

    // Build meshes from triangles
    std::unordered_map<std::string, std::vector<MeshVertex>> meshVerts;
    std::unordered_map<std::string, std::vector<uint32_t>> meshIndices;
    std::unordered_map<std::string, int> meshCounts;
    int globalIdx = 0;

    for (auto& tri : smdTriangles) {
        auto& verts = meshVerts[tri.material];
        auto& indices = meshIndices[tri.material];

        for (int i = 0; i < 3; i++) {
            SmdVertex& sv = tri.verts[i];
            MeshVertex mv;
            // Source -> Minecraft coordinate conversion
            mv.x = -sv.y; mv.y = sv.z; mv.z = sv.x;
            mv.nx = -sv.ny; mv.ny = sv.nz; mv.nz = sv.nx;
            mv.u = sv.u; mv.v = 1.0f - sv.v;
            verts.push_back(mv);
            indices.push_back(static_cast<uint32_t>(verts.size() - 1));
        }
    }

    // Load textures if materials directory exists
    fs::path smdMaterialsDir = materialsDir;
    if (smdMaterialsDir.empty()) {
        smdMaterialsDir = pkgDir / "materials";
        if (!fs::exists(smdMaterialsDir)) {
            fs::path ancestor = pkgDir.parent_path();
            while (!ancestor.empty()) {
                fs::path candidate = ancestor / "materials";
                if (fs::exists(candidate)) {
                    smdMaterialsDir = candidate;
                    break;
                }
                ancestor = ancestor.parent_path();
            }
        }
    }

    if (!smdMaterialsDir.empty() && fs::exists(smdMaterialsDir)) {
        std::unordered_map<std::string, std::string> matToTex;
        std::unordered_map<std::string, VmtInfo> vmtInfoMap;
        std::string defaultTexName;
        std::vector<TextureData> texDataList;
        std::vector<fs::path> texPaths;
        discoverTextures(smdMaterialsDir, matToTex, vmtInfoMap, defaultTexName, texDataList, texPaths);

        std::unordered_map<std::string, int> texNameToIdx;
        for (int i = 0; i < static_cast<int>(texDataList.size()); i++) {
            texNameToIdx[toLower(texDataList[i].name)] = i;
        }
        // Same slot-keyed dedupe the MDL path uses: one RGBA per sheet even when
        // many SMD materials resolve to it (and no re-decode of a moved-out slot).
        std::unordered_map<int, int> smdSlotToModelIdx;

        for (auto& [material, verts] : meshVerts) {
            if (verts.empty()) continue;
            MeshData mesh;
            mesh.vertices = std::move(verts);

            std::string matLower = toLower(material);
            // Try to find matching texture
            auto texIt = texNameToIdx.find(matLower);
            if (texIt == texNameToIdx.end()) {
                for (auto& [k, vi] : texNameToIdx) {
                    if (k.find(matLower) != std::string::npos || matLower.find(k) != std::string::npos) {
                        texIt = texNameToIdx.find(k);
                        break;
                    }
                }
            }
            if (texIt != texNameToIdx.end()) {
                int slot = texIt->second;
                bool usable = slot >= 0 && slot < static_cast<int>(texDataList.size()) &&
                    (smdSlotToModelIdx.find(slot) != smdSlotToModelIdx.end() ||
                     ensureTextureDecoded(texDataList[slot], texPaths[slot]));
                if (usable) {
                    auto got = smdSlotToModelIdx.find(slot);
                    if (got == smdSlotToModelIdx.end()) {
                        int modelIdx = static_cast<int>(model->textureData.size());
                        model->textureData.push_back(std::move(texDataList[slot]));
                        model->textures.push_back({0, 0, 0});
                        smdSlotToModelIdx.emplace(slot, modelIdx);
                    }
                    mesh.textureName = matLower;
                }
            }

            auto vmtIt = vmtInfoMap.find(matLower);
            if (vmtIt == vmtInfoMap.end()) {
                for (auto& [k, vi] : vmtInfoMap) {
                    std::string keyLower = ModelLoader::toLower(k);
                    if (keyLower.find(matLower) != std::string::npos || matLower.find(keyLower) != std::string::npos) {
                        vmtIt = vmtInfoMap.find(k);
                        break;
                    }
                }
            }
            if (vmtIt != vmtInfoMap.end()) {
                mesh.renderMode = inferRenderMode(vmtIt->second);
            }

            mesh.indices = std::move(meshIndices[material]);
            model->meshes.push_back(std::move(mesh));
        }
    } else {
        for (auto& [material, verts] : meshVerts) {
            if (verts.empty()) continue;
            MeshData mesh;
            mesh.vertices = std::move(verts);
            mesh.indices = std::move(meshIndices[material]);
            model->meshes.push_back(std::move(mesh));
        }
    }

    model->minZ = computeMinZ(model->meshes);
    return model;
}

std::vector<MeshData> ModelLoader::buildMeshes(
    const MdlParser::ParsedMdl& mdl,
    const VvdParser::ParsedVvd& vvd,
    const VtxParser::ParsedVtx& vtx,
    int lodLevel,
    const std::vector<int>& bodyGroupChoices
) {
    std::vector<MeshData> result;

    const auto& vvdVerts = vvd.vertices;

    // Build bind-pose bone transforms for skinning (Phase 1: no animation, use bind pose).
    // These are WORLD bind matrices (pose-to-bone concatenated up the parent chain),
    // paired with the matching world-space invBindPose from mdl_parser so that
    // boneTransforms[i] * invBindPose[i] = identity at the rest pose.
    int numBones = static_cast<int>(mdl.invBindPose.size());
    std::vector<Matrix4x4> boneTransforms(numBones);
    std::vector<Matrix4x4> bindWorld(numBones);
    for (int i = 0; i < numBones; i++) {
        Matrix4x4 local = Matrix4x4::from3x4(mdl.bones[i].poseToBone);
        int parent = mdl.bones[i].parent;
        if (parent >= 0 && parent < numBones) {
            bindWorld[i] = Matrix4x4::multiply(bindWorld[parent], local);
        } else {
            bindWorld[i] = local;
        }
        boneTransforms[i] = bindWorld[i];
    }

    if (vvdVerts.empty()) {
        std::cerr << "[MeshBuilder] No VVD vertices available for LOD " << lodLevel << std::endl;
        return result;
    }

    // Build a per-VTX-mesh descriptor that stays in LOCKSTEP with the VTX mesh list.
    // The VTX mesh list is ordered (bodypart -> model -> LOD0 mesh), identical to the
    // MDL bodypart/model/mesh nesting, so we walk the same nesting and emit one entry
    // per MDL mesh. This mirrors ModelLoadManager.buildMeshesForLod (Java):
    //   - vvdModelBase : per-model VVD vertex base. When the VVD has no fixup table the
    //     vertices are tightly packed in MDL model order, so the correct base is the
    //     running sum of preceding models' numvertices (NOT model.vertexindex, which is
    //     an offset inside the .mdl file and unrelated to the .vvd layout; using it
    //     pulls every model after the first from the wrong vertex block and mangles the
    //     whole mesh). With a fixup table present we fall back to the model.vertexindex
    //     math (those models need a fixup-aware path resolved per triangle).
    //   - shadowOnly   : bodygroup variants are mutually exclusive alternatives; only
    //     the first model per bodypart emits geometry, later ones advance the cursors
    //     (lockstep) but are skipped so alternatives don't overlap.
    struct MeshInfo { int modelIdx; int vertexOffset; int vvdModelBase; bool shadowOnly; };
    size_t totalMeshes = 0;
    for (const auto& mdlModel : mdl.models) {
        totalMeshes += static_cast<size_t>(mdlModel.nummeshes);
    }
    std::vector<MeshInfo> meshInfos;
    meshInfos.reserve(totalMeshes);

    {
        int meshCounter = 0;
        int numModels = static_cast<int>(mdl.models.size());
        int numMeshes = static_cast<int>(mdl.meshes.size());
        int numBodyParts = static_cast<int>(mdl.bodyParts.size());
        int numVvdVerts = static_cast<int>(vvdVerts.size());
        bool vvdTightlyPacked = vvd.fixups.empty();
        int vvdAccumBase = 0;

        // Determine the chosen sub-model ordinal per bodypart (GMod SetBodygroup).
        // Each bodypart maps to one bodygroup; the choice is the in-bodypart ordinal
        // of the sub-model to render (e.g. Bra vs Bra_up vs Bra_down). Default (or an
        // invalid/empty choice) resolves to the first model with geometry, preserving
        // the historical "first non-empty model per bodypart" behavior.
        std::vector<int> chosenOrdinalPerBp(numBodyParts > 0 ? numBodyParts : 1, 0);
        for (int bpIdx = 0; bpIdx < numBodyParts; bpIdx++) {
            int firstNonEmpty = 0;
            int geometryOrdinal = 0;      // ordinal of models that carry geometry
            int queriedIdx = (static_cast<int>(bodyGroupChoices.size()) > bpIdx &&
                              bodyGroupChoices[bpIdx] >= 0) ? bodyGroupChoices[bpIdx] : -1;
            int chosen = -1;
            // First pass: discover geometry-bearing ordinals so the default equals the
            // first non-empty model and invalid choices fall back to it.
            for (int mi = 0; mi < numModels; mi++) {
                if (mi >= static_cast<int>(mdl.modelBodyPartIndices.size())) continue;
                if (mdl.modelBodyPartIndices[mi] != bpIdx) continue;
                const auto& model = mdl.models[mi];
                if (model.nummeshes > 0) {
                    if (firstNonEmpty == 0) firstNonEmpty = geometryOrdinal;
                    if (chosen < 0) {
                        if (queriedIdx < 0 || geometryOrdinal == queriedIdx) {
                            chosen = geometryOrdinal;
                        }
                    }
                }
                geometryOrdinal++;
            }
            if (chosen < 0) chosen = firstNonEmpty;
            chosenOrdinalPerBp[bpIdx] = chosen;
        }

        for (int bpIdx = 0; bpIdx < numBodyParts; bpIdx++) {
            int ordinalInBp = 0;
            for (int mi = 0; mi < numModels; mi++) {
                if (mi >= static_cast<int>(mdl.modelBodyPartIndices.size())) continue;
                if (mdl.modelBodyPartIndices[mi] != bpIdx) continue;
                const auto& model = mdl.models[mi];

                // Emit geometry only for the chosen sub-model; all other sub-models in
                // this bodygroup are mutually-exclusive alternatives and are skipped.
                bool shadowOnly = (ordinalInBp != chosenOrdinalPerBp[bpIdx]);
                ordinalInBp++;

                int vvdModelBase;
                if (vvdTightlyPacked) {
                    vvdModelBase = vvdAccumBase;
                } else {
                    int rawBase = model.vertexindex - vvd.header.vertexDataStart;
                    if (rawBase < 0) rawBase = 0;
                    vvdModelBase = rawBase / VVD_VERTEX_SIZE;
                }
                if (vvdModelBase < 0) vvdModelBase = 0;
                if (vvdModelBase > numVvdVerts) vvdModelBase = numVvdVerts;

                for (int j = 0; j < model.nummeshes; j++) {
                    MeshInfo info;
                    info.modelIdx = mi;
                    info.vvdModelBase = vvdModelBase;
                    info.shadowOnly = shadowOnly;
                    info.vertexOffset = (meshCounter < numMeshes) ? mdl.meshes[meshCounter].vertexoffset : 0;
                    meshInfos.push_back(info);
                    meshCounter++;
                }

                if (vvdTightlyPacked) {
                    vvdAccumBase += model.numvertices;
                }
            }
        }
    }

    const auto& stripGroupsList = VtxParser::getStripGroupsForLod(vtx, lodLevel);

    // The VTX parser groups strip groups per-MODEL (one inner vector per model,
    // with one StripGroupInfo per mesh in that model), but the MDL/VTX mesh list
    // the walker below iterates is per-MESH (bodypart -> model -> LOD0 mesh, one
    // entry per mesh). Indexing the per-model list with a per-mesh cursor desyncs
    // as soon as any model has more than one mesh (e.g. Face.smd has 2 meshes):
    // every subsequent mesh then pairs the wrong strip group with the wrong
    // vertexOffset/vvdBase and resolves triangles from unrelated VVD regions ->
    // "hand-to-foot" long-edge triangles. Flatten to one entry per mesh, exactly
    // like native_core_bridge.cpp does for the serialized VTX contract.
    std::vector<std::vector<VtxParser::StripGroupInfo>> flatMeshes;
    flatMeshes.reserve(stripGroupsList.size());
    for (const auto& modelGroups : stripGroupsList) {
        for (const auto& meshSg : modelGroups) {
            flatMeshes.push_back(std::vector<VtxParser::StripGroupInfo>{meshSg});
        }
    }

    int vtxMeshCount = static_cast<int>(flatMeshes.size());
    if (vtxMeshCount == 0) {
        std::cerr << "[MeshBuilder] No VTX meshes for LOD " << lodLevel << std::endl;
        return result;
    }

    int numMeshInfos = static_cast<int>(meshInfos.size());
    int totalTris = 0;
    result.reserve(vtxMeshCount);

    for (int meshIdx = 0; meshIdx < vtxMeshCount; meshIdx++) {
        // Skip bodygroup variant meshes (only the first model per bodypart emits geometry).
        if (meshIdx < numMeshInfos && meshInfos[meshIdx].shadowOnly) {
            continue;
        }

        MeshData mesh;

        int vvdBase = 0;
        int vertexOffset = 0;
        if (meshIdx < numMeshInfos) {
            const auto& info = meshInfos[meshIdx];
            vvdBase = info.vvdModelBase;
            vertexOffset = info.vertexOffset;
        }

        int vvdVertexCount = static_cast<int>(vvdVerts.size());
        // Resolve a VTX origMeshVertID to a raw VVD vertex index. Mirrors the Java
        // ModelLoadManager.resolveVvdIndex: when a fixup table is present the VTX id is a
        // sequential index across the concatenation of all fixup vertex blocks, so walk the
        // fixups subtracting each block's count until the id lands inside one, then map it
        // into the raw VVD vertex array via that fixup's sourceVertexID. Without fixups,
        // origMeshVertID is a per-mesh offset and the primary mapping is vvdBase +
        // vertexOffset + id (standard Source semantics); the absolute form is only used
        // as a fallback when base+offset lands out of range (some tools store it that way).
        auto resolveVvdIndex = [&](int origMeshVertId) -> int {
            if (origMeshVertId < 0) return -1;
            if (!vvd.fixups.empty()) {
                int id = origMeshVertId;
                for (const auto& f : vvd.fixups) {
                    if (f.numVertexes <= 0) continue;
                    if (id < f.numVertexes) {
                        int raw = f.sourceVertexID + id;
                        return (raw >= 0 && raw < vvdVertexCount) ? raw : -1;
                    }
                    id -= f.numVertexes;
                }
                return -1;
            }
            int adjusted = vvdBase + vertexOffset + origMeshVertId;
            if (adjusted >= 0 && adjusted < vvdVertexCount) {
                return adjusted;
            }
            if (origMeshVertId >= 0 && origMeshVertId < vvdVertexCount) {
                return origMeshVertId;
            }
            return -1;
        };

        const auto& stripGroups = flatMeshes[meshIdx];
        size_t estimatedVerts = 0;
        size_t estimatedIndices = 0;
        for (const auto& sg : stripGroups) {
            for (const auto& strip : sg.strips) {
                estimatedIndices += strip.indices.size();
            }
        }
        mesh.vertices.reserve(estimatedIndices);
        mesh.indices.reserve(estimatedIndices / 3);

        for (const auto& sg : stripGroups) {
            if (sg.vertices.empty() || sg.strips.empty()) continue;
            size_t numVerts = sg.vertices.size();

            for (const auto& strip : sg.strips) {
                size_t idxSize = strip.indices.size();
                for (size_t i = 0; i + 2 < idxSize; i += 3) {
                    uint32_t ci0 = strip.indices[i];
                    uint32_t ci1 = strip.indices[i + 1];
                    uint32_t ci2 = strip.indices[i + 2];

                    if (ci0 >= numVerts || ci1 >= numVerts || ci2 >= numVerts) continue;

                    int vvdIdx0 = resolveVvdIndex(sg.vertices[ci0].origMeshVertID);
                    int vvdIdx1 = resolveVvdIndex(sg.vertices[ci1].origMeshVertID);
                    int vvdIdx2 = resolveVvdIndex(sg.vertices[ci2].origMeshVertID);

                    if (vvdIdx0 < 0 || vvdIdx1 < 0 || vvdIdx2 < 0) continue;

                    auto addVert = [&](const StudioVertexExt& sv) {
                        SkinnedVertex sk;
                        if (numBones > 0 && mdl.invBindPose.size() == static_cast<size_t>(numBones)) {
                            skinVertex(sv, boneTransforms.data(), mdl.invBindPose.data(), numBones, sk);
                        } else {
                            sk.x = sv.x; sk.y = sv.y; sk.z = sv.z;
                            sk.nx = sv.nx; sk.ny = sv.ny; sk.nz = sv.nz;
                            sk.u = sv.u; sk.v = sv.v;
                        }
                        MeshVertex mv;
                        mv.x = -sk.y; mv.y = sk.z; mv.z = sk.x;
                        mv.nx = -sk.ny; mv.ny = sk.nz; mv.nz = sk.nx;
                        mv.u = sk.u;
                        mv.v = 1.0f - sk.v;
                        mesh.vertices.push_back(mv);
                    };

                    addVert(vvdVerts[vvdIdx0]);
                    addVert(vvdVerts[vvdIdx1]);
                    addVert(vvdVerts[vvdIdx2]);

                    uint32_t baseIdx = static_cast<uint32_t>(mesh.vertices.size()) - 3;
                    mesh.indices.push_back(baseIdx);
                    mesh.indices.push_back(baseIdx + 1);
                    mesh.indices.push_back(baseIdx + 2);
                    totalTris++;
                }
            }
        }

        if (!mesh.indices.empty()) {
            // Remember which source MDL mesh this is: shadowOnly variants are
            // skipped above, so the index in `result` diverges from the index
            // in ParsedMdl::meshes and material lookup must use the source one.
            mesh.srcMeshIdx = meshIdx;
            result.push_back(std::move(mesh));
        }
    }

    // Fallback for empty VTX
    if (result.empty() && vvdVerts.size() >= 3) {
        MeshData fallback;
        int vvdCount = static_cast<int>(vvdVerts.size());
        fallback.vertices.reserve(vvdCount);
        fallback.indices.reserve(vvdCount / 3);
        int count = 0;

        auto skinOrCopy = [&](const StudioVertexExt& sv, SkinnedVertex& sk) {
            if (numBones > 0 && mdl.invBindPose.size() == static_cast<size_t>(numBones)) {
                skinVertex(sv, boneTransforms.data(), mdl.invBindPose.data(), numBones, sk);
            } else {
                sk.x = sv.x; sk.y = sv.y; sk.z = sv.z;
                sk.nx = sv.nx; sk.ny = sv.ny; sk.nz = sv.nz;
                sk.u = sv.u; sk.v = sv.v;
            }
        };

        for (int i = 0; i + 2 < vvdCount; i++) {
            const auto& v0 = vvdVerts[i];
            const auto& v1 = vvdVerts[i + 1];
            const auto& v2 = vvdVerts[i + 2];

            SkinnedVertex sk0, sk1, sk2;
            skinOrCopy(v0, sk0);
            skinOrCopy(v1, sk1);
            skinOrCopy(v2, sk2);

            MeshVertex mv0, mv1, mv2;
            mv0.x = -sk0.y; mv0.y = sk0.z; mv0.z = sk0.x;
            mv0.nx = -sk0.ny; mv0.ny = sk0.nz; mv0.nz = sk0.nx;
            mv0.u = sk0.u; mv0.v = 1.0f - sk0.v;

            mv1.x = -sk1.y; mv1.y = sk1.z; mv1.z = sk1.x;
            mv1.nx = -sk1.ny; mv1.ny = sk1.nz; mv1.nz = sk1.nx;
            mv1.u = sk1.u; mv1.v = 1.0f - sk1.v;

            mv2.x = -sk2.y; mv2.y = sk2.z; mv2.z = sk2.x;
            mv2.nx = -sk2.ny; mv2.ny = sk2.nz; mv2.nz = sk2.nx;
            mv2.u = sk2.u; mv2.v = 1.0f - sk2.v;

            if (i % 2 == 0) {
                fallback.vertices.push_back(mv0);
                fallback.vertices.push_back(mv1);
                fallback.vertices.push_back(mv2);
            } else {
                fallback.vertices.push_back(mv1);
                fallback.vertices.push_back(mv0);
                fallback.vertices.push_back(mv2);
            }
            uint32_t base = static_cast<uint32_t>(fallback.vertices.size()) - 3;
            fallback.indices.push_back(base);
            fallback.indices.push_back(base + 1);
            fallback.indices.push_back(base + 2);
            count++;
        }
        if (!fallback.indices.empty()) {
            result.push_back(std::move(fallback));
        }
    }

    return result;
}

float ModelLoader::computeMinZ(const std::vector<MeshData>& meshes) {
    // Start at +inf, not 0: with 0 as the initial value a model whose lowest
    // vertex sits above the origin returns 0 (never corrected -> it floats
    // that far above the ground) and any model with minY>0 is treated as
    // already planted. Only clamp back to 0 when the model is empty.
    float minZ = std::numeric_limits<float>::max();
    for (const auto& mesh : meshes) {
        for (const auto& v : mesh.vertices) {
            if (v.y < minZ) minZ = v.y;
        }
    }
    return (minZ == std::numeric_limits<float>::max()) ? 0.0f : minZ;
}