#include "Drawing.h"
#include <stdexcept>
#include <cstring>
#include <cmath>
#include <algorithm>

Drawing::Drawing(int side, float density) : side_(side), density_(density), pixels_(size_t(side) * side * 4) {
    sk_imageinfo_t image{nullptr, side, side, RGBA_8888_SK_COLORTYPE, PREMUL_SK_ALPHATYPE};
    surface_ = sk_surface_new_raster_direct(&image, pixels_.data(), side * 4, nullptr, nullptr, nullptr);
    if (!surface_) throw std::runtime_error("Cannot allocate the Challenger raster surface");
    canvas_ = sk_surface_get_canvas(surface_);
    paint_ = sk_paint_new();
    changing_ = sk_path_new();
    sk_paint_set_antialias(paint_, true);
    sk_paint_set_stroke_cap(paint_, ROUND_SK_STROKE_CAP);
    sk_paint_set_stroke_join(paint_, ROUND_SK_STROKE_JOIN);
    sk_canvas_save(canvas_);
}

Drawing::~Drawing() {
    for (auto& pair : fixed_) sk_path_delete(pair.second);
    sk_path_delete(changing_);
    sk_paint_delete(paint_);
    sk_surface_unref(surface_);
}

void Drawing::Begin(float yaw, float collapse) {
    sk_canvas_restore(canvas_);
    sk_canvas_clear(canvas_, 0);
    sk_canvas_save(canvas_);
    sk_canvas_translate(canvas_, side_ * 0.5f, side_ * 0.5f);
    // Native textures start on the bottom row. The original drawing's Y points down.
    const float pixelsPerUnit = density_ * 0.0369f;
    sk_canvas_scale(canvas_, pixelsPerUnit, -pixelsPerUnit);
    sk_canvas_rotate_radians(canvas_, yaw);
    if (collapse > 0) {
        sk_canvas_translate(canvas_, -3 * collapse, 2 * collapse);
        sk_canvas_rotate_radians(canvas_, -.43f * collapse);
        sk_canvas_scale(canvas_, 1 + .12f * collapse, 1 - .28f * collapse);
    }
}

bool Drawing::Path(const char* data, uint32_t fill, uint32_t stroke, float width,
                   float x, float y, float angle, float scale, float breadth, bool moving) {
    const float cosA = std::cos(angle), sinA = std::sin(angle);
    const sk_matrix_t transform{cosA * scale * breadth, -sinA * scale, x,
                                sinA * scale * breadth, cosA * scale, y, 0, 0, 1};
    return Path(data, fill, stroke, width, transform, moving);
}

bool Drawing::Path(const char* data, uint32_t fill, uint32_t stroke, float width,
                   const sk_matrix_t& transform, bool moving, int cap, int join) {
    sk_path_t* path = changing_;
    if (moving) {
        sk_path_reset(path);
        if (!sk_path_parse_svg_string(path, data)) return false;
    } else {
        auto slot = fixed_.try_emplace(data, nullptr);
        if (slot.second) {
            slot.first->second = sk_path_new();
            if (!sk_path_parse_svg_string(slot.first->second, data)) return false;
        }
        path = slot.first->second;
    }
    Paint(path, fill, stroke, width, transform, cap, join);
    return true;
}

void Drawing::Paint(sk_path_t* path, uint32_t fill, uint32_t stroke, float width, const sk_matrix_t& transform, int cap, int join) {
    sk_canvas_save(canvas_);
    sk_canvas_concat(canvas_, &transform);
    if (fill) {
        sk_paint_set_style(paint_, FILL_SK_PAINT_STYLE);
        sk_paint_set_color(paint_, fill);
        sk_canvas_draw_path(canvas_, path, paint_);
    }
    if (width > 0 && stroke) {
        sk_paint_set_style(paint_, STROKE_SK_PAINT_STYLE);
        sk_paint_set_color(paint_, stroke);
        sk_paint_set_stroke_cap(paint_, static_cast<sk_stroke_cap_t>(cap));
        sk_paint_set_stroke_join(paint_, static_cast<sk_stroke_join_t>(join));
        sk_paint_set_stroke_width(paint_, width);
        sk_canvas_draw_path(canvas_, path, paint_);
    }
    sk_canvas_restore(canvas_);
}

void Drawing::FoldedContour(const double* coordinates, size_t count, uint32_t fill, uint32_t stroke, const double* placement) {
    const double dx = placement[6], dy = placement[7], passing = placement[8];
    const double toe = placement[9], heel = placement[10];
    // Use the same hundredth-unit grid as the authored SVG contours.
    auto rounded = [](double value) { return static_cast<float>(std::floor(value * 100.0 + .5) / 100.0); };
    auto point = [&](size_t i) {
        double x = coordinates[i], y = coordinates[i + 1];
        return sk_point_t{rounded(x + dx + std::min(0.0, y) * .12 * passing), rounded(y * (y < 0 ? toe : heel) + dy)};
    };
    sk_path_reset(changing_);
    auto start = point(0);
    sk_path_move_to(changing_, start.x, start.y);
    for (size_t i = 2; i < count; i += 6) {
        auto a = point(i), b = point(i + 2), end = point(i + 4);
        sk_path_cubic_to(changing_, a.x, a.y, b.x, b.y, end.x, end.y);
    }
    sk_path_close(changing_);
    float angle = static_cast<float>(placement[3]), scale = static_cast<float>(placement[4]);
    float breadth = static_cast<float>(placement[5]), c = std::cos(angle), s = std::sin(angle);
    const sk_matrix_t matrix{c * scale * breadth, -s * scale, static_cast<float>(placement[1]),
                             s * scale * breadth, c * scale, static_cast<float>(placement[2]), 0, 0, 1};
    Paint(changing_, fill, stroke, static_cast<float>(placement[0]), matrix, ROUND_SK_STROKE_CAP, ROUND_SK_STROKE_JOIN);
}

void Drawing::CopyTo(std::vector<uint8_t>& output) {
    // Unity's sprite shader consumes straight-alpha texels. Skia keeps premultiplied working pixels.
    sk_imageinfo_t image{nullptr, side_, side_, RGBA_8888_SK_COLORTYPE, UNPREMUL_SK_ALPHATYPE};
    if (!sk_surface_read_pixels(surface_, &image, output.data(), side_ * 4, 0, 0))
        throw std::runtime_error("Cannot read the Challenger drawing");
}
