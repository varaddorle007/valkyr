// Real frame events from Windows (ETW). Nothing is estimated and nothing is injected into the game.
// Sources: DXGI Present (D3D10/11/12), D3D9 Present, and the graphics kernel's Present for Vulkan/OpenGL.
#define INITGUID
#include "app.h"
#include <evntrace.h>
#include <evntcons.h>
#include <algorithm>
namespace hr {

static const GUID P_DXGI = { 0xCA11C036,0x0102,0x4A2D,{0xA6,0xAD,0xF0,0x3C,0xFE,0xD5,0xD3,0xC9} };
static const GUID P_D3D9 = { 0x783ACA0A,0x790E,0x4D7F,{0x84,0x51,0xAA,0x85,0x05,0x11,0xC6,0xB9} };
static const GUID P_DXGK = { 0x802EC45A,0x1E99,0x4B83,{0x99,0x20,0x87,0xC9,0x82,0x77,0xBA,0x9D} };
static const wchar_t* SESSION = L"ValkyrGameFrames" TAG;

struct Stream { DWORD pid; uint64_t key; int api; std::vector<int64_t> t; uint32_t head = 0, n = 0; int64_t last = 0;
    void add(int64_t q) {
        if (n == t.size() && t.size() < 32768) {              // grow while the ring holds less than ~35 s
            std::vector<int64_t> b(t.empty() ? 256 : t.size() * 2);
            for (uint32_t i = 0; i < n; i++) b[i] = at(i);
            t.swap(b); head = n;
        }
        t[head] = q; head = (head + 1) % (uint32_t)t.size(); if (n < t.size()) n++; last = q;
    }
    int64_t at(uint32_t i) const { return t[(head + t.size() - n + i) % t.size()]; }   // 0 = oldest
};
static SRWLOCK lk = SRWLOCK_INIT;
static std::vector<Stream*> S;
static TRACEHANDLE hSess = 0, hTrace = INVALID_PROCESSTRACE_HANDLE;
static HANDLE hThread = 0;
static int64_t qpf = 10000000;
static int64_t now() { LARGE_INTEGER q; QueryPerformanceCounter(&q); return q.QuadPart; }

static void WINAPI onEvent(PEVENT_RECORD e) {
    const EVENT_HEADER& h = e->EventHeader; const BYTE* d = (const BYTE*)e->UserData; UINT len = e->UserDataLength;
    UINT ps = (h.Flags & EVENT_HEADER_FLAG_32_BIT_HEADER) ? 4 : 8;
    uint64_t key = 0; int api;
    if (h.ProviderId.Data1 == P_DXGK.Data1) {
        if (h.EventDescriptor.Id != 184 || len < 12) return;
        api = 3; memcpy(&key, d + 4, 8);                      // hContext(u32), hWindow(ptr)
    } else {
        if (len < ps + 4) return;
        memcpy(&key, d, ps); uint32_t flags; memcpy(&flags, d + ps, 4);
        if (h.ProviderId.Data1 == P_DXGI.Data1) {
            if (h.EventDescriptor.Id != 42 && h.EventDescriptor.Id != 55) return;
            if (flags & 1) return;                            // DXGI_PRESENT_TEST is not a frame
            api = 1;
        } else { if (h.EventDescriptor.Id != 1) return; api = 2; }
    }
    int64_t q = h.TimeStamp.QuadPart; DWORD pid = h.ProcessId;
    AcquireSRWLockExclusive(&lk);
    Stream* s = nullptr;
    for (auto x : S) if (x->pid == pid && x->key == key && x->api == api) { s = x; break; }
    if (!s) {
        for (size_t i = 0; i < S.size();) if (q - S[i]->last > 40 * qpf) { delete S[i]; S[i] = S.back(); S.pop_back(); } else i++;
        if (S.size() < 96) { s = new Stream{ pid, key, api }; S.push_back(s); }
    }
    if (s) s->add(q);
    ReleaseSRWLockExclusive(&lk);
}

struct Props { EVENT_TRACE_PROPERTIES p; wchar_t name[64]; };
static void initProps(Props& P) {
    ZeroMemory(&P, sizeof P); P.p.Wnode.BufferSize = sizeof P; P.p.Wnode.ClientContext = 1; P.p.Wnode.Flags = WNODE_FLAG_TRACED_GUID;
    P.p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE; P.p.FlushTimer = 1;
    P.p.BufferSize = 32; P.p.MinimumBuffers = 8; P.p.MaximumBuffers = 32; P.p.LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES);
}
static ULONG enable(const GUID& g, const USHORT* ids, int n, ULONGLONG kw) {
    BYTE buf[64] = {}; auto f = (EVENT_FILTER_EVENT_ID*)buf; f->FilterIn = TRUE; f->Count = (USHORT)n;
    for (int i = 0; i < n; i++) f->Events[i] = ids[i];
    EVENT_FILTER_DESCRIPTOR fd = { (ULONGLONG)f, (ULONG)(sizeof(EVENT_FILTER_EVENT_ID) + 2 * (n - 1)), EVENT_FILTER_TYPE_EVENT_ID };
    ENABLE_TRACE_PARAMETERS ep = { ENABLE_TRACE_PARAMETERS_VERSION_2 }; ep.EnableFilterDesc = &fd; ep.FilterDescCount = 1;
    return EnableTraceEx2(hSess, &g, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_INFORMATION, kw, 0, 0, &ep);
}
static DWORD WINAPI pump(void*) { ProcessTrace(&hTrace, 1, 0, 0); return 0; }

ULONG etw::start() {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); qpf = f.QuadPart;
    Props P; initProps(P); ControlTraceW(0, SESSION, &P.p, EVENT_TRACE_CONTROL_STOP);   // left over after a crash
    initProps(P); ULONG r = StartTraceW(&hSess, SESSION, &P.p); if (r) return r;
    const USHORT a[] = { 42,55 }, b[] = { 1 }, c[] = { 184 };
    r = enable(P_DXGI, a, 2, 0); enable(P_D3D9, b, 1, 0); enable(P_DXGK, c, 1, 0x8000000);
    if (r) { stop(); return r; }
    EVENT_TRACE_LOGFILEW L = {}; L.LoggerName = (LPWSTR)SESSION; L.EventRecordCallback = onEvent;
    L.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD | PROCESS_TRACE_MODE_RAW_TIMESTAMP;
    hTrace = OpenTraceW(&L); if (hTrace == INVALID_PROCESSTRACE_HANDLE) { r = GetLastError(); stop(); return r; }
    hThread = CreateThread(0, 128 * 1024, pump, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0);
    return 0;
}
void etw::flush() { if (hSess) { Props P; initProps(P); ControlTraceW(hSess, 0, &P.p, EVENT_TRACE_CONTROL_FLUSH); } }
void etw::stop() {
    if (hSess) { Props P; initProps(P); ControlTraceW(hSess, 0, &P.p, EVENT_TRACE_CONTROL_STOP); hSess = 0; }
    if (hTrace != INVALID_PROCESSTRACE_HANDLE) { CloseTrace(hTrace); hTrace = INVALID_PROCESSTRACE_HANDLE; }
    if (hThread) { WaitForSingleObject(hThread, 3000); CloseHandle(hThread); hThread = 0; }
}

static float rate(const Stream* s, int64_t win) {                      // frames per second over the last `win` ticks of the stream
    if (s->n < 2) return 0; uint32_t i = s->n - 1; int64_t e = s->at(i);
    while (i > 0 && e - s->at(i - 1) <= win) i--;
    uint32_t k = s->n - 1 - i; if (!k) { i = s->n - 2; k = 1; }
    int64_t d = e - s->at(i); return d > 0 ? (float)((double)k * qpf / d) : 0;
}
// The kernel sees D3D frames too, so it is only used when the app has no D3D frames of its own.
static const Stream* best(const std::vector<DWORD>& pids, int64_t t) {
    const Stream* b = nullptr; float bf = 0; bool rt = false;
    for (int pass = 0; pass < 2 && !b; pass++) for (auto s : S) {
        if ((s->api == 3) != (pass == 1) || t - s->last > 2 * qpf) continue;
        if (std::find(pids.begin(), pids.end(), s->pid) == pids.end()) continue;
        float f = rate(s, qpf); if (!b || f > bf) { b = s; bf = f; }
    }
    (void)rt; return b;
}
bool etw::snapshot(const std::vector<DWORD>& pids, FrameSnap& o) {
    static std::vector<float> all; all.clear(); o = FrameSnap();
    AcquireSRWLockShared(&lk);
    const Stream* s = best(pids, now());
    if (s && s->n >= 2) {
        o.live = true; o.fps = rate(s, qpf); o.ft = o.fps > 0 ? 1000.f / o.fps : NA;
        o.api = s->api == 1 ? L"Direct3D" : s->api == 2 ? L"Direct3D 9" : L"Vulkan / OpenGL";
        int64_t e = s->last; uint32_t i = s->n - 1;
        while (i > 0 && e - s->at(i - 1) <= 30 * qpf) i--;
        for (uint32_t k = i + 1; k < s->n; k++) {
            float ms = (float)((s->at(k) - s->at(k - 1)) * 1000.0 / qpf); all.push_back(ms);
            if (e - s->at(k) <= 5 * qpf) o.recent.push_back(ms);
        }
    }
    ReleaseSRWLockShared(&lk);
    if (all.size() >= 100) {                                           // 1% low = the 99th percentile frame time over 30 s, as FPS
        size_t k = (size_t)(all.size() * 0.99); std::nth_element(all.begin(), all.begin() + k, all.end()); o.low1 = 1000.f / all[k];
    }
    return o.live;
}
float etw::fpsOf(const std::vector<DWORD>& pids) {
    AcquireSRWLockShared(&lk); const Stream* s = best(pids, now()); float f = s ? rate(s, qpf) : 0; ReleaseSRWLockShared(&lk); return f;
}
void etw::active(std::vector<ActiveApp>& out) {
    out.clear(); std::vector<DWORD> p; int64_t t = now();
    AcquireSRWLockShared(&lk);
    for (auto s : S) if (t - s->last < 2 * qpf && std::find(p.begin(), p.end(), s->pid) == p.end()) p.push_back(s->pid);
    for (DWORD x : p) { std::vector<DWORD> one{ x }; const Stream* s = best(one, t); if (s) out.push_back({ x, rate(s, qpf) }); }
    ReleaseSRWLockShared(&lk);
    std::sort(out.begin(), out.end(), [](const ActiveApp& a, const ActiveApp& b) { return a.fps > b.fps; });
}
int64_t etw::range(const std::vector<DWORD>& pids, int64_t from, std::vector<float>& ms) {
    ms.clear(); int64_t last = 0; AcquireSRWLockShared(&lk); const Stream* s = best(pids, now());
    if (s) for (uint32_t k = 1; k < s->n; k++) if (s->at(k - 1) >= from) { ms.push_back((float)((s->at(k) - s->at(k - 1)) * 1000.0 / qpf)); last = s->at(k); }
    ReleaseSRWLockShared(&lk); return last;
}
}
