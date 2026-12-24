// Graphics card overclock through NVIDIA's own NVML library: core and memory clock offsets only, never voltage, never past fixed limits.
// NVIDIA lets only an administrator change clocks, so a small helper (this same .exe with --game /oc) does it after Windows has asked you.
// The helper watches gaming mode and puts the old clocks back when it closes or crashes. A restart of the PC also clears them.
// The finder (/octest) is a third process: if the driver gives up during a test, the main window is not hurt.
#include "app.h"
#include <shellapi.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <algorithm>
namespace hr {
struct OcShare {
    DWORD app, helper; int core, mem; volatile LONG seq, ack; int err, nowCore, nowMem; volatile LONG quit;                    // app <-> helper
    volatile LONG stage, beat, stop; int goodCore, goodMem, left, n, maxCore, maxMem, fake; float gainCore, gainMem; oc::Step step[oc::STEPS];   // finder -> app
};
static OcShare* S; static HANDLE go;
static const wchar_t* MAPN = L"Local\\ValkyrOC" TAG, * GON = L"Local\\ValkyrOCgo" TAG;
static int lim(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// ---- NVML ----
struct Off { unsigned version; int type, pstate, mhz, lo, hi; };
static void* dev; static int(*gOff)(void*, Off*), (*sOff)(void*, Off*), (*gClk)(void*, int, unsigned*);
static bool nvml() {
    static int st = -1; if (st >= 0) return st == 1; st = 0; HMODULE h = LoadLibraryExW(L"nvml.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!h) return false;
    auto in = (int(*)())GetProcAddress(h, "nvmlInit_v2"); auto by = (int(*)(unsigned, void**))GetProcAddress(h, "nvmlDeviceGetHandleByIndex_v2"); gClk = (decltype(gClk))GetProcAddress(h, "nvmlDeviceGetClockInfo");
    gOff = (decltype(gOff))GetProcAddress(h, "nvmlDeviceGetClockOffsets"); sOff = (decltype(sOff))GetProcAddress(h, "nvmlDeviceSetClockOffsets"); if (!in || !by || !gOff || !sOff || !gClk || in() || by(0, &dev)) return false; st = 1; return true;
}
// memory is counted the way Afterburner does it: NVML's number is the transfer rate, twice the clock
static bool getOff(bool mem, int& v) { Off o = { sizeof(Off) | 1u << 24, mem ? 2 : 0, 0 }; if (!nvml() || gOff(dev, &o) || o.lo >= o.hi) return false; v = mem ? o.mhz / 2 : o.mhz; return true; }
static int setOff(bool mem, int v) { Off o = { sizeof(Off) | 1u << 24, mem ? 2 : 0, 0, mem ? v * 2 : v }; return nvml() ? sOff(dev, &o) : 9; }
static bool openShare() { if (S) return true; HANDLE m = OpenFileMappingW(FILE_MAP_ALL_ACCESS, 0, MAPN); S = m ? (OcShare*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(OcShare)) : nullptr; go = OpenEventW(EVENT_MODIFY_STATE | SYNCHRONIZE, 0, GON); return S && go; }
static std::wstring me() { wchar_t p[1024]; GetModuleFileNameW(0, p, 1024); return p; }
static std::wstring pathOf(HANDLE h) { wchar_t p[1024]; DWORD n = 1024; return QueryFullProcessImageNameW(h, 0, p, &n) ? p : L""; }

// ---------------------------------------------------------------- the helper ----
static int helperMain(DWORD pid) {
    HANDLE par = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!par || _wcsicmp(pathOf(par).c_str(), me().c_str()) || !openShare() || S->app != pid) return 1;
    int o[2] = {}, set[2] = {}; if (!getOff(false, o[0]) || !getOff(true, o[1])) return 2; set[0] = o[0]; set[1] = o[1]; S->nowCore = o[0]; S->nowMem = o[1]; S->helper = GetCurrentProcessId(); HANDLE h[] = { par, go };
    for (;;) {
        DWORD w = WaitForMultipleObjects(2, h, FALSE, 3000); if (w == WAIT_OBJECT_0 || S->quit) break; LONG q = S->seq;
        if (q != S->ack) { int c[2] = { lim(S->core, oc::CORE_LO, oc::CORE_HI), lim(S->mem, oc::MEM_LO, oc::MEM_HI) }, e = 0; for (int i = 0; i < 2 && !e; i++) { e = setOff(i == 1, c[i]); if (!e) set[i] = c[i]; } S->err = e; }
        getOff(false, S->nowCore); getOff(true, S->nowMem); S->ack = q;
    }
    for (int i = 0; i < 2; i++) { int now; if (getOff(i == 1, now) && now == set[i] && now != o[i]) setOff(i == 1, o[i]); } S->helper = 0; return 0;      // only undo what is still ours
}

// ---------------------------------------------------------------- the finder's load: real maths on the card, every answer compared ----
static const char* HLSL = R"(
RWStructuredBuffer<uint> o : register(u0); RWByteAddressBuffer a : register(u1); RWByteAddressBuffer b : register(u2);
cbuffer c : register(b0) { uint loops, seed, pad0, pad1; };
[numthreads(64,1,1)] void math(uint3 id : SV_DispatchThreadID) {
  uint x = id.x * 1664525u + 1013904223u; float4 p = float4(x & 1023, (x >> 10) & 1023, (x >> 20) & 1023, 7) / 1024 + .5, q = p.wzyx;
  for (uint i = 0; i < loops; i++) { p = mad(p, q, .37f); q = mad(q, p, -.21f); p = frac(p) + .5f; q = frac(q) + .5f; x = (x * 1103515245u + 12345u) ^ asuint(p.x); }
  o[id.x] = x ^ asuint(p.y) ^ asuint(q.z) ^ asuint(q.w); }
uint4 mix4(uint i) { uint4 v = uint4(i, i + 1, i + 2, i + 3) * 2654435761u + seed; v ^= v >> 15; v *= 2246822519u; v ^= v >> 13; return v; }
[numthreads(256,1,1)] void put(uint3 id : SV_DispatchThreadID) { a.Store4(id.x * 16, mix4(id.x * 4)); }
[numthreads(256,1,1)] void ab(uint3 id : SV_DispatchThreadID) { b.Store4(id.x * 16, a.Load4(id.x * 16) ^ 0xA5A5A5A5u); }
[numthreads(256,1,1)] void ba(uint3 id : SV_DispatchThreadID) { a.Store4(id.x * 16, b.Load4(id.x * 16) ^ 0xA5A5A5A5u); }
[numthreads(256,1,1)] void chk(uint3 id : SV_DispatchThreadID) { if (any(a.Load4(id.x * 16) != mix4(id.x * 4))) InterlockedAdd(o[0], 1); }
)";
static double secs() { static LARGE_INTEGER f; LARGE_INTEGER t; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart / f.QuadPart; }
struct Load {
    static const UINT N = 65536, MB = 192;
    ID3D11Device* d = 0; ID3D11DeviceContext* c = 0; ID3D11ComputeShader* cs[5] = {}; ID3D11Buffer* out = 0, * rd = 0, * va = 0, * vb = 0, * cb = 0; ID3D11UnorderedAccessView* u[3] = {}; UINT loops = 64; std::vector<UINT> ref; float mhz = 0;
    void consts(UINT l, UINT s) { UINT v[4] = { l, s }; c->UpdateSubresource(cb, 0, 0, v, 0, 0); }
    bool open() {
        auto mk = (PFN_D3D11_CREATE_DEVICE)GetProcAddress(LoadLibraryExW(L"d3d11.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "D3D11CreateDevice"); auto comp = (pD3DCompile)GetProcAddress(LoadLibraryExW(L"d3dcompiler_47.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "D3DCompile"); if (!mk || !comp) return false;
        IDXGIFactory1* f = 0; IDXGIAdapter1* ad = 0; if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) return false;
        for (UINT i = 0; f->EnumAdapters1(i, &ad) == S_OK; i++) { DXGI_ADAPTER_DESC1 x; ad->GetDesc1(&x); if (x.VendorId == 0x10DE) break; ad->Release(); ad = 0; } f->Release(); if (!ad) return false;
        D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0; HRESULT r = mk(ad, D3D_DRIVER_TYPE_UNKNOWN, 0, 0, &fl, 1, D3D11_SDK_VERSION, &d, 0, &c); ad->Release(); if (FAILED(r)) return false;
        const char* nm[] = { "math","put","ab","ba","chk" };
        for (int i = 0; i < 5; i++) { ID3DBlob* s = 0, * e = 0; r = comp(HLSL, strlen(HLSL), 0, 0, 0, nm[i], "cs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &s, &e); if (e) { OutputDebugStringA((char*)e->GetBufferPointer()); e->Release(); } if (FAILED(r)) return false; r = d->CreateComputeShader(s->GetBufferPointer(), s->GetBufferSize(), 0, &cs[i]); s->Release(); if (FAILED(r)) return false; }
        D3D11_BUFFER_DESC b = { N * 4, D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0, D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, 4 }; if (FAILED(d->CreateBuffer(&b, 0, &out))) return false;
        b = { N * 4, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0 }; if (FAILED(d->CreateBuffer(&b, 0, &rd))) return false;
        b = { MB << 20, D3D11_USAGE_DEFAULT, D3D11_BIND_UNORDERED_ACCESS, 0, D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS, 0 }; if (FAILED(d->CreateBuffer(&b, 0, &va)) || FAILED(d->CreateBuffer(&b, 0, &vb))) return false;
        b = { 16, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0 }; if (FAILED(d->CreateBuffer(&b, 0, &cb)) || FAILED(d->CreateUnorderedAccessView(out, 0, &u[0]))) return false;
        D3D11_UNORDERED_ACCESS_VIEW_DESC v = {}; v.Format = DXGI_FORMAT_R32_TYPELESS; v.ViewDimension = D3D11_UAV_DIMENSION_BUFFER; v.Buffer.NumElements = MB << 18; v.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;
        if (FAILED(d->CreateUnorderedAccessView(va, &v, &u[1])) || FAILED(d->CreateUnorderedAccessView(vb, &v, &u[2]))) return false; c->CSSetUnorderedAccessViews(0, 3, u, 0); c->CSSetConstantBuffers(0, 1, &cb); return true;
    }
    void close() { for (auto& x : cs) if (x) x->Release(), x = 0; for (auto& x : u) if (x) x->Release(), x = 0; for (ID3D11Buffer** x : { &out,&rd,&va,&vb,&cb }) if (*x) (*x)->Release(), *x = 0; if (c) c->Release(); if (d) d->Release(); c = 0; d = 0; }
    bool read(std::vector<UINT>& v, UINT n) { D3D11_BOX b = { 0,0,0,n * 4,1,1 }; c->CopySubresourceRegion(rd, 0, 0, 0, 0, out, 0, &b); D3D11_MAPPED_SUBRESOURCE m; if (FAILED(c->Map(rd, 0, D3D11_MAP_READ, 0, &m))) return false; v.assign((UINT*)m.pData, (UINT*)m.pData + n); c->Unmap(rd, 0); return d->GetDeviceRemovedReason() == S_OK; }
    void clock() { unsigned x; if (nvml() && !gClk(dev, 0, &x)) mhz = std::max(mhz, (float)x); InterlockedIncrement(&S->beat); }
    bool one(int k, std::vector<UINT>& v) { consts(loops, 0); c->CSSetShader(cs[0], 0, 0); for (int i = 0; i < k; i++) c->Dispatch(N / 64, 1, 1); return read(v, N); }
    bool tune() { std::vector<UINT> v; for (int i = 0; i < 12; i++) { double t = secs(); if (!one(1, v)) return false; t = secs() - t; if (t > .007) break; loops = (UINT)std::min(60000., loops * std::min(4., .009 / std::max(t, .0005))); } return one(1, ref) && one(1, v) && v == ref; }
    // returns false on a wrong answer or when the driver gave up. score = finished pieces of work in one second
    bool maths(double heavy, double light, float& score) {
        std::vector<UINT> v; double t0 = secs(), t = t0 + .6; int n = 0; mhz = 0; while (secs() < t) if (!one(3, v) || v != ref) return false;
        t0 = secs(); while (secs() - t0 < heavy && !S->stop) { if (!one(3, v) || v != ref) return false; n += 3; if (n % 30 == 0) clock(); } score = (float)(n / (secs() - t0));
        t0 = secs(); while (secs() - t0 < light && !S->stop) { if (!one(1, v) || v != ref) return false; Sleep(12); clock(); } return true;      // short bursts: the card then jumps to its highest clocks, where a bad overclock fails first
    }
    bool memory(double sec, float& score) {                       // copies random data through the card's memory and checks all of it. score = GB in one second
        std::vector<UINT> v; UINT z[4] = {}, seed = 1; double t0 = secs(), busy = 0; long long n = 0; mhz = 0;
        while (secs() - t0 < sec && !S->stop) {
            consts(0, seed++); c->ClearUnorderedAccessViewUint(u[0], z); auto run = [&](int k) { c->CSSetShader(cs[k], 0, 0); c->Dispatch((MB << 20) / 16 / 256, 1, 1); }; run(1); if (!read(v, 1)) return false;
            double a = secs(); for (int i = 0; i < 10; i++) { run(2); run(3); } if (!read(v, 1)) return false; busy += secs() - a; n += 20; run(4); if (!read(v, 1) || v[0]) return false; clock();
        }
        score = busy > 0 ? (float)(n * MB * 2 / 1024. / busy) : 0; return true;
    }
};
static bool put(int c, int m) { S->core = c; S->mem = m; LONG q = InterlockedIncrement(&S->seq); SetEvent(go); for (int i = 0; i < 300 && S->ack != q; i++) Sleep(10); Sleep(250); return S->ack == q && !S->err && S->nowCore == c && S->nowMem == m; }
static int finderMain(DWORD pid) {
    HANDLE par = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!par || _wcsicmp(pathOf(par).c_str(), me().c_str()) || !openShare() || S->app != pid) return 1;
    auto gone = [&] { return S->stop || WaitForSingleObject(par, 0) != WAIT_TIMEOUT; }; auto cant = [&](int code) { put(0, 0); S->stage = gone() ? oc::F_STOPPED : oc::F_CANT; return code; };
    static Load L; float s = 0, best = 0; S->stage = oc::F_BASE; if (!put(0, 0) || !L.open() || !L.tune()) return cant(2);
    auto note = [&](int mem, int off, bool good, float score) { if (S->n < oc::STEPS) { S->step[S->n] = { mem, off, good, score, L.mhz }; S->n++; } };
    auto again = [&](int c, int m) { L.close(); put(c, m); for (int i = 0; i < 5; i++) { Sleep(1500); InterlockedIncrement(&S->beat); if (L.open()) return true; L.close(); } return false; };
    auto bad = [&](int c, int m) { return S->fake > 0 && c + m >= S->fake; };      // only used to test this program's own reaction to a failed step
    int C = 0, M = 0, nc = S->maxCore / oc::CORE_STEP, nm = S->maxMem / oc::MEM_STEP; S->left = 19 + nc * 8 + nm * 6 + 60;
    if (!L.maths(9, 3, best) || !L.maths(5, 1, best)) return cant(3); note(0, 0, true, best); S->left -= 19; S->stage = oc::F_CORE;
    for (int i = 1; i <= nc && !gone(); i++) {
        int c = i * oc::CORE_STEP; bool r = put(c, 0) && L.maths(4.5, 2, s) && !bad(c, 0); if (gone()) break; S->left -= 8; if (r && s < best * .975f) { note(0, c, false, s); break; }      // still right but slower: the card is protecting itself
        note(0, c, r, r ? s : 0); if (!r) { if (!again(0, 0)) return cant(4); break; } C = c; S->goodCore = c; best = std::max(best, s);
    }
    C = std::max(0, C - oc::CORE_STEP); S->goodCore = C; S->left = nm * 6 + 60; S->stage = oc::F_MEM; if (!put(C, 0) || !L.memory(1, s) || !L.memory(4, best)) return cant(5); note(1, 0, true, best);
    for (int i = 1; i <= nm && !gone(); i++) {                    // the card repeats broken transfers by itself, so memory that is too fast shows up as getting slower
        int m = i * oc::MEM_STEP; bool r = put(C, m) && L.memory(4.5, s) && !bad(C, m); if (gone()) break; S->left -= 6; if (r && s < best * .99f) { note(1, m, false, s); break; }
        note(1, m, r, r ? s : 0); if (!r) { if (!again(C, 0)) return cant(6); break; } M = m; S->goodMem = m; best = std::max(best, s);
    }
    M = std::max(0, M - 2 * oc::MEM_STEP); S->goodMem = M; S->stage = oc::F_CHECK; S->left = 60;
    for (int k = 0; k < 4 && !gone(); k++) {                      // long check of both together, then the same work at normal clocks to see the real gain
        float x, a1, a2, b1, m1, m0; bool r = put(C, M) && L.maths(9, 6, x) && L.memory(7, m1) && L.maths(5, 3, a1); if (gone()) break;
        if (r) { if (!put(0, 0) || !L.maths(5, 0, b1) || !L.memory(4, m0) || !put(C, M) || !L.maths(5, 0, a2) || gone()) return cant(7); S->gainCore = ((a1 + a2) / 2 / b1 - 1) * 100; S->gainMem = (m1 / m0 - 1) * 100; S->left = 0; L.close(); S->stage = oc::F_DONE; return 0; }
        C = std::max(0, C - oc::CORE_STEP); M = std::max(0, M - oc::MEM_STEP); S->goodCore = C; S->goodMem = M; if (!again(C, M)) break;
    }
    return cant(8);
}
int oc::child(const wchar_t* cmd) { const wchar_t* p = wcsstr(cmd, L"/octest "); if (p) return finderMain(wcstoul(p + 8, 0, 10)); p = wcsstr(cmd, L"/oc "); return p ? helperMain(wcstoul(p + 4, 0, 10)) : -1; }

// ---------------------------------------------------------------- the app's side ----
static HANDLE hHelper, hFind, hAsked; static volatile LONG asking = 0; static bool adminOnly = false, plainHelper = false, on = false, mode = false, wantFind = false, finding = false, can = false;
static std::wstring msg; static ULONGLONG beatAt = 0, sentAt = 0; static LONG beat = 0; static int curC = 0, curM = 0;
static bool elevated() { static int e = -1; if (e < 0) { HANDLE t; TOKEN_ELEVATION x = {}; DWORD n; e = 0; if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) { if (GetTokenInformation(t, TokenElevation, &x, sizeof x, &n)) e = x.TokenIsElevated != 0; CloseHandle(t); } } return e == 1; }
static bool run(HANDLE h) { return h && WaitForSingleObject(h, 0) == WAIT_TIMEOUT; }
static bool share() { if (S) return true; HANDLE m = CreateFileMappingW(INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, sizeof(OcShare), MAPN); S = m ? (OcShare*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(OcShare)) : nullptr; go = CreateEventW(0, 0, 0, GON); if (S) { ZeroMemory(S, sizeof(OcShare)); S->app = GetCurrentProcessId(); } return S && go; }
static HANDLE spawn(const wchar_t* arg) { std::wstring c = L"\"" + me() + L"\" --game " + arg + fmt(L" %lu", GetCurrentProcessId()); STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; if (!CreateProcessW(0, &c[0], 0, 0, 0, 0, 0, 0, &si, &pi)) return 0; CloseHandle(pi.hThread); return pi.hProcess; }
static DWORD WINAPI askThread(void* w) {                           // Windows' own administrator question. It waits for the answer, so it does not run on the window's thread
    CoInitializeEx(0, COINIT_APARTMENTTHREADED); std::wstring p = me(), a = fmt(L"--game /oc %lu", GetCurrentProcessId()); SHELLEXECUTEINFOW s = { sizeof s }; s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC; s.hwnd = (HWND)w; s.lpVerb = L"runas"; s.lpFile = p.c_str(); s.lpParameters = a.c_str(); s.nShow = SW_HIDE;
    bool r = ShellExecuteExW(&s) && s.hProcess; hAsked = r ? s.hProcess : 0; InterlockedExchange(&asking, r ? 2 : 3); CoUninitialize(); return 0;
}
static void send(int c, int m) { S->core = c; S->mem = m; InterlockedIncrement(&S->seq); SetEvent(go); sentAt = GetTickCount64(); }
static void now() { if (on) send(g.c.ocCore, g.c.ocMem); else send(0, 0); }
static void ensure() {                                             // makes sure a helper is there. Tried without administrator rights first
    if (run(hHelper) || asking || !share()) return; if (hHelper) { CloseHandle(hHelper); hHelper = 0; } S->quit = 0; S->err = 0; S->ack = S->seq;
    if (adminOnly && !elevated()) { msg = L"Windows is asking for your OK."; asking = 1; HANDLE t = CreateThread(0, 0, askThread, ui::hwnd(), 0, 0); if (t) CloseHandle(t); else asking = 3; } else { plainHelper = !elevated(); hHelper = spawn(L"/oc"); }
}
void oc::apply() { if (finding || wantFind || !can) return; on = true; mode = false; msg.clear(); ensure(); if (run(hHelper)) now(); }
void oc::reset() { if (finding || wantFind) { stopFind(); return; } bool was = on || curC || curM; on = false; mode = false; if (!was) return; msg = L"Back to normal clocks."; ensure(); if (run(hHelper)) now(); }
void oc::modeOn(bool byItself) {
    if (!g.c.ocAuto || on || finding || !(g.c.ocCore || g.c.ocMem)) return; read(); if (!g.s.ocState) can = getOff(false, curC) && getOff(true, curM); if (!can) return;      // the mode can start before the first readings are in
    if (byItself && !run(hHelper) && !elevated()) { msg = L"Gaming mode started by itself. Press APPLY to add your overclock."; return; } apply(); mode = on;      // a question from Windows must not jump in front of a game that just started
}
void oc::modeOff() { if (mode) reset(); }
void oc::find() { if (finding || wantFind || !can) return; on = false; mode = false; wantFind = true; msg.clear(); ensure(); if (run(hHelper)) now(); }
void oc::stopFind() { if (S) S->stop = 1; if (wantFind) { wantFind = false; msg = L"Stopped."; } }
static ULONGLONG hold = 0;                                         // the sensors are up to 2 seconds behind a change, so the clock helper's own answer counts until then
void oc::read() {                                                  // from the sensor helper: loading NVIDIA's library here would keep its 20 MB in this program for good
    if (GetTickCount64() < hold) return; if (g.s.ocState) { can = g.s.ocState > 0; if (can) { curC = g.s.ocCore; curM = g.s.ocMem; } }
}
static void findEnds(LONG st) {
    finding = false; if (st == oc::F_DONE) { g.c.ocCore = S->goodCore; g.c.ocMem = S->goodMem; on = g.c.ocCore || g.c.ocMem; mode = false; if (on) g.c.ocAuto = true; saveConfig(); now(); return; }      // you asked for an overclock and it passed: use it with gaming mode
    if (st == oc::F_STOPPED) msg = L"Stopped. The clocks are back to normal."; else if (st == oc::F_CANT) msg = L"The test could not finish. The clocks are back to normal.";
    else { g.c.ocCore = std::max(0, S->goodCore - 2 * oc::CORE_STEP); g.c.ocMem = std::max(0, S->goodMem - 2 * oc::MEM_STEP); saveConfig(); S->stage = oc::F_CANT; msg = L"The graphics driver gave up during a step. The clocks are back to normal. The sliders now show a careful guess below that step."; } on = false; now();
}
void oc::tick(bool look) {                                         // twice a second
    static int t = 0; t++; if (look ? t % 4 == 1 : on && t % 20 == 0) read(); if (!S) return;
    if (asking == 2) { hHelper = hAsked; hAsked = 0; plainHelper = false; asking = 0; msg.clear(); now(); }
    if (asking == 3) { asking = 0; on = mode = wantFind = false; msg = L"Windows did not get your OK, so the clocks were not touched."; }
    if (asking) return; bool acked = S->ack == S->seq;
    if (!finding && acked && S->err) {
        int e = S->err; S->err = 0; if (e == 4 && plainHelper) { adminOnly = true; S->quit = 1; SetEvent(go); WaitForSingleObject(hHelper, 1000); CloseHandle(hHelper); hHelper = 0; ensure(); }       // 4 = NVIDIA wants an administrator
        else { on = mode = wantFind = false; sentAt = 0; msg = fmt(L"NVIDIA's driver refused the change (NVML error %d).", e); } return;
    }
    if (hHelper && !run(hHelper)) { CloseHandle(hHelper); hHelper = 0; S->ack = S->seq; sentAt = 0; read(); if (on || wantFind || finding) { on = mode = wantFind = false; if (finding) S->stop = 1; msg = L"The part that changes the clocks stopped by itself."; } }
    else if (!finding && acked && sentAt) {
        sentAt = 0; curC = S->nowCore; curM = S->nowMem; hold = GetTickCount64() + 3000; if (on) msg = curC == g.c.ocCore && curM == g.c.ocMem ? L"" : L"The driver took different values than asked.";
        if (wantFind) { S->stage = F_BASE; S->n = 0; S->stop = 0; S->goodCore = S->goodMem = 0; S->maxCore = lim(iniInt(L"findcore", 240), CORE_STEP, CORE_HI); S->maxMem = lim(iniInt(L"findmem", 800), MEM_STEP, MEM_HI); S->fake = iniInt(L"findfake", 0); wantFind = false; hFind = spawn(L"/octest"); finding = hFind != 0; beat = S->beat; beatAt = GetTickCount64(); if (!finding) msg = L"The test could not start."; }
    }
    if (!finding) return; if (S->beat != beat) { beat = S->beat; beatAt = GetTickCount64(); } bool ended = !run(hFind), hung = GetTickCount64() - beatAt > 25000; if (!ended && !hung) return;
    if (!ended) TerminateProcess(hFind, 1); CloseHandle(hFind); hFind = 0; findEnds(S->stage);
}
void oc::done() { if (S) S->stop = 1; if (hFind) { WaitForSingleObject(hFind, 3000); if (run(hFind)) TerminateProcess(hFind, 1); } if (S && run(hHelper)) { S->quit = 1; SetEvent(go); WaitForSingleObject(hHelper, 3000); } }
oc::View oc::view() {
    View v; v.can = can; v.on = on; v.waiting = asking || wantFind || (S && !finding && S->ack != S->seq); v.finding = finding; v.core = curC; v.mem = curM; v.msg = msg;
    if (S) { v.stage = S->stage; v.left = S->left; v.n = S->n; v.step = S->step; v.gainCore = S->gainCore; v.gainMem = S->gainMem; if (finding) { v.core = S->nowCore; v.mem = S->nowMem; } } return v;
}
}
