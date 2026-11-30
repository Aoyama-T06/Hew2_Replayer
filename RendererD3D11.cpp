// =====================================================================
//  RendererD3D11.cpp ― Direct3D 11 / Direct2D / DirectWrite の初期化と描画
//
//  描画の流れ（1フレーム）
//    1. 図形の頂点を CPU 側にためる（RendererShapes.cpp）
//    2. 文字を描く直前 or フレームの最後に、ためた図形を
//       MSAAテクスチャに描く → 解決(Resolve) → バックバッファに重ねる
//    3. 文字は Direct2D でバックバッファに直接描く
//  こうすることで「図形と文字を描いた順に重ねる」ことができる
// =====================================================================
#include "Renderer.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <unordered_map>
#include <cstring>
#include <cstdio>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")

using Microsoft::WRL::ComPtr;

namespace {

// ---------------------------------------------------------------
//  シェーダ（実行時にコンパイル。外部ファイル不要）
// ---------------------------------------------------------------
const char kShaderSource[] = R"(
struct VSIn  { float2 pos : POSITION; float4 col : COLOR; };
struct VSOut { float4 pos : SV_Position; float4 col : COLOR; };

// 論理座標(0〜SCREEN_W, 0〜SCREEN_H) → クリップ座標(-1〜1)
VSOut VSShape(VSIn i)
{
    VSOut o;
    o.pos = float4(i.pos.x / HALF_W - 1.0, 1.0 - i.pos.y / HALF_H, 0.0, 1.0);
    o.col = i.col;
    return o;
}
float4 PSShape(VSOut i) : SV_Target { return i.col; }

// 画面全体を覆う三角形1枚で、解決済みテクスチャをバックバッファに重ねる
Texture2D<float4> gScene : register(t0);
float4 VSFull(uint id : SV_VertexID) : SV_Position
{
    float2 uv = float2((id << 1) & 2, id & 2);
    return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}
float4 PSFull(float4 pos : SV_Position) : SV_Target
{
    return gScene.Load(int3(pos.xy, 0));
}
)";

constexpr UINT kVBCapacity = 3 * 32768;   // 1回で送れる頂点数（3の倍数）

std::wstring Widen(const char* s, size_t n) {
    std::wstring w;
    w.reserve(n);
    for (size_t i = 0; i < n && s[i]; ++i) w.push_back(static_cast<wchar_t>(static_cast<unsigned char>(s[i])));
    return w;
}

} // namespace

// =====================================================================
//  DirectX の中身
// =====================================================================
struct Renderer::Impl {
    HWND hwnd = nullptr;
    int width = 1, height = 1;

    // Direct3D 11
    ComPtr<ID3D11Device>             device;
    ComPtr<ID3D11DeviceContext>      ctx;
    ComPtr<IDXGISwapChain>           swapChain;
    ComPtr<ID3D11RenderTargetView>   backRTV;
    ComPtr<ID3D11Texture2D>          msaaTex;      // 図形を描くMSAAテクスチャ
    ComPtr<ID3D11RenderTargetView>   msaaRTV;
    ComPtr<ID3D11Texture2D>          resolveTex;   // MSAAを1枚に解決したもの
    ComPtr<ID3D11ShaderResourceView> resolveSRV;
    UINT msaaCount = 1;
    ComPtr<ID3D11VertexShader>       vsShape, vsFull;
    ComPtr<ID3D11PixelShader>        psShape, psFull;
    ComPtr<ID3D11InputLayout>        layout;
    ComPtr<ID3D11Buffer>             vb;
    ComPtr<ID3D11BlendState>         blend;
    ComPtr<ID3D11RasterizerState>    raster;

    // Direct2D / DirectWrite（文字）
    ComPtr<ID2D1Factory1>            d2dFactory;
    ComPtr<ID2D1Device>              d2dDevice;
    ComPtr<ID2D1DeviceContext>       d2dCtx;
    ComPtr<ID2D1Bitmap1>             d2dTarget;
    ComPtr<ID2D1SolidColorBrush>     brush;
    ComPtr<IDWriteFactory>           dwFactory;
    std::unordered_map<int, ComPtr<IDWriteTextFormat>> formats;
    bool inD2D = false;

    // レターボックス（16:9 を保って中央に表示）
    float vpX = 0, vpY = 0, vpW = 1, vpH = 1, scale = 1;

    void EndD2D() {
        if (inD2D && d2dCtx) d2dCtx->EndDraw();
        inD2D = false;
    }

    void ReleaseSizeDependent() {
        EndD2D();
        if (d2dCtx) d2dCtx->SetTarget(nullptr);
        d2dTarget.Reset();
        backRTV.Reset();
        msaaRTV.Reset();
        msaaTex.Reset();
        resolveSRV.Reset();
        resolveTex.Reset();
        if (ctx) { ctx->ClearState(); ctx->Flush(); }
    }

    bool CreateSizeDependent() {
        ComPtr<ID3D11Texture2D> back;
        if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&back)))) return false;
        if (FAILED(device->CreateRenderTargetView(back.Get(), nullptr, &backRTV))) return false;

        D3D11_TEXTURE2D_DESC td = {};
        td.Width = static_cast<UINT>(width);
        td.Height = static_cast<UINT>(height);
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = msaaCount;
        td.SampleDesc.Quality = 0;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(device->CreateTexture2D(&td, nullptr, &msaaTex))) return false;
        if (FAILED(device->CreateRenderTargetView(msaaTex.Get(), nullptr, &msaaRTV))) return false;

        td.SampleDesc.Count = 1;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device->CreateTexture2D(&td, nullptr, &resolveTex))) return false;
        if (FAILED(device->CreateShaderResourceView(resolveTex.Get(), nullptr, &resolveSRV))) return false;

        // Direct2D の描画先＝バックバッファ
        if (d2dCtx) {
            ComPtr<IDXGISurface> surface;
            if (SUCCEEDED(back.As(&surface))) {
                const D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
                    D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                    D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
                    96.0f, 96.0f);
                if (SUCCEEDED(d2dCtx->CreateBitmapFromDxgiSurface(surface.Get(), &bp, &d2dTarget))) {
                    d2dCtx->SetTarget(d2dTarget.Get());
                }
            }
        }

        // 16:9 を保ったまま最大に表示（余白は黒帯）
        const float sx = static_cast<float>(width) / cfg::SCREEN_W;
        const float sy = static_cast<float>(height) / cfg::SCREEN_H;
        scale = sx < sy ? sx : sy;
        vpW = cfg::SCREEN_W * scale;
        vpH = cfg::SCREEN_H * scale;
        vpX = (static_cast<float>(width) - vpW) * 0.5f;
        vpY = (static_cast<float>(height) - vpH) * 0.5f;
        return true;
    }

    IDWriteTextFormat* Format(float size, bool bold) {
        const int key = static_cast<int>(size * 4.0f) * 2 + (bold ? 1 : 0);
        auto it = formats.find(key);
        if (it != formats.end()) return it->second.Get();
        ComPtr<IDWriteTextFormat> fmt;
        if (FAILED(dwFactory->CreateTextFormat(L"Yu Gothic UI", nullptr,
                bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
                size, L"ja-jp", &fmt))) {
            return nullptr;
        }
        fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        formats[key] = fmt;
        return fmt.Get();
    }

    bool Compile(const char* entry, const char* target, ComPtr<ID3DBlob>& out, std::wstring* err) {
        char halfW[32], halfH[32];
        std::snprintf(halfW, sizeof(halfW), "%.1f", cfg::SCREEN_W * 0.5f);
        std::snprintf(halfH, sizeof(halfH), "%.1f", cfg::SCREEN_H * 0.5f);
        const D3D_SHADER_MACRO defines[] = { { "HALF_W", halfW }, { "HALF_H", halfH }, { nullptr, nullptr } };
        ComPtr<ID3DBlob> errors;
        const HRESULT hr = D3DCompile(kShaderSource, sizeof(kShaderSource) - 1, "ReplayEnemyShaders",
                                      defines, nullptr, entry, target,
                                      D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0,
                                      &out, &errors);
        if (FAILED(hr) && err) {
            *err = L"シェーダのコンパイルに失敗しました: ";
            if (errors) *err += Widen(static_cast<const char*>(errors->GetBufferPointer()), errors->GetBufferSize());
        }
        return SUCCEEDED(hr);
    }
};

// =====================================================================
//  初期化
// =====================================================================
Renderer::Renderer() = default;

Renderer::~Renderer() {
    if (m_impl) {
        m_impl->EndD2D();
        if (m_impl->ctx) m_impl->ctx->ClearState();
        delete m_impl;
        m_impl = nullptr;
    }
}

bool Renderer::Init(void* hwndPtr, int width, int height, std::wstring* error) {
    m_impl = new Impl();
    Impl& I = *m_impl;
    I.hwnd = static_cast<HWND>(hwndPtr);
    I.width = width > 0 ? width : 1;
    I.height = height > 0 ? height : 1;

    // ---- デバイスとスワップチェーン（だめなら条件を落として再挑戦） ----
    struct Attempt { D3D_DRIVER_TYPE driver; DXGI_SWAP_EFFECT effect; UINT buffers; };
    const Attempt attempts[] = {
        { D3D_DRIVER_TYPE_HARDWARE, DXGI_SWAP_EFFECT_FLIP_DISCARD, 2 },
        { D3D_DRIVER_TYPE_HARDWARE, DXGI_SWAP_EFFECT_DISCARD,      1 },
        { D3D_DRIVER_TYPE_WARP,     DXGI_SWAP_EFFECT_FLIP_DISCARD, 2 },
        { D3D_DRIVER_TYPE_WARP,     DXGI_SWAP_EFFECT_DISCARD,      1 },
    };
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 };
#ifdef _DEBUG
    const int debugTries = 2;   // デバッグレイヤー付き → なし
#else
    const int debugTries = 1;
#endif
    HRESULT hr = E_FAIL;
    for (const Attempt& at : attempts) {
        for (int t = 0; t < debugTries; ++t) {
            UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;   // Direct2D と共有するのに必要
            if (debugTries == 2 && t == 0) flags |= D3D11_CREATE_DEVICE_DEBUG;

            DXGI_SWAP_CHAIN_DESC sd = {};
            sd.BufferCount = at.buffers;
            sd.BufferDesc.Width = static_cast<UINT>(I.width);
            sd.BufferDesc.Height = static_cast<UINT>(I.height);
            sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            sd.OutputWindow = I.hwnd;
            sd.SampleDesc.Count = 1;
            sd.Windowed = TRUE;
            sd.SwapEffect = at.effect;

            D3D_FEATURE_LEVEL got = {};
            hr = D3D11CreateDeviceAndSwapChain(nullptr, at.driver, nullptr, flags, levels,
                                               static_cast<UINT>(sizeof(levels) / sizeof(levels[0])),
                                               D3D11_SDK_VERSION, &sd, &I.swapChain, &I.device, &got, &I.ctx);
            if (SUCCEEDED(hr)) break;
        }
        if (SUCCEEDED(hr)) break;
    }
    if (FAILED(hr)) {
        if (error) *error = L"Direct3D 11 のデバイスを作成できませんでした。";
        return false;
    }

    // Alt+Enter の自動フルスクリーン切り替えは使わない（F11で自前の切り替え）
    {
        ComPtr<IDXGIFactory> factory;
        if (SUCCEEDED(I.swapChain->GetParent(IID_PPV_ARGS(&factory)))) {
            factory->MakeWindowAssociation(I.hwnd, DXGI_MWA_NO_ALT_ENTER);
        }
    }

    // ---- 4x MSAA が使えるか ----
    UINT quality = 0;
    if (SUCCEEDED(I.device->CheckMultisampleQualityLevels(DXGI_FORMAT_B8G8R8A8_UNORM, 4, &quality)) && quality > 0) {
        I.msaaCount = 4;
    }

    // ---- シェーダ ----
    ComPtr<ID3DBlob> vsBlob, psBlob, vsFullBlob, psFullBlob;
    if (!I.Compile("VSShape", "vs_4_0", vsBlob, error) || !I.Compile("PSShape", "ps_4_0", psBlob, error) ||
        !I.Compile("VSFull", "vs_4_0", vsFullBlob, error) || !I.Compile("PSFull", "ps_4_0", psFullBlob, error)) {
        return false;
    }
    I.device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &I.vsShape);
    I.device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &I.psShape);
    I.device->CreateVertexShader(vsFullBlob->GetBufferPointer(), vsFullBlob->GetBufferSize(), nullptr, &I.vsFull);
    I.device->CreatePixelShader(psFullBlob->GetBufferPointer(), psFullBlob->GetBufferSize(), nullptr, &I.psFull);

    const D3D11_INPUT_ELEMENT_DESC elems[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0 },
        { "COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0 },
    };
    if (FAILED(I.device->CreateInputLayout(elems, 2, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &I.layout))) {
        if (error) *error = L"入力レイアウトを作成できませんでした。";
        return false;
    }

    // ---- 頂点バッファ（毎フレーム書き換える） ----
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = kVBCapacity * static_cast<UINT>(sizeof(ShapeVertex));
    bd.Usage = D3D11_USAGE_DYNAMIC;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(I.device->CreateBuffer(&bd, nullptr, &I.vb))) {
        if (error) *error = L"頂点バッファを作成できませんでした。";
        return false;
    }

    // ---- ブレンド（乗算済みアルファ。アルファ=0の頂点は加算合成になる） ----
    D3D11_BLEND_DESC blend = {};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    I.device->CreateBlendState(&blend, &I.blend);

    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;       // 2Dなので裏表を気にしない
    rs.DepthClipEnable = TRUE;
    rs.MultisampleEnable = TRUE;
    I.device->CreateRasterizerState(&rs, &I.raster);

    // ---- Direct2D / DirectWrite（失敗しても文字が出ないだけでゲームは動く） ----
    {
        D2D1_FACTORY_OPTIONS opts = {};
        ComPtr<IDXGIDevice> dxgiDevice;
        if (SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory1), &opts,
                                        reinterpret_cast<void**>(I.d2dFactory.GetAddressOf()))) &&
            SUCCEEDED(I.device.As(&dxgiDevice)) &&
            SUCCEEDED(I.d2dFactory->CreateDevice(dxgiDevice.Get(), &I.d2dDevice)) &&
            SUCCEEDED(I.d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &I.d2dCtx)) &&
            SUCCEEDED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                          reinterpret_cast<IUnknown**>(I.dwFactory.GetAddressOf()))) &&
            SUCCEEDED(I.d2dCtx->CreateSolidColorBrush(D2D1::ColorF(1.0f, 1.0f, 1.0f, 1.0f), &I.brush))) {
            I.d2dCtx->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        } else {
            I.d2dCtx.Reset();   // 文字なしで続行
        }
    }

    if (!I.CreateSizeDependent()) {
        if (error) *error = L"描画先を作成できませんでした。";
        return false;
    }
    return true;
}

void Renderer::Resize(int width, int height) {
    if (!m_impl || !m_impl->swapChain || width <= 0 || height <= 0) return;
    Impl& I = *m_impl;
    if (width == I.width && height == I.height) return;
    m_verts.clear();
    I.ReleaseSizeDependent();
    I.width = width;
    I.height = height;
    if (FAILED(I.swapChain->ResizeBuffers(0, static_cast<UINT>(width), static_cast<UINT>(height),
                                          DXGI_FORMAT_UNKNOWN, 0))) {
        return;
    }
    I.CreateSizeDependent();
}

// =====================================================================
//  フレーム
// =====================================================================
void Renderer::BeginFrame(Color clear) {
    m_verts.clear();
    if (!m_impl || !m_impl->backRTV) return;
    const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    m_impl->ctx->ClearRenderTargetView(m_impl->backRTV.Get(), black);   // 黒帯
    const Vec2 savedOffset = m_offset;
    const bool savedAdd = m_additive;
    m_offset = {};
    m_additive = false;
    Rect(0.0f, 0.0f, cfg::SCREEN_W, cfg::SCREEN_H, clear);              // 背景
    m_offset = savedOffset;
    m_additive = savedAdd;
}

void Renderer::EndFrame() {
    if (!m_impl || !m_impl->swapChain) return;
    FlushShapes();
    m_impl->EndD2D();
    m_impl->swapChain->Present(1, 0);   // 垂直同期あり
}

void Renderer::BeginShapes() {
    if (m_impl && m_impl->inD2D) m_impl->EndD2D();
}

void Renderer::FlushShapes() {
    if (m_verts.empty()) return;
    if (!m_impl || !m_impl->msaaRTV) { m_verts.clear(); return; }
    Impl& I = *m_impl;
    I.EndD2D();
    ID3D11DeviceContext* c = I.ctx.Get();

    // ---- 1. MSAAテクスチャに図形を描く ----
    const float transparent[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    c->ClearRenderTargetView(I.msaaRTV.Get(), transparent);
    ID3D11RenderTargetView* rtv = I.msaaRTV.Get();
    c->OMSetRenderTargets(1, &rtv, nullptr);
    const D3D11_VIEWPORT vp = { I.vpX, I.vpY, I.vpW, I.vpH, 0.0f, 1.0f };
    c->RSSetViewports(1, &vp);
    c->RSSetState(I.raster.Get());
    const float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
    c->OMSetBlendState(I.blend.Get(), blendFactor, 0xffffffff);
    c->OMSetDepthStencilState(nullptr, 0);
    c->IASetInputLayout(I.layout.Get());
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    const UINT stride = sizeof(ShapeVertex), offset = 0;
    ID3D11Buffer* vb = I.vb.Get();
    c->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    c->VSSetShader(I.vsShape.Get(), nullptr, 0);
    c->GSSetShader(nullptr, nullptr, 0);
    c->PSSetShader(I.psShape.Get(), nullptr, 0);

    size_t done = 0;
    while (done < m_verts.size()) {
        size_t n = m_verts.size() - done;
        if (n > kVBCapacity) n = kVBCapacity;
        D3D11_MAPPED_SUBRESOURCE ms = {};
        if (FAILED(c->Map(I.vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &ms))) break;
        std::memcpy(ms.pData, m_verts.data() + done, n * sizeof(ShapeVertex));
        c->Unmap(I.vb.Get(), 0);
        c->Draw(static_cast<UINT>(n), 0);
        done += n;
    }
    m_verts.clear();

    // ---- 2. MSAAを1枚に解決 ----
    if (I.msaaCount > 1) c->ResolveSubresource(I.resolveTex.Get(), 0, I.msaaTex.Get(), 0, DXGI_FORMAT_B8G8R8A8_UNORM);
    else                 c->CopyResource(I.resolveTex.Get(), I.msaaTex.Get());

    // ---- 3. バックバッファに重ねる ----
    ID3D11RenderTargetView* back = I.backRTV.Get();
    c->OMSetRenderTargets(1, &back, nullptr);
    const D3D11_VIEWPORT full = { 0.0f, 0.0f, static_cast<float>(I.width), static_cast<float>(I.height), 0.0f, 1.0f };
    c->RSSetViewports(1, &full);
    c->IASetInputLayout(nullptr);
    c->VSSetShader(I.vsFull.Get(), nullptr, 0);
    c->PSSetShader(I.psFull.Get(), nullptr, 0);
    ID3D11ShaderResourceView* srv = I.resolveSRV.Get();
    c->PSSetShaderResources(0, 1, &srv);
    c->Draw(3, 0);
    ID3D11ShaderResourceView* nullSrv = nullptr;
    c->PSSetShaderResources(0, 1, &nullSrv);
}

// =====================================================================
//  文字
// =====================================================================
void Renderer::Text(const std::wstring& s, Vec2 pos, float size, Color col, TextAlign align, bool bold) {
    if (!m_impl || !m_impl->d2dCtx || !m_impl->d2dTarget || s.empty() || col.a <= 0.001f) return;
    Impl& I = *m_impl;
    IDWriteTextFormat* fmt = I.Format(size, bold);
    if (!fmt) return;

    FlushShapes();                       // ここまでの図形を先に描く（文字が上に重なる）
    if (!I.inD2D) { I.d2dCtx->BeginDraw(); I.inD2D = true; }

    const float boxW = 4096.0f;
    const float x = pos.x + m_offset.x;
    const float y = pos.y + m_offset.y;
    float left = x;
    DWRITE_TEXT_ALIGNMENT ta = DWRITE_TEXT_ALIGNMENT_LEADING;
    if (align == TextAlign::Center) { left = x - boxW * 0.5f; ta = DWRITE_TEXT_ALIGNMENT_CENTER; }
    else if (align == TextAlign::Right) { left = x - boxW; ta = DWRITE_TEXT_ALIGNMENT_TRAILING; }

    ComPtr<IDWriteTextLayout> textLayout;
    if (FAILED(I.dwFactory->CreateTextLayout(s.c_str(), static_cast<UINT32>(s.size()), fmt, boxW, size * 3.0f, &textLayout))) {
        return;
    }
    textLayout->SetTextAlignment(ta);

    I.d2dCtx->SetTransform(D2D1::Matrix3x2F::Scale(I.scale, I.scale) * D2D1::Matrix3x2F::Translation(I.vpX, I.vpY));
    I.brush->SetColor(D2D1::ColorF(col.r, col.g, col.b, Clamp01(col.a)));
    I.d2dCtx->DrawTextLayout(D2D1::Point2F(left, y), textLayout.Get(), I.brush.Get());
}
