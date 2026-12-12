#ifndef VTF_DECODER_H
#define VTF_DECODER_H

#include <vector>
#include <cstdint>
#include <string>

namespace vtf {

constexpr int VTF_SIGNATURE = 0x00465456;

// IMAGE_FORMAT_* values glCompressedTexImage2D can take directly (S3TC).
constexpr int FORMAT_DXT1 = 13;
constexpr int FORMAT_DXT3 = 14;
constexpr int FORMAT_DXT5 = 15;
inline bool isS3tcFormat(int format) {
    return format == FORMAT_DXT1 || format == FORMAT_DXT3 || format == FORMAT_DXT5;
}

class VtfDecoder {
public:
    struct DecodedTexture {
        int width = 0;
        int height = 0;
        int format = 0;
        std::vector<uint8_t> rgbaData;
        std::vector<uint8_t> paletteData; // For P8 format
    };

    // Zero-copy locate of a VTF mip chain (Phase-B compressed direct upload).
    // Header/resource-table parsing is the exact code path decode() uses, but
    // pixels are never decoded: mips[i] indexes into the caller's buffer.
    struct MipLevel {
        int width = 0;
        int height = 0;
        size_t offset = 0; // absolute byte offset of frame 0 within the buffer
        size_t size = 0;   // per-frame byte size at this level
    };
    struct CompressedView {
        int width = 0;
        int height = 0;
        int format = 0;     // IMAGE_FORMAT_* (13=DXT1, 14=DXT3, 15=DXT5, ...)
        int mipCount = 0;
        int frames = 1;
        bool mip0Zlib = false; // decode()'s 0x78 heuristic hit -> must fall back to decode()
        std::vector<MipLevel> mips; // mips[0] = full resolution
    };
    static CompressedView extractCompressed(const uint8_t* data, size_t size);

    static DecodedTexture decode(const std::vector<uint8_t>& data);
    static DecodedTexture decodeFile(const std::string& path);

    // Format utilities
    static int computeImageDataSize(int w, int h, int format);
    static bool isBlockCompressed(int format);
    static int getBlockSize(int format);
    static int getBytesPerPixel(int format);

private:
    // Zlib decompression
    static std::vector<uint8_t> decompressZlib(const uint8_t* data, size_t size);

    // DXT decoders
    static void decodeDXT1(const uint8_t* data, size_t rawSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeDXT3(const uint8_t* data, size_t rawSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeDXT5(const uint8_t* data, size_t rawSize, int width, int height, std::vector<uint8_t>& rgba);

    // BC6H and BC7 decoders
    static void decodeBC6H(const uint8_t* data, size_t rawSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeBC7(const uint8_t* data, size_t rawSize, int width, int height, std::vector<uint8_t>& rgba);

    // Raw format decoders
    static void decodeRawRGBA(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba, int format);
    static void decodeI8(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeIA88(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeA8(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeRGB565(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeBGR565(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeBGRA5551(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba, bool ignoreAlpha);
    static void decodeBGRA4444(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeP8(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba, std::vector<uint8_t>& palette);

    // Floating point decoders
    static void decodeRGBA16F(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeRGB32F(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeRGBA16161616(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);
    static void decodeRGBA32323232F(const uint8_t* data, size_t srcSize, int width, int height, std::vector<uint8_t>& rgba);

    // Half-float conversion
    static float halfToFloat(uint16_t half);
    static uint8_t floatToUint8(float f);

    // Color interpolation helpers
    static uint32_t lerpColorDXT(uint32_t c0, uint32_t c1, int t);
    static uint32_t lerpColorDXTHalf(uint32_t c0, uint32_t c1);
    static void rgb565To888(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b);
};

} // namespace vtf

#endif // VTF_DECODER_H
