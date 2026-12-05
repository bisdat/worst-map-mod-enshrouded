#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace explored_pins {
// The game's fog is tiled in 32 by 32 texels. Each texel covers eight metres.
inline bool At(const uint8_t* bitmap, float depth, uint32_t tilesX, uint32_t tilesZ,
               uint64_t tileCount, int32_t x, int32_t z) {
    if (!bitmap || !tilesX || !tilesZ || tilesX > 256 || tilesZ > 256 ||
        tileCount < static_cast<uint64_t>(tilesX) * tilesZ || !std::isfinite(depth) || depth <= 0)
        return false;
    const double south = static_cast<double>(depth) - z;
    if (x < 0 || static_cast<uint32_t>(x) >= tilesX * 256 || south < 0 || south >= tilesZ * 256)
        return false;
    const uint32_t px = static_cast<uint32_t>(x) / 8, py = static_cast<uint32_t>(south) / 8;
    const size_t tile = (py / 32) * tilesX + px / 32;
    return bitmap[tile * 1024 + (py % 32) * 32 + px % 32] >= 64;
}
}
