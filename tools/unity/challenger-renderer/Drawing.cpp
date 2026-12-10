#include "Drawing.h"
#include <stdexcept>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <array>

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
        sk_path_rewind(path);
        if (!sk_path_parse_svg_string(path, data)) return false;
    } else {
        const std::string_view key(data);
        const auto found = fixed_.find(key);
        if (found != fixed_.end()) {
            path = found->second;
        } else {
            path = sk_path_new();
            if (!sk_path_parse_svg_string(path, data)) {
                sk_path_delete(path);
                return false;
            }
            fixed_.emplace(key, path);
        }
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
    sk_path_rewind(changing_);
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

void Drawing::RigContour(const float* points, bool sleeve, uint32_t fill, uint32_t stroke, float width, float breadth) {
    sk_path_rewind(changing_);
    sk_path_move_to(changing_, points[0], points[1]);
    if (sleeve) {
        sk_path_quad_to(changing_, points[2], points[3], points[4], points[5]);
        sk_path_line_to(changing_, points[6], points[7]);
        sk_path_quad_to(changing_, points[8], points[9], points[10], points[11]);
        sk_path_close(changing_);
    } else {
        sk_path_line_to(changing_, points[2], points[3]);
    }
    const sk_matrix_t transform{breadth, 0, 0, 0, 1, 0, 0, 0, 1};
    Paint(changing_, fill, stroke, width, transform, ROUND_SK_STROKE_CAP, ROUND_SK_STROKE_JOIN);
}

void Drawing::TaperedLinks(const double* joints, int segments, uint32_t fill, uint32_t stroke, float width, float breadth) {
    // Rounded endpoints and SVG sweep flags are part of the authored silhouette.
    const auto rounded = [](double value) { return static_cast<float>(std::floor(value * 100.0 + .5) / 100.0); };
    const auto arc = [&](double radius, bool large, sk_point_t end) {
        const float r = rounded(radius);
        sk_path_arc_to(changing_, r, r, 0, large ? LARGE_SK_PATH_ARC_SIZE : SMALL_SK_PATH_ARC_SIZE,
            CW_SK_PATH_DIRECTION, end.x, end.y);
    };
    sk_path_rewind(changing_);
    for (int i = 0; i < segments; ++i) {
        const double* from = joints + i * 3;
        const double* to = from + 3;
        const double r = from[2], s = to[2], dx = to[0] - from[0], dy = to[1] - from[1];
        const double length = std::hypot(dx, dy);
        if (length <= std::abs(r - s) + .005) {
            const double* center = r >= s ? from : to;
            const double radius = std::max(r, s);
            const sk_point_t left{rounded(center[0] - radius), rounded(center[1])};
            const sk_point_t right{rounded(center[0] + radius), left.y};
            sk_path_move_to(changing_, left.x, left.y);
            arc(radius, false, right);
            arc(radius, false, left);
        } else {
            const double ux = dx / length, uy = dy / length, along = (r - s) / length;
            const double across = std::sqrt(1.0 - along * along);
            const auto tangent = [&](const double* joint, double normal) {
                return sk_point_t{rounded(joint[0] + joint[2] * (along*ux + normal*uy)),
                                  rounded(joint[1] + joint[2] * (along*uy - normal*ux))};
            };
            const auto start = tangent(from, across), end = tangent(to, across), back = tangent(from, -across);
            sk_path_move_to(changing_, start.x, start.y);
            sk_path_line_to(changing_, end.x, end.y);
            arc(s, s > r, tangent(to, -across));
            sk_path_line_to(changing_, back.x, back.y);
            arc(r, r > s, start);
        }
        sk_path_close(changing_);
    }
    const sk_matrix_t transform{breadth, 0, 0, 0, 1, 0, 0, 0, 1};
    Paint(changing_, fill, stroke, width, transform, ROUND_SK_STROKE_CAP, ROUND_SK_STROKE_JOIN);
}

int Drawing::OccupiedExtent() const {
    // An ordinary suit fits in the middle of the approved surface. Some contacts and dashes extend farther.
    constexpr int full = 424, compact = 192, margin = (full - compact) / 2;
    if (side_ != full) return side_;
    static constexpr std::array<uint8_t, full * 4> transparent{};
    constexpr int pitch = full * 4;
    for (int y = 0; y < full; ++y) {
        const auto* row = pixels_.data() + y * pitch;
        if (y < margin || y >= margin + compact) {
            if (std::memcmp(row, transparent.data(), pitch)) return full;
        } else if (std::memcmp(row, transparent.data(), margin * 4) ||
                   std::memcmp(row + (margin + compact) * 4, transparent.data(), margin * 4)) {
            return full;
        }
    }
    return compact;
}

int Drawing::CopyTo(std::vector<uint8_t>& output, int previousExtent) {
    // A newly used timeline slot lends its empty buffer back to the worker. Grow it outside the publication lock.
    output.resize(pixels_.size());
    const int extent = OccupiedExtent();
    const int offset = (side_ - extent) / 2;
    if (extent < previousExtent) std::fill(output.begin(), output.end(), 0);
    // Keep the full stride and transparent surround for readers of the original straight-alpha ABI.
    sk_imageinfo_t image{nullptr, extent, extent, RGBA_8888_SK_COLORTYPE, UNPREMUL_SK_ALPHATYPE};
    if (!sk_surface_read_pixels(surface_, &image, output.data() + (offset * side_ + offset) * 4, side_ * 4, offset, offset))
        throw std::runtime_error("Cannot read the Challenger drawing");
    return extent;
}
