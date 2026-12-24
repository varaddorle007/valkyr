// Gaming mode and the rest of Valkyr: what the phone sees and may do, and what the part near the clock has to know.
// The phone's part (worker.cpp) is asked twice a second whether somebody looks at the gaming page; only then the full state goes out, and only when it changed.
#include "../dh.h"
#include "app.h"
#include <algorithm>
namespace hr {
static HWND wk; static bool look = false; static ::S last;
static HWND work() { return FindWindowExW(HWND_MESSAGE, 0, L"ValkyrWork" TAG, 0); }
static void out(const ::S& s) { if (!wk) return; COPYDATASTRUCT c = { 4, (DWORD)s.size(), (void*)s.data() }; DWORD_PTR r = 0; SendMessageTimeoutW(wk, WM_COPYDATA, (WPARAM)ui::hwnd(), (LPARAM)&c, SMTO_ABORTIFHUNG, 500, &r); }
/** 1: runs now (l = its process), 2: the window was closed but it goes on, 3: the saved games changed, 4: on, 5: off */
void remote::tray(int what, LPARAM l) { if (HWND t = FindWindowW(L"ValkyrTray" TAG, 0)) PostMessageW(t, WM_APP + 5, what, l); }
bool remote::looking() { return look; }

static ::S num(const char* k, float v, int dec = 0) { return ok(v) ? ::fmt(",\"%s\":%.*f", k, dec, v) : ::S(); }
static ::S obj(const ::S& s) { return s.empty() ? ::S("{}") : "{" + s.substr(1) + "}"; }
static ::S state() {
    static const char* N[] = { "Windows power mode", "Screen speed", "NVIDIA FPS limit", "Windows Game Mode", "The game goes first", "Other apps step back" };
    bool on = boost::active(); ::S o = ::fmt("{\"t\":\"game\",\"run\":1,\"on\":%d,\"exe\":", on) + jstr(g.t.exe) + ",\"auto\":" + (g.prof.empty() ? "0" : "1");
    static DWORD np = 0; static std::wstring nm; if (g.t.pid != np) { np = g.t.pid; nm = np ? niceName(g.t.path, g.t.exe) : L""; } o += ",\"name\":" + jstr(nm); if (!look) return o + "}";
    static ULONGLONG at = 0; if (!on && (!at || GetTickCount64() - at > 5000)) { at = GetTickCount64(); boost::scan(); }
    boost::Row r[B_COUNT]; boost::status(r); o += ",\"rows\":["; for (int i = 0; i < B_COUNT; i++) o += (i ? ",{\"n\":\"" : "{\"n\":\"") + ::S(N[i]) + "\",\"s\":" + jstr(g.c.boost >> i & 1 ? r[i].text : std::wstring(L"Left as it is")) + ::fmt(",\"st\":%d,\"w\":%d}", r[i].st, g.c.boost >> i & 1); o += "]";
    std::wstring m; bool bad = true; if (boost::needsAdmin()) m = L"This game runs as administrator. Restart gaming mode as administrator on the PC, then it can go first."; else if (boost::needsRestart()) m = L"Close the game and open it again once. NVIDIA reads its FPS limit only when a game starts."; else if (boost::battery()) m = L"Running on battery. Plug in the charger for full speed."; else { bad = false; m = boost::message(); } if (g.exclusive && g.c.overlay && m.empty()) m = L"Exclusive fullscreen: the overlay can't show. Use Borderless in the game's settings.";
    o += ",\"msg\":" + jstr(m) + ::fmt(",\"bad\":%d,\"gr\":%d,\"ov\":%d,\"most\":%d,\"hz\":%d,\"live\":%d,\"win\":%d,\"cap\":", bad && !m.empty(), boost::graceLeft(), g.c.overlay, ui::isMost(), g.refresh, g.f.live, ui::open()) + jstr(ui::holdsBack());
    o += ",\"saved\":["; bool f = true; for (auto& p : profiles()) { o += (f ? "" : ",") + jstr(p); f = false; } o += "]"; oc::View v = oc::view(); if (v.can) o += ::fmt(",\"oc\":{\"on\":%d,\"c\":%d,\"m\":%d}", v.on, v.core, v.mem);
    const TestState& t = test::state(); if (t.st != T_IDLE) o += ::fmt(",\"test\":{\"st\":%d,\"left\":%d", t.st, t.left) + num("a", t.a.fps, 1) + num("b", t.b.fps, 1) + num("la", t.a.low, 1) + num("lb", t.b.low, 1) + ",\"g\":" + jstr(t.game) + ",\"v\":" + jstr(t.verdict) + "}";
    return o + "}";
}
/** Twice a second. */
void remote::tick() {
    HWND w = work(); if (w != wk) { wk = w; last.clear(); } DWORD_PTR r = 0; look = wk && SendMessageTimeoutW(wk, WM_APP + 1, 0, 0, SMTO_ABORTIFHUNG, 300, &r) && r & 1; if (r & 2) last.clear(); static bool was = false; bool on = boost::active(); if (on != was) { was = on; tray(on ? 4 : 5); }
    if (!wk) return; ::S s = state(); if (s != last) { last = s; out(s); }
}
/** The readings, in the form the phone already knows. While they come from here, the phone's part does not measure again. */
void remote::numbers() {
    if (!look || !wk || !g.s.cores) return; const Sensors& s = g.s; const float* v = s.v; ::S c = num("u", v[M_CPU], 1) + num("f", v[M_CCLK]) + num("t", v[M_CTEMP]) + num("p", v[M_CPWR]), k = num("u", v[M_GPU]) + num("t", v[M_GTEMP]) + num("f", v[M_GCLK]) + num("m", s.gpuMemClk) + num("p", v[M_GPWR], 1) + num("v", v[M_VRAM]) + num("vt", s.vramTotal) + num("fx", s.gpuClkMax);
    out("{\"t\":\"s\",\"c\":" + obj(c) + ",\"g\":" + obj(k) + num("r", v[M_RAM]) + num("rt", s.ramTotal) + num("fps", g.f.fps, 1) + num("ft", g.f.ft, 1) + num("low", g.f.low1, 1) + "}");
}
void remote::bye() { if (!wk) wk = work(); out("{\"t\":\"game\",\"run\":0,\"on\":0}"); tray(5); }
/** What the phone may do here. Anything else is ignored. */
bool remote::got(const COPYDATASTRUCT* c) {
    if (!c || c->dwData != 3 || !c->lpData || c->cbData > 4096) return false; J m; if (!J::parse(::S((char*)c->lpData, c->cbData), m) || m["t"].s != "game") return false; const ::S& d = m["do"].s; int v = m["v"].i();
    if (d == "on") { ui::perf(true); if (m["w"].i()) ui::show(true); } else if (d == "off") ui::perf(false); else if (d == "open") ui::show(true);
    else if (d == "item") { if (v < 0 || v >= B_COUNT) return false; boost::toggleItem(v); } else if (d == "ov") setOverlay(v != 0); else if (d == "most") ui::most(v != 0);
    else if (d == "save") { if ((v != 0) == g.prof.empty()) setProfile(v != 0); } else if (d == "drop") { std::wstring n = wide(m["s"].s); for (auto& p : profiles()) if (p == n) { dropProfile(p); break; } }
    else if (d == "test") { if (v && !test::running()) test::start(); else if (!v) test::stop(); } else if (d == "skip") test::skipRestart(); else return false;
    last.clear(); ui::repaint(); overlay::update(); remote::tick(); return true;
}
}
