#pragma once
#include "services/kiln_map.h"
#include <cmath>

namespace worst_map {
// Pixel bounds include the entire 14px glyph, including the letterboxed clip.
inline bool project(const KilnMapView& v, float width, float height, double x, double z,
                    float& px, float& py) {
    if (!(x >= 0 && x <= v.world_width && z >= 0 && z <= v.world_depth &&
          v.world_width > 0 && v.world_depth > 0 && v.pixels_per_unit > 0 &&
          v.map_width > 0 && v.map_height > 0 && width > 0 && height > 0)) return false;
    float span_x = v.viewport_width + 2 * v.viewport_x;
    float span_y = v.viewport_height + 2 * v.viewport_y;
    if (!(span_x > 0 && span_y > 0)) return false;
    float sx = width / span_x, sy = height / span_y;
    auto pixel_x = [&](double u) { return float((v.viewport_x + u * v.pixels_per_unit) * sx); };
    auto pixel_y = [&](double u) { return float((v.viewport_y + u * v.pixels_per_unit) * sy); };
    px = pixel_x(v.map_x + x / v.world_width * v.map_width);
    py = pixel_y(v.map_y + (1 - z / v.world_depth) * v.map_height);
    return px >= 7 && px <= width - 7 && py >= 7 && py <= height - 7 &&
           px >= pixel_x(v.clip_x) + 7 && px <= pixel_x(v.clip_x + v.clip_width) - 7 &&
           py >= pixel_y(v.clip_y) + 7 && py <= pixel_y(v.clip_y + v.clip_height) - 7;
}
}
