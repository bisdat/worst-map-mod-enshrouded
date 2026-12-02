#pragma once
#include "services/kiln_map.h"
#include <algorithm>
#include <cmath>

namespace worst_map {
struct MapPanel { float x, y, w, h; };

// Work in the game's UI units. Retain only the central portion of its measured
// map panel, inside all four native vignette strips and the visible world.
inline bool map_interior(KilnMapView& v, MapPanel p) {
    if (!(std::isfinite(p.x) && std::isfinite(p.y) && p.w > 800 && p.h > 400 &&
          p.x >= 0 && p.y >= 0 && p.x+p.w <= v.canvas_width+1 &&
          p.y+p.h <= v.canvas_height+1 && v.pixels_per_unit > 0 &&
          v.viewport_width > 0 && v.viewport_height > 0)) return false;
    const float dx = std::max(400.f, p.w * .4f);
    const float dy = std::max(200.f, p.h * .4f);
    float left = std::max({p.x+dx, v.map_x, 0.f});
    float top = std::max({p.y+dy, v.map_y, 0.f});
    float right = std::min({p.x+p.w-dx, v.map_x+v.map_width, v.viewport_width/v.pixels_per_unit});
    float bottom = std::min({p.y+p.h-dy, v.map_y+v.map_height, v.viewport_height/v.pixels_per_unit});
    if (!(right > left && bottom > top)) return false;
    v.clip_x=left; v.clip_y=top; v.clip_width=right-left; v.clip_height=bottom-top;
    return true;
}
}
