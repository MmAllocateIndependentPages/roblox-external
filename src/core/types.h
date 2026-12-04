// math types (used for 3d positions and screen coordinates)
#pragma once
#include <cstdint>
#include <cmath>

struct Vec3 { float x, y, z; }; // 3d world position
struct Vec2 { float x, y; };    // 2d screen position
struct Mat4 { float m[4][4]; };  // 4x4 matrix
