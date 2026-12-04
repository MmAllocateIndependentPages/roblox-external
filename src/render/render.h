// render functions (gdi pixel drawing for overlay)
#pragma once
#include <windows.h>
#include <cstdint>
#include "types.h"

namespace Render {
    void Begin(int w, int h, uint32_t* pixels);   // clear frame
    void End(HWND hwnd, int w, int h, uint32_t* pixels); // present frame
    void Rect(uint32_t* px, int sw, int sh, int x, int y, int w, int h, uint32_t col);  // outline
    void Fill(uint32_t* px, int sw, int sh, int x, int y, int w, int h, uint32_t col);  // filled rect
    void Line(uint32_t* px, int sw, int sh, int x0, int y0, int x1, int y1, uint32_t col); // line
    void Text(uint32_t* px, int sw, int sh, int x, int y, const char* str, uint32_t col);  // bitmap text
    void Circle(uint32_t* px, int sw, int sh, int cx, int cy, int r, uint32_t col); // circle outline
    bool WorldToScreen(const float vm[16], float sw, float sh, Vec3 world, Vec2& screen); // 3d to 2d
}
