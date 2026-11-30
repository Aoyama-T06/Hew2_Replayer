// =====================================================================
//  main.cpp ― ウィンドウ作成とメインループ
//  ゲームは 1/60秒 ごとに固定で更新し（記録と再生がズレないように）、描画は毎フレーム行う
// =====================================================================
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "Renderer.h"
#include "Input.h"
#include "Game.h"

namespace {

Renderer* g_renderer = nullptr;
Input g_input;
bool g_fullscreen = false;
WINDOWPLACEMENT g_prevPlacement = {};

// F11 / Alt+Enter：ボーダーレス全画面の切り替え
void ToggleFullscreen(HWND hwnd) {
    const DWORD style = static_cast<DWORD>(GetWindowLongW(hwnd, GWL_STYLE));
    if (!g_fullscreen) {
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        g_prevPlacement.length = sizeof(g_prevPlacement);
        if (GetWindowPlacement(hwnd, &g_prevPlacement) &&
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongW(hwnd, GWL_STYLE, static_cast<LONG>((style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP));
            SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
            g_fullscreen = true;
        }
    } else {
        SetWindowLongW(hwnd, GWL_STYLE, static_cast<LONG>((style & ~WS_POPUP) | WS_OVERLAPPEDWINDOW));
        SetWindowPlacement(hwnd, &g_prevPlacement);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        g_fullscreen = false;
    }
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (g_renderer && wp != SIZE_MINIMIZED) g_renderer->Resize(LOWORD(lp), HIWORD(lp));
        return 0;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN: {
        const bool repeat = (lp & (1 << 30)) != 0;
        const bool alt = (GetKeyState(VK_MENU) & 0x8000) != 0;
        if (!repeat && (wp == VK_F11 || (wp == VK_RETURN && alt))) { ToggleFullscreen(hwnd); return 0; }
        if (msg == WM_SYSKEYDOWN && wp == VK_F4) break;   // Alt+F4 は通常どおり閉じる
        g_input.OnKeyDown(static_cast<int>(wp));
        return 0;
    }
    case WM_KEYUP:
    case WM_SYSKEYUP:
        g_input.OnKeyUp(static_cast<int>(wp));
        return 0;   // Alt を離したときにメニューに入らないように

    case WM_KILLFOCUS:
        g_input.Clear();
        break;

    case WM_GETMINMAXINFO: {
        MINMAXINFO* mmi = reinterpret_cast<MINMAXINFO*>(lp);
        mmi->ptMinTrackSize.x = 480;
        mmi->ptMinTrackSize.y = 300;
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// 高DPI対応（4Kモニターでもぼやけないように）
void EnableDpiAwareness() {
    using SetCtxFn = BOOL(WINAPI*)(HANDLE);
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll")) {
        FARPROC proc = GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (proc) {
            SetCtxFn fn = reinterpret_cast<SetCtxFn>(reinterpret_cast<void*>(proc));
            if (fn(reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4)))) return;   // PER_MONITOR_AWARE_V2
        }
    }
    SetProcessDPIAware();
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    EnableDpiAwareness();

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    wc.hIcon = LoadIconW(nullptr, reinterpret_cast<LPCWSTR>(IDI_APPLICATION));
    wc.lpszClassName = L"ReplayEnemyWindow";
    RegisterClassExW(&wc);

    // 画面の8割くらいの大きさで、16:9 のウィンドウを中央に出す
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    const int workW = work.right - work.left, workH = work.bottom - work.top;
    int clientH = static_cast<int>(workH * 0.8f);
    int clientW = clientH * 16 / 9;
    if (clientW > static_cast<int>(workW * 0.9f)) { clientW = static_cast<int>(workW * 0.9f); clientH = clientW * 9 / 16; }
    RECT rc = { 0, 0, clientW, clientH };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    const int winW = rc.right - rc.left, winH = rc.bottom - rc.top;

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"リプレイ・エネミー（プロトタイプ）", WS_OVERLAPPEDWINDOW,
                                work.left + (workW - winW) / 2, work.top + (workH - winH) / 2, winW, winH,
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;

    Renderer renderer;
    {
        RECT client = {};
        GetClientRect(hwnd, &client);
        std::wstring error;
        if (!renderer.Init(hwnd, client.right - client.left, client.bottom - client.top, &error)) {
            MessageBoxW(hwnd, error.empty() ? L"DirectX 11 の初期化に失敗しました。" : error.c_str(),
                        L"リプレイ・エネミー", MB_OK | MB_ICONERROR);
            DestroyWindow(hwnd);
            return 1;
        }
    }
    g_renderer = &renderer;
    ShowWindow(hwnd, nCmdShow);

    Game game;

    LARGE_INTEGER freq, prev, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);
    double accumulator = 0.0;
    bool running = true;

    while (running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) { running = false; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        QueryPerformanceCounter(&now);
        double dt = static_cast<double>(now.QuadPart - prev.QuadPart) / static_cast<double>(freq.QuadPart);
        prev = now;
        if (dt > 0.25) dt = 0.25;   // ウィンドウを掴んで止めたときなど
        accumulator += dt;

        // 1/60秒ごとに固定で更新
        int steps = 0;
        while (accumulator >= cfg::FIXED_DT && steps < 5) {
            game.Update(g_input);
            g_input.EndUpdate();
            accumulator -= cfg::FIXED_DT;
            ++steps;
        }
        if (steps >= 5) accumulator = 0.0;

        if (game.WantsQuit()) { DestroyWindow(hwnd); continue; }

        if (IsIconic(hwnd)) { Sleep(16); continue; }   // 最小化中は描かない
        game.Draw(renderer);
        if (steps == 0) Sleep(0);
    }

    g_renderer = nullptr;
    return 0;
}
