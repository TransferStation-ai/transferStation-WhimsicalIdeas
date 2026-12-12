#ifndef VTF_ENCODER_H
#define VTF_ENCODER_H

#include <cstdint>
#include <cstddef>
#include <vector>

namespace vtf {

// RGBA8 -> DXT5/BC3 block compression (16 bytes per 4x4 block, alpha plane
// first). Endpoint selection is the plain per-block min/max ("default"
// quality) - good enough for runtime transcoding of uncompressed VTF sheets
// (Phase-B5). `rgba` is top-down row-major, exactly what VtfDecoder::decode
// produces and what glCompressedTexImage2D expects. Handles non-multiple-of-4
// dimensions by clamping edge samples.
std::vector<uint8_t> encodeDXT5(const uint8_t* rgba, int width, int height);

} // namespace vtf

#endif // VTF_ENCODER_H
