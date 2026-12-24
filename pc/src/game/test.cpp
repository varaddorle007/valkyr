// Before / after test: records every real frame for 30 s with gaming mode off, then 30 s with it on.
#include "app.h"
#include <algorithm>
namespace hr {

static TestState T;
static int64_t cursor; static ULONGLONG t0; static int calm; static bool wasOn; static DWORD pidA; static std::wstring exe;
#ifdef DH_TEST
static const int SECS = GetEnvironmentVariableW(L"DH_BA", 0, 0) ? 10 : 30, SETTLE = 12;      // checks need not wait that long
#else
static const int SECS = 30, SETTLE = 12;                          // SETTLE is in half seconds
#endif
static int64_t now() { LARGE_INTEGER q; QueryPerformanceCounter(&q); return q.QuadPart; }
const TestState& test::state() { return T; }
bool test::running() { return T.st != T_IDLE && T.st != T_DONE; }
static float mean(const std::vector<float>& v) { double s = 0; for (float x : v) s += x; return v.empty() ? NA : (float)(s / v.size()); }
static float lowOf(std::vector<float> v) { if (v.size() < 50) return NA; size_t k = (size_t)(v.size() * .99); std::nth_element(v.begin(), v.begin() + k, v.end()); return 1000 / v[k]; }
static float err2(const std::vector<float>& v) { float m = mean(v); double s = 0; for (float x : v) s += (x - m) * (x - m); return v.size() < 2 ? 0 : (float)(s / (v.size() - 1) / v.size()); }     // squared standard error
static void finish(TestRun& r) {                                  // averages for the whole run, and for six 5 s pieces to see how much the game wobbles by itself
    r.ft = mean(r.ms); r.fps = 1000 / r.ft; r.low = lowOf(r.ms); r.sec.clear(); r.pf.clear(); r.pl.clear(); std::vector<float> s, p; double a = 0, b = 0;
    for (float m : r.ms) { s.push_back(m); a += m; p.push_back(m); b += m; if (a >= 1000) { r.sec.push_back((float)(s.size() * 1000 / a)); s.clear(); a = 0; } if (b >= 5000) { r.pf.push_back((float)(p.size() * 1000 / b)); r.pl.push_back(lowOf(p)); p.clear(); b = 0; } }
}
static void judge() {
    TestRun& a = T.a, & b = T.b; T.dFps = b.fps - a.fps; T.dLow = b.low - a.low; T.nFps = std::max(2.2f * sqrtf(err2(a.pf) + err2(b.pf)), a.fps * .01f); T.nLow = std::max(2.2f * sqrtf(err2(a.pl) + err2(b.pl)), a.low * .02f);
    float p = T.dFps / a.fps * 100; if (T.dFps > T.nFps) T.verdict = fmt(L"Gaming mode gave %+.1f FPS (%+.0f%%) in this spot.", T.dFps, p); else if (T.dFps < -T.nFps) T.verdict = fmt(L"It was slower with gaming mode: %+.1f FPS (%+.0f%%).", T.dFps, p); else T.verdict = fmt(L"No real change. The difference (%+.1f FPS) is inside this game's own wobble of about %.1f FPS.", T.dFps, T.nFps);
    int cap = 0; for (int h : { g.refresh, g.c.fpsCap, 30, 60, 120, 144 }) if (fabsf(b.fps - h) < h * .012f) cap = h; if (cap) T.verdict += fmt(L" The game sits at %d FPS, so a limit or V-Sync is holding it there.", cap); else if (T.dLow > T.nLow) T.verdict += fmt(L" The slowest moments got better too: 1%% low %+.0f.", T.dLow);
    if (T.sameProc && T.capLeft) T.verdict += L" The game was not restarted, so the NVIDIA limit still counted.";
    FILE* f; bool isNew = GetFileAttributesW((dataDir() + L"\\tests.csv").c_str()) == INVALID_FILE_ATTRIBUTES; if (!_wfopen_s(&f, (dataDir() + L"\\tests.csv").c_str(), L"a, ccs=UTF-8")) { SYSTEMTIME s; GetLocalTime(&s); if (isNew) fwprintf(f, L"date,game,fps before,fps after,low1 before,low1 after,frame ms before,frame ms after,normal wobble fps\n");
        fwprintf(f, L"%04d-%02d-%02d %02d:%02d,%s,%.1f,%.1f,%.1f,%.1f,%.2f,%.2f,%.1f\n", s.wYear, s.wMonth, s.wDay, s.wHour, s.wMinute, exe.c_str(), a.fps, b.fps, a.low, b.low, a.ft, b.ft, T.nFps); fclose(f); }
}
void test::start() { if (running() || !g.t.pid) return; wasOn = boost::active(); boost::off(true); T = TestState(); exe = T.game = g.t.exe; pidA = g.t.pid; calm = 0; T.st = T_WAIT_A; }
void test::stop() { if (!running()) return; T = TestState(); if (!wasOn) boost::off(true); else if (!boost::active()) boost::on(false); }
void test::skipRestart() { if (T.st == T_RESTART) { T.st = T_WAIT_B; T.sameProc = true; calm = 0; } }
static bool rec(TestRun& r) {                                      // adds the frames since the last call; true when the time is up
    static std::vector<float> v; int64_t c = etw::range(g.t.pids, cursor, v); if (c) cursor = c; r.ms.insert(r.ms.end(), v.begin(), v.end()); T.left = std::max(0, SECS - (int)((GetTickCount64() - t0) / 1000)); return GetTickCount64() - t0 >= SECS * 1000ULL;
}
void test::tick() {
    if (!running()) return; bool same = g.t.pid && !_wcsicmp(g.t.exe.c_str(), exe.c_str()), ready = same && g.f.live && GetForegroundWindow() == g.t.hwnd; T.front = ready;
    if (T.st == T_RESTART) { if (same && g.t.pid != pidA) { T.st = T_WAIT_B; calm = 0; } return; }
    if (T.st == T_WAIT_A || T.st == T_WAIT_B) { calm = ready ? calm + 1 : 0; T.left = (SETTLE - calm + 1) / 2; if (calm >= SETTLE) { bool a = T.st == T_WAIT_A; (a ? T.a : T.b) = TestRun(); cursor = now(); t0 = GetTickCount64(); T.st = a ? T_REC_A : T_REC_B; } return; }
    if (!ready) { T.redo = true; calm = 0; T.st = T.st == T_REC_A ? T_WAIT_A : T_WAIT_B; return; }                       // left the game: that half starts again
    if (T.st == T_REC_A) { if (rec(T.a)) { finish(T.a); boost::on(false); T.capLeft = boost::needsRestart(); calm = 0; T.st = T.capLeft ? T_RESTART : T_WAIT_B; if (!T.capLeft) T.sameProc = true; } }
    else if (T.st == T_REC_B && rec(T.b)) { finish(T.b); judge(); T.st = T_DONE; if (!wasOn) boost::off(true); }
}
std::wstring test::line() {
    switch (T.st) { case T_WAIT_A: return T.front ? fmt(L"TEST 1/2 starts in %d", T.left) : L"TEST: go to your game"; case T_REC_A: return fmt(L"TEST 1/2, mode off: %d s, stay here", T.left); case T_RESTART: return L"TEST: close and reopen the game"; case T_WAIT_B: return T.front ? fmt(L"TEST 2/2 starts in %d", T.left) : L"TEST: go to your game"; case T_REC_B: return fmt(L"TEST 2/2, mode on: %d s, stay here", T.left); } return L"";
}
}
