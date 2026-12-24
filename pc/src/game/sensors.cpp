// Hardware readings. NVIDIA through NVML, AMD chip temperature/power through the AMD driver's own library.
// No kernel driver is installed or loaded by this app.
#include "app.h"
#include <winternl.h>
#include <dxgi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <intrin.h>
namespace hr {

// shared by gaming mode and its helper. seq is odd while the helper writes. The helper ends when run is no longer its own number.
struct Share { volatile LONG seq, run, gap, watch; Sensors s; };
static Share* S; static HANDLE go;
static std::wstring shName(const wchar_t* what, DWORD app) { return fmt(L"Local\\ValkyrGame%s.%lu", what, app); }

// ---- NVML ----
struct MemV2 { unsigned version; unsigned long long total, reserved, free, used; };
struct Util { unsigned gpu, mem; };
typedef void* Dev;
static HMODULE nvml; static Dev dev;
#define NVF(name, ...) static int(*name)(__VA_ARGS__)
NVF(nvInit); NVF(nvShut); NVF(nvByIdx, unsigned, Dev*); NVF(nvUtil, Dev, Util*); NVF(nvClk, Dev, int, unsigned*); NVF(nvMaxClk, Dev, int, unsigned*);
NVF(nvTemp, Dev, int, unsigned*); NVF(nvMem, Dev, MemV2*); NVF(nvPwr, Dev, unsigned*); NVF(nvLim, Dev, unsigned*); NVF(nvWhy, Dev, unsigned long long*); NVF(nvHeat, Dev, int, unsigned*); NVF(nvOff, Dev, void*);
struct ClkOff { unsigned version, type, pstate; int mhz, lo, hi; };
template<class T> static void bind(T& f, const char* n) { f = (T)GetProcAddress(nvml, n); }
static void nvmlOpen() {
    nvml = LoadLibraryExW(L"nvml.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!nvml) return;
    bind(nvInit, "nvmlInit_v2"); bind(nvShut, "nvmlShutdown"); bind(nvByIdx, "nvmlDeviceGetHandleByIndex_v2"); bind(nvUtil, "nvmlDeviceGetUtilizationRates");
    bind(nvClk, "nvmlDeviceGetClockInfo"); bind(nvMaxClk, "nvmlDeviceGetMaxClockInfo"); bind(nvTemp, "nvmlDeviceGetTemperature"); bind(nvMem, "nvmlDeviceGetMemoryInfo_v2");
    bind(nvPwr, "nvmlDeviceGetPowerUsage"); bind(nvLim, "nvmlDeviceGetEnforcedPowerLimit"); bind(nvOff, "nvmlDeviceGetClockOffsets");
    bind(nvWhy, "nvmlDeviceGetCurrentClocksEventReasons"); if (!nvWhy) bind(nvWhy, "nvmlDeviceGetCurrentClocksThrottleReasons"); bind(nvHeat, "nvmlDeviceGetTemperatureThreshold");
    if (!nvInit || nvInit() || !nvByIdx || nvByIdx(0, &dev)) dev = nullptr;
}

// ---- AMD ADL (part of the installed AMD display driver) ----
struct AdlAdapter { int size, index; char udid[256]; int bus, devn, fn, vendor; char name[256], disp[256]; int present, exist; char p1[256], p2[256], pnp[256]; int os; };
struct AdlOne { int sup, val; }; struct AdlLog { int size; AdlOne s[256]; };
enum { ADL_ASIC_POWER = 23, ADL_TEMP_CPU = 32 };
static void* adlCtx; static int adlIdx = -1; static int(*adlQuery)(void*, int, AdlLog*); static int(*adlFree)(void*);
static void* __stdcall adlAlloc(int n) { return malloc(n); }
static void adlOpen() {
    HMODULE a = LoadLibraryExW(L"atiadlxx.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!a) return;
    auto cr = (int(*)(void* (__stdcall*)(int), int, void**))GetProcAddress(a, "ADL2_Main_Control_Create");
    auto na = (int(*)(void*, int*))GetProcAddress(a, "ADL2_Adapter_NumberOfAdapters_Get");
    auto ai = (int(*)(void*, AdlAdapter*, int))GetProcAddress(a, "ADL2_Adapter_AdapterInfo_Get");
    adlQuery = (int(*)(void*, int, AdlLog*))GetProcAddress(a, "ADL2_New_QueryPMLogData_Get");
    if (!cr || !na || !ai || !adlQuery || cr(adlAlloc, 1, &adlCtx)) return;
    int n = 0; if (na(adlCtx, &n) || n < 1 || n > 64) return;
    std::vector<AdlAdapter> v(n); if (ai(adlCtx, v.data(), (int)(n * sizeof(AdlAdapter)))) return;
    for (auto& x : v) { AdlLog L = {}; if (adlQuery(adlCtx, x.index, &L) == 0 && L.s[ADL_TEMP_CPU].sup) { adlIdx = x.index; break; } }
}

// ---- CPU ----
struct CpuPerf { LARGE_INTEGER idle, kernel, user, dpc, irq; ULONG irqs; };
typedef LONG(NTAPI* NtQSI)(ULONG, void*, ULONG, ULONG*);
static NtQSI ntq; static CpuPerf prev[64]; static bool havePrev = false; static int nCpu; static float baseMHz = NA;
static void readCpu(Sensors& s) {
    CpuPerf c[64]; ULONG got = 0; if (!ntq || ntq(8, c, sizeof(CpuPerf) * nCpu, &got) < 0) return;
    int n = (int)(got / sizeof(CpuPerf)); s.cores = n; double ti = 0, tt = 0;
    if (havePrev) { for (int i = 0; i < n; i++) {
        double id = (double)(c[i].idle.QuadPart - prev[i].idle.QuadPart), t = (double)((c[i].kernel.QuadPart - prev[i].kernel.QuadPart) + (c[i].user.QuadPart - prev[i].user.QuadPart));
        s.core[i] = t > 0 ? (float)fmax(0, fmin(100, 100.0 * (1 - id / t))) : NA; ti += id; tt += t; }
        if (tt > 0) s.v[M_CPU] = (float)fmax(0, 100.0 * (1 - ti / tt)); }
    memcpy(prev, c, sizeof c); havePrev = true;
}
static DWORD regDw(const wchar_t* k, const wchar_t* v) { DWORD d = 0, n = 4; RegGetValueW(HKEY_LOCAL_MACHINE, k, v, RRF_RT_REG_DWORD, 0, &d, &n); return d; }
static std::wstring regSz(const wchar_t* k, const wchar_t* v) { wchar_t b[256] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_LOCAL_MACHINE, k, v, RRF_RT_REG_SZ, 0, b, &n); std::wstring s = b; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
static const wchar_t* CPUKEY = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0";

static void worker(HANDLE app, HWND wnd, UINT msg, LONG run) {
    nvmlOpen(); adlOpen();
    SYSTEM_INFO si; GetSystemInfo(&si); nCpu = si.dwNumberOfProcessors > 64 ? 64 : si.dwNumberOfProcessors;
    ntq = (NtQSI)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQuerySystemInformation");
    baseMHz = (float)regDw(CPUKEY, L"~MHz");
    LUID luid = {}; bool haveLuid = false;                                     // the NVIDIA card's id, for per-app VRAM
    { IDXGIFactory1* f = 0; if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) { IDXGIAdapter1* a = 0;
        for (UINT i = 0; f->EnumAdapters1(i, &a) == S_OK; i++) { DXGI_ADAPTER_DESC1 d; a->GetDesc1(&d); if (d.VendorId == 0x10DE && !haveLuid) { luid = d.AdapterLuid; haveLuid = true; } a->Release(); } f->Release(); } }
    PDH_HQUERY q = 0; PDH_HCOUNTER cPerf = 0, cMem = 0; DWORD memPid = 0;
    if (PdhOpenQueryW(0, 0, &q) == 0) PdhAddEnglishCounterW(q, L"\\Processor Information(_Total)\\% Processor Performance", 0, &cPerf);
    for (int turn = 0;; turn++) {
        Sensors s;
        if (dev) {
            Util u; if (nvUtil && !nvUtil(dev, &u) && u.gpu <= 100) s.v[M_GPU] = (float)u.gpu;
            unsigned x; if (nvClk && !nvClk(dev, 0, &x)) s.v[M_GCLK] = (float)x; if (nvMaxClk && !nvMaxClk(dev, 0, &x)) s.gpuClkMax = (float)x; if (nvClk && !nvClk(dev, 2, &x)) s.gpuMemClk = (float)x; if (nvHeat && !nvHeat(dev, 7, &x) && x > 40 && x < 120) s.gpuHeatLimit = (float)x; unsigned long long y; if (nvWhy && !nvWhy(dev, &y)) { s.why = (unsigned)y; s.whyOk = true; }
            if (nvTemp && !nvTemp(dev, 0, &x) && x > 0 && x < 130) s.v[M_GTEMP] = (float)x;
            if (nvPwr && !nvPwr(dev, &x)) s.v[M_GPWR] = x / 1000.f; if (nvLim && !nvLim(dev, &x)) s.gpuPwrLimit = x / 1000.f;
            ClkOff a = { sizeof(ClkOff) | 1u << 24, 0, 0 }, b = { sizeof(ClkOff) | 1u << 24, 2, 0 }; s.ocState = -1; if (nvOff && !nvOff(dev, &a) && !nvOff(dev, &b) && a.lo < a.hi && b.lo < b.hi) { s.ocState = 1; s.ocCore = a.mhz; s.ocMem = b.mhz / 2; }
            MemV2 m = {}; m.version = sizeof(MemV2) | (2u << 24);
            if (nvMem && !nvMem(dev, &m)) { s.vramTotal = m.total / 1048576.f; s.v[M_VRAM] = m.used / 1048576.f; s.vramReserved = m.reserved / 1048576.f; }
        }
        if (adlIdx >= 0) { static AdlLog L; ZeroMemory(&L, sizeof L); if (adlQuery(adlCtx, adlIdx, &L) == 0) {
            int t = L.s[ADL_TEMP_CPU].val; if (L.s[ADL_TEMP_CPU].sup && t > 0 && t < 125) s.v[M_CTEMP] = (float)t;
            int p = L.s[ADL_ASIC_POWER].val; if (L.s[ADL_ASIC_POWER].sup && p > 0 && p < 400) s.v[M_CPWR] = (float)p; } }
        readCpu(s);
        MEMORYSTATUSEX ms = { sizeof ms }; if (GlobalMemoryStatusEx(&ms)) { s.ramTotal = ms.ullTotalPhys / 1048576.f; s.v[M_RAM] = (ms.ullTotalPhys - ms.ullAvailPhys) / 1048576.f; }
        if (q) {
            DWORD want = (DWORD)S->watch;
            if (want != memPid) { if (cMem) PdhRemoveCounter(cMem); cMem = 0; memPid = want;
                if (want && haveLuid) PdhAddEnglishCounterW(q, fmt(L"\\GPU Process Memory(pid_%lu_luid_0x%08X_0x%08X_phys_0)\\Dedicated Usage", want, luid.HighPart, luid.LowPart).c_str(), 0, &cMem); }
            PdhCollectQueryData(q); PDH_FMT_COUNTERVALUE v;
            if (cPerf && PdhGetFormattedCounterValue(cPerf, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, 0, &v) == 0 && baseMHz > 0) s.v[M_CCLK] = (float)(baseMHz * v.doubleValue / 100.0);
            // Windows sometimes reports nonsense here (145 GB was seen on a 6 GB card), so anything over what is in use is dropped
            if (cMem && PdhGetFormattedCounterValue(cMem, PDH_FMT_DOUBLE, 0, &v) == 0) { float mb = (float)(v.doubleValue / 1048576.0); if (mb >= 0 && ok(s.v[M_VRAM]) && mb <= s.v[M_VRAM] + 64) s.v[M_GVRAM] = mb; }
        }
        if (S->run != run) break; InterlockedIncrement(&S->seq); S->s = s; InterlockedIncrement(&S->seq); PostMessageW(wnd, msg, 0, 0);
        if (turn == 1) SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);       // once: hand back what was only needed to load the libraries, as Windows does by itself when a window is minimised
        HANDLE h[] = { app, go }; DWORD w = WaitForMultipleObjects(2, h, 0, turn ? (DWORD)S->gap : 250); if (w == WAIT_OBJECT_0 || w == WAIT_FAILED || S->run != run) break;       // load needs two readings, so the second one comes quickly
    }
    if (q) PdhCloseQuery(q); if (nvShut && dev) nvShut();
}
static bool share(DWORD app, bool make) {
    std::wstring m = shName(L"Sensors", app), e = shName(L"SensorsGo", app); HANDLE h = make ? CreateFileMappingW(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, sizeof(Share), m.c_str()) : OpenFileMappingW(FILE_MAP_ALL_ACCESS, 0, m.c_str());
    S = h ? (Share*)MapViewOfFile(h, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Share)) : nullptr; go = make ? CreateEventW(0, 0, 0, e.c_str()) : OpenEventW(SYNCHRONIZE, 0, e.c_str()); return S && go;
}
int sensors::child(const wchar_t* cmd) {
    const wchar_t* p = wcsstr(cmd, L"/sensors "); if (!p) return -1; wchar_t* e; DWORD app = wcstoul(p + 9, &e, 10); LONG run = wcstol(e, &e, 10); HWND w = (HWND)(ULONG_PTR)wcstoull(e, &e, 10); UINT m = wcstoul(e, &e, 10);
    HANDLE h = OpenProcess(SYNCHRONIZE, 0, app); if (!h || !share(app, false)) return 1; worker(h, w, m, run); return 0;
}

// ---- the side of gaming mode ----
static HWND nWnd; static UINT nMsg; static HANDLE hProc;
HANDLE sensors::helper() { return hProc; }
static void letGo() { InterlockedIncrement(&S->run); SetEvent(go); }
bool sensors::need(bool now) {
    static ULONGLONG last = 0, again = 0; ULONGLONG t = GetTickCount64(); if (!S) return false; if (now) last = t;
    if (hProc && WaitForSingleObject(hProc, 0) == WAIT_OBJECT_0) { CloseHandle(hProc); hProc = 0; return true; }                                   // it stopped by itself: the next call starts another
    if (hProc && t - last > 10000) { letGo(); CloseHandle(hProc); hProc = 0; return true; }
    if (!now || hProc || t < again) return false; again = t + 3000;
    wchar_t me[1024]; GetModuleFileNameW(0, me, 1024); std::wstring c = fmt(L"\"%s\" --game /sensors %lu %ld %llu %u", me, GetCurrentProcessId(), InterlockedIncrement(&S->run), (unsigned long long)(ULONG_PTR)nWnd, nMsg);
    STARTUPINFOW si = { sizeof si }; si.dwFlags = STARTF_FORCEOFFFEEDBACK; PROCESS_INFORMATION pi; if (CreateProcessW(0, &c[0], 0, 0, 0, 0, 0, 0, &si, &pi)) { CloseHandle(pi.hThread); hProc = pi.hProcess; } return false;
}
void sensors::start(HWND w, UINT m, int p) { nWnd = w; nMsg = m; if (share(GetCurrentProcessId(), true)) { S->gap = p; need(true); } }
void sensors::stop() { if (!hProc) return; letGo(); WaitForSingleObject(hProc, 4000); CloseHandle(hProc); hProc = 0; }
void sensors::period(int ms) { if (S) { S->gap = ms; SetEvent(go); } }
void sensors::get(Sensors& o) { if (!hProc) { o = Sensors(); return; } for (int i = 0; i < 100; i++) { LONG a = S->seq; MemoryBarrier(); if (a & 1) { Sleep(0); continue; } Sensors x = S->s; MemoryBarrier(); if (S->seq == a) { if (a) o = x; return; } } }
void sensors::watchPid(DWORD p) { if (S) InterlockedExchange(&S->watch, (LONG)p); }

// ---- what holds FPS back: NVIDIA's global limits (read only, through NVIDIA's own NVAPI) and the screen's refresh rate ----
void sensors::readCaps(Caps& c) {
    c = Caps(); DEVMODEW now = {}, m = {}; now.dmSize = m.dmSize = sizeof m; EnumDisplaySettingsW(0, ENUM_CURRENT_SETTINGS, &now);
    for (int i = 0; EnumDisplaySettingsW(0, i, &m); i++) if (m.dmPelsWidth == now.dmPelsWidth && m.dmPelsHeight == now.dmPelsHeight && (int)m.dmDisplayFrequency > c.hzMax) c.hzMax = m.dmDisplayFrequency;
    unsigned v; if (nv::get(0x10835002, v)) { c.nvMaxFps = v & 0x3FF; if (c.nvMaxFps >= 500) c.nvMaxFps = 0; }     // NVIDIA's slider ends at 1000: that holds nothing back
     if (nv::get(0x00A879CF, v)) c.vsyncForced = v == 0x47814940;
}
// ---- PC specs ----
void sensors::readSpecs(Specs& S) {
    auto add = [&](const wchar_t* k, std::wstring v) { S.rows.push_back({ k, v.empty() ? L"not available" : v }); }; S.rows.clear();
    const wchar_t* BIOS = L"HARDWARE\\DESCRIPTION\\System\\BIOS"; const wchar_t* NT = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    add(L"PC", regSz(BIOS, L"SystemProductName"));
    add(L"Processor", regSz(CPUKEY, L"ProcessorNameString"));
    DWORD len = 0; GetLogicalProcessorInformationEx(RelationAll, 0, &len); std::vector<BYTE> b(len); int cores = 0, thr = 0; DWORD l3 = 0;
    if (GetLogicalProcessorInformationEx(RelationAll, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)b.data(), &len))
        for (DWORD o = 0; o < len;) { auto p = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)(b.data() + o); if (p->Relationship == RelationProcessorCore) { cores++; thr += (int)__popcnt64(p->Processor.GroupMask[0].Mask); } if (p->Relationship == RelationCache && p->Cache.Level == 3) l3 += p->Cache.CacheSize; o += p->Size; }
    add(L"Cores", fmt(L"%d cores, %d threads, %.1f GHz base, %lu MB L3 cache", cores, thr, regDw(CPUKEY, L"~MHz") / 1000.0, l3 / 1048576));
    IDXGIFactory1* f = 0; if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) { IDXGIAdapter1* a = 0; int k = 0; std::vector<std::wstring> seen;
        for (UINT i = 0; f->EnumAdapters1(i, &a) == S_OK; i++) { DXGI_ADAPTER_DESC1 d; a->GetDesc1(&d); a->Release(); if (d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue; bool dup = false; for (auto& x : seen) dup |= x == d.Description; if (dup) continue; seen.push_back(d.Description);
            add(k++ ? L"Other graphics" : L"Graphics", fmt(d.VendorId == 0x10DE ? L"%s, %.0f GB %s" : L"%s, %.1f GB %s", d.Description, d.DedicatedVideoMemory / 1073741824.0, d.VendorId == 0x10DE ? L"VRAM" : L"set aside from RAM")); } f->Release(); }
    // RAM sticks from the firmware table
    DWORD n = GetSystemFirmwareTable('RSMB', 0, 0, 0); std::wstring sticks; if (n > 8) { std::vector<BYTE> t(n); GetSystemFirmwareTable('RSMB', 0, t.data(), n); const BYTE* p = t.data() + 8, * e = t.data() + n; int cnt = 0; unsigned spd = 0, type = 0; double gb = 0;
        while (p + 4 < e && p[1] >= 4) { if (p[0] == 17 && p[1] >= 0x17) { unsigned sz = *(WORD*)(p + 0x0C); double g1 = sz == 0x7FFF && p[1] >= 0x20 ? (*(DWORD*)(p + 0x1C) & 0x7FFFFFFF) / 1024.0 : (sz & 0x8000) ? (sz & 0x7FFF) / 1048576.0 : sz / 1024.0; if (sz && sz != 0xFFFF) { cnt++; gb += g1; type = p[0x12]; spd = p[1] >= 0x22 ? *(WORD*)(p + 0x20) : *(WORD*)(p + 0x15); } }
            const BYTE* q = p + p[1]; while (q + 1 < e && (q[0] || q[1])) q++; p = q + 2; }
        if (cnt) sticks = fmt(L"%.0f GB %s, %d stick%s, %u MT/s", gb, type == 0x22 ? L"DDR5" : type == 0x1A ? L"DDR4" : type == 0x23 ? L"LPDDR5" : L"", cnt, cnt > 1 ? L"s" : L"", spd); }
    add(L"Memory", sticks);
    MEMORYSTATUSEX ms = { sizeof ms }; GlobalMemoryStatusEx(&ms); add(L"Usable memory", fmt(L"%.1f GB (the rest is kept by the PC)", ms.ullTotalPhys / 1073741824.0));
    DEVMODEW dm = {}; dm.dmSize = sizeof dm; if (EnumDisplaySettingsW(0, ENUM_CURRENT_SETTINGS, &dm)) add(L"Main screen", fmt(L"%lu x %lu at %lu Hz", dm.dmPelsWidth, dm.dmPelsHeight, dm.dmDisplayFrequency));
    ULARGE_INTEGER fr, to; if (GetDiskFreeSpaceExW(L"C:\\", 0, &to, &fr)) add(L"Windows drive", fmt(L"%.0f GB free of %.0f GB", fr.QuadPart / 1073741824.0, to.QuadPart / 1073741824.0));
    add(L"Windows", fmt(L"Windows %s, version %s, build %s.%lu", _wtoi(regSz(NT, L"CurrentBuildNumber").c_str()) >= 22000 ? L"11" : L"10", regSz(NT, L"DisplayVersion").c_str(), regSz(NT, L"CurrentBuildNumber").c_str(), regDw(NT, L"UBR")));
    auto cut = [](std::wstring s, std::initializer_list<const wchar_t*> drop) { for (auto d : drop) { size_t k = s.find(d); if (k != s.npos) s.erase(k, wcslen(d)); } return s; };
    for (auto& r : S.rows) { if (r.first == L"Processor") { S.cpu = r.second.substr(0, r.second.find(L" w/")); S.cpu = cut(S.cpu, { L"AMD ", L"Intel(R) Core(TM) " }); } if (r.first == L"Graphics" && S.gpu.empty()) S.gpu = cut(r.second.substr(0, r.second.find(L",")), { L"NVIDIA GeForce ", L" Laptop GPU" }); }
    add(L"BIOS", regSz(BIOS, L"BIOSVersion") + L", " + regSz(BIOS, L"BIOSReleaseDate"));
}
}
