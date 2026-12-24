// Gaming mode - start-up, picking the app to watch, settings, timer
#include "draw.h"
#include <shellapi.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <stdarg.h>
#include <share.h>
#include <shlobj.h>
#include <algorithm>
namespace hr {
State g; HINSTANCE g_inst; ID2D1Factory* g_d2d; IDWriteFactory* g_dw;
bool newD2D() { if (g_d2d) g_d2d->Release(); g_d2d = 0; return SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g_d2d)); }
static std::wstring dir;
std::wstring dataDir() { return dir; }
#define TICK_MS 500

std::wstring fmt(const wchar_t* f, ...) { wchar_t b[512]; va_list a; va_start(a, f); _vsnwprintf_s(b, 512, _TRUNCATE, f, a); va_end(a); return b; }
static std::wstring low(std::wstring s) { for (auto& c : s) c = towlower(c); return s; }
std::wstring exeOfPid(DWORD pid, std::wstring* path) {
    wchar_t b[1024]; DWORD n = 1024; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return L""; bool r = QueryFullProcessImageNameW(h, 0, b, &n); CloseHandle(h); if (!r) return L"";
    if (path) *path = b; const wchar_t* q = wcsrchr(b, L'\\'); return q ? q + 1 : b;
}
// ---- settings: a small text file next to the .exe, nothing in the registry ----
static std::wstring ini() { return dir + L"\\settings.ini"; }
static void put(const wchar_t* k, const std::wstring& v) { WritePrivateProfileStringW(L"headroom", k, v.c_str(), ini().c_str()); }
static int geti(const wchar_t* k, int d) { return (int)GetPrivateProfileIntW(L"headroom", k, d, ini().c_str()); }
int iniInt(const wchar_t* k, int d) { return geti(k, d); }
// a game with its own saved settings has a section [game:name.exe]; what it does not hold comes from the normal settings
static std::wstring gsec(const std::wstring& exe) { return L"game:" + low(exe); }
static void putg(const wchar_t* k, const std::wstring& v) { WritePrivateProfileStringW(g.prof.empty() ? L"headroom" : gsec(g.prof).c_str(), k, v.c_str(), ini().c_str()); }
static int getg(const wchar_t* k, int d) { int v = geti(k, d); return g.prof.empty() ? v : (int)GetPrivateProfileIntW(gsec(g.prof).c_str(), k, v, ini().c_str()); }
static std::wstring gets(const std::wstring& sec, const wchar_t* k) { wchar_t b[1024]; GetPrivateProfileStringW(sec.c_str(), k, L"", b, 1024, ini().c_str()); return b; }
int appSetting(const std::wstring& exe, int def) { return (int)GetPrivateProfileIntW(L"apps", low(exe).c_str(), def, ini().c_str()); }
void setApp(const std::wstring& exe, int act) { WritePrivateProfileStringW(L"apps", low(exe).c_str(), fmt(L"%d", act).c_str(), ini().c_str()); }
void saveConfig() {
    CreateDirectoryW(dir.c_str(), 0); if (GetFileAttributesW(ini().c_str()) == INVALID_FILE_ATTRIBUTES) { HANDLE f = CreateFileW(ini().c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0); if (f != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(f, "\xFF\xFE", 2, &n, 0); CloseHandle(f); } }
    const Config& c = g.c; put(L"pick", c.pick); put(L"ondesktop", fmt(L"%d", c.onDesktop)); put(L"zoom", fmt(L"%d", c.zoom)); put(L"ontop", fmt(L"%d", c.onTop)); put(L"hotkey", fmt(L"%d", (int)(c.hkMod << 16 | c.hkVk))); put(L"period", fmt(L"%d", c.period)); put(L"occore", fmt(L"%d", c.ocCore)); put(L"ocmem", fmt(L"%d", c.ocMem)); put(L"ocauto", fmt(L"%d", c.ocAuto)); put(L"stay", fmt(L"%d", c.stay));
    putg(L"overlay", fmt(L"%d", c.overlay)); putg(L"corner", fmt(L"%d", c.corner)); putg(L"size", fmt(L"%d", c.size)); putg(L"alpha", fmt(L"%d", c.alpha)); putg(L"items", fmt(L"%d", (int)c.items)); putg(L"boost", fmt(L"%d", (int)c.boost));
    putg(L"fpscap", fmt(L"%d", c.fpsCap)); putg(L"vsync", fmt(L"%d", c.vsync)); putg(L"latency", fmt(L"%d", c.lat)); putg(L"texture", fmt(L"%d", c.tex)); putg(L"turbo", fmt(L"%d", c.turbo)); putg(L"priority", fmt(L"%d", c.prio));
}
static void loadLayout() {                                           // the part a game can have its own version of
    Config& c = g.c; int def = (int)(1u << M_FPS | 1u << M_FT | 1u << M_LOW | 1u << M_GPU | 1u << M_GTEMP | 1u << M_GCLK | 1u << M_VRAM | 1u << M_CPU | 1u << M_CTEMP | 1u << M_CCLK | 1u << M_RAM | ITEM_GRAPH), all = (1 << B_COUNT) - 1;
    c.overlay = getg(L"overlay", 1) != 0; c.corner = getg(L"corner", 0) & 3; c.size = std::min(2, std::max(0, getg(L"size", 1))); c.alpha = std::min(100, std::max(0, getg(L"alpha", 72))); c.items = (uint32_t)getg(L"items", def); c.boost = getg(L"boost", all) & all;
    auto in = [](int v, int hi) { return v < 0 || v > hi ? 0 : v; }; c.fpsCap = in(getg(L"fpscap", 0), 500); c.vsync = in(getg(L"vsync", 0), 2); c.lat = in(getg(L"latency", 0), 1); c.tex = in(getg(L"texture", 0), 2); c.turbo = in(getg(L"turbo", 0), 2); c.prio = in(getg(L"priority", 0), 1);
}
static bool hasProfile(const std::wstring& exe) { return !exe.empty() && GetPrivateProfileIntW(gsec(exe).c_str(), L"auto", 0, ini().c_str()) == 1; }
static void useProfile(const std::wstring& exe) { std::wstring p = hasProfile(exe) ? low(exe) : L""; if (p == g.prof) return; g.prof = p; loadLayout(); overlay::update(); }
void saveGame(const std::wstring& path, const std::wstring& gpuOld, const std::wstring& nvOld) { std::wstring s = gsec(path.substr(path.rfind(L'\\') + 1)); WritePrivateProfileStringW(s.c_str(), L"path", path.c_str(), ini().c_str()); WritePrivateProfileStringW(s.c_str(), L"gpuold", gpuOld.c_str(), ini().c_str()); WritePrivateProfileStringW(s.c_str(), L"nvold", nvOld.c_str(), ini().c_str()); }
void refreshGameNv() { std::wstring s = gsec(g.prof), p = gets(s, L"path"), o = gets(s, L"nvold"); if (p.empty() || !nv::present()) return; if (!o.empty()) nv::gameOff(p, o); WritePrivateProfileStringW(s.c_str(), L"nvold", nv::gameOn(p).c_str(), ini().c_str()); }
bool gameHasNv() { return !g.prof.empty() && !gets(gsec(g.prof), L"nvold").empty(); }
std::vector<std::wstring> profiles() { std::vector<wchar_t> b(16384); GetPrivateProfileSectionNamesW(b.data(), 16384, ini().c_str()); std::vector<std::wstring> v; for (const wchar_t* p = b.data(); *p; p += wcslen(p) + 1) if (!wcsncmp(p, L"game:", 5)) v.push_back(p + 5); return v; }
void setProfile(bool on) {
    if (!on) { dropProfile(g.prof); return; } if (!g.t.pid || g.t.path.empty() || !g.prof.empty()) return; saveConfig(); std::wstring a, b; boost::gameSettings(g.t.path, a, b);
    WritePrivateProfileStringW(gsec(g.t.exe).c_str(), L"auto", L"1", ini().c_str()); g.prof = low(g.t.exe); saveConfig(); remote::tray(3); if (!boost::active()) boost::on(true);
}
void dropProfile(const std::wstring& exe) {
    if (exe.empty()) return; std::wstring s = gsec(exe); boost::gameUndo(gets(s, L"path"), gets(s, L"gpuold"), gets(s, L"nvold")); WritePrivateProfileStringW(s.c_str(), 0, 0, ini().c_str()); if (g.prof == low(exe)) { g.prof = L""; loadLayout(); } remote::tray(3);
}
static void loadConfig() {
    Config& c = g.c; wchar_t b[512]; GetPrivateProfileStringW(L"headroom", L"pick", L"", b, 512, ini().c_str()); c.pick = b;
    c.zoom = std::min(100, std::max(60, geti(L"zoom", 100))); c.onTop = geti(L"ontop", 0) != 0; c.onDesktop = geti(L"ondesktop", 0) != 0; c.stay = geti(L"stay", 0) != 0; loadLayout();
    c.period = geti(L"period", 1000); if (c.period != 500 && c.period != 2000) c.period = 1000; c.ocCore = std::min((int)oc::CORE_HI, std::max((int)oc::CORE_LO, geti(L"occore", 0))); c.ocMem = std::min((int)oc::MEM_HI, std::max((int)oc::MEM_LO, geti(L"ocmem", 0))); c.ocAuto = geti(L"ocauto", 0) != 0; int hk = geti(L"hotkey", (int)((MOD_CONTROL | MOD_ALT) << 16 | 'F')); c.hkMod = hk >> 16; c.hkVk = hk & 0xFFFF;
}
// ---- the old program Headroom: its settings and saved games move over once ----
static const wchar_t* RUN = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static std::wstring oldDir() {
#ifdef DH_TEST
    wchar_t t[600]; return GetEnvironmentVariableW(L"DH_OLDHR", t, 600) ? t : L"";       // checks use a copy, never the real one
#else
    PWSTR p = 0; std::wstring r; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_UserProgramFiles, 0, 0, &p))) r = std::wstring(p) + L"\\Headroom"; CoTaskMemFree(p); return r;
#endif
}
static HWND oldWnd() {
#ifdef DH_TEST
    return 0;
#else
    return FindWindowW(L"HeadroomMain", 0);
#endif
}
std::wstring oldApp() { std::wstring d = oldDir(), e = d + L"\\Headroom.exe"; return !d.empty() && GetFileAttributesW(e.c_str()) != INVALID_FILE_ATTRIBUTES ? e : L""; }
void takeOver() {
    dir = dataFile(L"game"); std::wstring o = oldDir(); if (o.empty() || oldWnd()) return; o += L"\\data\\"; std::wstring from = o + L"settings.ini", rec = o + L"restore.txt";
    if (GetFileAttributesW(ini().c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(from.c_str()) != INVALID_FILE_ATTRIBUTES) {
        CreateDirectoryW(dir.c_str(), 0); if (!CopyFileW(from.c_str(), ini().c_str(), TRUE)) return;
        for (auto& p : profiles()) WritePrivateProfileStringW(gsec(p).c_str(), 0, 0, from.c_str());          // a saved game belongs to one program only, or removing the old one would undo it
#ifndef DH_TEST
        if (!RegGetValueW(HKEY_CURRENT_USER, RUN, L"Headroom", RRF_RT_REG_SZ, 0, 0, 0)) { put(L"stay", L"1"); RegDeleteKeyValueW(HKEY_CURRENT_USER, RUN, L"Headroom"); }      // it started with Windows for the overlay: Valkyr does that now
#endif
    }
    if (GetFileAttributesW(rec.c_str()) != INVALID_FILE_ATTRIBUTES && GetFileAttributesW((dir + L"\\restore.txt").c_str()) == INVALID_FILE_ATTRIBUTES) { CreateDirectoryW(dir.c_str(), 0); MoveFileExW(rec.c_str(), (dir + L"\\restore.txt").c_str(), MOVEFILE_COPY_ALLOWED); }      // it crashed and left something to put back
}
/** Two programs must not change the same settings. The old one is closed the normal way, so it puts its own changes back first. */
void closeOld() { HWND h = oldWnd(); if (!h) return; DWORD pid = 0; GetWindowThreadProcessId(h, &pid); HANDLE p = OpenProcess(SYNCHRONIZE, 0, pid); PostMessageW(h, WM_CLOSE, 0, 0); if (p) { WaitForSingleObject(p, 10000); CloseHandle(p); } }
std::vector<std::wstring> savedGames(bool& stay) { dir = dataFile(L"game"); stay = geti(L"stay", 0) != 0; std::vector<std::wstring> v; for (auto& p : profiles()) if (hasProfile(p)) v.push_back(p); return v; }
static void openLog(const std::wstring& name) { CreateDirectoryW(dir.c_str(), 0); g.logName = name; g.log = _wfsopen((dir + L"\\" + name).c_str(), L"w", _SH_DENYNO); if (g.log) fprintf(g.log, "time,fps,frame_ms,low1,gpu,gpu_mhz,gpu_c,gpu_w,vram,game_vram,cpu,cpu_mhz,cpu_c,cpu_w,ram,self_cpu,self_mb,overlay\n"); }
void setLog(bool on) { if (g.log) { fclose(g.log); g.log = nullptr; } if (on) { SYSTEMTIME t; GetLocalTime(&t); openLog(fmt(L"readings %04d-%02d-%02d %02d.%02d.csv", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute)); } }
void setOverlay(bool on) { g.c.overlay = on; saveConfig(); overlay::update(); ui::repaint(); }
bool bindHotkey() { UnregisterHotKey(ui::hwnd(), 1); g.hotkeyOk = RegisterHotKey(ui::hwnd(), 1, g.c.hkMod | MOD_NOREPEAT, g.c.hkVk) != 0; return g.hotkeyOk; }
std::wstring hotkeyText() {
    std::wstring s; if (g.c.hkMod & MOD_CONTROL) s += L"Ctrl + "; if (g.c.hkMod & MOD_ALT) s += L"Alt + "; if (g.c.hkMod & MOD_SHIFT) s += L"Shift + ";
    wchar_t b[64] = L""; UINT vk = g.c.hkVk; LONG sc = MapVirtualKeyW(vk, MAPVK_VK_TO_VSC) << 16; if ((vk >= VK_PRIOR && vk <= VK_DELETE)) sc |= 1 << 24; if (vk >= 'A' && vk <= 'Z' || vk >= '0' && vk <= '9') { b[0] = (wchar_t)vk; b[1] = 0; } else GetKeyNameTextW(sc, b, 64); return s + b;
}
// ---- which app to watch ----
static std::vector<DWORD> family(DWORD pid) {                        // the app and the processes it started (browsers and some games draw from a child process)
    std::vector<DWORD> v{ pid }; HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return v; static std::vector<std::pair<DWORD, DWORD>> all; all.clear();
    PROCESSENTRY32W e = { sizeof e }; for (BOOL r = Process32FirstW(s, &e); r; r = Process32NextW(s, &e)) all.push_back({ e.th32ProcessID, e.th32ParentProcessID }); CloseHandle(s);
    for (size_t i = 0; i < v.size() && v.size() < 64; i++) for (auto& p : all) if (p.second == v[i] && p.first != v[i] && std::find(v.begin(), v.end(), p.first) == v.end()) v.push_back(p.first); return v;
}
static DWORD findExe(const std::wstring& exe) {
    HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return 0; PROCESSENTRY32W e = { sizeof e }; DWORD r = 0;
    for (BOOL k = Process32FirstW(s, &e); k; k = Process32NextW(s, &e)) if (!_wcsicmp(e.szExeFile, exe.c_str())) { r = e.th32ProcessID; break; } CloseHandle(s); return r;
}
struct FindWin { const std::vector<DWORD>* pids; HWND best; LONG area; };
static HWND mainWindow(const std::vector<DWORD>& pids) {
    FindWin f = { &pids, 0, 0 }; EnumWindows([](HWND h, LPARAM l) -> BOOL { auto& f = *(FindWin*)l; DWORD p; GetWindowThreadProcessId(h, &p); RECT r; if (IsWindowVisible(h) && std::find(f.pids->begin(), f.pids->end(), p) != f.pids->end() && GetWindowRect(h, &r)) { LONG a = (r.right - r.left) * (r.bottom - r.top); if (a > f.area) { f.area = a; f.best = h; } } return TRUE; }, (LPARAM)&f); return f.best;
}
static DWORD realPid(HWND w) {                                       // Store apps sit inside a frame window owned by another process
    DWORD p = 0; GetWindowThreadProcessId(w, &p); struct X { DWORD host, found; } x = { p, 0 };
    if (!_wcsicmp(exeOfPid(p).c_str(), L"ApplicationFrameHost.exe")) { EnumChildWindows(w, [](HWND h, LPARAM l) -> BOOL { auto& x = *(X*)l; DWORD q; GetWindowThreadProcessId(h, &q); if (q != x.host) { x.found = q; return FALSE; } return TRUE; }, (LPARAM)&x); if (x.found) return x.found; } return p;
}
static bool ignored(DWORD pid) {                                     // normal desktop apps are not treated as games in auto mode. They can still be picked by hand.
    static const wchar_t* no[] = { L"valkyr.exe",L"headroom.exe",L"explorer.exe",L"searchhost.exe",L"startmenuexperiencehost.exe",L"shellexperiencehost.exe",L"textinputhost.exe",L"lockapp.exe",L"dwm.exe",L"chrome.exe",L"msedge.exe",L"firefox.exe",L"brave.exe",L"opera.exe",L"claude.exe",L"discord.exe",L"code.exe",L"devenv.exe",L"windowsterminal.exe",L"steam.exe",L"steamwebhelper.exe",L"epicgameslauncher.exe",L"nvidia overlay.exe",L"nvidia app.exe",L"spotify.exe",L"whatsapp.exe",L"whatsapp.root.exe",L"taskmgr.exe",L"systemsettings.exe",L"rtss.exe",L"msiafterburner.exe",L"omencommandcenter.exe",L"omencommandcenterbackground.exe",L"notepad.exe",L"telegram.exe",L"obs64.exe",L"vlc.exe",L"photos.exe",L"applicationframehost.exe",L"msedgewebview2.exe",L"snippingtool.exe",L"wallpaper64.exe",L"wallpaper32.exe",L"ms-teams.exe",L"zoom.exe",L"slack.exe",L"winword.exe",L"excel.exe",L"powerpnt.exe",L"acrobat.exe",L"wt.exe" };
    std::wstring path, l = low(exeOfPid(pid, &path)); if (l.empty()) return true; static const std::wstring win = [] { wchar_t b[300]; GetWindowsDirectoryW(b, 300); return low(b) + L"\\"; }(); if (!low(path).compare(0, win.size(), win)) return true;       // no game lives in the Windows folder
    for (auto n : { L"launcher", L"setup", L"install", L"updater", L"powertoys", L"cmdpal", L"wallpaper" }) if (l.find(n) != std::wstring::npos) return true; for (auto n : no) if (l == n) return true; return false;
}
static void attach(DWORD pid, HWND w) {
    Target t; t.pid = pid; if (pid) { t.exe = exeOfPid(pid, &t.path); t.pids = family(pid); t.hwnd = w ? w : mainWindow(t.pids); } bool same = t.pid == g.t.pid; g.t = t; sensors::watchPid(pid); useProfile(t.exe);
    if (!same) { g.f = FrameSnap(); for (int m : { M_FPS, M_FT, M_LOW, M_GVRAM }) g.h[m] = Hist(); }
}
static bool alive(DWORD pid) { HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return GetLastError() == ERROR_ACCESS_DENIED; bool a = WaitForSingleObject(h, 0) == WAIT_TIMEOUT; CloseHandle(h); return a; }
void setPick(const std::wstring& e) { g.c.pick = e; saveConfig(); attach(0, 0); ui::repaint(); }
static bool likely = false;                                          // the app in front draws like a game: get the readings ready before it is taken
static void chooseTarget(int tick) {
    likely = false;
    if (g.t.pid && !alive(g.t.pid)) attach(0, 0);
    if (!g.c.pick.empty()) { if (!g.t.pid) { if (tick % 2 == 0) if (DWORD p = findExe(g.c.pick)) attach(p, 0); } else if (tick % 10 == 0 && (!g.f.live || !IsWindow(g.t.hwnd))) attach(g.t.pid, 0); return; }
    if (boost::holding() || (test::running() && g.t.pid)) { if (g.t.hwnd && GetForegroundWindow() != g.t.hwnd && tick % 4 == 0) { DWORD q = realPid(GetForegroundWindow()); if (q == g.t.pid) g.t.hwnd = GetForegroundWindow(); } return; }      // stay with the game while gaming mode or a test is on
    static DWORD seen = 0; static int steady = 0; HWND fg = GetForegroundWindow(); if (!fg) return; DWORD p = realPid(fg); if (!p || p == GetCurrentProcessId()) return;
    if (p == g.t.pid) { g.t.hwnd = fg; if (!g.f.live && tick % 10 == 0) g.t.pids = family(p); return; }
    // A game draws its own window. Launchers, browsers and chat apps let a helper process draw, so they don't count. It also has to go on for 2 seconds.
    if (p != seen) { seen = p; steady = 0; } if (etw::fpsOf({ p }) >= 10 && !ignored(p)) { likely = true; if (++steady >= 4) attach(p, fg); } else steady = 0;
}
static void selfUse() {
    // both programs together: this one and the helper that reads the sensors
    static ULONGLONG last = 0, lastCpu = 0; static HANDLE lastH = 0; ULONGLONG t = GetTickCount64(), c = 0; HANDLE hs[] = { GetCurrentProcess(), sensors::helper() }; if (last && t - last < 4000) return;
    for (HANDLE h : hs) { FILETIME a, b, k, u; if (h && GetProcessTimes(h, &a, &b, &k, &u)) c += ((ULONGLONG)k.dwHighDateTime << 32 | k.dwLowDateTime) + ((ULONGLONG)u.dwHighDateTime << 32 | u.dwLowDateTime); }
    bool same = lastH == hs[1]; lastH = hs[1]; if (last && same) { SYSTEM_INFO si; GetSystemInfo(&si); g.selfCpu = (float)((c - lastCpu) / 10000.0 / (double)(t - last) / si.dwNumberOfProcessors * 100); } last = t; lastCpu = c;
    float mb = 0; for (HANDLE h : hs) { PROCESS_MEMORY_COUNTERS_EX2 m = { sizeof m }; if (h && GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS*)&m, sizeof m)) mb += m.PrivateWorkingSetSize / 1048576.f; } if (mb > 0) g.selfMB = mb;   // same number as Task Manager
}
void readHz() { DEVMODEW d = {}; d.dmSize = sizeof d; if (EnumDisplaySettingsW(0, ENUM_CURRENT_SETTINGS, &d) && d.dmDisplayFrequency > 1) g.refresh = d.dmDisplayFrequency; }
void onTick() {                                                      // twice a second
    static int tick = 0; tick++; chooseTarget(tick);
    if (g.t.pid) etw::snapshot(g.t.pids, g.f); else g.f = FrameSnap();
    QUERY_USER_NOTIFICATION_STATE q; g.exclusive = g.t.hwnd && GetForegroundWindow() == g.t.hwnd && SUCCEEDED(SHQueryUserNotificationState(&q)) && q == QUNS_RUNNING_D3D_FULL_SCREEN;
    selfUse(); if (tick % 20 == 0) readHz();
    test::tick(); boost::tick(test::running()); oc::tick(ui::clocksOpen());
    bool seen = ui::visible(); if (sensors::need(seen || remote::looking() || g.t.pid || likely || g.log || g.overlayShown || test::running() || (g.c.overlay && g.c.onDesktop))) { g.s = Sensors(); g.warm = true; }
    if (seen && (ui::capsOld || tick % 600 == 0)) { ui::capsOld = false; sensors::readCaps(g.caps); }     // asking NVIDIA costs a moment, so only when the window comes to the front
    overlay::update(); if (!seen) ui::rest(); else if (tick & 1 || g.f.live || g.c.period < 1000 || test::running()) ui::repaint();     // sensors change once a second, FPS twice
    remote::tick(); static int idle = 0; static bool playing = false; if (tick % 10 == 1) { playing = false; for (auto& p : profiles()) if (findExe(p)) playing = true; }
    oc::View o = oc::view(); bool busy = ui::open() || boost::active() || test::running() || o.on || o.finding || o.waiting || o.core || o.mem || g.log || g.c.stay || playing || remote::looking(); idle = busy ? 0 : idle + 1; if (idle > 8) DestroyWindow(ui::hwnd());       // nothing left to do: gone from memory
}
void onSensors() {                                                   // once a second, when the sensor thread has new numbers
    sensors::get(g.s); g.warm = !g.s.cores; g.s.v[M_FPS] = g.f.fps; g.s.v[M_FT] = g.f.ft; g.s.v[M_LOW] = g.f.low1; for (int i = 0; i < M_COUNT; i++) g.h[i].push(g.s.v[i]);
    remote::numbers(); if (g.log) { FILETIME t; GetSystemTimeAsFileTime(&t); fprintf(g.log, "%.2f", (((ULONGLONG)t.dwHighDateTime << 32 | t.dwLowDateTime) - 116444736000000000ULL) / 1e7); for (float v : g.s.v) if (ok(v)) fprintf(g.log, ",%.3f", v); else fprintf(g.log, ","); fprintf(g.log, ",%.3f,%.2f,%d\n", g.selfCpu, g.selfMB, g.overlayShown); fflush(g.log); }
}
/** Valkyr.exe --game [/tray hidden] [/boost turn it on] [/phone the phone asked: never jump in front of a game] [/restore only put things back after a crash] */
int run(HINSTANCE inst, const wchar_t* cmd) {
    g_inst = inst; if (int r = sensors::child(cmd); r >= 0) return r; if (int r = oc::child(cmd); r >= 0) return r;
    bool hidden = wcsstr(cmd, L"/tray") != 0, on = wcsstr(cmd, L"/boost") != 0, phone = wcsstr(cmd, L"/phone") != 0, again = wcsstr(cmd, L"/restart") != 0; HANDLE one = CreateMutexW(0, FALSE, L"Local\\ValkyrGame" TAG); bool there = GetLastError() == ERROR_ALREADY_EXISTS; (void)one;
    if (there && !again) { for (int i = 0; i < 40; i++) { if (HWND h = FindWindowW(GAMEWND, 0)) { DWORD p; GetWindowThreadProcessId(h, &p); AllowSetForegroundWindow(p); PostMessageW(h, WM_APP + 9, (hidden ? 0 : 1) | (on ? 2 : 0) | (phone ? 4 : 0), 0); return 0; } Sleep(100); } return 0; }
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); if (wcsstr(cmd, L"/restore")) { dir = dataFile(L"game"); boost::init(); return 0; }
    closeOld(); takeOver(); loadConfig(); if (wcsstr(cmd, L"/log")) openLog(L"log.csv");
    if (!newD2D() || FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)&g_dw))) return 1;
    readHz();
    g.etwErr = etw::start();
    if (!ui::create(SW_HIDE)) return 1; remote::tray(1, GetCurrentProcessId()); overlay::create(); bindHotkey(); sensors::start(ui::hwnd(), WM_APP + 1, g.c.period); SetTimer(ui::hwnd(), 1, TICK_MS, 0); boost::init(); sensors::readCaps(g.caps); if (on) boost::on(false); if (!hidden) ui::show(phone);
    MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); }
    boost::off(true); remote::bye(); oc::done(); overlay::destroy(); sensors::stop(); etw::stop(); saveConfig(); return 0;
}
}
