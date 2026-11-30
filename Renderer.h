#pragma once
// =====================================================================
//  Renderer.h ― 2D描画（DirectX11）
//
//  ・図形（三角形・四角・円・線など）は Direct3D 11 でまとめて描画（4xMSAAでなめらか）
//  ・文字は Direct2D / DirectWrite で描画（日本語OK）
//  ・座標は常に 1280x720 の「論理座標」。ウィンドウの大きさが変わっても自動で拡大縮小する
//  ・描いた順に重なる（後から描いたものが上）
// =====================================================================
#include <string>
#include <vector>
#include "MathUtil.h"
#include "Config.h"

enum class TextAlign { Left, Center, Right };

// GPUに送る頂点（色は乗算済みアルファ。加算合成のときはアルファ=0）
struct ShapeVertex { float x, y, r, g, b, a; };

class Renderer {
public:
    Renderer();
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // hwnd は HWND（ヘッダーに windows.h を持ち込まないため void*）
    bool Init(void* hwnd, int width, int height, std::wstring* error = nullptr);
    void Resize(int width, int height);
    void BeginFrame(Color clear);
    void EndFrame();

    // 画面揺れなど、以降の描画をずらす
    void SetOffset(Vec2 offset) { m_offset = offset; }
    // 加算合成（光の表現）。true の間に描いた図形は明るく重なる
    void SetAdditive(bool on) { m_additive = on; }

    // ---- 図形 ----
    void Triangle(Vec2 a, Vec2 b, Vec2 c, Color col);
    void TriangleGrad(Vec2 a, Vec2 b, Vec2 c, Color ca, Color cb, Color cc);
    void Quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col);
    void Rect(float x, float y, float w, float h, Color col);
    void RectOutline(float x, float y, float w, float h, float thick, Color col);
    void RectRot(Vec2 center, float w, float h, float angle, Color col);
    void Circle(Vec2 c, float r, Color col, int segments = 0);
    void Ellipse(Vec2 c, float rx, float ry, float angle, Color col, int segments = 0);
    void Ring(Vec2 c, float r, float thick, Color col, float startAngle = 0.0f, float sweep = 2.0f * kPI);
    void Glow(Vec2 c, float r, Color col);   // 中心が明るく外側が透明になる光の円（加算合成）
    void Line(Vec2 a, Vec2 b, float thick, Color col);

    // ---- 文字 ----  pos は文字の上端（align に合わせて左端・中央・右端）
    void Text(const std::wstring& s, Vec2 pos, float size, Color col,
              TextAlign align = TextAlign::Left, bool bold = true);

private:
    void PushVertex(Vec2 p, Color c);
    void BeginShapes();    // 文字描画モード中なら図形モードに戻す
    void FlushShapes();    // たまった図形をGPUで描く

    struct Impl;           // DirectX の中身（RendererD3D11.cpp）
    Impl* m_impl = nullptr;
    std::vector<ShapeVertex> m_verts;
    Vec2 m_offset;
    bool m_additive = false;
};
