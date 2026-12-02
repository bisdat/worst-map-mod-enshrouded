#pragma once
#include "services/kiln_map.h"
#include <algorithm>
#include <cmath>

namespace worst_map {
struct PixelBounds {
    float left{}, top{}, right{}, bottom{};
    bool valid() const {
        return std::isfinite(left) && std::isfinite(top) && std::isfinite(right) &&
               std::isfinite(bottom) && left < right && top < bottom;
    }
    bool contains(float x, float y, float radius = 0) const {
        return valid() && x >= left + radius && x <= right - radius &&
               y >= top + radius && y <= bottom - radius;
    }
};

// Kiln expresses map and clip in UI units, viewport origin/extent in game
// pixels, and the drawing frame and ImGui pointer in overlay pixels.
struct MapPixels {
    float x_scale{}, y_scale{}, x_offset{}, y_offset{};
    PixelBounds viewport{};
    bool valid() const { return viewport.valid() && x_scale > 0 && y_scale > 0 &&
                                std::isfinite(x_scale) && std::isfinite(y_scale); }
    float x(double u) const { return float(x_offset + u * x_scale); }
    float y(double u) const { return float(y_offset + u * y_scale); }
    PixelBounds bounds(float u, float v, float w, float h) const {
        return {x(u), y(v), x(double(u)+w), y(double(v)+h)};
    }
};

inline MapPixels pixel_mapping(const KilnMapView& v, float width, float height) {
    float span_x = v.viewport_width + 2 * v.viewport_x;
    float span_y = v.viewport_height + 2 * v.viewport_y;
    if (!(width > 0 && height > 0 && span_x > 0 && span_y > 0 &&
          v.viewport_width > 0 && v.viewport_height > 0 && v.pixels_per_unit > 0)) return {};
    float sx = width / span_x, sy = height / span_y;
    float left = v.viewport_x * sx, top = v.viewport_y * sy;
    return {v.pixels_per_unit*sx, v.pixels_per_unit*sy, left, top,
            {std::max(0.f,left), std::max(0.f,top),
             std::min(width,left+v.viewport_width*sx), std::min(height,top+v.viewport_height*sy)}};
}

inline bool valid_map(const KilnMapView& v) {
    return std::isfinite(v.world_width) && v.world_width > 0 && std::isfinite(v.world_depth) && v.world_depth > 0 &&
           std::isfinite(v.map_x) && std::isfinite(v.map_y) && std::isfinite(v.map_width) && v.map_width > 0 &&
           std::isfinite(v.map_height) && v.map_height > 0;
}

inline bool within_world(const KilnMapView& v, double x, double z) {
    return x >= 0 && x <= v.world_width && z >= 0 && z <= v.world_depth;
}

inline void project_point(const MapPixels& m, const KilnMapView& v, double x, double z, float& px, float& py) {
    px = m.x(v.map_x + x / v.world_width * v.map_width);
    py = m.y(v.map_y + (1 - z / v.world_depth) * v.map_height);
}

inline bool project(const KilnMapView& v, float width, float height, double x, double z, float& px, float& py) {
    auto m = pixel_mapping(v,width,height);
    if (!valid_map(v) || !m.valid() || !within_world(v,x,z)) return false;
    project_point(m,v,x,z,px,py);
    return m.viewport.contains(px,py,7) && m.bounds(v.clip_x,v.clip_y,v.clip_width,v.clip_height).contains(px,py,7);
}

enum CursorIssue : unsigned { bad_world=1, bad_projection=2, outside_viewport=4, outside_panel=8,
                              disagreement_x=16, disagreement_y=32 };

struct CursorSample {
    uint64_t frame{}, session{};
    unsigned issues{};
    bool shift{};
    float wx{}, wz{}, px=NAN, py=NAN, mouse_x{}, mouse_y{};
    PixelBounds clip{}, viewport{};
};

inline CursorSample compare_cursor(const KilnMapView& v, const MapPixels& m, float mouse_x, float mouse_y, bool shift) {
    CursorSample s{v.frame,v.session,0,shift,v.cursor_x,v.cursor_z,NAN,NAN,mouse_x,mouse_y};
    s.viewport = m.viewport;
    if (m.valid()) s.clip = m.bounds(v.clip_x,v.clip_y,v.clip_width,v.clip_height);
    if (!m.valid() || !s.clip.valid() || !valid_map(v)) s.issues = bad_projection;
    else if (!within_world(v,s.wx,s.wz)) s.issues = bad_world;
    else {
        project_point(m,v,s.wx,s.wz,s.px,s.py);
        if (!std::isfinite(s.px) || !std::isfinite(s.py)) s.issues = bad_projection;
        else {
            if (!m.viewport.contains(s.px,s.py,7) || !m.viewport.contains(mouse_x,mouse_y)) s.issues |= outside_viewport;
            if (!s.clip.contains(s.px,s.py,7)) s.issues |= outside_panel;
            if (!(std::abs(s.px-mouse_x)<=3)) s.issues |= disagreement_x;
            if (!(std::abs(s.py-mouse_y)<=3)) s.issues |= disagreement_y;
        }
    }
    return s;
}
}
