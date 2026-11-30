// =====================================================================
//  RendererShapes.cpp ― 図形を三角形に分解して頂点リストに積む部分
//  （DirectXに依存しない。実際にGPUへ送るのは RendererD3D11.cpp）
// =====================================================================
#include "Renderer.h"

namespace {
// 半径に応じて円の分割数を決める
int AutoSegments(float r) {
    const int s = static_cast<int>(r * 0.8f) + 10;
    return s < 10 ? 10 : (s > 72 ? 72 : s);
}
} // namespace

void Renderer::PushVertex(Vec2 p, Color c) {
    p += m_offset;
    const float a = Clamp01(c.a);
    // 乗算済みアルファ。加算合成のときはアルファ=0にすると「足し算」になる
    m_verts.push_back({ p.x, p.y, c.r * a, c.g * a, c.b * a, m_additive ? 0.0f : a });
}

void Renderer::Triangle(Vec2 a, Vec2 b, Vec2 c, Color col) {
    if (col.a <= 0.001f) return;
    BeginShapes();
    PushVertex(a, col);
    PushVertex(b, col);
    PushVertex(c, col);
}

void Renderer::TriangleGrad(Vec2 a, Vec2 b, Vec2 c, Color ca, Color cb, Color cc) {
    if (ca.a <= 0.001f && cb.a <= 0.001f && cc.a <= 0.001f) return;
    BeginShapes();
    PushVertex(a, ca);
    PushVertex(b, cb);
    PushVertex(c, cc);
}

void Renderer::Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col) {
    Triangle(a, b, c, col);
    Triangle(a, c, d, col);
}

void Renderer::Rect(float x, float y, float w, float h, Color col) {
    Quad({ x, y }, { x + w, y }, { x + w, y + h }, { x, y + h }, col);
}

void Renderer::RectOutline(float x, float y, float w, float h, float t, Color col) {
    Rect(x, y, w, t, col);
    Rect(x, y + h - t, w, t, col);
    Rect(x, y + t, t, h - t * 2.0f, col);
    Rect(x + w - t, y + t, t, h - t * 2.0f, col);
}

void Renderer::RectRot(Vec2 c, float w, float h, float angle, Color col) {
    const Vec2 ux = FromAngle(angle);
    const Vec2 ax = ux * (w * 0.5f);
    const Vec2 ay = Perp(ux) * (h * 0.5f);
    Quad(c - ax - ay, c + ax - ay, c + ax + ay, c - ax + ay, col);
}

void Renderer::Circle(Vec2 c, float r, Color col, int segments) {
    Ellipse(c, r, r, 0.0f, col, segments);
}

void Renderer::Ellipse(Vec2 c, float rx, float ry, float angle, Color col, int segments) {
    if (rx <= 0.0f || ry <= 0.0f || col.a <= 0.001f) return;
    if (segments <= 0) segments = AutoSegments(rx > ry ? rx : ry);
    const Vec2 ux = FromAngle(angle);
    const Vec2 uy = Perp(ux);
    Vec2 prev = c + ux * rx;
    for (int i = 1; i <= segments; ++i) {
        const float t = 2.0f * kPI * static_cast<float>(i) / static_cast<float>(segments);
        const Vec2 p = c + ux * (std::cos(t) * rx) + uy * (std::sin(t) * ry);
        Triangle(c, prev, p, col);
        prev = p;
    }
}

void Renderer::Ring(Vec2 c, float r, float thick, Color col, float start, float sweep) {
    if (r <= 0.0f || thick <= 0.0f || col.a <= 0.001f) return;
    int seg = static_cast<int>(AutoSegments(r) * std::fabs(sweep) / (2.0f * kPI)) + 1;
    if (seg < 4) seg = 4;
    const float r0 = r - thick * 0.5f, r1 = r + thick * 0.5f;
    for (int i = 0; i < seg; ++i) {
        const float a0 = start + sweep * static_cast<float>(i) / static_cast<float>(seg);
        const float a1 = start + sweep * static_cast<float>(i + 1) / static_cast<float>(seg);
        const Vec2 d0 = FromAngle(a0), d1 = FromAngle(a1);
        Quad(c + d0 * r0, c + d0 * r1, c + d1 * r1, c + d1 * r0, col);
    }
}

void Renderer::Glow(Vec2 c, float r, Color col) {
    if (r <= 0.0f || col.a <= 0.001f) return;
    const bool prev = m_additive;
    m_additive = true;
    const int seg = AutoSegments(r);
    const Color edge = col.WithAlpha(0.0f);
    Vec2 p0 = c + Vec2(r, 0.0f);
    for (int i = 1; i <= seg; ++i) {
        const float t = 2.0f * kPI * static_cast<float>(i) / static_cast<float>(seg);
        const Vec2 p1 = c + FromAngle(t) * r;
        TriangleGrad(c, p0, p1, col, edge, edge);
        p0 = p1;
    }
    m_additive = prev;
}

void Renderer::Line(Vec2 a, Vec2 b, float thick, Color col) {
    const Vec2 d = b - a;
    const float len = Length(d);
    if (len < 1e-4f) return;
    const Vec2 n = Perp(d / len) * (thick * 0.5f);
    Quad(a + n, b + n, b - n, a - n, col);
}
