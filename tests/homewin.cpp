// A window for tests/movewin.sh that always opens on the main screen, like programs that remember their place. Says where it is whenever that changes.
// homewin <x> <y> <w> <h> [max] [back] [quiet] [mouse] [late]: maximised; puts itself back once after 300 ms; does not come to the front; only moves the mouse on the main screen; shows itself after 1.5 s
#include <windows.h>
#include <stdio.h>
#include <string.h>
#pragma comment(lib, "user32")
static int ax[4]; static void say(HWND h) { static RECT o; RECT r; GetWindowRect(h, &r); if (EqualRect(&r, &o)) return; o = r; printf("%ld %ld %ld %ld%s\n", r.left, r.top, r.right - r.left, r.bottom - r.top, IsZoomed(h) ? " max" : ""); fflush(stdout); }
static LRESULT CALLBACK W(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_WINDOWPOSCHANGED) { LRESULT r = DefWindowProcA(h, m, w, l); say(h); return r; } if (m == WM_CLOSE) { PostQuitMessage(0); return 0; } return DefWindowProcA(h, m, w, l); }
int main(int n, char** v) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); for (int i = 0; i < 4; i++) ax[i] = atoi(v[i + 1]); auto has = [&](const char* s) { for (int i = 5; i < n; i++) if (!strcmp(v[i], s)) return true; return false; };
    if (has("mouse")) { for (int i = 0; i < 20; i++) { SetCursorPos(500 + i * 3, 1000); Sleep(40); } return 0; } if (has("late")) Sleep(1500);
    WNDCLASSA c = {}; c.lpfnWndProc = W; c.lpszClassName = "ValkyrHome"; c.hbrBackground = (HBRUSH)(COLOR_HIGHLIGHT + 1); RegisterClassA(&c); HWND h = CreateWindowExA(0, "ValkyrHome", "Valkyr test", WS_OVERLAPPEDWINDOW, ax[0], ax[1], ax[2], ax[3], 0, 0, 0, 0);
    ShowWindow(h, has("max") ? SW_SHOWMAXIMIZED : has("quiet") ? SW_SHOWNOACTIVATE : SW_SHOWNORMAL); say(h); if (has("back")) SetTimer(h, 1, 300, [](HWND w, UINT, UINT_PTR i, DWORD) { KillTimer(w, i); SetWindowPos(w, 0, ax[0], ax[1], ax[2], ax[3], SWP_NOZORDER | SWP_NOACTIVATE); });
    SetTimer(h, 2, 2600, [](HWND, UINT, UINT_PTR, DWORD) { ExitProcess(0); }); MSG m; while (GetMessageA(&m, 0, 0, 0) > 0) DispatchMessageA(&m); return 0; }
