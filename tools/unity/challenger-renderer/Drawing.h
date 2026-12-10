#pragma once
#include "include/c/sk_canvas.h"
#include "include/c/sk_path.h"
#include "include/c/sk_paint.h"
#include "include/c/sk_surface.h"
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class Drawing final {
public:
    Drawing(int side, float density);
    ~Drawing();
    Drawing(const Drawing&) = delete;
    Drawing& operator=(const Drawing&) = delete;
    void Begin(float yaw, float collapse);
    bool Path(const char* data, uint32_t fill, uint32_t stroke, float width,
              float x, float y, float angle, float scale, float breadth, bool moving);
    bool Path(const char* data, uint32_t fill, uint32_t stroke, float width, const sk_matrix_t& transform, bool moving, int cap = 1, int join = 1);
    void FoldedContour(const double* coordinates, size_t count, uint32_t fill, uint32_t stroke, const double* placement);
    void RigContour(const float* points, bool sleeve, uint32_t fill, uint32_t stroke, float width, float breadth);
    void TaperedLinks(const double* joints, int segments, uint32_t fill, uint32_t stroke, float width, float breadth);
    int CopyTo(std::vector<uint8_t>& output, int previousExtent);
private:
    int OccupiedExtent() const;
    void Paint(sk_path_t* path, uint32_t fill, uint32_t stroke, float width, const sk_matrix_t& transform, int cap, int join);
    int side_;
    float density_;
    std::vector<uint8_t> pixels_;
    sk_surface_t* surface_ = nullptr;
    sk_canvas_t* canvas_ = nullptr;
    sk_paint_t* paint_ = nullptr;
    sk_path_t* changing_ = nullptr;
    struct PathHash {
        using is_transparent = void;
        size_t operator()(std::string_view path) const noexcept { return std::hash<std::string_view>{}(path); }
    };
    std::unordered_map<std::string, sk_path_t*, PathHash, std::equal_to<>> fixed_;
};
