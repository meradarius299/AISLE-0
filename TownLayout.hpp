#pragma once

// 04B | Plan comun pentru randare si coliziuni. Distante in metri.
// X pozitiv = dreapta, privind spre -Z. Toate cladirile sunt aliniate cu axele.
namespace gps::layout {
struct Plot {
    int type;
    float side, z, light;
    float x() const { return 14.7f * side; }
    float yaw() const { return 90.f * side; }
    float doorZ() const { return z + (type == 1 ? 1.4f * side : 0.f); }
};

inline constexpr Plot plots[] = {
    {0,  1,  33, .125f}, {1,  1,  18, .16f},
    {2,  1, -18, .080f}, {0,  1, -33, .028f},
    {1, -1,  32, .045f}, {2, -1,  19, .095f},
    {0, -1,   7, .160f}, {1, -1,  -7, .060f},
    {2, -1, -20, .120f}, {1, -1, -34, .095f}
};
inline constexpr float fenceX = 7.35f;
inline constexpr float fenceOffsets[] = {-2.7f, 2.7f};
inline constexpr float pathX = 9.65f;
inline constexpr float grassY = .148f, pathY = .157f, plazaY = .163f;

struct Block { float x, y, z, yaw, scale, light; };
inline constexpr Block blocks[] = {
    {-30, grassY,   3,  90, .77f, .29f},
    { 32, grassY,  -4, -90, .82f, .35f},
    { -3,      0, -74,   0, .70f, .65f},
    {  4,      0,  74, 180, .76f, .58f}
};
inline constexpr float benchX = 7.8f, benchScale = 1.18f;
inline constexpr float benches[] = {8.74f, -8.74f};
inline constexpr float ends[] = {-65.9f, 65.9f};
inline constexpr float barrierSpacing = 1.62f;

struct Plant { float x, z, angle, scale; };
inline constexpr Plant trees[] = {
    {  8.7f,  26,  65, 1.70f}, {  9.4f,  12, 155, 1.50f},
    {  9.6f, -12,  22, 1.92f}, { 10.1f, -26, 280, 1.70f},
    { -9.6f,  26,  18, 1.55f}, { -9.0f,  13, 114, 1.83f},
    { -8.7f,   1, 315, 1.70f}, { -9.2f, -14,  64, 1.41f},
    { -9.1f, -27, 194, 1.95f}, { -8.0f, -39, 130, 1.33f},
    {  8.2f,  40, 327, 1.55f}, {  8.0f, -39, 180, 1.71f}
};
} // namespace gps::layout
