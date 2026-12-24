// Which programs use the most of something, and how good the network is. Runs only while the phone shows it.
// Everything is read from Windows as a normal user: no driver, no admin rights, nothing injected.
#include "dh.h"
#include <winternl.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include <netioapi.h>
#include <wlanapi.h>
#include <evntrace.h>
#include <evntcons.h>
#include <algorithm>
#include <unordered_map>
#include <set>
#pragma comment(lib,"ntdll.lib")
static SRWLOCK lk = SRWLOCK_INIT; namespace { struct Lock { Lock() { AcquireSRWLockExclusive(&lk); } ~Lock() { ReleaseSRWLockExclusive(&lk); } }; }
static SRWLOCK ak = SRWLOCK_INIT; struct LockA { LockA() { AcquireSRWLockExclusive(&ak); } ~LockA() { ReleaseSRWLockExclusive(&ak); } };      // for `apps`
static ULONGLONG tick() { return GetTickCount64(); }

// ---- the programs: one entry for all processes of the same exe ----
struct App { W exe, name; S icon; std::set<DWORD> pids; };
static std::map<W, App> apps;                                                  // by exe path, small letters
namespace { struct Seen { LONGLONG born = 0, cpu = -1; ULONGLONG rd = 0, wr = 0; W key; bool now = false; }; } static std::unordered_map<DWORD, Seen> pids;
static S hash8(const W& s) { UINT h = 2166136261u; for (wchar_t c : s) { h ^= c; h *= 16777619u; } return fmt("x:%08x", h); }
static W low(W s) { for (auto& c : s) c = towlower(c); return s; }
static const W& keyOf(DWORD pid, LONGLONG born, const wchar_t* img, int len) {
    Seen& s = pids[pid]; s.now = true; if (s.born == born && !s.key.empty()) return s.key; s = Seen(); s.born = born; s.now = true; W exe;
    if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid)) { wchar_t b[1024]; DWORD k = 1024; if (QueryFullProcessImageNameW(p, 0, b, &k)) exe = b; CloseHandle(p); }
    W im(img, len), l = low(im); if (pid == 4) l = im = L"Windows"; bool path = !exe.empty() && pid != 4; if (l == L"svchost.exe") { path = false; im = L"Windows services"; } else if (l == L"msmpeng.exe") { path = false; im = L"Windows Defender"; } else if (l == L"memory compression") im = L"Windows memory compression"; else if (l == L"dwm.exe") { path = false; im = L"Windows desktop"; } else if (l == L"csrss.exe" || l == L"registry" || l == L"secure system" || l == L"system" || l == L"smss.exe" || l == L"wininit.exe" || l == L"services.exe" || l == L"lsass.exe" || l == L"lsaiso.exe" || l == L"winlogon.exe" || l == L"fontdrvhost.exe") { path = false; im = L"Windows"; } else if (l == L"vmmem" || l == L"vmmemwsl") im = L"WSL and virtual machines"; else if (!path && im.size() > 4 && l.compare(l.size() - 4, 4, L".exe") == 0) im.resize(im.size() - 4);
    s.key = path ? low(exe) : low(im); App& a = apps[s.key]; if (a.exe.empty() && a.name.empty()) { if (path) a.exe = exe; else a.name = im; } return s.key;
}

// ---- memory, processor and files: one question to Windows answers for all processes ----
struct Spi { ULONG next, threads; LARGE_INTEGER priv; ULONG hard, high; ULONGLONG cycles; LARGE_INTEGER born, user, kern; UNICODE_STRING name; LONG prio; HANDLE pid, parent; ULONG handles, session; ULONG_PTR key; SIZE_T pv, v; ULONG faults; SIZE_T pws, ws, qpp, qp, qpn, qn, pf, ppf, pp; LARGE_INTEGER rop, wop, oop, rb, wb, ob; };
struct Sum { double ram = 0, cpu = 0, rd = 0, wr = 0, gpu = 0, vram = 0, dn = 0, up = 0, rtt = 0, total = 0, fps = 0, low = 0; }; typedef std::map<W, Sum> Sums;
static Bytes buf; static ULONGLONG pAt;
static bool processes(Sums& o) {
    if (buf.empty()) buf.resize(1 << 20); ULONG n = 0; NTSTATUS r; while ((r = NtQuerySystemInformation((SYSTEM_INFORMATION_CLASS)5, buf.data(), (ULONG)buf.size(), &n)) == (NTSTATUS)0xC0000004L && buf.size() < 32u << 20) buf.resize(n + (256 << 10)); if (r < 0) return false;
    FILETIME ft; GetSystemTimePreciseAsFileTime(&ft); ULONGLONG t = ((ULONGLONG)ft.dwHighDateTime << 32) | ft.dwLowDateTime; double dt = pAt && t > pAt ? (double)(t - pAt) : 0; pAt = t; static DWORD cpus = GetActiveProcessorCount(ALL_PROCESSOR_GROUPS); LockA la; for (auto& p : pids) p.second.now = false; for (auto& a : apps) a.second.pids.clear();
    for (BYTE* p = buf.data();; ) { auto s = (Spi*)p; DWORD pid = (DWORD)(ULONG_PTR)s->pid; if (pid) { const W& k = keyOf(pid, s->born.QuadPart, s->name.Buffer ? s->name.Buffer : L"?", s->name.Buffer ? s->name.Length / 2 : 1); Seen& q = pids[pid]; Sum& u = o[k]; apps[k].pids.insert(pid); u.ram += s->priv.QuadPart / 1048576.0; LONGLONG c = s->user.QuadPart + s->kern.QuadPart;
            if (dt > 0 && q.cpu >= 0) { u.cpu += (std::max)(0.0, 100.0 * (c - q.cpu) / dt / cpus); u.rd += (s->rb.QuadPart - q.rd) * 1e7 / dt; u.wr += (s->wb.QuadPart - q.wr) * 1e7 / dt; } q.cpu = c; q.rd = s->rb.QuadPart; q.wr = s->wb.QuadPart; } if (!s->next) break; p += s->next; }
    for (auto i = pids.begin(); i != pids.end();) if (!i->second.now) i = pids.erase(i); else ++i; for (auto i = apps.begin(); i != apps.end();) if (i->second.pids.empty()) i = apps.erase(i); else ++i; return true;
}

// ---- graphics: the same counters the Task Manager shows, only for the graphics card on the STATS page ----
static PDH_HQUERY gq; static PDH_HCOUNTER gu, gm; static LUID gl; static bool glOk;
static void gpuOpen() { if (gq || PdhOpenQueryW(0, 0, &gq)) return; if (PdhAddEnglishCounterW(gq, L"\\GPU Engine(*)\\Utilization Percentage", 0, &gu)) gu = 0; if (PdhAddEnglishCounterW(gq, L"\\GPU Process Memory(*)\\Dedicated Usage", 0, &gm)) gm = 0; glOk = stats::mainGpu(gl); PdhCollectQueryData(gq); }
static void gpuClose() { if (gq) PdhCloseQuery(gq); gq = 0; gu = gm = 0; }
template<class F> static void items(PDH_HCOUNTER c, DWORD f, F fn) { if (!c) return; DWORD sz = 0, n = 0; if (PdhGetFormattedCounterArrayW(c, f, &sz, &n, 0) != (PDH_STATUS)PDH_MORE_DATA) return; static Bytes b; sz += 8192; b.resize(sz); auto it = (PDH_FMT_COUNTERVALUE_ITEM_W*)b.data(); if (PdhGetFormattedCounterArrayW(c, f, &sz, &n, it)) return;
    for (DWORD i = 0; i < n; i++) if (it[i].FmtValue.CStatus == PDH_CSTATUS_VALID_DATA || it[i].FmtValue.CStatus == PDH_CSTATUS_NEW_DATA) { DWORD pid = 0, hi = 0, lo = 0; if (swscanf_s(it[i].szName, L"pid_%lu_luid_0x%lx_0x%lx", &pid, &hi, &lo) != 3 || glOk && ((LONG)hi != gl.HighPart || lo != gl.LowPart)) continue; auto s = pids.find(pid); if (s != pids.end()) fn(s->second.key, it[i].szName, it[i].FmtValue); } }
static void graphics(Sums& o) { if (!gq) return; PdhCollectQueryData(gq); std::map<W, std::map<int, double>> e; items(gu, PDH_FMT_DOUBLE, [&](const W& k, const wchar_t* n, PDH_FMT_COUNTERVALUE& v) { const wchar_t* x = wcsstr(n, L"_eng_"); e[k][x ? _wtoi(x + 5) : 0] += v.doubleValue; }); for (auto& a : e) for (auto& x : a.second) if (x.second > o[a.first].gpu) o[a.first].gpu = (std::min)(100.0, x.second); items(gm, PDH_FMT_LARGE, [&](const W& k, const wchar_t*, PDH_FMT_COUNTERVALUE& v) { o[k].vram += v.largeValue / 1048576.0; }); }

// ---- network: Windows' own TCP/IP events tell how many bytes went to which process. Addresses are only looked at to leave out traffic inside the PC ----
static const GUID P_TCPIP = { 0x2F07E2EE,0x15DB,0x40F1,{0x90,0xEF,0x9D,0x7B,0xA2,0x82,0x18,0x8A} }; static const wchar_t* NET = L"ValkyrNet" TAG;
struct Con { DWORD pid = 0; bool local = false; }; static std::unordered_map<ULONGLONG, Con> cons; struct Flow { double dn = 0, up = 0, total = 0; double rtt = 0; ULONGLONG at = 0; }; static std::unordered_map<DWORD, Flow> flows; static TRACEHANDLE hs, ht = INVALID_PROCESSTRACE_HANDLE; static HANDLE hp; static ULONG netErr;
static bool same(const BYTE* a, ULONG al, const BYTE* b, ULONG bl) {          // the other end is this PC itself
    if (bl >= 8 && b[0] == AF_INET) return b[4] == 127 || al >= 8 && !memcmp(a + 4, b + 4, 4); if (bl >= 24 && b[0] == AF_INET6) { static const BYTE one[16] = { 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1 }; return !memcmp(b + 8, one, 16) || !memcmp(b + 8, "\0\0\0\0\0\0\0\0\0\0\xff\xff\x7f", 13) || al >= 24 && !memcmp(a + 8, b + 8, 16); } return false; }
static void WINAPI onNet(PEVENT_RECORD e) {
    if (e->EventHeader.ProviderId.Data1 != P_TCPIP.Data1) return; const BYTE* d = (const BYTE*)e->UserData, * end = d + e->UserDataLength; int id = e->EventHeader.EventDescriptor.Id; auto u4 = [&](const BYTE* p) { DWORD v = 0; if (p + 4 <= end) memcpy(&v, p, 4); return v; }; auto u8 = [&](const BYTE* p) { ULONGLONG v = 0; if (p + 8 <= end) memcpy(&v, p, 8); return v; };
    if (id == 1074 || id == 1332) { DWORD n = u4(d + (id == 1074 ? 8 : 16)); if (!n) return; Lock l; auto c = cons.find(u8(d)); if (c == cons.end() || c->second.local) return; Flow& f = flows[c->second.pid]; (id == 1074 ? f.dn : f.up) += n; f.total += n; f.at = tick(); if (id == 1332) { double r = u4(d + 24) / 1000.0; if (r > 0) f.rtt = f.rtt > 0 ? f.rtt * .7 + r * .3 : r; } return; }
    const BYTE* p = d + (id == 1300 ? 8 : id == 1169 || id == 1170 ? 16 : 0); ULONG al = u4(p); const BYTE* a = p + 4; if (al > 128 || a + al + 4 > end) return; ULONG bl = u4(a + al); const BYTE* b = a + al + 4, * r = b + bl; if (bl > 128 || r + 4 > end) return;
    if (id == 1169 || id == 1170) { DWORD n = u4(d + 12); if (same(a, al, b, bl)) return; Lock l; Flow& f = flows[u4(r)]; (id == 1170 ? f.dn : f.up) += n; f.total += n; f.at = tick(); return; }
    ULONGLONG tcb = id == 1300 ? u8(d) : u8(r + 12); Lock l; if (cons.size() > 20000) cons.clear(); cons[tcb] = { u4(r + 4), same(a, al, b, bl) };                                      // 1300 already open, 1033 opened by a program here, 1017 opened from outside
}
namespace { struct Props { EVENT_TRACE_PROPERTIES p; wchar_t name[64]; }; } static void props(Props& P) { ZeroMemory(&P, sizeof P); P.p.Wnode.BufferSize = sizeof P; P.p.Wnode.ClientContext = 1; P.p.Wnode.Flags = WNODE_FLAG_TRACED_GUID; P.p.LogFileMode = EVENT_TRACE_REAL_TIME_MODE; P.p.FlushTimer = 1; P.p.BufferSize = 64; P.p.MinimumBuffers = 6; P.p.MaximumBuffers = 32; P.p.LoggerNameOffset = sizeof(EVENT_TRACE_PROPERTIES); }
static void netClose() { if (hs) { Props P; props(P); ControlTraceW(hs, 0, &P.p, EVENT_TRACE_CONTROL_STOP); hs = 0; } if (ht != INVALID_PROCESSTRACE_HANDLE) { CloseTrace(ht); ht = INVALID_PROCESSTRACE_HANDLE; } if (hp) { WaitForSingleObject(hp, 3000); CloseHandle(hp); hp = 0; } Lock l; cons.clear(); flows.clear(); }
static ULONG netOpen() {
    Props P; props(P); ControlTraceW(0, NET, &P.p, EVENT_TRACE_CONTROL_STOP); props(P); ULONG r = StartTraceW(&hs, NET, &P.p); if (r) { hs = 0; return r; }
    EVENT_TRACE_LOGFILEW L = {}; L.LoggerName = (LPWSTR)NET; L.EventRecordCallback = onNet; L.ProcessTraceMode = PROCESS_TRACE_MODE_REAL_TIME | PROCESS_TRACE_MODE_EVENT_RECORD; ht = OpenTraceW(&L); if (ht == INVALID_PROCESSTRACE_HANDLE) { r = GetLastError(); netClose(); return r ? r : 1; } hp = CreateThread(0, 128 * 1024, [](void*) -> DWORD { ProcessTrace(&ht, 1, 0, 0); return 0; }, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0);
    static const USHORT ids[] = { 1074,1332,1169,1170,1300,1033,1017 }; const int n = 7; BYTE b[64] = {}; auto f = (EVENT_FILTER_EVENT_ID*)b; f->FilterIn = TRUE; f->Count = n; for (int i = 0; i < n; i++) f->Events[i] = ids[i]; EVENT_FILTER_DESCRIPTOR fd = { (ULONGLONG)f, (ULONG)(sizeof(EVENT_FILTER_EVENT_ID) + 2 * (n - 1)), EVENT_FILTER_TYPE_EVENT_ID }; ENABLE_TRACE_PARAMETERS ep = { ENABLE_TRACE_PARAMETERS_VERSION_2 }; ep.EnableFilterDesc = &fd; ep.FilterDescCount = 1;
    r = EnableTraceEx2(hs, &P_TCPIP, EVENT_CONTROL_CODE_ENABLE_PROVIDER, TRACE_LEVEL_INFORMATION, 0, 0, 0, &ep); if (!r) r = EnableTraceEx2(hs, &P_TCPIP, EVENT_CONTROL_CODE_CAPTURE_STATE, TRACE_LEVEL_INFORMATION, 0, 0, 0, 0); if (r) netClose(); return r;
}
static void network(Sums& o) { static ULONGLONG at; if (hs) { Props P; props(P); ControlTraceW(hs, 0, &P.p, EVENT_TRACE_CONTROL_FLUSH); Sleep(30); } ULONGLONG t = tick(); double s = at && t > at ? (t - at) / 1000.0 : 1; at = t; Lock l; for (auto i = flows.begin(); i != flows.end();) { auto p = pids.find(i->first); if (p == pids.end()) { i = flows.erase(i); continue; } Flow& f = i->second; Sum& u = o[p->second.key]; u.dn += f.dn / s; u.up += f.up / s; u.total += f.total; if (t - f.at < 15000 && f.rtt > u.rtt) u.rtt = f.rtt; f.dn = f.up = 0; ++i; } }

// ---- the list for the phone ----
static S list(const Sums& o, size_t most, std::function<double(const Sum&)> by, double least, std::function<S(const Sum&)> f) { LockA la;
    std::vector<std::pair<double, const W*>> v; for (auto& x : o) { double k = by(x.second); if (k >= least) v.push_back({ k, &x.first }); } std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.first > b.first; });
#ifdef DH_TEST
    if (getenv("DH_DEMO")) v.erase(std::remove_if(v.begin(), v.end(), [](auto& a) { auto p = apps.find(*a.second); if (p == apps.end()) return true; W e = p->second.exe.empty() ? p->first : p->second.exe; for (auto& c : e) c = (wchar_t)towlower(c); for (auto k : { L"chrome", L"explorer", L"dwm.exe", L"svchost", L"msmpeng", L"spotify", L"discord", L"memcompression", L"memory compression", L"brave", L"nvidia" }) if (e.find(k) != W::npos) return false; return true; }), v.end());   // neutral pictures
#endif
    S r = "["; for (size_t i = 0; i < v.size() && i < most; i++) { auto a = apps.find(*v[i].second); if (a == apps.end()) continue; if (a->second.name.empty()) { a->second.name = audio::nice(a->second.exe); a->second.icon = hash8(a->first); } if (r.size() > 1) r += ","; r += "[" + jstr(a->second.name) + "," + jstr(a->second.icon) + fmt(",%d,", (int)a->second.pids.size()) + f(o.at(*v[i].second)) + "]"; } return r + "]"; }
static S kind; static int every = 1500; static HANDLE wake, work, pinger; static bool pings, inet = true, quit; static Sums keep;       // guarded by lk
static double ema(double was, double now) { return was + (now - was) * .5; }
static DWORD WINAPI watch(void*) {
    S had; for (;;) { S k; int ms; { Lock l; k = quit ? "" : kind; ms = every; } if (k != had) { if (had == "net") netClose(); if (had == "load" || had == "mem") if (k != "load" && k != "mem") gpuClose(); keep.clear(); pAt = 0; for (auto& p : pids) p.second.cpu = -1; if (k == "net") netErr = netOpen(); had = k; if (!k.empty() && k != "mem" && k != "fps") { Sums x; processes(x); ResetEvent(wake); WaitForSingleObject(wake, 700); } if (k.empty()) { gpuClose(); Bytes().swap(buf); pids.clear(); { LockA la; apps.clear(); } { Lock l; if (kind.empty() || quit) { CloseHandle(work); work = 0; return 0; } } } continue; }
        Sums o; bool ok = processes(o); S j = "{\"t\":\"top\",\"k\":\"" + k + "\"";
        bool g = gq != 0; if (ok && k == "mem") { graphics(o); j += ",\"a\":" + list(o, 10, [](const Sum& s) { return s.ram; }, 1, [](const Sum& s) { return fmt("%.1f", s.ram); }); if (g) j += ",\"b\":" + list(o, 10, [](const Sum& s) { return s.vram; }, 1, [](const Sum& s) { return fmt("%.1f", s.vram); }); }
        else if (ok && k == "load") { graphics(o); for (auto& x : o) { auto p = keep.find(x.first); if (p != keep.end()) { x.second.cpu = ema(p->second.cpu, x.second.cpu); x.second.gpu = ema(p->second.gpu, x.second.gpu); } } keep = o; j += ",\"a\":" + list(o, 10, [](const Sum& s) { return s.cpu; }, .05, [](const Sum& s) { return fmt("%.1f", s.cpu); }); if (g) j += ",\"b\":" + list(o, 10, [](const Sum& s) { return s.gpu; }, .05, [](const Sum& s) { return fmt("%.1f", s.gpu); }); }
        else if (ok && k == "disk") { for (auto& x : o) { auto p = keep.find(x.first); if (p != keep.end()) { x.second.rd = ema(p->second.rd, x.second.rd); x.second.wr = ema(p->second.wr, x.second.wr); } } keep = o; j += ",\"a\":" + list(o, 10, [](const Sum& s) { return s.rd + s.wr; }, 1000, [](const Sum& s) { return fmt("%.0f,%.0f", s.rd, s.wr); }); }
        else if (ok && k == "fps") { etw::flush(); for (DWORD p : etw::live()) { etw::Snap s; auto q = pids.find(p); if (q == pids.end() || q->second.key == L"windows desktop" || !etw::snapshot({ p }, s) || s.fps < 1) continue; Sum& u = o[q->second.key]; if (s.fps > u.fps) { u.fps = s.fps; u.low = s.low1; } } j += ",\"a\":" + list(o, 10, [](const Sum& s) { return s.fps; }, 1, [](const Sum& s) { return fmt("%.0f,%.0f", s.fps, s.low); }); }
        else if (ok && k == "net") { if (netErr) j += fmt(",\"e\":%lu", netErr); network(o); for (auto& x : o) { auto p = keep.find(x.first); if (p != keep.end()) { x.second.dn = ema(p->second.dn, x.second.dn); x.second.up = ema(p->second.up, x.second.up); } } keep = o; j += ",\"a\":" + list(o, 10, [](const Sum& s) { return s.total > 0 ? 1 + s.dn + s.up + s.total / 1e6 : 0; }, 1, [](const Sum& s) { return fmt("%.0f,%.0f,%.1f,%.0f", s.dn, s.up, s.rtt, s.total); }); }
        sendJson(j + "}"); if (!g && (k == "mem" || k == "load")) { gpuOpen(); WaitForSingleObject(wake, 600); } else WaitForSingleObject(wake, ms); }         // the graphics counters need a moment to open: the first list does not wait for them
}

// ---- how good the connection is ----
struct Line { std::vector<float> v; void add(float x) { v.push_back(x); if (v.size() > 30) v.erase(v.begin()); } float now() const { return v.empty() ? -1 : v.back(); } int lost() const { int n = 0; for (float x : v) n += x < 0; return v.empty() ? 0 : (int)(100 * n / v.size()); } float jitter() const { float s = 0, p = -1; int n = 0; for (float x : v) if (x >= 0) { if (p >= 0) { s += fabsf(x - p); n++; } p = x; } return n ? s / n : -1; } };
static Line gw, in; static int wq = -1, wr, wt, wf, wd; static S ntype;
static float echo(HANDLE h, DWORD ip) { BYTE d[8] = {}, r[sizeof(ICMP_ECHO_REPLY) + 8 + 32]; LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); if (!IcmpSendEcho(h, ip, d, 8, 0, r, sizeof r, 1000)) return -1; QueryPerformanceCounter(&b); auto e = (ICMP_ECHO_REPLY*)r; if (e->Status != IP_SUCCESS) return -1; float ms = (float)((b.QuadPart - a.QuadPart) * 1000.0 / f.QuadPart); return (std::min)(ms, e->RoundTripTime + 1.f); }
static void wifi(HANDLE& h, const GUID& g) { if (!h) { DWORD v; if (WlanOpenHandle(2, 0, &v, &h)) { h = 0; return; } } DWORD n = 0; WLAN_REALTIME_CONNECTION_QUALITY* q = 0; DWORD r = WlanQueryInterface(h, &g, wlan_intf_opcode_realtime_connection_quality, 0, &n, (void**)&q, 0); Lock l; if (r || !q) { wq = -1; return; } wq = q->ulLinkQuality; wr = q->ulRxRate / 1000; wt = q->ulTxRate / 1000; wf = q->ulNumLinks ? q->linksInfo[0].ulChannelCenterFrequencyMhz : 0; wd = q->ulNumLinks ? q->linksInfo[0].lRssi : 0; WlanFreeMemory(q); }
static DWORD WINAPI ping(void*) {                         // one tiny echo packet to the router and one to 1.1.1.1 every two seconds
    HANDLE h = IcmpCreateFile(), w = 0; int round = 0, other = 0; for (;;) { bool net; { Lock l; if (quit || !pings) { CloseHandle(pinger); pinger = 0; break; } net = inet; }
        SOCKADDR_INET to = {}, src; to.Ipv4.sin_family = AF_INET; to.Ipv4.sin_addr.s_addr = 0x01010101; MIB_IPFORWARD_ROW2 r; if (GetBestRoute2(0, 0, 0, &to, 0, &r, &src)) { Lock l; gw.v.clear(); in.v.clear(); ntype = "Offline"; }
        else { static MIB_IF_ROW2 i; ZeroMemory(&i, sizeof i); i.InterfaceIndex = r.InterfaceIndex; if (!GetIfEntry2(&i)) { { Lock l; ntype = i.Type == IF_TYPE_IEEE80211 ? "Wi-Fi" : i.Type == IF_TYPE_ETHERNET_CSMACD ? "Cable" : i.Type == IF_TYPE_WWANPP || i.Type == IF_TYPE_WWANPP2 ? "Mobile" : "VPN"; } if (i.Type == IF_TYPE_IEEE80211) { if (round % 3 == 0) wifi(w, i.InterfaceGuid); } else { Lock l; wq = -1; } }
            DWORD g = r.NextHop.Ipv4.sin_addr.s_addr; float a = g && h != INVALID_HANDLE_VALUE ? echo(h, g) : -2; static const DWORD hosts[] = { 0x01010101, 0x08080808 }; float b = -2; if (net && h != INVALID_HANDLE_VALUE) { b = echo(h, hosts[other]); if (b < 0) { float c = echo(h, hosts[1 - other]); if (c >= 0) { other = 1 - other; b = c; } } } Lock l; if (a > -2) gw.add(a); else gw.v.clear(); if (b > -2) in.add(b); else in.v.clear(); }
        round++; for (int k = 0; k < 20; k++) { Sleep(100); Lock l; if (quit || !pings) break; } }
    if (h != INVALID_HANDLE_VALUE) IcmpCloseHandle(h); if (w) WlanCloseHandle(w, 0); return 0;
}
S top::net() { Lock l; if (!pings || ntype.empty()) return ""; S o = ",\"n\":{\"ty\":" + jstr(ntype); if (!gw.v.empty() && gw.now() >= 0) o += fmt(",\"gw\":%.1f", gw.now()); if (!in.v.empty()) { if (in.now() >= 0) o += fmt(",\"in\":%.1f", in.now()); if (in.jitter() >= 0) o += fmt(",\"ji\":%.1f", in.jitter()); o += fmt(",\"ls\":%d", in.lost()); } if (wq >= 0) o += fmt(",\"q\":%d,\"rx\":%d,\"tx\":%d,\"mhz\":%d,\"db\":%d", wq, wr, wt, wf, wd); return o + "}"; }
void top::show(const S& k, int ms, bool p, bool internet) {
    Lock l; if (quit) return; if (!wake) wake = CreateEventW(0, 0, 0, 0); inet = internet; if (kind != k || every != ms) { kind = k; every = ms < 500 ? 500 : ms; SetEvent(wake); } if (!k.empty() && !work) work = CreateThread(0, 256 * 1024, watch, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); if (work) SetThreadPriority(work, THREAD_PRIORITY_BELOW_NORMAL);
    if (p && !pings) { gw.v.clear(); in.v.clear(); ntype.clear(); } pings = p; if (p && !pinger) pinger = CreateThread(0, 128 * 1024, ping, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); }
void top::end() { HANDLE w = 0; { Lock l; quit = true; if (work) DuplicateHandle(GetCurrentProcess(), work, GetCurrentProcess(), &w, 0, 0, DUPLICATE_SAME_ACCESS); if (wake) SetEvent(wake); } if (w) { WaitForSingleObject(w, 4000); CloseHandle(w); } }
void top::clean() { Props P; props(P); ControlTraceW(0, NET, &P.p, EVENT_TRACE_CONTROL_STOP); }         // left over after a crash
W top::exe(const S& icon) { LockA l; for (auto& a : apps) if (a.second.icon == icon) return a.second.exe; return L""; }
// Asks a program to close, like the X in its window does. It can still ask about unsaved work.
bool top::app(const S& icon, bool close, S& err) {
    std::set<DWORD> p; { LockA l; for (auto& a : apps) if (a.second.icon == icon) p = a.second.pids; } struct C { std::set<DWORD>* p; bool close; int n; HWND first; } c = { &p, close, 0, 0 };
    EnumWindows([](HWND w, LPARAM l) -> BOOL { auto c = (C*)l; DWORD id; GetWindowThreadProcessId(w, &id); if (!c->p->count(id) || !IsWindowVisible(w) || GetWindow(w, GW_OWNER) || !GetWindowTextLengthW(w) || GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE; c->n++; if (!c->first) c->first = w; if (c->close) PostMessageW(w, WM_CLOSE, 0, 0); return TRUE; }, (LPARAM)&c);
    if (!c.n) { err = "This program has no window on the PC"; return false; } if (!close) return act::toFront(c.first); return true; }
