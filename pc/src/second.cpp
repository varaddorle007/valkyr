// Makes the phone a real second monitor. Windows only believes in a monitor when a driver says so, and that driver is not Valkyr's own work:
// it is the free Virtual Display Driver (MIT licence). Valkyr fetches it once when the owner asks for it, and switches it on only while the phone looks.
#include "dh.h"
#include "vdd.h"
#include <setupapi.h>
#include <newdev.h>
#include <cfgmgr32.h>
#include <initguid.h>
#include <devpkey.h>
#include <taskschd.h>
#include <comdef.h>
#include <wrl/client.h>
#pragma comment(lib,"setupapi.lib")
#pragma comment(lib,"newdev.lib")
#pragma comment(lib,"cfgmgr32.lib")
using Microsoft::WRL::ComPtr;
static const wchar_t* TASK2 = L"Valkyr second screen", * HWID = L"Root\\MttVDD", * VKEY = L"SOFTWARE\\MikeTheTech\\VirtualDisplayDriver";
static const wchar_t* URL = L"https://github.com/VirtualDrivers/Virtual-Display-Driver/releases/download/26.12.3/VirtualDisplayDriver-x64.Driver.Only.zip"; static const DWORD ZIPSIZE = 189381;
static const BYTE ZIPSHA[32] = { 0x92,0x38,0x06,0x8c,0x62,0x88,0xe0,0x54,0x45,0x38,0x1e,0x7b,0xfb,0x11,0x1d,0x71,0xe1,0xa5,0x54,0xd4,0x4f,0x5f,0x92,0x93,0xd5,0x15,0x6d,0x18,0x1c,0x83,0xc0,0x66 };      // only this very file is ever used

static bool exists(const W& p) { return GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES; }
static bool intel() { USHORT p = 0, n = 0; if (auto f = (BOOL(WINAPI*)(HANDLE, USHORT*, USHORT*))GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "IsWow64Process2")) f(GetCurrentProcess(), &p, &n); return n != IMAGE_FILE_MACHINE_ARM64; }
bool second::possible() { return intel(); }
bool second::installed() {
#ifdef DH_TEST
    if (const char* e = getenv("DH_SECOND")) return *e == '1' || exists(dataFile(L"second-ok.txt"));      // checks never look at the real driver, nor take it off
#endif
    wchar_t b[400]; DWORD n = sizeof b; return !RegGetValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VAL, RRF_RT_REG_SZ, 0, b, &n) && exists(progDir() + L"\\dhscreen.exe"); }
static bool copied;      // Windows shows the phone's screen as a copy of another one ("Duplicate"): then its monitor hangs on that other screen, and its own one is empty
/** The name Windows gives the phone's screen now, such as \\.\DISPLAY7. Empty when it is off. */
W second::name(bool* attached) {
#ifdef DH_TEST
    if (getenv("DH_SECOND")) { DISPLAY_DEVICEW d = { sizeof d }; EnumDisplayDevicesW(0, 0, &d, 0); if (attached) *attached = true; return d.DeviceName; }      // checks play the second screen with the first one
#endif
    W r, bare; bool twin = false; copied = false; if (attached) *attached = false; DISPLAY_DEVICEW d = { sizeof d };
    for (DWORD i = 0; EnumDisplayDevicesW(0, i, &d, 0); i++, d.cb = sizeof d) {
        DISPLAY_DEVICEW m = { sizeof m }; if (!wcsstr(d.DeviceID, L"MttVDD")) { if (d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) for (DWORD j = 0; EnumDisplayDevicesW(d.DeviceName, j, &m, 0); j++, m.cb = sizeof m) if (wcsstr(m.DeviceID, L"MTT1337")) twin = true; continue; }
        if (d.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) { if (attached) *attached = true; return d.DeviceName; } if (r.empty() && EnumDisplayDevicesW(d.DeviceName, 0, &m, 0)) r = d.DeviceName; if (bare.empty()) bare = d.DeviceName;
    } if (r.empty() && twin && !bare.empty()) { copied = true; r = bare; } return r;
}
/** 0 it has to be set up first, 1 ready, 2 there is no driver for this kind of processor */
int second::state() {
#ifdef DH_TEST
    if (const char* e = getenv("DH_SECOND")) return *e == '1' ? 1 : exists(dataFile(L"second-ok.txt")) ? 1 : *e - '0';
#endif
    if (installed() || !name(0).empty()) return 1; return intel() ? 0 : 2; }

// ---- switching it on for the phone ----
static HANDLE alive, bye;
static bool runTask(const W& arg) { ComPtr<ITaskService> s; ComPtr<ITaskFolder> f; ComPtr<IRegisteredTask> t; ComPtr<IRunningTask> r; return SUCCEEDED(CoCreateInstance(CLSID_TaskScheduler, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&s))) && SUCCEEDED(s->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t())) && SUCCEEDED(s->GetFolder(_bstr_t(L"\\"), &f)) && SUCCEEDED(f->GetTask(_bstr_t(TASK2), &t)) && SUCCEEDED(t->Run(_variant_t(arg.c_str()), &r)); }
static bool sized(const W& n, int w, int h) { DEVMODEW m = {}; m.dmSize = sizeof m; return EnumDisplaySettingsExW(n.c_str(), ENUM_CURRENT_SETTINGS, &m, 0) && (int)m.dmPelsWidth == w && (int)m.dmPelsHeight == h; }
/** How many pictures a second this monitor shows now. */
static int rate(const W& n) { DEVMODEW m = {}; m.dmSize = sizeof m; return EnumDisplaySettingsExW(n.c_str(), ENUM_CURRENT_SETTINGS, &m, 0) ? (int)m.dmDisplayFrequency : 0; }
int second::hz() {
#ifdef DH_TEST
    if (getenv("DH_SECOND")) { const char* e = getenv("DH_HZ"); return e ? atoi(e) : 240; }
#endif
    W n = name(0); int r = n.empty() ? 0 : rate(n); return r > 1 ? r : 60; }
/** The helper in Program Files is from a version that only knew 60 Hz. */
bool second::old() {
#ifdef DH_TEST
    if (getenv("DH_SECOND")) return getenv("DH_HZ") && !exists(dataFile(L"second-new.txt"));
#endif
    DWORD v = 0, n = sizeof v; return installed() && (RegGetValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VER, RRF_RT_REG_DWORD, 0, &v, &n) || v < 2); }
/** Takes the rate that comes closest to the wish. */
static void pace(const W& n, int w, int h, int hz) { int best = 0; DEVMODEW m = {}; m.dmSize = sizeof m; for (DWORD i = 0; EnumDisplaySettingsExW(n.c_str(), i, &m, 0); i++) if ((int)m.dmPelsWidth == w && (int)m.dmPelsHeight == h) { int f = (int)m.dmDisplayFrequency; if (!best || abs(f - hz) < abs(best - hz)) best = f; } if (!best || abs(rate(n) - best) < 2) return; m = {}; m.dmSize = sizeof m; m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY; m.dmPelsWidth = w; m.dmPelsHeight = h; m.dmDisplayFrequency = best; ChangeDisplaySettingsExW(n.c_str(), &m, 0, CDS_UPDATEREGISTRY, 0); }
static BOOL CALLBACK edge(HMONITOR, HDC, LPRECT r, LPARAM p) { LONG& x = *(LONG*)p; if (r->right > x) x = r->right; return TRUE; }
/** Puts the new screen to the right of the others. Where Windows already knows a place for it, that place stays: the owner may have moved it. */
static bool place(int w, int h, int hz, const std::function<bool()>& stop) {
    bool at; W n; auto wait = [&](int ms, bool want) { for (int i = 0; i <= ms / 100; i++) { n = second::name(&at); if (!n.empty() && (at || !want)) return true; if (stop()) return false; Sleep(100); } return false; };
    if (!wait(12000, false)) return false; if (at && second::installed()) for (int i = 0; i < 80 && !sized(n, w, h) && !stop(); i++) { Sleep(100); n = second::name(&at); }      // still on in the size from before: it goes off and comes back
    if (n.empty() && !wait(6000, false)) return false; if (!at && !copied && !wait(1500, true) && !copied) { DEVMODEW m = {}; m.dmSize = sizeof m; m.dmFields = DM_POSITION | DM_PELSWIDTH | DM_PELSHEIGHT; LONG x = 0; EnumDisplayMonitors(0, 0, edge, (LPARAM)&x); m.dmPosition.x = x; m.dmPelsWidth = w; m.dmPelsHeight = h; ChangeDisplaySettingsExW(n.c_str(), &m, 0, CDS_UPDATEREGISTRY | CDS_NORESET, 0); ChangeDisplaySettingsExW(0, 0, 0, 0, 0); }
    if (!at && (copied || !wait(2000, true))) { SetDisplayConfig(0, 0, 0, 0, SDC_APPLY | SDC_TOPOLOGY_EXTEND); if (!wait(3000, true)) return false; }      // the same as Windows+P, "Extend"
    if (second::installed() && !sized(n, w, h)) { DEVMODEW m = {}; m.dmSize = sizeof m; m.dmFields = DM_PELSWIDTH | DM_PELSHEIGHT; m.dmPelsWidth = w; m.dmPelsHeight = h; ChangeDisplaySettingsExW(n.c_str(), &m, 0, CDS_UPDATEREGISTRY, 0); } if (second::installed()) pace(n, w, h, hz); return true;
}
bool second::on(int w, int h, int hz, const std::function<bool()>& stop, S& err) {
#ifdef DH_TEST
    if (getenv("DH_SECOND")) { Sleep(700); return true; }
#endif
    alive = CreateMutexW(0, FALSE, VDD_ALIVE); if (alive) WaitForSingleObject(alive, 3000); bye = CreateEventW(0, FALSE, FALSE, VDD_BYE); if (bye) ResetEvent(bye);
    if (installed() && !runTask(wfmt(L"%d %d", w, h))) { err = "Windows did not start the second screen. In Valkyr on the PC, switch \"Phone as a second screen\" off and on again."; return false; }
    if (!place(w, h, hz, stop)) { err = name(0).empty() ? "The second screen did not start. In Valkyr on the PC, switch \"Phone as a second screen\" off and on again." : "Press Windows+P on the PC and choose \"Extend\"."; return false; } return true;
}
void second::off(bool said) { if (said && bye) SetEvent(bye); if (alive) ReleaseMutex(alive); }

// ---- setting it up: first in Valkyr's window, without special rights ----
/** 0 done, 1 no internet, 2 not the file it should be, 3 the owner said no, 4 Windows did not take the driver, 5 another program has one, 6 did not work, 7 nobody answered: Windows takes its question away after two minutes */
int second::setup(HWND wnd, const std::function<void(int)>& now) {
#ifdef DH_TEST
    if (const char* e = getenv("DH_SECOND")) { now(1); Sleep(1500); now(2); Sleep(2500); if (const char* q = getenv("DH_NO")) if (*q) return *q == '2' ? 7 : 3; if (*e != '0') return 3; writeFile(dataFile(L"second-ok.txt"), "1", 1); return 0; }
#endif
    now(1); W zip = dataFile(L"screen-driver.zip"); DeleteFileW(zip.c_str()); HMODULE u = LoadLibraryExW(L"urlmon.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); auto get = u ? (HRESULT(WINAPI*)(void*, LPCWSTR, LPCWSTR, DWORD, void*))GetProcAddress(u, "URLDownloadToFileW") : 0; CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    if (!get || FAILED(get(0, URL, zip.c_str(), 0, 0))) { DeleteFileW(zip.c_str()); return 1; } Bytes b; BYTE h[32]; if (!readFile(zip, b) || b.size() != ZIPSIZE || (cr::sha(b, h), memcmp(h, ZIPSHA, 32))) { DeleteFileW(zip.c_str()); return 2; }
    now(2); ULONGLONG t0 = GetTickCount64(); DWORD r = elevate(wnd, L"--install-screen " + userSid() + L" " + zip, 240000); DeleteFileW(zip.c_str()); return r == 0 ? 0 : r == NOTASKED ? (GetTickCount64() - t0 > 110000 ? 7 : 3) : r == 20 ? 4 : r == 30 ? 5 : 6;
}
/** Puts the newer helper in the place of an old one. The driver stays as it is, and nothing is fetched. */
int second::update(HWND wnd, const std::function<void(int)>& now) {
#ifdef DH_TEST
    if (getenv("DH_SECOND")) { now(2); Sleep(2500); if (const char* q = getenv("DH_NO")) if (*q) return *q == '2' ? 7 : 3; writeFile(dataFile(L"second-new.txt"), "1", 1); return 0; }
#endif
    now(2); ULONGLONG t0 = GetTickCount64(); DWORD r = elevate(wnd, L"--update-screen", 240000); return r == 0 ? 0 : r == NOTASKED ? (GetTickCount64() - t0 > 110000 ? 7 : 3) : 6; }
int second::drop(HWND wnd) {
#ifdef DH_TEST
    if (getenv("DH_SECOND")) { DeleteFileW(dataFile(L"second-ok.txt").c_str()); return 0; }
#endif
    return elevate(wnd, L"--remove-screen", 60000) ? 1 : 0; }
const char* second::why(int e) { return e == 1 ? "The driver could not be fetched. Is the PC on the internet?" : e == 2 ? "The file from the internet was not the right one, so it was not used" : e == 3 ? "Windows was told no, so nothing was changed" : e == 4 ? "Windows did not take the driver. Click \"Install\" when it asks" : e == 5 ? "Another program already has a virtual screen on this PC. Switch it on there, and Valkyr uses it" : e == 7 ? "Nobody clicked \"Yes\" on the PC within two minutes, so nothing was changed. Try again" : e ? "That did not work. Nothing was changed" : ""; }

// ---- and this runs once, as administrator, after the owner said yes ----
static bool removeDev(const W& id, W* inf) {
    HDEVINFO s = SetupDiCreateDeviceInfoList(0, 0); SP_DEVINFO_DATA d = { sizeof d }; bool ok = false; if (s == INVALID_HANDLE_VALUE) return false;
    if (SetupDiOpenDeviceInfoW(s, id.c_str(), 0, 0, &d)) { wchar_t b[260] = L""; DEVPROPTYPE t; if (inf && SetupDiGetDevicePropertyW(s, &d, &DEVPKEY_Device_DriverInfPath, &t, (BYTE*)b, sizeof b, 0, 0)) *inf = b; ok = SetupDiCallClassInstaller(DIF_REMOVE, s, &d); } SetupDiDestroyDeviceInfoList(s); return ok;
}
static void wipe(const W& dir) { WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { W n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) wipe(dir + L"\\" + n); else DeleteFileW((dir + L"\\" + n).c_str()); } while (FindNextFileW(h, &f)); FindClose(h); } RemoveDirectoryW(dir.c_str()); }
static W findInf(const W& dir) { W r; WIN32_FIND_DATAW f; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return r; do { W n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { W q = findInf(dir + L"\\" + n); if (!q.empty()) r = q; } else if (!_wcsicmp(n.c_str(), L"MttVDD.inf")) r = dir + L"\\" + n; } while (r.empty() && FindNextFileW(h, &f)); FindClose(h); return r; }
int second::remove() {
    CoInitializeEx(0, COINIT_MULTITHREADED); dropTask(TASK2); W dir = progDir() + L"\\screen", inf; wchar_t id[400], p[MAX_PATH]; DWORD n = sizeof id; if (!RegGetValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VAL, RRF_RT_REG_SZ, 0, id, &n)) { removeDev(id, &inf); if (!inf.empty()) SetupUninstallOEMInfW(inf.c_str(), SUOI_FORCEDELETE, 0); RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VAL); RegDeleteKeyValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VER); RegDeleteKeyW(HKEY_LOCAL_MACHINE, VDD_KEY); }
    n = sizeof p; if (!RegGetValueW(HKEY_LOCAL_MACHINE, VKEY, L"VDDPATH", RRF_RT_REG_SZ, 0, p, &n) && !_wcsicmp(p, dir.c_str())) { RegDeleteKeyW(HKEY_LOCAL_MACHINE, VKEY); RegDeleteKeyW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\MikeTheTech"); } wipe(dir); W x = progDir() + L"\\dhscreen.exe"; DeleteFileW((x + L".old").c_str()); for (int i = 0; i < 20 && exists(x) && !DeleteFileW(x.c_str()); i++) Sleep(150); RemoveDirectoryW(progDir().c_str()); return 0;
}
/** Writes this version's helper. One that runs right now cannot be overwritten, but it can be moved aside. */
static bool helper(const W& exe) {
    HRSRC r = FindResourceW(0, L"DHSCREEN", RT_RCDATA); HGLOBAL g = r ? LoadResource(0, r) : 0; W o = exe + L".old"; if (!g) return false; DeleteFileW(o.c_str()); if (!writeFile(exe, LockResource(g), SizeofResource(0, r))) { if (!MoveFileExW(exe.c_str(), o.c_str(), MOVEFILE_REPLACE_EXISTING)) return false; if (!writeFile(exe, LockResource(g), SizeofResource(0, r))) { MoveFileExW(o.c_str(), exe.c_str(), 0); return false; } MoveFileExW(o.c_str(), 0, MOVEFILE_DELAY_UNTIL_REBOOT); }
    DWORD v = 2; return !RegSetKeyValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VER, REG_DWORD, &v, sizeof v);
}
int second::renew() { wchar_t b[400]; DWORD n = sizeof b; W exe = progDir() + L"\\dhscreen.exe"; if (RegGetValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VAL, RRF_RT_REG_SZ, 0, b, &n) || !exists(exe)) return 2; return helper(exe) ? 0 : 3; }
// args: sid zip
int second::install(const W& a) {
    size_t k = a.find(L' '); if (k == W::npos || !intel()) return 2; W sid = a.substr(0, k), zip = a.substr(k + 1), dir = progDir() + L"\\screen", exe = progDir() + L"\\dhscreen.exe"; wchar_t p[MAX_PATH]; DWORD n = sizeof p; CoInitializeEx(0, COINIT_MULTITHREADED);
    if (!RegGetValueW(HKEY_LOCAL_MACHINE, VKEY, L"VDDPATH", RRF_RT_REG_SZ, 0, p, &n) && _wcsicmp(p, dir.c_str()) && exists(p)) return 30; remove();      // a clean start, also when it is set up a second time
    Bytes b; BYTE h[32]; if (!readFile(zip, b) || b.size() != ZIPSIZE) return 31; cr::sha(b, h); if (memcmp(h, ZIPSHA, 32)) return 31;      // checked again here, and from now on only the copy in Program Files counts, where no other program can swap it
    auto bad = [&](int r) { remove(); return r; }; CreateDirectoryW(progDir().c_str(), 0); CreateDirectoryW(dir.c_str(), 0); W drv = dir + L"\\driver", z = dir + L"\\driver.zip"; CreateDirectoryW(drv.c_str(), 0); if (!writeFile(z, b.data(), b.size())) return bad(3);
    { wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); W t = W(sys) + L"\\tar.exe", c = L"\"" + t + L"\" -xf \"" + z + L"\" -C \"" + drv + L"\""; STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; if (!CreateProcessW(t.c_str(), &c[0], 0, 0, 0, CREATE_NO_WINDOW, 0, dir.c_str(), &si, &pi)) return bad(4); WaitForSingleObject(pi.hProcess, 30000); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); DeleteFileW(z.c_str()); } W inf = findInf(drv); if (inf.empty()) return bad(4);
    std::string x = vddXml(1280, 720); if (!writeFile(dir + L"\\vdd_settings.xml", x.data(), x.size()) || !helper(exe) || RegSetKeyValueW(HKEY_LOCAL_MACHINE, VKEY, L"VDDPATH", REG_SZ, dir.c_str(), (DWORD)(dir.size() + 1) * 2)) return bad(3);
    GUID cls; wchar_t cn[64], id[400] = L""; if (!SetupDiGetINFClassW(inf.c_str(), &cls, cn, 64, 0)) return bad(5); HDEVINFO s = SetupDiCreateDeviceInfoList(&cls, 0); SP_DEVINFO_DATA d = { sizeof d }; wchar_t hw[] = L"Root\\MttVDD\0";
    bool ok = s != INVALID_HANDLE_VALUE && SetupDiCreateDeviceInfoW(s, cn, &cls, 0, 0, DICD_GENERATE_ID, &d) && SetupDiSetDeviceRegistryPropertyW(s, &d, SPDRP_HARDWAREID, (BYTE*)hw, sizeof hw) && SetupDiCallClassInstaller(DIF_REGISTERDEVICE, s, &d) && SetupDiGetDeviceInstanceIdW(s, &d, id, 400, 0); if (s != INVALID_HANDLE_VALUE) SetupDiDestroyDeviceInfoList(s); if (!ok || RegSetKeyValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VAL, REG_SZ, id, (DWORD)(wcslen(id) + 1) * 2)) { if (*id) removeDev(id, 0); return bad(6); }
    BOOL boot = FALSE; if (!UpdateDriverForPlugAndPlayDevicesW(0, HWID, inf.c_str(), INSTALLFLAG_FORCE, &boot)) return bad(20);      // Windows itself may ask "Install this device software?" here
    DEVINST dn; if (CM_Locate_DevNodeW(&dn, id, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS || CM_Disable_DevNode(dn, CM_DISABLE_PERSIST | CM_DISABLE_UI_NOT_OK) != CR_SUCCESS) return bad(7);
    return makeTask(TASK2, exe, sid, L"Switches the phone's screen on while Valkyr shows it. Remove it in Valkyr's window.", L"Parallel", L"PT0S") ? bad(8) : 0;
}
