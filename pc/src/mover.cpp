// What is opened on the phone's screen stays on the phone's screen. Windows opens a program where it was the last time, and that is mostly the main screen.
// Runs only while the phone is a second monitor, in the small program that shows it. It hooks into nothing: it looks at the list of windows a few times a second.
#include "dh.h"
#include <dwmapi.h>
#include <shobjidl.h>
#include <wrl/client.h>
#include <deque>
#include <set>
using Microsoft::WRL::ComPtr; typedef ULONGLONG U; static const U LONGAGO = 15000;
static bool (*where)(RECT&); static SRWLOCK lk = SRWLOCK_INIT; static HANDLE ev; static DWORD shell; static ComPtr<IVirtualDesktopManager> desks;
namespace { struct Lock { Lock() { AcquireSRWLockExclusive(&lk); } ~Lock() { ReleaseSRWLockExclusive(&lk); } }; }

// ---- which screen the owner was busy with, and when ----
struct Use { U a, b; bool phone; }; static std::deque<Use> used; static U fingerAt, tapAt; static bool tapShell; static HWND curApp, before, raised;
static void use(bool phone, U t) { if (!used.empty() && used.back().phone == phone && t < used.back().b + LONGAGO) { used.back().b = t; return; } used.push_back({ t, t, phone }); if (used.size() > 200) used.pop_front(); }
static bool onPhone(U t) { for (size_t i = used.size(); i--;) if (used[i].a <= t + 150) return used[i].phone && t < used[i].b + LONGAGO; return false; }
static bool alive(HWND h) { return IsWindow(h) && IsWindowVisible(h) && !IsIconic(h); }
static bool isShell(HWND h) { DWORD p = 0; wchar_t c[64] = L""; GetWindowThreadProcessId(h, &p); GetClassNameW(h, c, 64); return p == shell && wcscmp(c, L"CabinetWClass") || !wcscmp(c, L"Windows.UI.Core.CoreWindow"); }      // the taskbar, the desktop, Start and the search
void mover::finger(int x, int y, bool down) { if (!ev) return; HWND h = down ? WindowFromPoint({ x, y }) : 0; if (h) h = GetAncestor(h, GA_ROOT); bool s = h && isShell(h); { Lock l; fingerAt = GetTickCount64(); use(true, fingerAt); if (down) { tapAt = fingerAt; tapShell = s; before = curApp && alive(curApp) ? curApp : 0; } } SetEvent(ev); }

// ---- windows ----
static int cloak(HWND h) { int c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c); return c; }
/** An ordinary window of a program: no menu, no hint, no dialog that belongs to another window, nothing of Windows' own. */
static bool app(HWND h) {
    if (!IsWindowVisible(h)) return false; LONG x = GetWindowLongW(h, GWL_EXSTYLE); if (x & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE)) return false; HWND o = GetWindow(h, GW_OWNER); if (o && IsWindowVisible(o) && !(x & WS_EX_APPWINDOW)) return false; DWORD p = 0; GetWindowThreadProcessId(h, &p); if (p == GetCurrentProcessId()) return false;
    wchar_t c[64] = L""; GetClassNameW(h, c, 64); if (!wcscmp(c, L"Windows.UI.Core.CoreWindow") || p == shell && wcscmp(c, L"CabinetWClass") && wcscmp(c, L"#32770")) return false; if (IsIconic(h)) return true; RECT r; return GetWindowRect(h, &r) && r.right - r.left >= 120 && r.bottom - r.top >= 60;
}
static U born(HWND h) { DWORD p = 0; GetWindowThreadProcessId(h, &p); HANDLE q = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, p); FILETIME a, b, c, d, n; U r = 0; if (q && GetProcessTimes(q, &a, &b, &c, &d)) { GetSystemTimeAsFileTime(&n); U s = ((U)a.dwHighDateTime << 32) | a.dwLowDateTime, e = ((U)n.dwHighDateTime << 32) | n.dwLowDateTime, g = e > s ? (e - s) / 10000 : 0, t = GetTickCount64(); r = g < t ? t - g : 0; } if (q) CloseHandle(q); return r; }
static bool there(HWND h, const RECT& a) { MONITORINFO m = { sizeof m }; return GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m) && EqualRect(&m.rcMonitor, &a); }
/** Covers a whole screen without a frame: a game or a film. These choose their screen themselves. */
static bool full(HWND h) { if (IsZoomed(h) || (GetWindowLongW(h, GWL_STYLE) & WS_CAPTION) == WS_CAPTION) return false; MONITORINFO m = { sizeof m }; RECT r; if (!GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &m) || !GetWindowRect(h, &r)) return false; const RECT& q = m.rcMonitor; return r.left <= q.left && r.top <= q.top && r.right >= q.right && r.bottom >= q.bottom; }
static RECT work(const RECT& a) { MONITORINFO m = { sizeof m }; return GetMonitorInfoW(MonitorFromPoint({ (a.left + a.right) / 2, (a.top + a.bottom) / 2 }, MONITOR_DEFAULTTONEAREST), &m) ? m.rcWork : a; }
/** Moves a window to the phone. What is too big for it is made smaller, and what would fill most of it anyway fills it completely. Never waits for the program. */
static void bring(HWND h, const RECT& a) {
    RECT w = work(a), r; LONG st = GetWindowLongW(h, GWL_STYLE); bool max = IsZoomed(h) != 0, grow = st & WS_THICKFRAME; WINDOWPLACEMENT p = { sizeof p }; if (max && GetWindowPlacement(h, &p)) r = p.rcNormalPosition; else if (!GetWindowRect(h, &r)) return;
    int ww = w.right - w.left, wh = w.bottom - w.top, cw = r.right - r.left, ch = r.bottom - r.top; bool big = max || (st & WS_MAXIMIZEBOX) && (cw > ww || ch > wh || cw > ww * 3 / 5 && ch > wh * 3 / 5); if (grow || max) { cw = std::min(cw, ww * 9 / 10); ch = std::min(ch, wh * 9 / 10); } int x = w.left + std::max(0, (ww - cw) / 2), y = w.top + std::max(0, (wh - ch) / 2);
    if (max) { p.flags = WPF_ASYNCWINDOWPLACEMENT; p.showCmd = SW_SHOWNOACTIVATE; p.rcNormalPosition = { x, y, x + cw, y + ch }; SetWindowPlacement(h, &p); } else SetWindowPos(h, 0, x, y, cw, ch, SWP_NOZORDER | SWP_NOACTIVATE | SWP_ASYNCWINDOWPOS | (grow ? 0 : SWP_NOSIZE)); if (big) ShowWindowAsync(h, SW_MAXIMIZE);
}
struct Want { U end, last; int left; };
namespace { struct Seen { std::set<HWND> now, away; const std::set<HWND>* was; }; }
static BOOL CALLBACK each(HWND h, LPARAM l) {
    Seen& s = *(Seen*)l; if (!app(h)) return TRUE; if (!cloak(h)) { s.now.insert(h); return TRUE; }
    if (s.was->count(h)) { s.away.insert(h); return TRUE; } BOOL here = TRUE; if (desks) desks->IsWindowOnCurrentVirtualDesktop(h, &here); if (!here) s.away.insert(h); return TRUE;      // on another desktop of Windows: it was there all the time. Hidden on this one: a Store app that is just starting
}
static DWORD WINAPI loop(void*) {
    CoInitializeEx(0, COINIT_MULTITHREADED); CoCreateInstance(CLSID_VirtualDesktopManager, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&desks)); std::set<HWND> known; std::map<HWND, Want> want; HWND front = 0; POINT at = {}; GetCursorPos(&at); LASTINPUTINFO li = { sizeof li }; GetLastInputInfo(&li); DWORD input = li.dwTime; bool first = true;
    while (!linkDown) {
        RECT a; bool ok = where(a); U t = GetTickCount64(); HWND fg = GetForegroundWindow(), got = 0; bool shellTap = false, last = false; HWND was = 0;
        { Lock l; bool finger = t < fingerAt + 500; POINT c; if (GetCursorPos(&c) && (c.x != at.x || c.y != at.y)) { bool in = ok && PtInRect(&a, c); if (in || !finger) use(in, t); at = c; } else if (GetLastInputInfo(&li) && li.dwTime != input && !finger) { bool mouse = (GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8001; if (mouse) use(ok && PtInRect(&a, at), t); else if (fg) use(ok && there(fg, a), t); } input = li.dwTime;
            last = !used.empty() && used.back().phone; shellTap = tapShell && last && (t < tapAt + 2000 || front && isShell(front) && onPhone(t)); was = before; got = raised; raised = 0; }
        Seen s; s.was = &known; EnumWindows(each, (LPARAM)&s); if (got) want[got] = { t + 2500, 0, 4 };
        if (ok && !first) for (HWND h : s.now) if (!known.count(h)) { U b = born(h); Lock l; if (b && t < b + 120000 ? onPhone(b) : onPhone(t)) want[h] = { t + 2500, 0, 4 }; }
        if (fg != front) { if (ok && fg && fg != was && shellTap && known.count(fg) && app(fg) && (!was || alive(was))) want[fg] = { t + 1500, 0, 3 }; front = fg; }      // a window that was open already, called with the phone's own taskbar
        if (fg && app(fg)) { Lock l; curApp = fg; }
        for (auto i = want.begin(); i != want.end();) { HWND h = i->first; Want& w = i->second; GUITHREADINFO g = { sizeof g }; bool drag = GetGUIThreadInfo(GetWindowThreadProcessId(h, 0), &g) && g.flags & GUI_INMOVESIZE; if (!ok || t > w.end || !IsWindow(h) || drag || w.left < 1 || full(h)) { i = want.erase(i); continue; }
            if (alive(h) && t >= w.last + 160) { RECT r, k = work(a); bool in = there(h, a), fits = IsZoomed(h) || GetWindowRect(h, &r) && r.right - r.left <= k.right - k.left + 16 && r.bottom - r.top <= k.bottom - k.top + 16 || !(GetWindowLongW(h, GWL_STYLE) & WS_THICKFRAME); if (!in || !fits) { bring(h, a); w.left--; w.last = t; } } ++i; }      // looks again for a moment: many programs put themselves back once
        known.swap(s.now); known.insert(s.away.begin(), s.away.end()); first = false; U busy; { Lock l; busy = used.empty() || !used.back().phone ? 0 : used.back().b; } WaitForSingleObject(ev, !want.empty() || t < busy + 20000 ? 80 : 400);
    }
    desks.Reset(); CoUninitialize(); return 0;
}
void mover::start(bool (*w)(RECT&)) { if (ev) return; where = w; GetWindowThreadProcessId(GetShellWindow(), &shell); ev = CreateEventW(0, 0, 0, 0); HANDLE h = CreateThread(0, 262144, loop, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); if (h) CloseHandle(h); }
/** The "Open" button of the phone: starts a program, or fetches it from the other screen when it runs already. */
static DWORD WINAPI opener(void* p) {
    J* a = (J*)p; CoInitializeEx(0, COINIT_APARTMENTTHREADED); { Lock l; U t = GetTickCount64(); use(true, t); tapAt = t; tapShell = true; before = 0; } S err; const S& k = (*a)["k"].s; if (k != "app" && k != "file" && k != "url") err = "That can't be opened here"; else { act::raised = 0; if (act::run(*a, err) && act::raised) { Lock l; raised = act::raised; } } if (!err.empty()) sendJson("{\"t\":\"say\",\"s\":" + jstr(err) + "}");
    { Lock l; use(true, GetTickCount64()); } SetEvent(ev); CoUninitialize(); delete a; return 0;
}
void mover::open(const J& a) { if (!ev) return; HANDLE h = CreateThread(0, 0, opener, new J(a), 0, 0); if (h) CloseHandle(h); }
