// Test window: writes down every touch it gets (touchwin.txt) and can move a picture without a pause, so the screen part can be checked.
#include <windows.h>
#include <windowsx.h>
#include <stdio.h>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
static FILE* f; static int n; static bool mv;
static LRESULT CALLBACK wp(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_POINTERDOWN || m == WM_POINTERUP || m == WM_POINTERUPDATE) { POINTER_INFO i; GetPointerInfo(GET_POINTERID_WPARAM(w), &i); POINT p = i.ptPixelLocation; ScreenToClient(h, &p); fprintf(f, "%s type=%d id=%d x=%ld y=%ld t=%llu\n", m == WM_POINTERDOWN ? "DOWN" : m == WM_POINTERUP ? "UP" : "MOVE", (int)i.pointerType, i.pointerId, p.x, p.y, GetTickCount64()); fflush(f); }
    if (m == WM_CONTEXTMENU || m == WM_RBUTTONUP || m == WM_LBUTTONDOWN || m == WM_MOUSEWHEEL || m == WM_CHAR || m == WM_GESTURE) { fprintf(f, "msg %x w=%llx\n", m, (unsigned long long)w); fflush(f); }
    if (m == WM_MOUSEMOVE) { static int c; if (++c % 20 == 0) { fprintf(f, "mouse %d %d\n", GET_X_LPARAM(l), GET_Y_LPARAM(l)); fflush(f); } }
    if (m == WM_TIMER || m == WM_USER) { n++; InvalidateRect(h, 0, 0); return 0; }
    if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); RECT r; GetClientRect(h, &r); HDC md = CreateCompatibleDC(d); HBITMAP b = CreateCompatibleBitmap(d, r.right, r.bottom); SelectObject(md, b); HBRUSH bg = CreateSolidBrush(0x302820); FillRect(md, &r, bg); DeleteObject(bg); int s = 1 << 5; for (int y = 0; y < r.bottom; y += s) for (int x = -s; x < r.right; x += s) if ((x / s + y / s) & 1) { HBRUSH q = CreateSolidBrush(RGB((x * 3 + n * 5) & 255, (y * 5 + n * 3) & 255, (x + y + n * 7) & 255)); RECT t = { x + n % s, y, x + n % s + s, y + s }; FillRect(md, &t, q); DeleteObject(q); } char c[40]; int k = sprintf(c, " %d ", n); TextOutA(md, 10, 10, c, k); BitBlt(d, 0, 0, r.right, r.bottom, md, 0, 0, SRCCOPY); DeleteObject(b); DeleteDC(md); EndPaint(h, &p); return 0; }
    if (m == WM_DESTROY) PostQuitMessage(0); return DefWindowProcW(h, m, w, l);
}
// touchwin <seconds> <move 0/1> <w> <h>
int WINAPI WinMain(HINSTANCE in, HINSTANCE, LPSTR a, int) {
    int s = 15, m = 0, w = 640, hh = 400; sscanf(a, "%d %d %d %d", &s, &m, &w, &hh); mv = m; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); f = fopen("touchwin.txt", "w"); WNDCLASSW c = {}; c.lpfnWndProc = wp; c.hInstance = in; c.lpszClassName = L"DhTouch"; c.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW); RegisterClassW(&c); RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
    HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"DhTouch", L"", WS_POPUP, wa.left, wa.bottom - hh, w, hh, 0, 0, in, 0); RegisterTouchWindow(h, 0); UnregisterTouchWindow(h); ShowWindow(h, SW_SHOWNOACTIVATE); fprintf(f, "win %ld %ld %d %d screen %d %d\n", wa.left, wa.bottom - hh, w, hh, GetSystemMetrics(0), GetSystemMetrics(1)); fflush(f); ULONGLONG e = GetTickCount64() + s * 1000; if (mv) SetTimer(h, 1, 10, 0);
    MSG q; while (GetTickCount64() < e) { MsgWaitForMultipleObjects(0, 0, FALSE, 100, QS_ALLINPUT); while (PeekMessageW(&q, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&q); DispatchMessageW(&q); } } DestroyWindow(h); fclose(f); return 0;
}
