// A small window for tests/closeapp.js. It keeps one core busy (so that it is in the list) and says what happens to it.
#include <windows.h>
#include <stdio.h>
#pragma comment(lib, "user32")
static LRESULT CALLBACK W(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_ACTIVATE && LOWORD(w)) { puts("front"); fflush(stdout); } if (m == WM_CLOSE) { puts("asked"); fflush(stdout); PostQuitMessage(0); return 0; } return DefWindowProcA(h, m, w, l); }
int main() { WNDCLASSA c = {}; c.lpfnWndProc = W; c.lpszClassName = "ValkyrTry"; c.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1); RegisterClassA(&c); HWND h = CreateWindowExA(0, "ValkyrTry", "Valkyr test", WS_OVERLAPPEDWINDOW, 20, 20, 260, 90, 0, 0, 0, 0); ShowWindow(h, SW_SHOWNOACTIVATE);
    CreateThread(0, 0, [](void*) -> DWORD { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); for (;;) YieldProcessor(); }, 0, 0, 0); SetTimer(h, 1, 25000, [](HWND, UINT, UINT_PTR, DWORD) { ExitProcess(2); }); MSG m; while (GetMessageA(&m, 0, 0, 0) > 0) DispatchMessageA(&m); return 0; }
