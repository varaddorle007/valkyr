// PC readings. Only runs while the phone is connected, and only as often as the phone asks.
#include "dh.h"
#include <winternl.h>
#include <d3dkmthk.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <cfgmgr32.h>
#include <setupapi.h>
#include <initguid.h>
#include <devguid.h>
#include <devpkey.h>
#pragma comment(lib,"pdh.lib")
#pragma comment(lib,"iphlpapi.lib")
#pragma comment(lib,"cfgmgr32.lib")
#pragma comment(lib,"setupapi.lib")
int stats::gpuTemp = -1, stats::cpuTemp = -1;
// ---- NVIDIA, through NVIDIA's own library ----
struct Util { unsigned gpu, mem; }; struct MemV2 { unsigned version; unsigned long long total, reserved, free, used; };
typedef void* Dev; static HMODULE nvml; static Dev dev;
#define NVF(name, ...) static int(*name)(__VA_ARGS__)
NVF(nvInit); NVF(nvShut); NVF(nvByIdx, unsigned, Dev*); NVF(nvUtil, Dev, Util*); NVF(nvClk, Dev, int, unsigned*); NVF(nvTemp, Dev, int, unsigned*); NVF(nvMem, Dev, MemV2*); NVF(nvPwr, Dev, unsigned*); NVF(nvName, Dev, char*, unsigned); NVF(nvMax, Dev, int, unsigned*);
template<class T> static void bind(T& f, const char* n) { f = (T)GetProcAddress(nvml, n); }
static void nvOpen() {
    if (dev) return; if (!nvml) { nvml = LoadLibraryExW(L"nvml.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!nvml) return;
        bind(nvInit, "nvmlInit_v2"); bind(nvShut, "nvmlShutdown"); bind(nvByIdx, "nvmlDeviceGetHandleByIndex_v2"); bind(nvUtil, "nvmlDeviceGetUtilizationRates"); bind(nvClk, "nvmlDeviceGetClockInfo"); bind(nvMax, "nvmlDeviceGetMaxClockInfo"); bind(nvTemp, "nvmlDeviceGetTemperature"); bind(nvMem, "nvmlDeviceGetMemoryInfo_v2"); bind(nvPwr, "nvmlDeviceGetPowerUsage"); bind(nvName, "nvmlDeviceGetName"); }
    if (!nvInit || nvInit()) return; if (!nvByIdx || nvByIdx(0, &dev)) { dev = 0; if (nvShut) nvShut(); }
}
static void nvClose() { if (dev) { dev = 0; if (nvShut) nvShut(); } }
// On battery the NVIDIA card switches itself off when nothing uses it. Asking it for readings would keep it on, so it is left alone then.
static DEVINST gpuNode; static bool gpuNodeOk;
static bool kmtTest() {
#ifdef DH_TEST
    return GetEnvironmentVariableW(L"DH_KMT", 0, 0) != 0;
#else
    return false;
#endif
}
static void findGpuNode() { HDEVINFO h = SetupDiGetClassDevsW(&GUID_DEVCLASS_DISPLAY, L"PCI", 0, DIGCF_PRESENT); if (h == INVALID_HANDLE_VALUE) return; SP_DEVINFO_DATA d = { sizeof d }; for (DWORD i = 0; SetupDiEnumDeviceInfo(h, i, &d); i++) { wchar_t id[256]; if (SetupDiGetDeviceInstanceIdW(h, &d, id, 256, 0) && wcsstr(id, L"VEN_10DE")) { gpuNode = d.DevInst; gpuNodeOk = true; break; } } SetupDiDestroyDeviceInfoList(h); }
static bool gpuOff() { if (!gpuNodeOk) return false; CM_POWER_DATA p = {}; ULONG n = sizeof p; DEVPROPTYPE t; return CM_Get_DevNode_PropertyW(gpuNode, &DEVPKEY_Device_PowerData, &t, (PBYTE)&p, &n, 0) == CR_SUCCESS && p.PD_MostRecentPowerState == PowerDeviceD3; }
static int idleGpu; static ULONGLONG retryAt;

// ---- any other graphics card, through Windows' own driver interface (what the Task Manager uses) ----
static struct { D3DKMT_HANDLE h; LUID id; UINT nodes, segs; ULONGLONG vram, when; std::vector<ULONGLONG> run; } kg; static S kmtName;
template<class T> static bool kmt(D3DKMT_HANDLE h, KMTQUERYADAPTERINFOTYPE t, T& d) { D3DKMT_QUERYADAPTERINFO q = {}; q.hAdapter = h; q.Type = t; q.pPrivateDriverData = &d; q.PrivateDriverDataSize = sizeof d; return D3DKMTQueryAdapterInfo(&q) >= 0; }
static void pickGpu(D3DKMT_HANDLE& h, LUID& id, ULONGLONG& vram) {          // the graphics card with the most memory of its own
    D3DKMT_ENUMADAPTERS2 e = {}; if (D3DKMTEnumAdapters2(&e) < 0 || !e.NumAdapters) return; std::vector<D3DKMT_ADAPTERINFO> v(e.NumAdapters); e.pAdapters = v.data(); if (D3DKMTEnumAdapters2(&e) < 0) return; ULONGLONG best = 0;
    for (ULONG i = 0; i < e.NumAdapters; i++) { D3DKMT_ADAPTERTYPE t = {}; D3DKMT_SEGMENTSIZEINFO s = {}; bool ok = kmt(v[i].hAdapter, KMTQAITYPE_ADAPTERTYPE, t) && t.RenderSupported && !t.SoftwareDevice && kmt(v[i].hAdapter, KMTQAITYPE_GETSEGMENTSIZE, s); if (ok && (!h || s.DedicatedVideoMemorySize > best)) { if (h) { D3DKMT_CLOSEADAPTER c = { h }; D3DKMTCloseAdapter(&c); } best = s.DedicatedVideoMemorySize; h = v[i].hAdapter; id = v[i].AdapterLuid; vram = best; } else { D3DKMT_CLOSEADAPTER c = { v[i].hAdapter }; D3DKMTCloseAdapter(&c); } }
}
bool stats::mainGpu(LUID& id) { if (kg.h) { id = kg.id; return true; } D3DKMT_HANDLE h = 0; ULONGLONG m = 0; pickGpu(h, id, m); if (!h) return false; D3DKMT_CLOSEADAPTER c = { h }; D3DKMTCloseAdapter(&c); return true; }
static void kmtOpen() {
    pickGpu(kg.h, kg.id, kg.vram); if (!kg.h) return; D3DKMT_QUERYSTATISTICS q = {}; q.Type = D3DKMT_QUERYSTATISTICS_ADAPTER; q.AdapterLuid = kg.id; if (D3DKMTQueryStatistics(&q) >= 0) { kg.nodes = q.QueryResult.AdapterInformation.NodeCount; kg.segs = q.QueryResult.AdapterInformation.NbSegments; } if (kg.nodes > 64) kg.nodes = 64; if (kg.segs > 32) kg.segs = 32; kg.run.assign(kg.nodes, 0); D3DKMT_ADAPTERREGISTRYINFO r = {}; if (kmt(kg.h, KMTQAITYPE_ADAPTERREGISTRYINFO, r)) kmtName = utf8(r.AdapterString);
}
static void kmtRead(S& o); static void num(S& s, const char* k, double v, const char* f = "%.0f");
// ---- AMD chip temperature and power, through the installed AMD driver ----
struct AdlAdapter { int size, index; char udid[256]; int bus, devn, fn, vendor; char name[256], disp[256]; int present, exist; char p1[256], p2[256], pnp[256]; int os; };
struct AdlOne { int sup, val; }; struct AdlLog { int size; AdlOne s[256]; }; enum { ADL_ASIC_POWER = 23, ADL_TEMP_CPU = 32 };
static void* adlCtx; static int adlIdx = -1; static int(*adlQuery)(void*, int, AdlLog*); static void* __stdcall adlAlloc(int n) { return malloc(n); }
static void adlOpen() {
    HMODULE a = LoadLibraryExW(L"atiadlxx.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!a) return;
    auto cre = (int(*)(void* (__stdcall*)(int), int, void**))GetProcAddress(a, "ADL2_Main_Control_Create"); auto na = (int(*)(void*, int*))GetProcAddress(a, "ADL2_Adapter_NumberOfAdapters_Get"); auto ai = (int(*)(void*, AdlAdapter*, int))GetProcAddress(a, "ADL2_Adapter_AdapterInfo_Get");
    adlQuery = (int(*)(void*, int, AdlLog*))GetProcAddress(a, "ADL2_New_QueryPMLogData_Get"); if (!cre || !na || !ai || !adlQuery || cre(adlAlloc, 1, &adlCtx)) return;
    int n = 0; if (na(adlCtx, &n) || n < 1 || n > 64) return; std::vector<AdlAdapter> v(n); if (ai(adlCtx, v.data(), (int)(n * sizeof(AdlAdapter)))) return;
    for (auto& x : v) { AdlLog L = {}; if (adlQuery(adlCtx, x.index, &L) == 0 && L.s[ADL_TEMP_CPU].sup) { adlIdx = x.index; break; } }
}
// ---- everything else, from Windows ----
static ULONGLONG pIdle, pKern, pUser, pRx, pTx, pWhen; static double baseMHz; static PDH_HQUERY q; static PDH_HCOUNTER cPerf, cRd, cWr; static bool etwOn; static S gpuName, cpuName, pcName;
static ULONGLONG u64(FILETIME f) { return ((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime; }
static S regS(const wchar_t* k, const wchar_t* v) { wchar_t b[256] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_LOCAL_MACHINE, k, v, RRF_RT_REG_SZ, 0, b, &n); S s = utf8(b); while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }
static void cut(S& s, const char* d) { size_t k = s.find(d); if (k != S::npos) s.erase(k, strlen(d)); }
void stats::start() {
    findGpuNode(); adlOpen(); const wchar_t* C = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0"; DWORD d = 0, n = 4; RegGetValueW(HKEY_LOCAL_MACHINE, C, L"~MHz", RRF_RT_REG_DWORD, 0, &d, &n); baseMHz = d;
    cpuName = regS(C, L"ProcessorNameString"); size_t k = cpuName.find(" w/"); if (k != S::npos) cpuName.resize(k); for (auto x : { "AMD ", "Intel(R) Core(TM) ", "(R)", "(TM)", " Processor" }) cut(cpuName, x); while (!cpuName.empty() && cpuName.back() == ' ') cpuName.pop_back();
    wchar_t h[64]; n = 64; GetComputerNameExW(ComputerNamePhysicalDnsHostname, h, &n); pcName = utf8(h);
#ifdef DH_TEST
    if (getenv("DH_DEMO")) pcName = "MY-PC"; // neutral names for pictures
#endif
   
    if (!PdhOpenQueryW(0, 0, &q)) { PdhAddEnglishCounterW(q, L"\\Processor Information(_Total)\\% Processor Performance", 0, &cPerf); PdhAddEnglishCounterW(q, L"\\PhysicalDisk(_Total)\\Disk Read Bytes/sec", 0, &cRd); PdhAddEnglishCounterW(q, L"\\PhysicalDisk(_Total)\\Disk Write Bytes/sec", 0, &cWr); PdhCollectQueryData(q); }
    DISPLAY_DEVICEW dd = { sizeof dd }; for (DWORD i = 0; EnumDisplayDevicesW(0, i, &dd, 0); i++) if (gpuName.empty() || wcsstr(dd.DeviceString, L"NVIDIA")) if (!wcsstr(dd.DeviceString, L"Virtual")) gpuName = utf8(dd.DeviceString);
    if (!gpuNodeOk || kmtTest()) { kmtOpen(); if (!kmtName.empty()) gpuName = kmtName; }
    for (auto x : { "NVIDIA GeForce ", " Laptop GPU", "NVIDIA ", "(TM)" }) cut(gpuName, x);
    FILETIME a, b, c; GetSystemTimes(&a, &b, &c); pIdle = u64(a); pKern = u64(b); pUser = u64(c);
}
void stats::rest() { if (etwOn) etw::stop(); etwOn = false; }          // gaming mode measures now
void stats::stop() { if (etwOn) etw::stop(); etwOn = false; nvClose(); if (q) PdhCloseQuery(q); q = 0; }
S stats::hello() { MEMORYSTATUSEX m = { sizeof m }; GlobalMemoryStatusEx(&m); DEVMODEW dm = {}; dm.dmSize = sizeof dm; EnumDisplaySettingsW(0, ENUM_CURRENT_SETTINGS, &dm);
    return "\"pc\":" + jstr(pcName) + ",\"cpu\":" + jstr(cpuName) + ",\"gpu\":" + jstr(gpuName) + fmt(",\"ram\":%llu,\"hz\":%lu", m.ullTotalPhys >> 20, dm.dmDisplayFrequency); }
static void num(S& s, const char* k, double v, const char* f) { s += (s.back() == '{' ? "\"" : ",\"") + S(k) + "\":" + fmt(f, v); }
static void kmtRead(S& o) {
    ULONGLONG now = GetTickCount64(); double u = -1; for (UINT i = 0; i < kg.nodes; i++) { D3DKMT_QUERYSTATISTICS q = {}; q.Type = D3DKMT_QUERYSTATISTICS_NODE; q.AdapterLuid = kg.id; q.QueryNode.NodeId = i; if (D3DKMTQueryStatistics(&q) < 0) continue; ULONGLONG r = q.QueryResult.NodeInformation.GlobalInformation.RunningTime.QuadPart; if (kg.when && now > kg.when && r >= kg.run[i]) { double x = (r - kg.run[i]) / 100.0 / (now - kg.when); if (x > u) u = x; } kg.run[i] = r; } kg.when = now; if (u >= 0) num(o, "u", u > 100 ? 100 : u);     // the busiest part of the chip counts
    D3DKMT_ADAPTER_PERFDATA a = {}; if (kmt(kg.h, KMTQAITYPE_ADAPTERPERFDATA, a)) { if (a.Temperature > 0 && a.Temperature < 1300) { num(o, "t", a.Temperature / 10.0); stats::gpuTemp = a.Temperature / 10; } if (a.MemoryFrequency) num(o, "m", a.MemoryFrequency / 1e6); } D3DKMT_NODE_PERFDATA n = {}; if (kmt(kg.h, KMTQAITYPE_NODEPERFDATA, n) && n.Frequency) num(o, "f", n.Frequency / 1e6);
    if (kg.vram >= 512ull << 20) { ULONGLONG s = 0; for (UINT i = 0; i < kg.segs; i++) { D3DKMT_QUERYSTATISTICS q = {}; q.Type = D3DKMT_QUERYSTATISTICS_SEGMENT; q.AdapterLuid = kg.id; q.QuerySegment.SegmentId = i; if (D3DKMTQueryStatistics(&q) >= 0 && !q.QueryResult.SegmentInformation.Aperture) s += q.QueryResult.SegmentInformation.BytesResident; } num(o, "v", s / 1048576.0); num(o, "vt", kg.vram / 1048576.0); }
}
static BOOL CALLBACK kid(HWND w, LPARAM l) { auto v = (std::vector<DWORD>*)l; DWORD p; GetWindowThreadProcessId(w, &p); if (p != (*v)[0]) v->push_back(p); return TRUE; }

S stats::read(bool fps) {
    S o = "{\"t\":\"s\",\"c\":{"; FILETIME a, b, c; GetSystemTimes(&a, &b, &c); ULONGLONG id = u64(a) - pIdle, all = u64(b) - pKern + u64(c) - pUser; pIdle = u64(a); pKern = u64(b); pUser = u64(c);
    if (all) num(o, "u", 100.0 * (1 - (double)id / all)); double rd = -1, wr = -1;
    if (q) { PdhCollectQueryData(q); PDH_FMT_COUNTERVALUE v; if (!PdhGetFormattedCounterValue(cPerf, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, 0, &v)) num(o, "f", baseMHz * v.doubleValue / 100); if (!PdhGetFormattedCounterValue(cRd, PDH_FMT_DOUBLE, 0, &v)) rd = v.doubleValue; if (!PdhGetFormattedCounterValue(cWr, PDH_FMT_DOUBLE, 0, &v)) wr = v.doubleValue; }
    cpuTemp = -1; if (adlIdx >= 0) { static AdlLog L; ZeroMemory(&L, sizeof L); if (!adlQuery(adlCtx, adlIdx, &L)) { int t = L.s[ADL_TEMP_CPU].val, p = L.s[ADL_ASIC_POWER].val;
#ifdef DH_TEST
        if (getenv("DH_HOT")) t = atoi(getenv("DH_HOT"));      // for checking the warning without heating anything
#endif
         if (L.s[ADL_TEMP_CPU].sup && t > 0 && t < 125) { cpuTemp = t; num(o, "t", t); } if (L.s[ADL_ASIC_POWER].sup && p > 0 && p < 400) num(o, "p", p); } }
    o += "},\"g\":{"; SYSTEM_POWER_STATUS ps = {}; GetSystemPowerStatus(&ps); bool battery = ps.ACLineStatus == 0; ULONGLONG now = GetTickCount64(); gpuTemp = -1;
    if (battery && idleGpu > 20) { nvClose(); idleGpu = 0; retryAt = now + 25000; }
    if (!dev && (gpuNodeOk && !kmtTest()) && now >= retryAt) { if (battery && gpuOff()) retryAt = now + 3000; else { nvOpen(); if (!dev) retryAt = now + 10000; } }
    if (kg.h) kmtRead(o); else if (dev) { Util u; unsigned x; if (nvUtil && !nvUtil(dev, &u) && u.gpu <= 100) { num(o, "u", u.gpu); idleGpu = u.gpu ? 0 : idleGpu + 1; } if (nvTemp && !nvTemp(dev, 0, &x) && x > 0 && x < 130) { num(o, "t", x); gpuTemp = x; }
        if (nvClk && !nvClk(dev, 0, &x)) num(o, "f", x); if (nvClk && !nvClk(dev, 2, &x)) num(o, "m", x); if (nvPwr && !nvPwr(dev, &x)) num(o, "p", x / 1000.0, "%.1f"); MemV2 m = {}; m.version = sizeof(MemV2) | (2u << 24); if (nvMem && !nvMem(dev, &m)) { num(o, "v", m.used / 1048576.0); num(o, "vt", m.total / 1048576.0); }
        if (nvMax && !nvMax(dev, 0, &x)) num(o, "fx", x); if (nvMax && !nvMax(dev, 2, &x)) num(o, "mx", x); }
    else if (gpuNodeOk && battery) num(o, "off", 1);
    MEMORYSTATUSEX ms = { sizeof ms }; GlobalMemoryStatusEx(&ms); o += "}"; num(o, "r", (ms.ullTotalPhys - ms.ullAvailPhys) / 1048576.0); num(o, "rt", ms.ullTotalPhys / 1048576.0);
    SOCKADDR_INET to = {}; to.Ipv4.sin_family = AF_INET; to.Ipv4.sin_addr.s_addr = 0x08080808; NET_IFINDEX ix = 0; if (!GetBestInterfaceEx((sockaddr*)&to, &ix)) { static MIB_IF_ROW2 r; ZeroMemory(&r, sizeof r); r.InterfaceIndex = ix; if (!GetIfEntry2(&r)) { if (pWhen && now > pWhen && r.InOctets >= pRx && r.OutOctets >= pTx) { double s = (now - pWhen) / 1000.0; num(o, "dn", (r.InOctets - pRx) / s); num(o, "up", (r.OutOctets - pTx) / s); } pRx = r.InOctets; pTx = r.OutOctets; pWhen = now; } }
    if (rd >= 0) num(o, "rd", rd); if (wr >= 0) num(o, "wr", wr); if (ps.BatteryLifePercent <= 100) { num(o, "b", ps.BatteryLifePercent); num(o, "ac", ps.ACLineStatus == 1); } num(o, "up_s", now / 1000.0);
    if (fps != etwOn) { if (fps) etwOn = etw::start() == 0; else { etw::stop(); etwOn = false; } }
    if (etwOn) { HWND w = GetForegroundWindow(); DWORD pid = 0; GetWindowThreadProcessId(w, &pid); 
#ifdef DH_TEST
        { Bytes tb; if (readFile(dataFile(L"test-fps-pid.txt"), tb)) { tb.push_back(0); pid = atoi((char*)tb.data()); } }        // test build: look at the test program instead of the one in front
#endif
        if (pid) { std::vector<DWORD> pids{ pid }; wchar_t cls[64] = L""; GetClassNameW(w, cls, 64); if (!wcscmp(cls, L"ApplicationFrameWindow")) EnumChildWindows(w, kid, (LPARAM)&pids);
        etw::flush(); etw::Snap sn; if (etw::snapshot(pids, sn) && sn.fps >= 1) { num(o, "fps", sn.fps); num(o, "ft", sn.ft, "%.1f"); if (sn.low1 > 0) num(o, "low", sn.low1); } } }
    return o + top::net() + "}";
}
