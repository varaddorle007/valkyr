// Gaming mode. Every change is written to data\restore.txt with its old value BEFORE it is made,
// and put back when the game closes, when the button is pressed, when gaming mode closes, or at the next start after a crash.
// A setting is only put back if it is still what Valkyr set, so a change made by you in the meantime is never overwritten.
#include "app.h"
#include <objbase.h>
#include <winternl.h>
#include <shellapi.h>
#include <appmodel.h>
#include <map>
#include <set>
#include <algorithm>
namespace hr {

typedef std::wstring Str;
struct J { Str kind, key, old, now; };
static std::vector<J> jr; static bool live = false, byProfile = false; static DWORD game = 0; static ULONGLONG gameCt = 0, capAt = 0, entryAt = 0, graceEnd = 0; static DWORD skipPid = 0; static bool prioDenied = false;
static std::vector<BgApp> list; static std::set<Str> done; static Str msg;
struct Closing { Str exe, path; ULONGLONG until; }; static std::vector<Closing> closing;
static Str low(Str s) { for (auto& c : s) c = towlower(c); return s; }
static ULONGLONG u64(FILETIME f) { return (ULONGLONG)f.dwHighDateTime << 32 | f.dwLowDateTime; }

// ---- the restore record ----
static Str jfile() { return dataDir() + L"\\restore.txt"; }
static bool jsave() {
    if (jr.empty()) return DeleteFileW(jfile().c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND; CreateDirectoryW(dataDir().c_str(), 0); Str s = L"\xFEFF"; for (auto& j : jr) s += j.kind + L"\t" + j.key + L"\t" + j.old + L"\t" + j.now + L"\r\n";
    Str t = jfile() + L".new"; HANDLE f = CreateFileW(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) return false; DWORD n; bool r = WriteFile(f, s.data(), (DWORD)(s.size() * 2), &n, 0) && n == s.size() * 2 && FlushFileBuffers(f); CloseHandle(f);
    return r && MoveFileExW(t.c_str(), jfile().c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static void jload() {
    HANDLE f = CreateFileW(jfile().c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return; DWORD z = GetFileSize(f, 0), n = 0; Str s(z / 2, 0); ReadFile(f, &s[0], z / 2 * 2, &n, 0); CloseHandle(f);
    J j; Str* p[] = { &j.kind,&j.key,&j.old,&j.now }; int i = 0; for (wchar_t c : s) { if (c == 0xFEFF || c == L'\r') continue; if (c == L'\t') { if (i < 3) i++; } else if (c == L'\n') { if (i == 3) jr.push_back(j); j = J(); i = 0; } else *p[i] += c; }
}
static bool note(const Str& kind, const Str& key, const Str& old, const Str& now) {        // false = could not save the old value, so the change must not be made
    jr.push_back({ kind, key, old, now }); if (jsave()) return true; jr.pop_back(); msg = L"The old settings could not be saved to disk, so nothing was changed."; return false;
}
static int itemOf(const Str& k) { return k == L"power" || k == L"plan" ? B_POWER : k == L"hz" ? B_HZ : k == L"nv" ? B_NV : k == L"gamemode" ? B_GAME : k == L"game" ? B_PRIO : k == L"nva" || k == L"cpu" ? B_ADV : B_APPS; }
static const J* find(const wchar_t* kind, const wchar_t* key = nullptr) { for (auto& j : jr) if (j.kind == kind && (!key || j.key == key)) return &j; return nullptr; }

// ---- Windows power mode ----
static const wchar_t* BEST = L"{DED574B5-45A0-4F42-8737-46345C09C238}", * BAL = L"{381B4222-F694-41F0-9685-FF5BB260DF2E}", * SAVER = L"{A1841308-3541-4FAB-BC81-F71556F20B4A}";
template<class F> static F pw(const char* n) { static HMODULE h = LoadLibraryExW(L"powrprof.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); return (F)GetProcAddress(h, n); }
static Str gs(const GUID& g) { wchar_t b[64]; StringFromGUID2(g, b, 64); return b; }
static bool powerGet(bool ac, Str& s) { static auto a = pw<DWORD(WINAPI*)(GUID*)>("PowerGetUserConfiguredACPowerMode"), d = pw<DWORD(WINAPI*)(GUID*)>("PowerGetUserConfiguredDCPowerMode"); auto f = ac ? a : d; GUID g; if (!f || f(&g)) return false; s = gs(g); return true; }
static bool powerSet(bool ac, const Str& s) { static auto a = pw<DWORD(WINAPI*)(const GUID*)>("PowerSetUserConfiguredACPowerMode"), d = pw<DWORD(WINAPI*)(const GUID*)>("PowerSetUserConfiguredDCPowerMode"); auto f = ac ? a : d; GUID g; return f && SUCCEEDED(CLSIDFromString(s.c_str(), &g)) && !f(&g); }
static Str planGet() { static auto f = pw<DWORD(WINAPI*)(HKEY, GUID**)>("PowerGetActiveScheme"); GUID* g = 0; if (!f || f(0, &g)) return L""; Str s = gs(*g); LocalFree(g); return s; }
static bool planSet(const Str& s) { static auto f = pw<DWORD(WINAPI*)(HKEY, const GUID*)>("PowerSetActiveScheme"); GUID g; return f && SUCCEEDED(CLSIDFromString(s.c_str(), &g)) && !f(0, &g); }
static bool onAC() { SYSTEM_POWER_STATUS s; return !GetSystemPowerStatus(&s) || s.ACLineStatus != 0; }
static void powerOn() {
    if (planGet() == SAVER && note(L"plan", L"", SAVER, BAL)) planSet(BAL); Str s; bool ac = onAC(); if (powerGet(ac, s) && _wcsicmp(s.c_str(), BEST) && note(L"power", ac ? L"ac" : L"dc", s, BEST)) powerSet(ac, BEST);
}
static const wchar_t* powerName(const Str& s) { return !_wcsicmp(s.c_str(), BEST) ? L"Best performance" : s.find(L"961CC777") != Str::npos ? L"Best power saving" : L"Balanced"; }

// ---- CPU turbo: Windows' own "processor performance boost mode" in the active power plan ----
static const GUID CPUG = { 0x54533251,0x82be,0x4824,{0x96,0xc1,0x47,0xb6,0x0b,0x74,0x0d,0x00} }, TURBO = { 0xbe337238,0x0d82,0x4146,{0xa9,0x60,0x4f,0x37,0x49,0xd4,0x70,0xc7} };
static bool turboGet(const Str& plan, bool ac, DWORD& v) { typedef DWORD(WINAPI* F)(HKEY, const GUID*, const GUID*, const GUID*, DWORD*); static F a = pw<F>("PowerReadACValueIndex"), d = pw<F>("PowerReadDCValueIndex"); F f = ac ? a : d; GUID p; return f && SUCCEEDED(CLSIDFromString(plan.c_str(), &p)) && !f(0, &p, &CPUG, &TURBO, &v); }
static bool turboSet(const Str& plan, bool ac, DWORD v) { typedef DWORD(WINAPI* F)(HKEY, const GUID*, const GUID*, const GUID*, DWORD); static F a = pw<F>("PowerWriteACValueIndex"), d = pw<F>("PowerWriteDCValueIndex"); F f = ac ? a : d; GUID p; return f && SUCCEEDED(CLSIDFromString(plan.c_str(), &p)) && !f(0, &p, &CPUG, &TURBO, v) && (planGet() != plan || planSet(plan)); }
static void turboOn() { if (!g.c.turbo) return; DWORD v, w = g.c.turbo == 1 ? 2 : 0; Str p = planGet(); bool ac = onAC(); if (turboGet(p, ac, v) && v != w && note(L"cpu", (ac ? L"ac" : L"dc") + p, std::to_wstring(v), std::to_wstring(w)) && !turboSet(p, ac, w)) { jr.pop_back(); jsave(); msg = L"Windows refused the CPU turbo change."; } }

// ---- screen refresh rate, not written to Windows' saved settings, so a reboot also brings the old one back ----
static bool hzNow(const wchar_t* dev, DEVMODEW& m) { m = {}; m.dmSize = sizeof m; return EnumDisplaySettingsExW(dev, ENUM_CURRENT_SETTINGS, &m, 0) != 0; }
static bool hzSet(const Str& dev, DWORD hz) {
    DEVMODEW c, m = {}; m.dmSize = sizeof m; if (!hzNow(dev.c_str(), c)) return false;
    for (int i = 0; EnumDisplaySettingsExW(dev.c_str(), i, &m, 0); i++) if (m.dmPelsWidth == c.dmPelsWidth && m.dmPelsHeight == c.dmPelsHeight && m.dmBitsPerPel == c.dmBitsPerPel && !(m.dmDisplayFlags & DM_INTERLACED) && m.dmDisplayFrequency == hz) { m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL | DM_DISPLAYFREQUENCY; return ChangeDisplaySettingsExW(dev.c_str(), &m, 0, 0, 0) == DISP_CHANGE_SUCCESSFUL; } return false;
}
static void hzOn() {
    DISPLAY_DEVICEW d = { sizeof d }; for (int k = 0; EnumDisplayDevicesW(0, k, &d, 0); k++) { DEVMODEW c, m = {}; m.dmSize = sizeof m; if (!(d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) || _wcsnicmp(d.DeviceID, L"PCI\\", 4) || !hzNow(d.DeviceName, c)) continue; DWORD top = c.dmDisplayFrequency;          // only real screens: the phone as a second monitor keeps the speed that was picked for it
        for (int i = 0; EnumDisplaySettingsExW(d.DeviceName, i, &m, 0); i++) if (m.dmPelsWidth == c.dmPelsWidth && m.dmPelsHeight == c.dmPelsHeight && m.dmBitsPerPel == c.dmBitsPerPel && !(m.dmDisplayFlags & DM_INTERLACED)) top = std::max(top, m.dmDisplayFrequency);
        if (top > c.dmDisplayFrequency + 1 && note(L"hz", d.DeviceName, std::to_wstring(c.dmDisplayFrequency), std::to_wstring(top)) && !hzSet(d.DeviceName, top)) { jr.pop_back(); jsave(); msg = L"Windows refused the faster screen rate."; } }
}
// ---- NVIDIA limit, Game Mode ----
static void nvOn(bool adv) { if (byProfile && gameHasNv()) return; for (auto& w : nv::want()) { if (w.adv != adv) continue; unsigned v = 0; bool has = nv::get(w.id, v); if ((has && v == w.v) || (!has && w.v == 0) || (has && w.id == 0x10835002 && !w.v && (v & 0x3FF) >= 500)) continue;     // 500 and more holds nothing back
      if (!note(adv ? L"nva" : L"nv", fmt(L"%X", w.id), has ? fmt(L"%X", v) : L"none", fmt(L"%X", w.v))) return; if (!nv::set(w.id, true, w.v)) msg = L"NVIDIA's settings could not be changed."; else { FILETIME t; GetSystemTimeAsFileTime(&t); capAt = u64(t); } } }
static void advOn() { nvOn(true); turboOn(); }
static const wchar_t* GB = L"Software\\Microsoft\\GameBar";
static bool gmGet(DWORD& v) { DWORD n = 4; return !RegGetValueW(HKEY_CURRENT_USER, GB, L"AutoGameModeEnabled", RRF_RT_REG_DWORD, 0, &v, &n); }
static void gmOn() { DWORD v = 1, one = 1; if (gmGet(v) && !v && note(L"gamemode", L"", L"0", L"1")) RegSetKeyValueW(HKEY_CURRENT_USER, GB, L"AutoGameModeEnabled", REG_DWORD, &one, 4); }

// ---- one process: priority and Windows' power throttling ----
static ULONGLONG born(HANDLE h) { FILETIME a, b, c, d; return GetProcessTimes(h, &a, &b, &c, &d) ? u64(a) : 0; }
static bool thGet(HANDLE h, DWORD& c, DWORD& s) { PROCESS_POWER_THROTTLING_STATE t = { 1,0,0 }; if (!GetProcessInformation(h, ProcessPowerThrottling, &t, sizeof t)) return false; c = t.ControlMask; s = t.StateMask; return true; }
static void thSet(HANDLE h, DWORD c, DWORD s) { PROCESS_POWER_THROTTLING_STATE t = { 1,c,s }; SetProcessInformation(h, ProcessPowerThrottling, &t, sizeof t); }
struct Ch { HANDLE h; DWORD prio, c, s; };
static bool plan(DWORD pid, bool isGame, bool fresh, std::vector<Ch>& todo) {      // works out the change for one process and adds it to the record; the change itself comes later
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return false; DWORD p = GetPriorityClass(h), c = 0, s = 0; thGet(h, c, s); DWORD np = p, op = p, nc = 1, ns = 1, gp = g.c.prio ? HIGH_PRIORITY_CLASS : ABOVE_NORMAL_PRIORITY_CLASS;
    if (isGame) { if (p == NORMAL_PRIORITY_CLASS || p == BELOW_NORMAL_PRIORITY_CLASS || p == IDLE_PRIORITY_CLASS || (g.c.prio && p == ABOVE_NORMAL_PRIORITY_CLASS)) np = gp; nc = 1 | 4; ns = 0; }
    else { if (p == NORMAL_PRIORITY_CLASS || p == ABOVE_NORMAL_PRIORITY_CLASS) np = BELOW_NORMAL_PRIORITY_CLASS; if (fresh && p == BELOW_NORMAL_PRIORITY_CLASS) op = NORMAL_PRIORITY_CLASS; if (p == HIGH_PRIORITY_CLASS || p == REALTIME_PRIORITY_CLASS) { CloseHandle(h); return false; } }     // a program started by a slowed one inherits the low priority, so its real one is normal
    if (np == op && nc == c && ns == s) { CloseHandle(h); return true; } jr.push_back({ isGame ? L"game" : L"slow", fmt(L"%lu:%llu", pid, born(h)), fmt(L"%lX:%lX:%lX", op, c, s), fmt(L"%lX:%lX:%lX", np, nc, ns) }); todo.push_back({ h, np, nc, ns }); return true;
}
static bool carry(std::vector<Ch>& todo, size_t from) { bool all = true, good = todo.empty() || jsave(); if (!good) { jr.resize(from); msg = L"The old settings could not be saved to disk, so nothing was changed."; } for (auto& t : todo) { if (good) { if (!SetPriorityClass(t.h, t.prio)) all = false; thSet(t.h, t.c, t.s); } CloseHandle(t.h); } return all; }
static void procBack(const J& j) {
    DWORD pid; ULONGLONG ct; if (swscanf_s(j.key.c_str(), L"%lu:%llu", &pid, &ct) != 2) return; DWORD a[3], b[3]; if (swscanf_s(j.old.c_str(), L"%lX:%lX:%lX", a, a + 1, a + 2) != 3 || swscanf_s(j.now.c_str(), L"%lX:%lX:%lX", b, b + 1, b + 2) != 3) return;
    HANDLE h = OpenProcess(PROCESS_SET_INFORMATION | PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return; if (born(h) == ct) { DWORD c, s; if (GetPriorityClass(h) == b[0]) SetPriorityClass(h, a[0]); if (thGet(h, c, s) && c == b[1] && s == b[2]) thSet(h, a[1], a[2]); } CloseHandle(h);
}

// ---- other open apps ----
static bool starts(const Str& s, std::initializer_list<const wchar_t*> v) { for (auto p : v) if (!wcsncmp(s.c_str(), p, wcslen(p))) return true; return false; }
static int kindOf(const Str& path, const Str& exe) {              // 0 = never shown or touched, 1 = left alone unless you say so, 2 = slowed
    static const Str win = [] { wchar_t b[300]; GetWindowsDirectoryW(b, 300); return low(b) + L"\\"; }(); Str p = low(path), e = low(exe); if (p.empty() || !p.compare(0, win.size(), win) || p.find(L"\\windows defender") != Str::npos || p.find(L"\\windows security") != Str::npos) return 0;
    for (auto v : { L"\\hp\\",L"\\hp inc",L"omen",L"lightstudio",L"\\razer",L"\\logi",L"\\lghub",L"\\corsair",L"\\steelseries",L"\\nvidia corporation",L"\\amd\\",L"\\realtek",L"rivatuner",L"msi afterburner" }) if (p.find(v) != Str::npos) return 0;      // fans, lights, mouse, sound and graphics tools
    if (starts(e, { L"valkyr.exe",L"headroom.exe",L"msmpeng",L"securityhealth",L"avast",L"avg",L"mbam",L"malwarebytes",L"ekrn",L"egui",L"bdagent",L"bdservice",L"avp",L"mcafee",L"mcuicnt",L"norton",L"sophos",L"vgc",L"vgtray",L"easyanticheat",L"beservice",L"faceit",L"nvcontainer",L"nvidia ",L"nvsphelper",L"nvdisplay",L"rtss",L"msiafterburner",L"encoderserver",L"omen",L"hp",L"radeonsoftware",L"amdrs",L"amddvr",L"amdow",L"razer",L"rz",L"lghub",L"lcore",L"logi",L"steelseries",L"icue",L"corsair",L"syntp",L"etdctrl",L"nahimic",L"dolby",L"dax3",L"rtk",L"ravcpl",L"waves",L"voicemeeter",L"fxsound",L"dts" })) return 0;
    if (starts(e, { L"discord",L"teams",L"ms-teams",L"zoom",L"skype",L"slack",L"whatsapp",L"obs",L"streamlabs",L"medal",L"spotify",L"applemusic",L"itunes",L"vlc",L"foobar",L"steam",L"epic",L"eadesktop",L"eabackground",L"ealauncher",L"ubisoft",L"upc",L"galaxy",L"battle.net",L"riot",L"rockstar",L"launcher",L"xbox",L"gamebar",L"playnite",L"autohotkey",L"parsec",L"powertoys",L"claude" })) return 1; return 2;
}
Str niceName(const Str& path, const Str& exe) {
    DWORD z, n = GetFileVersionInfoSizeW(path.c_str(), &z); Str r = exe; if (r.size() > 4 && !_wcsicmp(r.c_str() + r.size() - 4, L".exe")) r.resize(r.size() - 4); if (!n) return r; std::vector<BYTE> b(n); struct { WORD l, c; } *t; UINT m; wchar_t* s;
    if (GetFileVersionInfoW(path.c_str(), 0, n, b.data()) && VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &m) && m >= 4 && VerQueryValueW(b.data(), fmt(L"\\StringFileInfo\\%04x%04x\\FileDescription", t->l, t->c).c_str(), (void**)&s, &m) && m > 2) { Str q = s; if (q.size() > 2 && q.size() < 60) r = q; } return r;
}
struct Info { Str path, exe, name; ULONGLONG ct = 0, cpu = 0; int kind = 0; bool seen = false; };
struct SPI { ULONG next, threads; LARGE_INTEGER wsPrivate; ULONG a, b; ULONGLONG cycles; LARGE_INTEGER create, user, kernel; UNICODE_STRING name; LONG prio; HANDLE pid, parent; ULONG handles, session; };
void boost::scan() {
    static auto q = (NTSTATUS(NTAPI*)(int, void*, ULONG, ULONG*))GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation"); static std::map<DWORD, Info> cache; static ULONGLONG last = 0; static DWORD cores = [] { SYSTEM_INFO s; GetSystemInfo(&s); return s.dwNumberOfProcessors; }();
    std::vector<BYTE> b(1 << 20); ULONG n; while (q(5, b.data(), (ULONG)b.size(), &n) == (NTSTATUS)0xC0000004) b.resize(b.size() * 2); ULONGLONG t = GetTickCount64(); double dt = (double)(t - last) * 1e4 * cores; DWORD me = GetCurrentProcessId(), ses = 0; ProcessIdToSessionId(me, &ses);
    std::set<DWORD> win; EnumWindows([](HWND h, LPARAM l) -> BOOL { DWORD p; if (IsWindowVisible(h) && !GetWindow(h, GW_OWNER) && GetWindowTextLengthW(h)) { GetWindowThreadProcessId(h, &p); ((std::set<DWORD>*)l)->insert(p); } return TRUE; }, (LPARAM)&win);
    for (auto& c : cache) c.second.seen = false; list.clear();
    for (BYTE* p = b.data();;) { auto s = (SPI*)p; DWORD pid = (DWORD)(ULONG_PTR)s->pid;
        if (s->session == ses && pid && pid != me) { Info& i = cache[pid]; i.seen = true; bool fresh = i.ct != (ULONGLONG)s->create.QuadPart; ULONGLONG cpu = s->user.QuadPart + s->kernel.QuadPart; if (fresh) { i = Info(); i.seen = true; i.ct = s->create.QuadPart; i.exe = exeOfPid(pid, &i.path); i.kind = kindOf(i.path, i.exe); if (i.kind) i.name = niceName(i.path, i.exe); i.cpu = cpu; }
            if (i.kind && std::find(g.t.pids.begin(), g.t.pids.end(), pid) == g.t.pids.end()) { BgApp* a = nullptr; for (auto& x : list) if (!_wcsicmp(x.exe.c_str(), i.exe.c_str())) a = &x; if (!a) { list.push_back(BgApp()); a = &list.back(); a->exe = i.exe; a->name = i.name; a->path = i.path; a->kind = i.kind; }
                a->pids.push_back(pid); a->mb += s->wsPrivate.QuadPart / 1048576.f; if (last && dt > 0) a->cpu += (float)((cpu - i.cpu) / dt * 100); if (win.count(pid)) a->window = true; } i.cpu = cpu; }
        if (!s->next) break; p += s->next; }
    for (auto i = cache.begin(); i != cache.end();) if (!i->second.seen) i = cache.erase(i); else ++i; last = t; std::sort(list.begin(), list.end(), [](const BgApp& a, const BgApp& b) { return a.mb > b.mb; });
}
const std::vector<BgApp>& boost::apps() { return list; }
int boost::act(const BgApp& a) { return appSetting(a.exe, a.kind == 1 ? A_LEAVE : A_SLOW); }
static void slowApps(bool first) {
    if (jr.size() > 300) jr.erase(std::remove_if(jr.begin(), jr.end(), [](const J& j) { if (j.kind != L"slow") return false; HANDLE h = OpenProcess(SYNCHRONIZE, 0, _wtoi(j.key.c_str())); if (h) CloseHandle(h); return !h && GetLastError() == ERROR_INVALID_PARAMETER; }), jr.end());      // forget programs that have ended
    std::vector<Ch> todo; size_t from = jr.size(); for (auto& a : list) { int w = boost::act(a); if (w == A_LEAVE || (w == A_CLOSE && a.window && first)) continue; for (DWORD p : a.pids) { HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, p); if (!h) continue; Str id = fmt(L"%lu:%llu", p, born(h)); CloseHandle(h); if (done.insert(id).second) plan(p, false, !first, todo); } } carry(todo, from);
}
static void closeApps() {
    for (auto& a : list) if (boost::act(a) == A_CLOSE && a.window) { Str id; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, a.pids[0]); if (h) { wchar_t b[200]; UINT32 n = 200; if (GetApplicationUserModelId(h, &n, b) == ERROR_SUCCESS) id = b; CloseHandle(h); }
        if (!note(L"closed", a.path, id, L"")) return; closing.push_back({ a.exe, a.path, GetTickCount64() + 6000 }); EnumWindows([](HWND h, LPARAM l) -> BOOL { auto& v = *(std::vector<DWORD>*)l; DWORD p; GetWindowThreadProcessId(h, &p); if (IsWindowVisible(h) && !GetWindow(h, GW_OWNER) && GetWindowTextLengthW(h) && std::find(v.begin(), v.end(), p) != v.end()) PostMessageW(h, WM_CLOSE, 0, 0); return TRUE; }, (LPARAM)&a.pids); }      // the same as pressing the app's own X
}
static void reopen(const J& j) {
    size_t s = j.key.rfind(L'\\'); boost::scan(); for (auto& a : list) if (!_wcsicmp(a.exe.c_str(), j.key.c_str() + s + 1)) return;        // already open again
    Str arg = j.old.empty() ? L"\"" + j.key + L"\"" : L"shell:AppsFolder\\" + j.old; ShellExecuteW(0, L"open", L"explorer.exe", arg.c_str(), 0, SW_SHOWMINNOACTIVE);        // through Explorer, so it never starts as administrator
}
// ---- putting things back ----
static bool back(const J& j, bool open) {
    if (j.kind == L"power") { Str s; return !powerGet(j.key == L"ac", s) || _wcsicmp(s.c_str(), j.now.c_str()) || powerSet(j.key == L"ac", j.old); }
    if (j.kind == L"plan") return planGet() != j.now || planSet(j.old);
    if (j.kind == L"hz") { DEVMODEW m; return !hzNow(j.key.c_str(), m) || std::to_wstring(m.dmDisplayFrequency) != j.now || hzSet(j.key, _wtoi(j.old.c_str())); }
    if (j.kind == L"cpu") { bool ac = !j.key.compare(0, 2, L"ac"); Str p = j.key.substr(2); DWORD v; return !turboGet(p, ac, v) || v != (DWORD)_wtoi(j.now.c_str()) || turboSet(p, ac, _wtoi(j.old.c_str())); }
    if (j.kind == L"nv" || j.kind == L"nva") { unsigned id = wcstoul(j.key.c_str(), 0, 16), v; return !nv::get(id, v) || v != wcstoul(j.now.c_str(), 0, 16) || nv::set(id, j.old != L"none", wcstoul(j.old.c_str(), 0, 16)); }
    if (j.kind == L"gamemode") { DWORD v = 0, o = _wtoi(j.old.c_str()); return !gmGet(v) || v != 1 || !RegSetKeyValueW(HKEY_CURRENT_USER, GB, L"AutoGameModeEnabled", REG_DWORD, &o, 4); }
    if (j.kind == L"closed") { if (open) reopen(j); return true; } procBack(j); return true;
}
static int putBack(uint32_t items, bool open, bool keepClosed = false) {
    int n = 0; std::vector<J> keep, failed; for (size_t i = jr.size(); i--;) { J j = jr[i]; if (!(items >> itemOf(j.kind) & 1) || (keepClosed && j.kind == L"closed")) keep.insert(keep.begin(), j); else if (back(j, open)) n++; else { keep.insert(keep.begin(), j); msg = L"One setting could not be put back yet. Valkyr tries again at the next start of gaming mode."; } }
    if (items >> B_APPS & 1) done.clear(); jr = keep; jsave(); return n;
}
static void fresh() { readHz(); sensors::readCaps(g.caps); ui::repaint(); }
// ---- the mode itself ----
void boost::init() { jload(); if (jr.empty()) return; int n = (int)jr.size(); putBack(~0u, true); if (jr.empty()) msg = fmt(L"Gaming mode did not close normally last time. %d change%s put back.", n, n == 1 ? L" was" : L"s were"); }
bool boost::active() { return live; }
static void takeGame() {
    game = g.t.pid; graceEnd = 0; prioDenied = false; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, game); gameCt = h ? born(h) : 0; if (h) CloseHandle(h);
    if (g.c.boost >> B_PRIO & 1) { std::vector<Ch> t; size_t from = jr.size(); bool can = plan(game, true, false, t); prioDenied = !(carry(t, from) && can); } if (g.c.boost >> B_APPS & 1) { boost::scan(); closeApps(); slowApps(true); }
}
static void apply(uint32_t m) { if (m >> B_POWER & 1) powerOn(); if (m >> B_HZ & 1) hzOn(); if (m >> B_NV & 1) nvOn(false); if (m >> B_GAME & 1) gmOn(); if (m >> B_ADV & 1) advOn(); }
void boost::on(bool prof) { if (live) return; closeOld(); live = true; byProfile = prof; msg.clear(); graceEnd = 0; game = 0; skipPid = 0; capAt = 0; apply(g.c.boost | 1u << B_ADV); if (g.t.pid) takeGame(); oc::modeOn(prof); fresh(); }
void boost::off(bool open) { if (!live) return; live = false; skipPid = g.t.pid; game = 0; graceEnd = 0; closing.clear(); oc::modeOff(); int n = putBack(~0u, open); if (jr.empty()) msg = n ? fmt(L"Off. %d change%s put back.", n, n == 1 ? L" was" : L"s were") : L"Off. Nothing had to be put back."; fresh(); }
void boost::toggleItem(int i) { g.c.boost ^= 1u << i; saveConfig(); if (!live) return; uint32_t b = 1u << i; if (!(g.c.boost & b)) putBack(b, true); else if (i == B_PRIO || i == B_APPS) { if (game) { uint32_t all = g.c.boost; bool pd = prioDenied; g.c.boost = b; takeGame(); g.c.boost = all; if (i == B_APPS) prioDenied = pd; } } else apply(b); fresh(); }
void boost::advChanged() {                                  // a choice on the ADVANCED page was changed
    saveConfig(); if (!g.prof.empty()) { refreshGameNv(); FILETIME t; GetSystemTimeAsFileTime(&t); entryAt = u64(t); } if (!live) return; putBack(1u << B_ADV | 1u << B_NV, false); apply((g.c.boost & 1u << B_NV) | 1u << B_ADV);
    if (game && (g.c.boost >> B_PRIO & 1)) { putBack(1u << B_PRIO, false); std::vector<Ch> t; size_t from = jr.size(); bool can = plan(game, true, false, t); prioDenied = !(carry(t, from) && can); } fresh();
}
void boost::appChanged(BgApp a) {                          // a choice in the list was changed while the mode is on
    if (!live || !game || !(g.c.boost >> B_APPS & 1)) return; for (size_t i = jr.size(); i--;) if (jr[i].kind == L"slow") if (std::find(a.pids.begin(), a.pids.end(), (DWORD)_wtoi(jr[i].key.c_str())) != a.pids.end()) { procBack(jr[i]); done.erase(jr[i].key); jr.erase(jr.begin() + i); }
    jsave(); std::vector<BgApp> all = list; list = { a }; if (act(a) == A_CLOSE) closeApps(); slowApps(true); list = all;
}
static bool alive(DWORD pid) { HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!h) return GetLastError() == ERROR_ACCESS_DENIED; bool a = WaitForSingleObject(h, 0) == WAIT_TIMEOUT; CloseHandle(h); return a; }
bool boost::holding() { return live && game && alive(game); }
void boost::tick(bool hold) {                                     // twice a second. hold = the before/after test is running and decides by itself
    static int t = 0; static bool ac = onAC(); t++; if (g.t.pid != skipPid) skipPid = 0; if (ac != onAC()) { ac = !ac; if (live) { if (g.c.boost >> B_POWER & 1) powerOn(); turboOn(); } }
    if (!live) { if (!hold && !g.prof.empty() && g.t.pid && g.t.pid != skipPid) on(true); return; }
    if (game && !alive(game)) { game = 0; gameCt = 0; prioDenied = false; putBack(1u << B_PRIO | 1u << B_APPS, false, true); graceEnd = GetTickCount64() + (byProfile ? 5000 : 120000); }
    if (g.t.pid && g.t.pid != game && alive(g.t.pid)) takeGame();
    if (!game && graceEnd && GetTickCount64() > graceEnd && !hold) { off(true); msg = L"The game closed, so everything was put back."; return; }
    if (game && t % 20 == 0 && (g.c.boost >> B_APPS & 1)) { scan(); slowApps(false); }
    for (size_t i = closing.size(); i--;) if (GetTickCount64() > closing[i].until) { Closing c = closing[i]; closing.erase(closing.begin() + i); scan(); for (auto& a : list) if (!_wcsicmp(a.exe.c_str(), c.exe.c_str())) { for (size_t k = jr.size(); k--;) if (jr[k].kind == L"closed" && jr[k].key == c.path) jr.erase(jr.begin() + k); jsave(); std::vector<BgApp> all = list, one{ a }; list = one; slowApps(false); list = all; msg = one[0].name + L" stayed open, so it was slowed instead."; break; } }
}
int boost::graceLeft() { return live && !game && graceEnd ? (int)std::max<LONGLONG>(0, (LONGLONG)(graceEnd - GetTickCount64()) / 1000) : 0; }
bool boost::needsRestart() { const J* j = find(L"nv", L"10835002"); if (!live || !game || !gameCt) return false; if (gameHasNv()) return entryAt > gameCt && (g.caps.nvMaxFps != g.c.fpsCap || g.c.vsync || g.c.lat || g.c.tex);     // without a difference the running game loses nothing
    return (j || find(L"nva")) && capAt > gameCt; }
bool boost::needsAdmin() { return live && prioDenied; }
const Str& boost::message() { return msg; }
int boost::turboNow() { DWORD v; return turboGet(planGet(), onAC(), v) ? (int)v : -1; }
bool boost::battery() { return !onAC(); }
void boost::status(Row* r) {
    for (int i = 0; i < B_COUNT; i++) r[i] = { L"", 0 }; bool w = live; auto on = [&](int i) { return (g.c.boost >> i & 1) != 0; }; Str s;
    { bool ac = onAC(); const J* j = find(L"power", ac ? L"ac" : L"dc"); if (!powerGet(ac, s)) r[B_POWER] = { L"Not available on this PC", 0 }; else if (j) r[B_POWER] = { Str(L"Best performance now, it was ") + powerName(j->old), 2 }; else if (!_wcsicmp(s.c_str(), BEST)) r[B_POWER] = { L"Already at Best performance", 0 }; else r[B_POWER] = { Str(powerName(s)) + L", goes to Best performance", 1 }; }
    { const J* j = find(L"hz"); if (j) r[B_HZ] = { j->now + L" Hz now, it was " + j->old + L" Hz", 2 }; else if (g.caps.hzMax > g.refresh + 1) r[B_HZ] = { fmt(L"%d Hz, goes to %d Hz", g.refresh, g.caps.hzMax), 1 }; else r[B_HZ] = { fmt(L"Already at its fastest, %d Hz", g.refresh), 0 }; }
    { const J* j = find(L"nv", L"10835002"); if (!nv::present()) r[B_NV] = { L"No NVIDIA card found", 0 }; else { Str to = g.c.fpsCap ? fmt(L"%d FPS", g.c.fpsCap) : L"no limit", To = g.c.fpsCap ? to : L"No limit"; int o = j ? (int)(wcstoul(j->old.c_str(), 0, 16) & 0x3FF) : 0; if (j) r[B_NV] = { To + L" now, it was " + (o ? fmt(L"%d FPS", o) : L"no limit"), 2 }; else if (gameHasNv()) r[B_NV] = { To + L", set only for this game", w ? 2 : 0 }; else if (g.caps.nvMaxFps != g.c.fpsCap) r[B_NV] = { (g.caps.nvMaxFps ? fmt(L"%d FPS", g.caps.nvMaxFps) : L"No limit") + Str(L" for every game, goes to ") + to, 1 }; else r[B_NV] = { g.c.fpsCap ? L"Already at " + to : L"No limit set", 0 }; } }
    { DWORD v = 1; gmGet(v); r[B_GAME] = find(L"gamemode") ? Row{ L"On now, it was off", 2 } : v ? Row{ L"Already on", 0 } : Row{ L"Off, goes on", 1 }; }
    if (prioDenied && w) r[B_PRIO] = { L"Windows said no: this game runs as administrator", 3 }; else if (w && game) r[B_PRIO] = { g.t.exe + (find(L"game") ? L" goes first now" : L" already goes first"), 2 }; else r[B_PRIO] = { w ? L"Waits for a game to open" : g.t.pid ? g.t.exe + L" will go before other apps" : L"The game goes before other apps", w ? 4 : 1 };
    { int n = 0, c = 0; if (w && game) { std::set<DWORD> k; for (auto& j : jr) if (j.kind == L"slow") k.insert((DWORD)_wtoi(j.key.c_str())); else c += j.kind == L"closed"; for (auto& a : list) for (DWORD p : a.pids) if (k.count(p)) { n++; break; } r[B_APPS] = { fmt(L"%d slowed now", n) + (c ? fmt(L", %d closed", c) : L""), 2 }; }
      else { for (auto& a : list) { int x = act(a); n += x == A_SLOW; c += x == A_CLOSE; } r[B_APPS] = { w ? L"Waits for a game to open" : fmt(L"%d will be slowed", n) + (c ? fmt(L", %d closed", c) : L""), w ? 4 : 1 }; } }
    for (int i = 0; i < B_COUNT; i++) if (!on(i)) r[i].st = 5;
}
// ---- settings that belong to one game and stay until its profile is removed: Windows and NVIDIA read them only when the game starts ----
static const wchar_t* UG = L"Software\\Microsoft\\DirectX\\UserGpuPreferences";
void boost::gameSettings(const Str& path, Str& gpuOld, Str& nvOld) {
    wchar_t b[512] = L""; DWORD n = sizeof b; bool has = !RegGetValueW(HKEY_CURRENT_USER, UG, path.c_str(), RRF_RT_REG_SZ, 0, b, &n); gpuOld = has ? L"=" + Str(b) : L"none"; saveGame(path, gpuOld, L""); Str v; for (Str s = has ? b : L""; !s.empty();) { size_t e = s.find(L';'); Str t = s.substr(0, e); s = e == Str::npos ? L"" : s.substr(e + 1); if (!t.empty() && t.compare(0, 14, L"GpuPreference=")) v += t + L";"; } v += L"GpuPreference=2;";
    if (RegSetKeyValueW(HKEY_CURRENT_USER, UG, path.c_str(), REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2)) gpuOld = L""; nvOld = nv::present() ? nv::gameOn(path) : L""; saveGame(path, gpuOld, nvOld); FILETIME t; GetSystemTimeAsFileTime(&t); entryAt = u64(t);
}
void boost::gameUndo(const Str& path, const Str& gpuOld, const Str& nvOld) {
    if (!gpuOld.empty()) { wchar_t b[512] = L""; DWORD n = sizeof b; if (!RegGetValueW(HKEY_CURRENT_USER, UG, path.c_str(), RRF_RT_REG_SZ, 0, b, &n) && wcsstr(b, L"GpuPreference=2;")) { if (gpuOld == L"none") RegDeleteKeyValueW(HKEY_CURRENT_USER, UG, path.c_str()); else { Str o = gpuOld.substr(1); RegSetKeyValueW(HKEY_CURRENT_USER, UG, path.c_str(), REG_SZ, o.c_str(), (DWORD)(o.size() + 1) * 2); } } }
    if (!nvOld.empty()) nv::gameOff(path, nvOld);
}
}
