#pragma once
// =====================================================================
//  MathUtil.h ― 2Dベクトル・色・矩形など、ゲーム全体で使う小物
// =====================================================================
#include <cmath>
#include <cstdint>

inline constexpr float kPI = 3.14159265358979f;

// ---------------------------------------------------------------
//  2Dベクトル
// ---------------------------------------------------------------
struct Vec2 {
    float x = 0.0f, y = 0.0f;
    constexpr Vec2() = default;
    constexpr Vec2(float x_, float y_) : x(x_), y(y_) {}
    constexpr Vec2 operator+(Vec2 o) const { return { x + o.x, y + o.y }; }
    constexpr Vec2 operator-(Vec2 o) const { return { x - o.x, y - o.y }; }
    constexpr Vec2 operator*(float s) const { return { x * s, y * s }; }
    constexpr Vec2 operator/(float s) const { return { x / s, y / s }; }
    constexpr Vec2 operator-() const { return { -x, -y }; }
    Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
    Vec2& operator-=(Vec2 o) { x -= o.x; y -= o.y; return *this; }
    Vec2& operator*=(float s) { x *= s; y *= s; return *this; }
};

inline float Dot(Vec2 a, Vec2 b) { return a.x * b.x + a.y * b.y; }
inline float LengthSq(Vec2 v) { return Dot(v, v); }
inline float Length(Vec2 v) { return std::sqrt(LengthSq(v)); }
inline float Distance(Vec2 a, Vec2 b) { return Length(a - b); }
inline Vec2  Normalize(Vec2 v) { const float l = Length(v); return l > 1e-6f ? v / l : Vec2{ 0.0f, 0.0f }; }
inline Vec2  Perp(Vec2 v) { return { -v.y, v.x }; }                         // 90度回転
inline Vec2  FromAngle(float a) { return { std::cos(a), std::sin(a) }; }
inline float AngleOf(Vec2 v) { return std::atan2(v.y, v.x); }

inline float Clamp(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float Clamp01(float v) { return Clamp(v, 0.0f, 1.0f); }
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline Vec2  Lerp(Vec2 a, Vec2 b, float t) { return a + (b - a) * t; }
inline float EaseOutCubic(float t) { t = Clamp01(t); const float u = 1.0f - t; return 1.0f - u * u * u; }
inline float EaseInCubic(float t) { t = Clamp01(t); return t * t * t; }
inline float SmoothStep(float e0, float e1, float x) { const float t = Clamp01((x - e0) / (e1 - e0)); return t * t * (3.0f - 2.0f * t); }

// ---------------------------------------------------------------
//  色（0〜1）
// ---------------------------------------------------------------
struct Color {
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    constexpr Color() = default;
    constexpr Color(float r_, float g_, float b_, float a_ = 1.0f) : r(r_), g(g_), b(b_), a(a_) {}
    constexpr Color WithAlpha(float a_) const { return { r, g, b, a_ }; }
    constexpr Color Scaled(float k) const { return { r * k, g * k, b * k, a }; }   // 明るさを変える
};

// 0xRRGGBB 形式から色を作る
inline constexpr Color Hex(uint32_t rgb, float a = 1.0f) {
    return Color(((rgb >> 16) & 0xFF) / 255.0f, ((rgb >> 8) & 0xFF) / 255.0f, (rgb & 0xFF) / 255.0f, a);
}
inline Color Mix(Color a, Color b, float t) {
    return { Lerp(a.r, b.r, t), Lerp(a.g, b.g, t), Lerp(a.b, b.b, t), Lerp(a.a, b.a, t) };
}

// ---------------------------------------------------------------
//  矩形（左上x, 左上y, 幅, 高さ）
// ---------------------------------------------------------------
struct RectF {
    float x = 0.0f, y = 0.0f, w = 0.0f, h = 0.0f;
    constexpr float Right() const { return x + w; }
    constexpr float Bottom() const { return y + h; }
    constexpr Vec2  Center() const { return { x + w * 0.5f, y + h * 0.5f }; }
    constexpr bool  Contains(Vec2 p) const { return p.x >= x && p.x <= x + w && p.y >= y && p.y <= y + h; }
};

// 円と矩形が重なっていたら true。push に「円を外に押し出すベクトル」を入れる
inline bool CircleRectPush(Vec2 c, float r, const RectF& rc, Vec2* push) {
    const float nx = Clamp(c.x, rc.x, rc.Right());
    const float ny = Clamp(c.y, rc.y, rc.Bottom());
    const Vec2 d = c - Vec2(nx, ny);
    const float l2 = LengthSq(d);
    if (l2 >= r * r) return false;
    if (push) {
        if (l2 > 1e-8f) {
            const float l = std::sqrt(l2);
            *push = d / l * (r - l);
        } else {
            // 中心が矩形の中に入っている → 一番近い辺から押し出す
            const float left = c.x - rc.x, right = rc.Right() - c.x;
            const float top = c.y - rc.y, bottom = rc.Bottom() - c.y;
            float m = left; *push = { -(left + r), 0.0f };
            if (right < m) { m = right; *push = { right + r, 0.0f }; }
            if (top < m) { m = top; *push = { 0.0f, -(top + r) }; }
            if (bottom < m) { *push = { 0.0f, bottom + r }; }
        }
    }
    return true;
}
inline bool CircleRectOverlap(Vec2 c, float r, const RectF& rc) { return CircleRectPush(c, r, rc, nullptr); }
