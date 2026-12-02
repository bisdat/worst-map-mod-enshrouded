#pragma once
#include "projection.h"
#include <array>
#include <algorithm>
#include <cmath>

namespace worst_map {
struct MapPanel { float x, y, w, h; };

// Work in the game's UI units. Retain only the central portion of its measured
// map panel, inside all four native vignette strips and the visible world.
inline bool map_interior(KilnMapView& v, MapPanel p) {
    if (!(valid_map(v) && std::isfinite(v.canvas_width) && std::isfinite(v.canvas_height) &&
          std::isfinite(p.w) && std::isfinite(p.h) && std::isfinite(p.x) && std::isfinite(p.y) && p.w > 800 && p.h > 400 &&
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

// Candidate region containing the display center. Every cut only shrinks it.
// Treat absent/invalid measurements and a covered center as unavailable.
inline PixelBounds center_region(PixelBounds region, float cx, float cy, const MapPixels& m,
                                 const std::array<MapPanel,4>& controls) {
    if (!m.valid() || !region.valid()) return {};
    region = {std::max(region.left,m.viewport.left),std::max(region.top,m.viewport.top),
              std::min(region.right,m.viewport.right),std::min(region.bottom,m.viewport.bottom)};
    if (!region.contains(cx,cy)) return {};
    for (auto c : controls) {
        auto b = m.bounds(c.x,c.y,c.w,c.h);
        if (!b.valid()) return {};
        if (b.right <= region.left || b.left >= region.right ||
            b.bottom <= region.top || b.top >= region.bottom) continue;
        // Keep the largest rectangle on one side of this control that still
        // contains the center. Touching a control edge cannot admit a glyph.
        std::array<PixelBounds,4> options{region,region,region,region};
        options[0].right = b.left;
        options[1].left = b.right;
        options[2].bottom = b.top;
        options[3].top = b.bottom;
        float best = 0;
        for (auto option : options) {
            float area = (option.right-option.left)*(option.bottom-option.top);
            if (option.contains(cx,cy) && area > best) {
                best = area;
                region = option;
            }
        }
        if (!best) return {};
    }
    return region;
}

// Require the complete visually confirmed center patch inside the measured region.
inline bool center_patch(KilnMapView& v, const MapPixels& m, PixelBounds region, float cx, float cy) {
    if (!region.contains(cx,cy,20)) return false;
    v.clip_x = (cx-20-m.x_offset)/m.x_scale;
    v.clip_y = (cy-20-m.y_offset)/m.y_scale;
    v.clip_width = 40/m.x_scale;
    v.clip_height = 40/m.y_scale;
    return true;
}
}
