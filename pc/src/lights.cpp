// Lights on the PC: Razer devices (direct USB command), laptop keyboard (through dhlight.exe), external keyboard 258A:002A, and everything the free OpenRGB program knows.
#include "dh.h"
#include <hidsdi.h>
#include <setupapi.h>
#include <taskschd.h>
#include <comdef.h>
#include <wrl/client.h>
#pragma comment(lib,"hid.lib")
#pragma comment(lib,"taskschd.lib")
#pragma comment(lib,"comsuppw.lib")
using Microsoft::WRL::ComPtr; static W pKb;
struct Rz { W p; BYTE tid = 0, led = 0; bool ok = false; }; static std::vector<Rz> rz; static bool probe(Rz& r);
static HANDLE openHid(const W& p, DWORD acc) { return p.empty() ? INVALID_HANDLE_VALUE : CreateFileW(p.c_str(), acc, 3, 0, OPEN_EXISTING, 0, 0); }
static void find() {
    rz.clear(); pKb.clear(); GUID g; HidD_GetHidGuid(&g); HDEVINFO h = SetupDiGetClassDevsW(&g, 0, 0, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE); SP_DEVICE_INTERFACE_DATA d = { sizeof d };
    for (DWORD i = 0; SetupDiEnumDeviceInterfaces(h, 0, &g, i, &d); i++) { alignas(8) BYTE b[2048]; auto p = (PSP_DEVICE_INTERFACE_DETAIL_DATA_W)b; p->cbSize = sizeof * p; if (!SetupDiGetDeviceInterfaceDetailW(h, &d, p, sizeof b, 0, 0)) continue;
        bool m = wcsstr(p->DevicePath, L"vid_1532&") != 0, k = wcsstr(p->DevicePath, L"vid_258a&pid_002a") != 0; if (!m && !k) continue;
        HANDLE f = openHid(p->DevicePath, 0); if (f == INVALID_HANDLE_VALUE) continue; PHIDP_PREPARSED_DATA pp; HIDP_CAPS c = {}; if (HidD_GetPreparsedData(f, &pp)) { HidP_GetCaps(pp, &c); HidD_FreePreparsedData(pp); } CloseHandle(f);
        if (m && c.FeatureReportByteLength == 91) { Rz r; r.p = p->DevicePath; if (probe(r)) rz.push_back(r); } if (k && c.UsagePage == 0xFF00 && c.FeatureReportByteLength == 42) pKb = p->DevicePath; }
    SetupDiDestroyDeviceInfoList(h);
}
// ---- Razer: commands as documented by the OpenRazer project ----
static bool razer(HANDLE f, BYTE tid, BYTE cmd, std::initializer_list<BYTE> a) { BYTE r[91] = {}, *x = r + 1; x[1] = tid; x[5] = (BYTE)a.size(); x[6] = 0x0F; x[7] = cmd; int i = 0; for (BYTE v : a) x[8 + i++] = v; BYTE c = 0; for (i = 2; i < 88; i++) c ^= x[i]; x[88] = c;
    if (!HidD_SetFeature(f, r, 91)) return false; for (int t = 0; t < 6; t++) { Sleep(8); BYTE o[91] = {}; if (!HidD_GetFeature(f, o, 91)) return false; if (o[1] == 2) return true; if (o[1] > 2) return false; } return false; }
/** Finds out how a Razer device wants to be spoken to, by only asking for its brightness. Asked once per device. */
static bool probe(Rz& r) {
    static std::map<W, Rz> known; auto k = known.find(r.p); if (k != known.end()) { r = k->second; return r.ok; } if (wcsstr(r.p.c_str(), L"pid_00a3")) { r.tid = 0x1F; r.led = 4; r.ok = true; }
    else { HANDLE f = openHid(r.p, 0); if (f != INVALID_HANDLE_VALUE) { for (BYTE t : { 0x1F, 0x3F, 0xFF }) for (BYTE l : { 4, 1, 5, 0 }) if (!r.ok && razer(f, t, 0x84, { 1, l, 0 })) { r.tid = t; r.led = l; r.ok = true; } CloseHandle(f); } } known[r.p] = r; return r.ok;
}
static bool mouse(const S& fx, DWORD c, int br, bool save, S& err) {
    bool any = false; for (int go = 0; go < 2 && !any; go++) { if (go || rz.empty()) find(); for (auto& d : rz) { HANDLE f = openHid(d.p, 0); if (f == INVALID_HANDLE_VALUE) continue; const BYTE T = d.tid, L = d.led; any = true;
    BYTE st = save ? 1 : 0, R = (BYTE)(c >> 16), G = (BYTE)(c >> 8), B = (BYTE)c; bool ok = razer(f, T, 0x04, { st, L, (BYTE)(fx == "off" ? 0 : br * 255 / 100) });
    if (ok && fx == "static") ok = razer(f, T, 0x02, { st, L, 1, 0, 0, 1, R, G, B }); else if (ok && fx == "breathe") ok = razer(f, T, 0x02, { st, L, 2, 1, 0, 1, R, G, B }); else if (ok && fx == "rainbow") ok = razer(f, T, 0x02, { st, L, 3, 0, 0, 0 });
    CloseHandle(f); if (!ok) { err = "The Razer device did not accept the colour"; return false; } } } if (!any) err = "The Razer device is not plugged in"; return any;
}
// ---- External keyboard: only bytes 1 to 4 of its light report are changed, everything else is written back as read. Off until the owner allows it on the phone. ----
static bool extAllowed() { Bytes b; return readFile(dataFile(L"keyboard-allowed.txt"), b); }
static bool kb(const S& fx, int slot, int br, S& err) {
    if (!extAllowed()) { err = "The external keyboard is not switched on yet"; return false; }
    HANDLE f = openHid(pKb, GENERIC_READ | GENERIC_WRITE); if (f == INVALID_HANDLE_VALUE) { find(); f = openHid(pKb, GENERIC_READ | GENERIC_WRITE); } if (f == INVALID_HANDLE_VALUE) { err = "The external keyboard is not plugged in"; return false; }
    BYTE r[42] = { 0x0A }; bool ok = HidD_GetFeature(f, r, 42) && r[0] == 0x0A && r[1] <= 32 && r[2] <= 8 && r[4] <= 5; if (!ok) { CloseHandle(f); err = "The external keyboard answered in an unknown way, so nothing was sent"; return false; }
    W bk = dataFile(L"keyboard-original.bin"); Bytes t; if (!readFile(bk, t)) writeFile(bk, r, 42);
    BYTE n[42]; memcpy(n, r, 42); if (fx == "restore") { if (readFile(bk, t) && t.size() == 42) memcpy(n, t.data(), 42); } else { n[4] = (BYTE)(fx == "off" ? 0 : br < 1 ? 1 : (br * 5 + 99) / 100); if (fx == "breathe") n[1] = 2; else if (fx != "off") n[1] = 1; n[2] = (BYTE)(fx == "rainbow" ? 8 : slot < 0 ? 0 : slot > 8 ? 8 : slot); }
    if (memcmp(n, r, 42)) { ok = HidD_SetFeature(f, n, 42); if (!ok) err = "The external keyboard did not accept the colour"; } CloseHandle(f); return ok;
}
// ---- Laptop keyboard: HP lets only an administrator change it. The owner approves that once; afterwards Windows' task scheduler starts dhlight.exe for each colour. ----
static ComPtr<IRegisteredTask> hpTask() { ComPtr<ITaskService> s; ComPtr<ITaskFolder> f; ComPtr<IRegisteredTask> t; if (SUCCEEDED(CoCreateInstance(CLSID_TaskScheduler, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&s))) && SUCCEEDED(s->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t())) && SUCCEEDED(s->GetFolder(_bstr_t(L"\\"), &f))) if (FAILED(f->GetTask(_bstr_t(L"Valkyr keyboard light"), &t))) f->GetTask(_bstr_t(L"Deckhand keyboard light"), &t); return t; }
static SRWLOCK lk = SRWLOCK_INIT; static CONDITION_VARIABLE cv = CONDITION_VARIABLE_INIT; static S want; static bool running;
static DWORD WINAPI hpThread(void*) { CoInitializeEx(0, COINIT_MULTITHREADED); S last; for (;;) { S c; AcquireSRWLockExclusive(&lk); while (want.empty()) if (!SleepConditionVariableSRW(&cv, &lk, 20000, 0)) { running = false; ReleaseSRWLockExclusive(&lk); CoUninitialize(); return 0; } c = want; want.clear(); ReleaseSRWLockExclusive(&lk);
    if (c != last) { last = c; auto t = hpTask(); ComPtr<IRunningTask> r; if (t) t->Run(_variant_t(wide(c).c_str()), &r); } Sleep(300); } }      // at most three changes a second, always ending on the newest colour
/** A laptop, and not a PC under the desk. */
bool lights::portable() { static int k = -1; if (k < 0) { k = 0; if (HMODULE m = LoadLibraryExW(L"powrprof.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32)) { if (auto f = (int(WINAPI*)(ULONG))GetProcAddress(m, "PowerDeterminePlatformRoleEx")) { int r = f(2); k = r == 2 || r == 8; } FreeLibrary(m); } } return k == 1; }
bool lights::hpKeyboard() { static int k = -1; if (!portable()) return false; if (k < 0) { wchar_t b[256] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"SystemProductName", RRF_RT_REG_SZ, 0, b, &n); k = wcsstr(b, L"Victus") || wcsstr(b, L"OMEN"); } return k == 1; }
static bool laptop(const S& fx, DWORD c, int br, S& err) {
    if (!hpTask()) { err = "Allow the laptop keyboard first: tap it on the LIGHTS page"; return false; } auto m = [&](int sh) { return (int)(((c >> sh) & 255) * br / 100); };
    AcquireSRWLockExclusive(&lk); want = fx == "off" ? S("off") : fmt("%02X%02X%02X", m(16), m(8), m(0)); if (!running) { running = true; CloseHandle(CreateThread(0, 131072, hpThread, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0)); } ReleaseSRWLockExclusive(&lk); WakeConditionVariable(&cv); return true;
}
// ---- OpenRGB: a free program that knows hundreds of keyboards, mice, fans and memory sticks. When its server runs on this PC, Valkyr gives it the colour. ----
static SOCKET og = INVALID_SOCKET; static std::vector<int> ogLeds; static SRWLOCK ol = SRWLOCK_INIT;
static void ogClose() { if (og != INVALID_SOCKET) closesocket(og); og = INVALID_SOCKET; ogLeds.clear(); }
static bool ogSend(DWORD d, DWORD id, const Bytes& b) { Bytes o(16); memcpy(&o[0], "ORGB", 4); DWORD n = (DWORD)b.size(); memcpy(&o[4], &d, 4); memcpy(&o[8], &id, 4); memcpy(&o[12], &n, 4); o.insert(o.end(), b.begin(), b.end()); return send(og, (char*)o.data(), (int)o.size(), 0) == (int)o.size(); }
static bool ogRecv(DWORD id, Bytes& b) { for (int i = 0; i < 20; i++) { BYTE h[16]; if (recv(og, (char*)h, 16, MSG_WAITALL) != 16 || memcmp(h, "ORGB", 4)) return false; DWORD k, n; memcpy(&k, h + 8, 4); memcpy(&n, h + 12, 4); if (n > 4 << 20) return false; b.resize(n); if (n && recv(og, (char*)b.data(), (int)n, MSG_WAITALL) != (int)n) return false; if (k == id) return true; } return false; }
static int ogCount(const Bytes& b) {                      // the number of lights, which stands at the end of the description
    size_t p = 4; bool bad = false; auto num = [&](int n) { DWORD v = 0; if (p + n > b.size()) { bad = true; return v; } memcpy(&v, &b[p], n); p += n; return v; }; auto str = [&] { DWORD n = num(2); p += n; if (p > b.size()) bad = true; };
    num(4); for (int i = 0; i < 5; i++) str(); int m = num(2); num(4); for (int i = 0; i < m && !bad; i++) { str(); p += 36; p += num(2) * 4; } int z = num(2); for (int i = 0; i < z && !bad; i++) { str(); p += 16; p += num(2); } int l = num(2); for (int i = 0; i < l && !bad; i++) { str(); p += 4; } int c = num(2); return bad ? 0 : c;
}
static bool ogOpen() {
    ogClose(); og = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons(6742); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); u_long nb = 1; ioctlsocket(og, FIONBIO, &nb); connect(og, (sockaddr*)&a, sizeof a); fd_set w; FD_ZERO(&w); FD_SET(og, &w); timeval tv = { 0, 150000 }; if (select(0, 0, &w, 0, &tv) != 1) { ogClose(); return false; }
    nb = 0; ioctlsocket(og, FIONBIO, &nb); DWORD to = 1500; setsockopt(og, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to); setsockopt(og, SOL_SOCKET, SO_SNDTIMEO, (char*)&to, sizeof to); Bytes b; const char* n = "Valkyr"; if (!ogSend(0, 50, Bytes(n, n + 9)) || !ogSend(0, 0, {}) || !ogRecv(0, b) || b.size() < 4) { ogClose(); return false; } DWORD c; memcpy(&c, b.data(), 4); if (c > 64) c = 64;
    for (DWORD i = 0; i < c; i++) { if (!ogSend(i, 1, {}) || !ogRecv(1, b)) { ogClose(); return false; } ogLeds.push_back(ogCount(b)); if (ogLeds.back()) ogSend(i, 1100, {}); } return true;
}
static int ogHave() { AcquireSRWLockExclusive(&ol); int n = 0; if (ogOpen()) for (int l : ogLeds) n += l > 0; ReleaseSRWLockExclusive(&ol); return n; }
static bool orgb(const S& fx, DWORD c, int br, S& err) {
    AcquireSRWLockExclusive(&ol); bool ok = false; DWORD v = 0; if (fx != "off") for (int i = 0; i < 3; i++) v |= ((c >> (16 - 8 * i) & 255) * br / 100) << (8 * i);
    for (int go = 0; go < 2 && !ok; go++) { if (og == INVALID_SOCKET && !ogOpen()) break; ok = true; for (size_t i = 0; i < ogLeds.size() && ok; i++) { WORD n = (WORD)ogLeds[i]; if (!n) continue; Bytes b(6 + n * 4); DWORD z = (DWORD)b.size(); memcpy(&b[0], &z, 4); memcpy(&b[4], &n, 2); for (int k = 0; k < n; k++) memcpy(&b[6 + k * 4], &v, 4); ok = ogSend((DWORD)i, 1050, b); } if (!ok) ogClose(); }
    ReleaseSRWLockExclusive(&ol); if (!ok) err = "OpenRGB is not running on the PC"; return ok;
}
/** 0 no laptop, 1 needs the owner's permission, 2 ready, 3 a laptop whose keyboard has no colour that programs can set */
static int lapNow() {
#ifdef DH_TEST
    if (const char* e = getenv("DH_LAP")) return *e - '0';
#endif
    return lights::hpKeyboard() ? hpTask() ? 2 : 1 : lights::portable() ? 3 : 0; }
S lights::list() { find(); return fmt("{\"t\":\"lights\",\"orgb\":%d,\"mouse\":%d,\"kb\":%d,\"laptop\":%d}", ogHave(), rz.empty() ? 0 : 2, pKb.empty() ? 0 : extAllowed() ? 2 : 1, lapNow()); }   // 0 not there, 1 needs permission, 2 ready, 3 a laptop whose keyboard no other program can colour
/** Something only an administrator may allow: Valkyr's window comes to the front and Windows asks there. The window says how far it is ("asks") and how it ended ("asked"). */
bool viaWindow(UINT msg, int secs, const std::function<void(int)>& now, int& res) {
    auto win = [] { return FindWindowW(L"ValkyrWindow" TAG, 0); }; HWND w = win(); if (!w) { wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W c = W(L"\"") + me + L"\" --window"; STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; if (CreateProcessW(me, &c[0], 0, 0, FALSE, 0, 0, exeDir().c_str(), &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } for (int i = 0; i < 80 && !(w = win()); i++) Sleep(50); if (w) Sleep(500); }
    if (!w) return false; act::toFront(w); Sleep(200); RemovePropW(w, L"asked"); PostMessageW(w, msg, 0, 0); int was = 0; for (int i = 0; i < secs * 5; i++) { Sleep(200); int a = (int)(INT_PTR)GetPropW(w, L"asks"); if (a && a != was) { was = a; if (now) now(a); } if (was && !a || !IsWindow(w) || i > 25 && !was) break; } res = (int)(INT_PTR)GetPropW(w, L"asked") - 1; return was != 0;
}
/** The phone wants the laptop keyboard. Only an administrator may change that light, so Windows asks for it, once. */
static DWORD WINAPI allowT(void*) { static volatile LONG once; if (InterlockedExchange(&once, 1)) return 0; CoInitializeEx(0, COINIT_MULTITHREADED); int r;
#ifdef DH_TEST
    if (getenv("DH_LAP")) { Sleep(3000); sendJson("{\"t\":\"lap\",\"ok\":0}"); CoUninitialize(); once = 0; return 0; }
#endif
    if (!hpTask()) viaWindow(WM_APP + 5, 120, nullptr, r); sendJson(fmt("{\"t\":\"lap\",\"ok\":%d}", hpTask() != 0)); CoUninitialize(); once = 0; return 0; }
void lights::allowLaptop() { if (!hpKeyboard()) return; HANDLE t = CreateThread(0, 262144, allowT, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); if (t) CloseHandle(t); }
bool lights::set(const S& dev, const S& fx, DWORD rgb, int br, bool save, S& err) { br = br < 0 ? 0 : br > 100 ? 100 : br; if (dev == "mouse") return mouse(fx, rgb, br, save, err); if (dev == "kb") return kb(fx, (int)rgb, br, err); if (dev == "laptop") return laptop(fx, rgb, br, err); if (dev == "orgb") return orgb(fx, rgb, br, err); err = "Unknown light"; return false; }
