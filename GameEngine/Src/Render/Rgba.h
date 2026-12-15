#pragma once
// 色（赤・緑・青・透明度。どれも 0〜1）。文字の色に使う（前は Direct2D の D2D1::ColorF）
//   書き方は前と同じ：Rgba(1, 0.8f, 0.2f)／Rgba(1, 1, 1, 0.5f)／Rgba(Rgba::White)／Rgba{ 1, 1, 1, 1 }
#include <cstdint>

struct Rgba
{
    // 名前の付いた色（0xRRGGBB。Direct2D の同じ名前の色と同じ値）
    enum Name : uint32_t
    {
        Black = 0x000000,
        White = 0xFFFFFF,
        Red = 0xFF0000,
        Orange = 0xFFA500,
        Gold = 0xFFD700,
        LightGray = 0xD3D3D3,
        LightBlue = 0xADD8E6,
    };

    float r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;   // 何も入れない時は透明な黒（Direct2D の D2D1_COLOR_F{} と同じ）

    constexpr Rgba() = default;
    constexpr Rgba(float r_, float g_, float b_, float a_ = 1.0f) : r(r_), g(g_), b(b_), a(a_) {}
    constexpr Rgba(Name rgb, float a_ = 1.0f)
        : r((float)((rgb >> 16) & 0xFF) / 255.0f), g((float)((rgb >> 8) & 0xFF) / 255.0f), b((float)(rgb & 0xFF) / 255.0f), a(a_) {}
};
