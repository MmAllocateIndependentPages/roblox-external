// entry point
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <dwmapi.h>
#include <stdio.h>
#pragma comment(lib, "dwmapi.lib")

#include "console.h"
#include "offsets.h"
#include "memory.h"
#include "render.h"
#include "ui.h"

extern void CacheServices();
extern void UpdatePositions();

static HWND g_overlay = NULL;
static bool g_menuOpen = false;
static int g_tab = 0;

// wnd callback
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_ACTIVATE) return 0;
    return DefWindowProcA(hwnd, msg, wp, lp);
}

// create overlay
static HWND CreateOverlay() {
    WNDCLASSEXA wc = {};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.lpszClassName = "OverlayClass";
    RegisterClassExA(&wc);

    HWND hwnd = CreateWindowExA(
        WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        "OverlayClass", "Overlay",
        WS_POPUP,
        0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN),
        NULL, NULL, GetModuleHandleA(NULL), NULL);

    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    return hwnd;
}

int main() {
    Con::Init();
    Con::Banner();

    // fetch offsets
    Con::Info("fetching offsets...");
    if (!Offsets::fetchOffsets()) {
        Con::Warn("failed to fetch offsets, exiting");
        Sleep(3000);
        return 1;
    }
    char buf[128];
    snprintf(buf, sizeof(buf), "offsets loaded for %s", Offsets::ClientVersion.c_str());
    Con::Ok(buf);

    // find roblox
    Con::Info("waiting for roblox...");
    while (true) {
        HWND rbx = FindWindowA(NULL, "Roblox");
        if (rbx) break;
        Sleep(500);
    }
    Con::Ok("roblox found");

    // attach process
    canada->attach_to_process("RobloxPlayerBeta.exe");
    if (!canada->get_process_id()) {
        Con::Warn("failed to attach");
        Sleep(3000);
        return 1;
    }
    snprintf(buf, sizeof(buf), "attached pid=%u base=0x%llX",
        canada->get_process_id(), canada->get_module_address());
    Con::Ok(buf);

    g_overlay = CreateOverlay();
    Con::Ok("overlay created");

    // first cache
    CacheServices();

    // pixel buffer
    int maxW = GetSystemMetrics(SM_CXSCREEN);
    int maxH = GetSystemMetrics(SM_CYSCREEN);
    uint32_t* pixels = new uint32_t[(size_t)maxW * maxH];

    uint64_t veAddr = 0;
    DWORD lastCache = GetTickCount();
    bool prevInsert = false;

    // main loop
    while (true) {
        // msg pump
        MSG msg;
        while (PeekMessageA(&msg, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageA(&msg);
        }

        // menu toggle
        bool insert = GetAsyncKeyState(VK_INSERT) & 0x8000;
        if (insert && !prevInsert) g_menuOpen = !g_menuOpen;
        prevInsert = insert;

        // click-through
        LONG_PTR exStyle = GetWindowLongPtrA(g_overlay, GWL_EXSTYLE);
        if (g_menuOpen)
            SetWindowLongPtrA(g_overlay, GWL_EXSTYLE, exStyle & ~WS_EX_TRANSPARENT);
        else
            SetWindowLongPtrA(g_overlay, GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT);

        // sync position
        HWND rbx = FindWindowA(NULL, "Roblox");
        if (!rbx) { Sleep(100); continue; }
        RECT rc;
        GetClientRect(rbx, &rc);
        POINT topLeft = {0, 0};
        ClientToScreen(rbx, &topLeft);
        int sw = rc.right - rc.left;
        int sh = rc.bottom - rc.top;
        if (sw <= 0 || sh <= 0 || sw > maxW || sh > maxH) { Sleep(16); continue; }

        SetWindowPos(g_overlay, HWND_TOPMOST, topLeft.x, topLeft.y, sw, sh, SWP_NOACTIVATE);

        // recache players
        if (GetTickCount() - lastCache > 2000) {
            CacheServices();
            veAddr = canada->read<uint64_t>(canada->get_module_address() + Offsets::VisualEngine::Pointer);
            lastCache = GetTickCount();
        }

        // view matrix
        float vm[16] = {};
        if (veAddr) {
            ReadProcessMemory(canada->get_process_handle(),
                reinterpret_cast<void*>(veAddr + Offsets::VisualEngine::ViewMatrix),
                vm, sizeof(vm), nullptr);
        }

        // update pos
        UpdatePositions();

        // mouse state
        POINT cursor;
        GetCursorPos(&cursor);
        int mouseX = cursor.x - topLeft.x;
        int mouseY = cursor.y - topLeft.y;
        bool mouseDown = GetAsyncKeyState(VK_LBUTTON) & 0x8000;
        bool mouseRight = GetAsyncKeyState(VK_RBUTTON) & 0x8000;

        // aimbot
        UI::RunAimbot(sw, sh, vm);

        // render
        Render::Begin(sw, sh, pixels);
        UI::DrawDebug(pixels, sw, sh);
        UI::DrawESP(pixels, sw, sh, vm);
        UI::DrawMenu(pixels, sw, sh, g_menuOpen, g_tab, mouseX, mouseY, mouseDown, mouseRight);
        Render::End(g_overlay, sw, sh, pixels);

        Sleep(16);
    }

    delete[] pixels;
    return 0;
}
