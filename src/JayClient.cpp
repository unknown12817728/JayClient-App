
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <windowsx.h>
#include <string>
#include <vector>
#include <cmath>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

static HINSTANCE g_instance{};
static HWND g_watermark{};
static HWND g_menu{};
static bool g_menuVisible = false;
static bool g_features[8]{};

static const wchar_t* g_featureNames[] = {
    L"Fullbright", L"X-ray", L"ESP", L"FPS Counter",
    L"Keystrokes", L"Coordinates", L"Zoom", L"Toggle Sprint"
};

static constexpr int HOTKEY_ID = 1;
static constexpr UINT_PTR TIMER_ID = 7;

static COLORREF Blend(COLORREF a, COLORREF b, double t) {
    int r = int(GetRValue(a) + (GetRValue(b) - GetRValue(a)) * t);
    int g = int(GetGValue(a) + (GetGValue(b) - GetGValue(a)) * t);
    int bl = int(GetBValue(a) + (GetBValue(b) - GetBValue(a)) * t);
    return RGB(r, g, bl);
}

static void DrawGradientText(HDC dc, const wchar_t* text, int x, int y, DWORD tick) {
    HFONT font = CreateFontW(
        30, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    HFONT oldFont = (HFONT)SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);

    int px = x;
    const int len = (int)wcslen(text);

    for (int i = 0; i < len; ++i) {
        wchar_t ch[2]{ text[i], 0 };

        double phase = (double)(tick % 2400) / 2400.0;
        double t = 0.5 + 0.5 * sin((i * 0.32) + phase * 6.2831853);

        COLORREF c = Blend(
            RGB(42, 125, 255),
            RGB(85, 225, 255),
            t
        );

        SetTextColor(dc, c);
        TextOutW(dc, px, y, ch, 1);

        SIZE sz{};
        GetTextExtentPoint32W(dc, ch, 1, &sz);
        px += sz.cx;
    }

    SelectObject(dc, oldFont);
    DeleteObject(font);
}

static void PaintWatermark(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);

    RECT r{};
    GetClientRect(hwnd, &r);

    HBRUSH clear = CreateSolidBrush(RGB(18, 18, 28));
    FillRect(dc, &r, clear);
    DeleteObject(clear);

    SetBkMode(dc, TRANSPARENT);
    DrawGradientText(dc, L"JayClient", 8, 3, GetTickCount());

    EndPaint(hwnd, &ps);
}

static void PaintMenu(HWND hwnd) {
    PAINTSTRUCT ps{};
    HDC dc = BeginPaint(hwnd, &ps);

    RECT r{};
    GetClientRect(hwnd, &r);

    HBRUSH bg = CreateSolidBrush(RGB(19, 16, 31));
    FillRect(dc, &r, bg);
    DeleteObject(bg);

    HPEN border = CreatePen(PS_SOLID, 2, RGB(85, 65, 155));
    HPEN oldPen = (HPEN)SelectObject(dc, border);
    HBRUSH oldBrush = (HBRUSH)SelectObject(
        dc, GetStockObject(NULL_BRUSH)
    );

    RoundRect(dc, 1, 1, r.right - 1, r.bottom - 1, 14, 14);

    SelectObject(dc, oldBrush);
    SelectObject(dc, oldPen);
    DeleteObject(border);

    SetBkMode(dc, TRANSPARENT);

    HFONT titleFont = CreateFontW(
        23, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    HFONT oldFont = (HFONT)SelectObject(dc, titleFont);
    SetTextColor(dc, RGB(105, 170, 255));
    TextOutW(dc, 20, 15, L"JayClient Menu", 13);

    SelectObject(dc, oldFont);
    DeleteObject(titleFont);

    HPEN line = CreatePen(PS_SOLID, 1, RGB(65, 54, 95));
    oldPen = (HPEN)SelectObject(dc, line);

    MoveToEx(dc, 18, 52, nullptr);
    LineTo(dc, r.right - 18, 52);

    SelectObject(dc, oldPen);
    DeleteObject(line);

    HFONT rowFont = CreateFontW(
        17, 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI"
    );

    oldFont = (HFONT)SelectObject(dc, rowFont);

    for (int i = 0; i < 8; ++i) {
        int y = 67 + i * 40;

        SetTextColor(dc, RGB(230, 226, 245));

        TextOutW(
            dc, 22, y,
            g_featureNames[i],
            (int)wcslen(g_featureNames[i])
        );

        RECT pill{
            r.right - 82, y - 1,
            r.right - 22, y + 25
        };

        HBRUSH pillBrush = CreateSolidBrush(
            g_features[i]
                ? RGB(73, 130, 220)
                : RGB(65, 59, 78)
        );

        FillRect(dc, &pill, pillBrush);
        DeleteObject(pillBrush);

        SetTextColor(dc, RGB(255, 255, 255));

        const wchar_t* state = g_features[i] ? L"ON" : L"OFF";

        SIZE sz{};
        GetTextExtentPoint32W(
            dc, state, (int)wcslen(state), &sz
        );

        TextOutW(
            dc,
            pill.left + (pill.right - pill.left - sz.cx) / 2,
            y + 2,
            state,
            (int)wcslen(state)
        );
    }

    SelectObject(dc, oldFont);
    DeleteObject(rowFont);

    SetTextColor(dc, RGB(120, 180, 255));
    TextOutW(dc, 22, 397, L"RSHIFT  -  OPEN / CLOSE", 23);

    EndPaint(hwnd, &ps);
}

static LRESULT CALLBACK WatermarkProc(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp
) {
    if (msg == WM_PAINT) {
        PaintWatermark(hwnd);
        return 0;
    }

    if (msg == WM_TIMER) {
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    }

    if (msg == WM_DESTROY) {
        KillTimer(hwnd, TIMER_ID);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

static LRESULT CALLBACK MenuProc(
    HWND hwnd, UINT msg, WPARAM wp, LPARAM lp
) {
    switch (msg) {
    case WM_PAINT:
        PaintMenu(hwnd);
        return 0;

    case WM_LBUTTONDOWN: {
        int y = GET_Y_LPARAM(lp);

        if (y >= 60 && y < 387) {
            int index = (y - 67) / 40;

            if (index >= 0 && index < 8) {
                g_features[index] = !g_features[index];
                InvalidateRect(hwnd, nullptr, TRUE);
            }
        }

        return 0;
    }

    case WM_DESTROY:
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wp, lp);
}

static bool RegisterWindowClass(
    const wchar_t* name, WNDPROC proc
) {
    WNDCLASSEXW wc{ sizeof(wc) };

    wc.lpfnWndProc = proc;
    wc.hInstance = g_instance;
    wc.lpszClassName = name;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);

    return RegisterClassExW(&wc) != 0 ||
        GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

static DWORD WINAPI OverlayThread(LPVOID) {
    RegisterWindowClass(
        L"JayClientWatermarkWindow", WatermarkProc
    );

    RegisterWindowClass(
        L"JayClientMenuWindow", MenuProc
    );

    g_watermark = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
        L"JayClientWatermarkWindow",
        L"JayClient",
        WS_POPUP,
        18, 18, 220, 48,
        nullptr, nullptr, g_instance, nullptr
    );

    if (g_watermark) {
        SetLayeredWindowAttributes(
            g_watermark,
            RGB(18, 18, 28),
            0,
            LWA_COLORKEY
        );

        ShowWindow(g_watermark, SW_SHOWNOACTIVATE);
        SetTimer(g_watermark, TIMER_ID, 45, nullptr);
    }

    g_menu = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
        L"JayClientMenuWindow",
        L"JayClient Menu",
        WS_POPUP,
        18, 76, 330, 440,
        nullptr, nullptr, g_instance, nullptr
    );

    if (g_menu) {
        ShowWindow(g_menu, SW_HIDE);
    }

    RegisterHotKey(
        nullptr,
        HOTKEY_ID,
        MOD_NOREPEAT,
        VK_RSHIFT
    );

    MSG msg{};

    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_HOTKEY &&
            msg.wParam == HOTKEY_ID) {

            g_menuVisible = !g_menuVisible;

            if (g_menu) {
                ShowWindow(
                    g_menu,
                    g_menuVisible
                        ? SW_SHOWNOACTIVATE
                        : SW_HIDE
                );
            }
        }

        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    UnregisterHotKey(nullptr, HOTKEY_ID);

    if (g_menu) DestroyWindow(g_menu);
    if (g_watermark) DestroyWindow(g_watermark);

    return 0;
}

extern "C" __declspec(dllexport) void JayClientStart() {
    static HANDLE thread = nullptr;

    if (!thread) {
        thread = CreateThread(
            nullptr, 0, OverlayThread, nullptr, 0, nullptr
        );
    }
}

extern "C" __declspec(dllexport) void JayClientStop() {
    // The standalone version is closed by exiting its process.
}

int WINAPI wWinMain(
    HINSTANCE instance,
    HINSTANCE,
    PWSTR,
    int
) {
    g_instance = instance;

    JayClientStart();

    MSG msg{};

    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return 0;
}
