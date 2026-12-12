#include "vtf_encoder.h"
#include <algorithm>
#include <cstring>

namespace vtf {

namespace {

inline uint16_t to565(int r, int g, int b) {
    return static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

inline void expand565(uint16_t c, int& r, int& g, int& b) {
    r = ((c >> 11) & 31) * 255 / 31;
    g = ((c >> 5) & 63) * 255 / 63;
    b = (c & 31) * 255 / 31;
}

// blockPx: 16 pixels, row-major (y*4+x), RGBA.
void encodeBlock(const uint8_t blockPx[16][4], uint8_t* out) {
    // --- alpha plane: 8 bytes, DXT5/BC3 layout puts alpha FIRST ---
    int amin = 255, amax = 0;
    for (int i = 0; i < 16; i++) {
        amin = std::min(amin, (int)blockPx[i][3]);
        amax = std::max(amax, (int)blockPx[i][3]);
    }
    out[0] = static_cast<uint8_t>(amax);
    out[1] = static_cast<uint8_t>(amin);
    int aidx[16] = {0};
    if (amax != amin) {
        // 8-entry table: a0, a1, then 6 values interpolating a0->a1
        int atab[8];
        atab[0] = amax;
        atab[1] = amin;
        for (int i = 0; i < 6; i++)
            atab[2 + i] = ((6 - i) * amax + (i + 1) * amin) / 7;
        for (int i = 0; i < 16; i++) {
            int a = blockPx[i][3], best = 0, bd = 1 << 30;
            for (int e = 0; e < 8; e++) {
                int d = a - atab[e];
                d = d * d;
                if (d < bd) { bd = d; best = e; }
            }
            aidx[i] = best;
        }
    }
    uint64_t abits = 0;
    for (int i = 0; i < 16; i++) abits |= static_cast<uint64_t>(aidx[i]) << (i * 3);
    for (int i = 0; i < 6; i++) out[2 + i] = static_cast<uint8_t>((abits >> (8 * i)) & 0xFF);

    // --- color plane: 8 bytes, always the 4-color mode in BC3 ---
    int rmin = 255, gmin = 255, bmin = 255, rmax = 0, gmax = 0, bmax = 0;
    for (int i = 0; i < 16; i++) {
        rmin = std::min(rmin, (int)blockPx[i][0]);
        gmin = std::min(gmin, (int)blockPx[i][1]);
        bmin = std::min(bmin, (int)blockPx[i][2]);
        rmax = std::max(rmax, (int)blockPx[i][0]);
        gmax = std::max(gmax, (int)blockPx[i][1]);
        bmax = std::max(bmax, (int)blockPx[i][2]);
    }
    uint16_t c0 = to565(rmax, gmax, bmax);
    uint16_t c1 = to565(rmin, gmin, bmin);
    if (c0 == c1) c1 = (c0 > 0) ? static_cast<uint16_t>(c0 - 1) : 1;

    int pal[4][3];
    expand565(c0, pal[0][0], pal[0][1], pal[0][2]);
    expand565(c1, pal[1][0], pal[1][1], pal[1][2]);
    for (int ch = 0; ch < 3; ch++) {
        pal[2][ch] = (2 * pal[0][ch] + pal[1][ch]) / 3;
        pal[3][ch] = (pal[0][ch] + 2 * pal[1][ch]) / 3;
    }

    uint32_t cidx = 0;
    for (int i = 0; i < 16; i++) {
        int best = 0, bd = 1 << 30;
        for (int e = 0; e < 4; e++) {
            int dr = (int)blockPx[i][0] - pal[e][0];
            int dg = (int)blockPx[i][1] - pal[e][1];
            int db = (int)blockPx[i][2] - pal[e][2];
            int d = dr * dr + dg * dg + db * db;
            if (d < bd) { bd = d; best = e; }
        }
        cidx |= static_cast<uint32_t>(best) << (i * 2);
    }
    out[8]  = static_cast<uint8_t>(c0 & 0xFF);
    out[9]  = static_cast<uint8_t>(c0 >> 8);
    out[10] = static_cast<uint8_t>(c1 & 0xFF);
    out[11] = static_cast<uint8_t>(c1 >> 8);
    for (int i = 0; i < 4; i++) out[12 + i] = static_cast<uint8_t>((cidx >> (8 * i)) & 0xFF);
}

} // namespace

std::vector<uint8_t> encodeDXT5(const uint8_t* rgba, int width, int height) {
    if (!rgba || width <= 0 || height <= 0) return {};
    const int bw = (width + 3) / 4;
    const int bh = (height + 3) / 4;
    std::vector<uint8_t> out(static_cast<size_t>(bw) * bh * 16);
    uint8_t patch[16][4];
    for (int by = 0; by < bh; by++) {
        for (int bx = 0; bx < bw; bx++) {
            for (int y = 0; y < 4; y++) {
                int sy = std::min(by * 4 + y, height - 1);
                for (int x = 0; x < 4; x++) {
                    int sx = std::min(bx * 4 + x, width - 1);
                    const uint8_t* p = rgba + ((size_t)sy * width + sx) * 4;
                    uint8_t* q = patch[y * 4 + x];
                    q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; q[3] = p[3];
                }
            }
            encodeBlock(patch, &out[(static_cast<size_t>(by) * bw + bx) * 16]);
        }
    }
    return out;
}

} // namespace vtf
