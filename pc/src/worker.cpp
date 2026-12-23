// The working part. Started when a phone answers, gone when it leaves, so nothing stays in memory.
#include "dh.h"
#include <objbase.h>
#include <mstcpip.h>
#include <shellapi.h>
static SOCKET so = INVALID_SOCKET; static cr::Gcm tx, rx; static SRWLOCK sl = SRWLOCK_INIT; static HANDLE wake; std::atomic<bool> linkDown{ false }; static std::atomic<bool>& stopAll = linkDown;
static std::atomic<int> gapStats{ 1000 }, wantFps{ 0 }, wantMix{ 0 }; static std::atomic<ULONGLONG> trimAt{ 0 }; static void trimSoon() { trimAt = GetTickCount64() + 15000; } // gives the memory of the start and of big lists back to Windows
static void trim() { trimAt = 0; HEAP_OPTIMIZE_RESOURCES_INFORMATION o = { HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION, 0 }; HeapSetInformation(0, HeapOptimizeResources, &o, sizeof o); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
 static std::atomic<bool> mixNow{ false }, statNow{ false }; static HWINEVENTHOOK hook; static DWORD fgPid; static W phIp, phId; static int phPort;
static bool sendAll(const void* p, size_t n) { const char* c = (const char*)p; while (n) { int k = send(so, c, (int)n, 0); if (k <= 0) return false; c += k; n -= k; } return true; }
static bool recvAll(void* p, size_t n) { char* c = (char*)p; while (n) { int k = recv(so, c, (int)n, 0); if (k <= 0) return false; c += k; n -= k; } return true; }
void frame(const Bytes& b) { AcquireSRWLockExclusive(&sl); Bytes e; tx.seal(b.data(), b.size(), e); BYTE h[4] = { (BYTE)(e.size() >> 24), (BYTE)(e.size() >> 16), (BYTE)(e.size() >> 8), (BYTE)e.size() }; e.insert(e.begin(), h, h + 4); if (!sendAll(e.data(), e.size())) { stopAll = true; if (wake) SetEvent(wake); } ReleaseSRWLockExclusive(&sl); }
void sendJson(const S& s) { Bytes b(1 + s.size()); b[0] = 'J'; memcpy(b.data() + 1, s.data(), s.size()); frame(b); }
void sendBlob(const S& id, const Bytes& d) { Bytes b(3); b[0] = 'B'; b[1] = (BYTE)(id.size() >> 8); b[2] = (BYTE)id.size(); b.insert(b.end(), id.begin(), id.end()); b.insert(b.end(), d.begin(), d.end()); frame(b); }
bool recvFrame(Bytes& out) { BYTE h[4]; if (!recvAll(h, 4)) return false; size_t n = ((size_t)h[0] << 24) | (h[1] << 16) | (h[2] << 8) | h[3]; if (n < 16 || n > 1 << 20) return false; Bytes e(n); return recvAll(e.data(), n) && rx.open(e.data(), n, out); }
static void cat(Bytes& b, const void* p, size_t n) { b.insert(b.end(), (const BYTE*)p, (const BYTE*)p + n); }
static void keysFrom(const BYTE k[32], const BYTE a[16], const BYTE b[16], bool vid = false) { BYTE x[32]; for (int d = 0; d < 2; d++) { Bytes m; cat(m, d ? "phone" : "pc", d ? 5 : 2); if (vid) cat(m, "screen", 6); cat(m, a, 16); cat(m, b, 16); cr::hmac(k, 32, m, x); (d ? rx : tx).init(x); } SecureZeroMemory(x, 32); }

static void send_fg() { HWND w = GetForegroundWindow(); DWORD p = 0; GetWindowThreadProcessId(w, &p); if (!p || p == fgPid) return; fgPid = p; HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, p); if (!h) return; wchar_t b[MAX_PATH]; DWORD n = MAX_PATH; if (QueryFullProcessImageNameW(h, 0, b, &n)) { W s = b; s = s.substr(s.rfind(L'\\') + 1); for (auto& c : s) c = towlower(c); sendJson("{\"t\":\"fg\",\"exe\":" + jstr(s) + "}"); } CloseHandle(h); }
static void CALLBACK onFg(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) { SetEvent(wake); }
static DWORD WINAPI ticker(void*) {
    CoInitializeEx(0, COINIT_MULTITHREADED); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); stats::start(); audio::init(); sendJson("{\"t\":\"hello\"," + stats::hello() + "}"); sendJson(lights::list()); send_fg(); media::start();
    ULONGLONG nS = 0, nM = 0, nP = 0; S lastMic; trimSoon();
    while (!stopAll) { ULONGLONG t = GetTickCount64(); int mix = wantMix, gap = gapStats; if (ULONGLONG w = trimAt) if (t >= w) trim();
        if (statNow.exchange(false) || (gap && t + 15 >= nS)) { nS = t + (gap ? gap : 5000); sendJson(stats::read(wantFps != 0)); S m = fmt("{\"t\":\"mic\",\"m\":%d,\"v\":", audio::micMuted()) + audio::master_() + "}"; if (m != lastMic) { lastMic = m; sendJson(m); } }
        if (mixNow.exchange(false) || (mix && t + 15 >= nM)) { nM = t + 1500; sendJson(audio::list()); } if (mix && t + 15 >= nP) { nP = t + 120; sendJson(audio::peaks()); }
        send_fg(); t = GetTickCount64(); ULONGLONG n = t + 5000; if (gap && nS < n) n = nS; if (mix) { if (nM < n) n = nM; if (nP < n) n = nP; } WaitForSingleObject(wake, n > t ? (DWORD)(n - t) : 1); }
    media::stop(); audio::quit(); stats::stop(); return 0;
}
static DWORD WINAPI hooks(void*) { hook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, onFg, 0, 0, WINEVENT_OUTOFCONTEXT); MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) DispatchMessageW(&m); return 0; }
/** Starts the part that shows the screen. It belongs to this worker: when the worker goes, Windows ends it too. */
static void showScreen(const J& m) {
    if (GetFileAttributesW(dataFile(L"screen-off.txt").c_str()) != INVALID_FILE_ATTRIBUTES) { sendJson("{\"t\":\"noscr\",\"s\":\"Showing the screen is switched off in Deckhand on the PC\"}"); return; }
    static HANDLE job; if (!job) { job = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l = {}; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &l, sizeof l); } else TerminateJobObject(job, 0);
    wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W c = wfmt(L"\"%s\" --screen %s %d %s %d %d %d %d", me, phIp.c_str(), phPort, phId.c_str(), m["w"].i(1920), m["h"].i(1080), m["fps"].i(30), m["m"].i()); STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi;
    if (!CreateProcessW(me, &c[0], 0, 0, FALSE, CREATE_SUSPENDED, 0, exeDir().c_str(), &si, &pi)) { sendJson("{\"t\":\"noscr\",\"s\":\"The PC could not start showing its screen\"}"); return; } AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
}
static void sendClip() {                                   // what was copied last: a text, an address, a file or a folder
    W s, f; for (int i = 0; i < 10 && !OpenClipboard(0); i++) Sleep(20); if (HDROP d = (HDROP)GetClipboardData(CF_HDROP)) { wchar_t b[1024]; if (DragQueryFileW(d, 0, b, 1024)) f = b; } else if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto p = (const wchar_t*)GlobalLock(h)) { s.assign(p, wcsnlen(p, 1000)); GlobalUnlock(h); } CloseClipboard();
    if (f.empty() && s.size() > 2 && s.size() < 1000) { W p = s; if (p.front() == L'"') p.erase(0, 1); while (!p.empty() && (p.back() == L'"' || p.back() == L'\r' || p.back() == L'\n' || p.back() == L' ')) p.pop_back(); if (p.size() > 2 && (p[1] == L':' || p[0] == L'\\') && GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) f = p; } sendJson("{\"t\":\"clip\",\"s\":" + jstr(s) + ",\"f\":" + jstr(f) + "}");
}
static void done(const J& m, bool ok, const S& e) { if (!ok || m.has("n")) sendJson(fmt("{\"t\":\"done\",\"n\":%d,\"ok\":%d,\"e\":", m["n"].i(), ok) + jstr(e) + "}"); }
#ifdef DH_TEST
bool dry(const S& what) { if (GetFileAttributesW((exeDir() + L"\\data\\dry.txt").c_str()) == INVALID_FILE_ATTRIBUTES) return false; FILE* f = 0; if (!_wfopen_s(&f, (exeDir() + L"\\data\\act-log.txt").c_str(), L"a")) { fprintf(f, "%s\n", what.c_str()); fclose(f); } return true; }     // checks only write down what a real PC would do now
#endif
static void onMsg(const J& m) {
    const S& t = m["t"].s; S e;
#ifdef DH_TEST
    if (t == "mouse" || t == "click" || t == "scroll" || t == "type" || t == "key" || t == "act" || t == "vol" || t == "mute" || t == "out" || t == "med") if (dry(t + " " + m["a"]["k"].s + " " + (t == "med" ? m["a"].s : m["a"]["v"].s) + m["v"].s + m["s"].s + m["id"].s + fmt(" v=%d m=%d b=%d x=%d y=%d", m["v"].i(), m["m"].i(2), m["b"].i(), m["x"].i(), m["y"].i()))) { done(m, true, ""); return; }
#endif
    if (t == "mouse") act::mouse(m["x"].i(), m["y"].i()); else if (t == "click") act::click(m["b"].i(), m["d"].i(2)); else if (t == "scroll") act::scroll(m["v"].i(), m["h"].i()); else if (t == "type") act::text(wide(m["s"].s)); else if (t == "key") done(m, act::keys(m["v"].s, e), e);
    else if (t == "sub") { gapStats = m["ms"].i(1000); if (gapStats && gapStats < 250) gapStats = 250; wantFps = m["fps"].i(); wantMix = m["mix"].i(); statNow = true; SetEvent(wake); } else if (t == "screen") showScreen(m); else if (t == "clip") sendClip();
    else if (t == "act") { done(m, act::run(m["a"], e), e); if (m["a"]["k"].s == "sys") { statNow = true; SetEvent(wake); } } else if (t == "vol") audio::vol(m["id"].s, m["v"].i()); else if (t == "mute") { audio::mute(m["id"].s, m["m"].i(2)); if (wantMix) mixNow = true; statNow = true; SetEvent(wake); } else if (t == "out") { audio::device(m["id"].s); mixNow = true; SetEvent(wake); }
    else if (t == "med") media::cmd(m["a"].s, m["v"].n); else if (t == "light") done(m, lights::set(m["dev"].s, m["fx"].s, (DWORD)m["c"].n, m["br"].i(100), m["save"].i() != 0, e), e); else if (t == "lights") sendJson(lights::list());
    else if (t == "allowkb") { W f = dataFile(L"keyboard-allowed.txt"); if (m["on"].i()) writeFile(f, "yes", 3); else { lights::set("kb", "restore", 0, 100, false, e); DeleteFileW(f.c_str()); } sendJson(lights::list()); }
    else if (t == "apps") { sendJson(act::apps()); trimSoon(); } else if (t == "icon") { trimSoon(); Bytes b; S id = m["id"].s; if (!id.compare(0, 4, "mix:")) { W x = audio::exeFor(id.substr(4)); if (!x.empty()) act::icon("file:" + utf8(x), b); } else act::icon(id, b); sendBlob("i:" + id, b); }
    else if (t == "ping") sendJson("{\"t\":\"pong\"}"); else if (t == "bye") stopAll = true;
}
void linkEnd() { shutdown(so, SD_BOTH); closesocket(so); }
int linkTo(const W& ip, int port, const S& pid, BYTE pair, Store& st) {
    so = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port); InetPtonW(AF_INET, ip.c_str(), &a.sin_addr); u_long nb = 1; ioctlsocket(so, FIONBIO, &nb); connect(so, (sockaddr*)&a, sizeof a); fd_set w, x; FD_ZERO(&w); FD_SET(so, &w); x = w; timeval tv = { 4,0 }; if (select(0, 0, &w, &x, &tv) <= 0 || !FD_ISSET(so, &w)) return 3; nb = 0; ioctlsocket(so, FIONBIO, &nb);
    BOOL one = 1; setsockopt(so, IPPROTO_TCP, TCP_NODELAY, (char*)&one, sizeof one); DWORD to = pair == 1 ? 90000 : 6000; setsockopt(so, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to); DWORD ts = 5000; setsockopt(so, SOL_SOCKET, SO_SNDTIMEO, (char*)&ts, sizeof ts);
    BYTE na[16], nb16[16]; cr::rnd(na, 16); Bytes h; cat(h, "DHK1", 4); h.push_back(pair); cat(h, st.me, 16); wchar_t cn[64] = L""; DWORD n = 64; GetComputerNameExW(ComputerNamePhysicalDnsHostname, cn, &n); S name = utf8(cn);
#ifdef DH_TEST
    if (getenv("DH_DEMO")) name = "MY-PC";
#endif
   
    if (pair == 1) {                                           // both sides show a number made from both keys; a third device in the middle can't make them match
        cr::Pair p; if (!cr::make(p)) return 4; Bytes c; cat(c, p.pub, 65); cat(c, na, 16); BYTE com[32], pubB[65], z[32], d[32]; cr::sha(c, com); cat(h, com, 32); h.push_back((BYTE)name.size()); cat(h, name.data(), name.size()); if (!sendAll(h.data(), h.size()) || !recvAll(pubB, 65) || !recvAll(nb16, 16)) return 5; BYTE ln; char nm[256] = {}; if (!recvAll(&ln, 1) || !recvAll(nm, ln)) return 5;
        if (!sendAll(p.pub, 65) || !sendAll(na, 16) || !cr::agree(p, pubB, z)) return 6; cr::drop(p); Bytes t; cat(t, p.pub, 65); cat(t, pubB, 65); cat(t, na, 16); cat(t, nb16, 16); Bytes t1 = t; cat(t1, "code", 4); cr::sha(t1, d); unsigned code = (((unsigned)d[0] << 24) | (d[1] << 16) | (d[2] << 8) | d[3]) % 1000000; Phone ph; ph.id = pid; ph.name = wide(nm); ph.ip = ip; cat(t, "key", 3); cr::hmac(z, 32, t, ph.key); SecureZeroMemory(z, 32);
        int yes = 0;
#ifdef DH_TEST
        { S cs = fmt("%06u", code); writeFile(dataFile(L"test-code.txt"), cs.data(), 6); yes = IDYES; }          // only in the test build
#else
        { W nm2; for (wchar_t x : ph.name) if (x >= 32 && x != L'"') nm2 += x; wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W c = wfmt(L"\"%s\" --pair %06u %s", me, code, nm2.c_str()); STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; DWORD r = 0; if (CreateProcessW(me, &c[0], 0, 0, FALSE, 0, 0, exeDir().c_str(), &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); WaitForSingleObject(pi.hProcess, 90000); GetExitCodeProcess(pi.hProcess, &r); if (r == STILL_ACTIVE) TerminateProcess(pi.hProcess, 0); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } yes = r == IDYES ? IDYES : IDNO; }      // the question has its own window (window.cpp)
#endif
        if (yes != IDYES) return 7; keysFrom(ph.key, na, nb16); sendJson("{\"t\":\"paired\"}"); Bytes ok; if (!recvFrame(ok)) return 8; if (auto o = st.find(pid)) *o = ph; else st.phones.push_back(ph); st.save(); SecureZeroMemory(ph.key, 32);
    } else { Phone* p = st.find(pid); if (!p) return 9; cat(h, na, 16); if (!sendAll(h.data(), h.size()) || !recvAll(nb16, 16)) return 5; keysFrom(p->key, na, nb16, pair == 2); sendJson("{\"t\":\"hi\"}"); Bytes ok; if (!recvFrame(ok)) return 8; if (!pair && p->ip != ip) { p->ip = ip; st.save(); } }
    for (auto& p : st.phones) SecureZeroMemory(p.key, 32); to = 15000; setsockopt(so, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to); return 0;      // the phone sends a ping every 5 seconds; silence means it is gone
}
// args: ip port phoneId pair(0/1)
int worker(const W& args) {
    wchar_t ip[64] = L"", id[40] = L""; int port = 0, pair = 0; if (swscanf_s(args.c_str(), L"%63s %d %39s %d", ip, 64, &port, id, 40, &pair) != 4) return 2; CoInitializeEx(0, COINIT_MULTITHREADED); wake = CreateEventW(0, 0, 0, 0); Store st; st.load(); phIp = ip; phId = id; phPort = port; if (int r = linkTo(ip, port, utf8(id), pair ? 1 : 0, st)) return r;
    HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, 0, L"Local\\DeckhandUp" TAG); if (ready) SetEvent(ready);
    HANDLE tk = CreateThread(0, 262144, ticker, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); CreateThread(0, 65536, hooks, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0);
    Bytes b; while (!stopAll && recvFrame(b)) { J m; if (b.size() > 1 && b[0] == 'J' && J::parse(S((char*)b.data() + 1, b.size() - 1), m)) onMsg(m); }
    stopAll = true; SetEvent(wake); shutdown(so, SD_BOTH); WaitForSingleObject(tk, 3000); linkEnd(); return 0;
}
