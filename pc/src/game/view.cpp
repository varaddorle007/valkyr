// The window of gaming mode: a shaped metal panel. All of it is drawn here from plain shapes, no picture or skin files.
#include "draw.h"
#include <shellapi.h>
#include <commdlg.h>
#include <algorithm>
namespace hr {
void onTick(); void onSensors();

const MetricInfo MI[M_COUNT] = {
    { L"FPS", L"FPS", L"", C_FPS, 0 }, { L"Frame time", L"FRAME", L" ms", C_FPS, 0 }, { L"1% low", L"1%", L"", C_FPS, 0 },
    { L"GPU usage", L"GPU", L"%", C_GPU, 100 }, { L"GPU clock", L"GPU", L" MHz", C_GPU, 0 }, { L"GPU temperature", L"GPU", L"\x00B0", C_GPU, 100 }, { L"GPU power", L"GPU", L" W", C_GPU, 0 },
    { L"VRAM used", L"VRAM", L" MB", C_MEM, 0 }, { L"VRAM used by the game", L"VRAM", L" MB", C_MEM, 0 },
    { L"CPU usage", L"CPU", L"%", C_CPU, 100 }, { L"CPU clock", L"CPU", L" MHz", C_CPU, 0 }, { L"CPU temperature", L"CPU", L"\x00B0", C_CPU, 100 }, { L"CPU chip power", L"CPU", L" W", C_CPU, 0 },
    { L"RAM used", L"RAM", L" MB", C_RAM, 0 } };
std::wstring val(int m, float v, bool unit) { if (!ok(v)) return g.warm ? L"..." : L"n/a"; const wchar_t* u = unit ? MI[m].unit : L""; return m == M_FT ? fmt(L"%.1f%s", v, u) : fmt(L"%.0f%s", v, u); }
UINT heat(int m, float v) { if (m != M_GTEMP && m != M_CTEMP) return MI[m].col; float w = m == M_CTEMP ? 88.f : 80.f; return ok(v) && v >= w ? C_HOT : MI[m].col; }

enum { H_MIN = 1, H_CLOSE, H_ADMIN, H_PIN, H_RESET, H_ZOOM, H_LOGO, H_TAB = 10, H_PICK = 20, H_OVERLAY, H_POPAUTO = 30, H_POPBROWSE, H_POPAPP = 40, H_ITEM = 100, H_CORNER = 140, H_SIZE = 150, H_ALPHA = 160, H_HOTKEY = 170, H_DESK, H_NONE, H_BITEM = 200, H_PERF = 210, H_PROFILE, H_UNDO, H_TEST, H_SKIP, H_DELPROF = 220, H_ACT = 300, H_SL = 400, H_SM = 410, H_OCAPPLY = 420, H_OCRESET, H_OCAUTO, H_OCFIND, H_ADV = 430, H_RUN = 480, H_LOG, H_MOST, H_DEF, H_OMEN, H_OLD };
struct Hit { RF r; int id; };
static HWND w; static ID2D1DCRenderTarget* rt; static Gfx G; static std::vector<Hit> hits;
static HDC dcP, dcW; static HBITMAP bmP, bmW; static int pw, ph; static float K = 1; static bool plateDirty = true, queued = false;
static int hover = 0, tab = 0; static bool popup = false, recording = false;

// ---- the panel's shape, in units of 1/96 inch ----
static const float M = 12, W = 1060 + 2 * M, H = 724 + 2 * M, OX = M, OY = M, CX = OX + 530;
static const float L = OX + 40, R = OX + 1020, T = OY + 10, B = OY + 714, CUT = 30;
static const float DY = OY + 176, PX = L + 22, PW = R - L - 44, PY = OY + 306, PH = 344, CW = PW / 3;      // dial centre, lower panel, one column
static const float RAILT = OY + 168, TABH = 74, LRT = OY + 122, LTH = 63;       // right rail: 3 buttons, left rail: 7 tabs
static const int NTAB = 7; enum { P_MON, P_BOOST, P_CLOCK, P_ADV, P_TEST, P_OVER, P_PC }; static RF trk[2]; static int drag = -1; static int scrollTop = 0; static std::vector<BgApp> seen;
static float railT(bool l) { return l ? LRT : RAILT; } static float railH(bool l) { return l ? LTH * NTAB : TABH * 3; }
static bool inside(const RF& r, float x, float y) { return x >= r.left && x < r.right && y >= r.top && y < r.bottom; }
static int hitAt(float x, float y) { for (size_t i = hits.size(); i--;) if (inside(hits[i].r, x, y)) return hits[i].id; return 0; }
static bool hot(int id) { return hover == id; }
static void hit(RF r, int id) { hits.push_back({ r, id }); }
static float hget(const void* c, int i) { auto h = (const Hist*)c; int n = std::min(h->n, 120); return h->at(h->n - n + i); }
static float fget(const void* c, int i) { return ((const float*)c)[i]; }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static const int LAB = 3;                                          // the wide label font

// ---------------------------------------------------------------- static metalwork (drawn once, then reused) ----
typedef std::vector<PF> Poly;
static Poly body(float d) { float c = CUT - d * .586f; return { {L + c + d,T + d},{R - c - d,T + d},{R - d,T + c + d},{R - d,B - c - d},{R - c - d,B - d},{L + c + d,B - d},{L + d,B - c - d},{L + d,T + c + d} }; }
static Poly crestTop(float d) { return { {CX - 184 + d * 1.6f,OY + d},{CX + 184 - d * 1.6f,OY + d},{CX + 142 - d * .6f,OY + 50 - d},{CX - 142 + d * .6f,OY + 50 - d} }; }
static Poly crestBot(float d) { float y = OY + 724; return { {CX - 236 + d * .6f,y - 60 + d},{CX + 236 - d * .6f,y - 60 + d},{CX + 288 - d * 1.6f,y - d},{CX - 288 + d * 1.6f,y - d} }; }
static Poly rail(bool left, float d) {
    float h = railH(left), t = railT(left), b = t + h; Poly p = { {OX + 16 + d * .7f,t + d},{L + 18 - d,t - 12 + d * 1.2f},{L + 18 - d,b + 12 - d * 1.2f},{OX + 16 + d * .7f,b - d},{OX + d,b - 16 - d * .5f},{OX + d,t + 16 + d * .5f} };
    if (!left) for (auto& q : p) q.x = 2 * CX - q.x; return p;
}
static void metal(const Poly& p, float top, float bot, UINT a, UINT b, UINT c) { ID2D1PathGeometry* g = Gfx::geo(p, true); G.gradient(g, { 0,top }, { 0,bot }, { {0,a,1},{.32f,b,1},{1,c,1} }); g->Release(); }
static void edge(const Poly& p, float top, float bot, float w0, UINT a, float aa, UINT b, float ba) { ID2D1PathGeometry* g = Gfx::geo(p, true); G.gradient(g, { 0,top }, { 0,bot }, { {0,a,aa},{1,b,ba} }, w0); g->Release(); }
static void groove(float x0, float y0, float x1, float y1) { bool v = x0 == x1; G.line(x0, y0, x1, y1, 0, .75f, 1.4f); if (v) G.line(x0 + 1.4f, y0, x1 + 1.4f, y1, 0xFFFFFF, .10f); else G.line(x0, y0 + 1.4f, x1, y1 + 1.4f, 0xFFFFFF, .10f); }
static Poly chamfer(RF r, float c) { return { {r.left + c,r.top},{r.right,r.top},{r.right,r.bottom - c},{r.right - c,r.bottom},{r.left,r.bottom},{r.left,r.top + c} }; }
static void well(RF r, float c = 6, UINT col = 0x0B0D10) {         // a part cut into the metal: dark inside, shadow on top, light catching the lower edge
    Poly p = chamfer(r, c); ID2D1PathGeometry* g = Gfx::geo(p, true); G.gradient(g, { 0,r.top }, { 0,r.bottom }, { {0,0x050607,1},{.25f,col,1},{1,col + 0x050505,1} }); G.gradient(g, { 0,r.top }, { 0,r.bottom }, { {0,0x000000,1},{.6f,0x30363E,1},{1,0x5B646F,1} }, 1.2f); g->Release();
}
static void raised(RF r, float c, bool lit) {                      // a button standing out of the metal
    Poly p = chamfer(r, c); ID2D1PathGeometry* g = Gfx::geo(p, true); G.gradient(g, { 0,r.top }, { 0,r.bottom }, { {0,lit ? 0x4B535DU : 0x3B424AU,1},{1,lit ? 0x2B3138U : 0x20242AU,1} }); G.gradient(g, { 0,r.top }, { 0,r.bottom }, { {0,0x8A95A2,.8f},{1,0x0A0B0D,1} }, 1.1f); g->Release();
}
static void strip(PF a, PF b, UINT c, float k = 1) { for (float s : { 11.f, 7.f, 4.f }) G.line(a.x, a.y, b.x, b.y, c, .10f * k, s); G.line(a.x, a.y, b.x, b.y, c, k, 2.2f); }
static void label(const std::wstring& s, RF r, float size, UINT c, Al al = L_, float a = 1) { G.text(s, r, size, c, al, 400, LAB, a); }

/** Valkyr's three wings, the same shapes as on the phone. */
static void logo(float cx, float cy, float s) {
    static const float O[3][8] = { {7,13,50,86,50,77.5f,18.2f,21}, {24.5f,13,50,58,50,51.5f,31.2f,18.6f}, {38,13,50,34,50,29,41.6f,14.8f} }, I[3][10] = { {7,13,27.5f,23.5f,50,63.5f,50,77.5f,18.2f,21}, {24.5f,13,36,19,50,43.5f,50,51.5f,31.2f,18.6f}, {38,13,46.2f,17.2f,50,23.8f,50,29,41.6f,14.8f} };
    float k = s / 86, x = cx - 50 * k, y = cy - 49.5f * k; auto side = [&](const float* q, int n, UINT a, UINT b, float end) { for (int m = 0; m < 2; m++) { Poly t; for (int i = 0; i < n; i++) t.push_back({ x + (m ? 100 - q[2 * i] : q[2 * i]) * k, y + q[2 * i + 1] * k }); ID2D1PathGeometry* g = Gfx::geo(t, true); G.gradient(g, { 0,y + 13 * k }, { 0,y + end * k }, { {0,a,1},{1,b,1} }); g->Release(); } };
    for (int n = 0; n < 3; n++) { bool h = n == 2; side(I[n], 5, h ? 0xFF9572 : 0xFCFDFF, h ? 0xFF5A36 : 0xA8B4C4, O[n][3]); side(O[n], 4, h ? 0xEB5332 : 0xB0BBCA, h ? 0x993620 : 0x545F6F, O[n][3]); }
}
static void drawPlate() {
    float bot = OY + 724;
    for (int i = 9; i > 0; i--) { ID2D1PathGeometry* g = Gfx::geo(body(0), true); G.rt->DrawGeometry(g, G.col(0, .045f), i * 2.4f); g->Release(); }     // soft shadow around the case
    Poly p = body(0); metal(p, T, B, 0x454C55, 0x262B31, 0x15171B);
    { ID2D1PathGeometry* g = Gfx::geo(p, true); ID2D1Layer* ly = 0; G.rt->CreateLayer(&ly); G.rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), g), ly);     // brushed lines and one hard-edged reflection
        for (float x = L - 700; x < R; x += 4) G.line(x, B, x + 704, T, 0xFFFFFF, .018f, 1);
        ID2D1PathGeometry* s = Gfx::geo({ {L,T},{R - 330,T},{L + 250,OY + 306},{L,OY + 306} }, true); G.gradient(s, { L,T }, { L + 300,OY + 306 }, { {0,0xFFFFFF,.085f},{1,0xFFFFFF,.015f} }); s->Release(); G.rt->PopLayer(); ly->Release(); g->Release(); }
    edge(p, T, B, 3.f, 0x050607, 1, 0x050607, 1); edge(body(2.2f), T, B, 1.2f, 0xDDE6F0, .62f, 0x6A7480, .30f); edge(body(7), T, B, 1.4f, 0x000000, .55f, 0x000000, .55f); edge(body(8.2f), T, B, 1.f, 0xFFFFFF, .13f, 0xFFFFFF, .06f);
    for (bool l : { true, false }) { ID2D1PathGeometry* g = Gfx::geo(rail(l, 0), true); for (int i = 4; i > 0; i--) G.rt->DrawGeometry(g, G.col(0, .08f), i * 2.5f); g->Release(); }
    for (bool l : { true, false }) { Poly p = rail(l, 0); float t0 = railT(l), t1 = t0 + railH(l); metal(p, t0 - 12, t1 + 12, 0x30363D, 0x23282E, 0x16191D); edge(p, t0, t1, 2.f, 0x050607, 1, 0x050607, 1); edge(rail(l, 1.6f), t0, t1, 1.f, 0xB9C4D0, .5f, 0x59636E, .35f); }
    // badge on top, controls crest at the bottom
    p = crestTop(0); metal(p, OY, OY + 50, 0x565E68, 0x2A2F36, 0x121417); edge(p, OY, OY + 50, 3.f, 0x050607, 1, 0x050607, 1); edge(crestTop(2.2f), OY, OY + 50, 1.1f, 0xE8F0F8, .7f, 0x7A8591, .25f);
    p = crestBot(0); metal(p, bot - 60, bot, 0x464D56, 0x23282D, 0x101215); edge(p, bot - 60, bot, 3.f, 0x050607, 1, 0x050607, 1); edge(crestBot(2.2f), bot - 60, bot, 1.1f, 0xC9D3DE, .55f, 0x4A535D, .4f);
    { float n = Gfx::width(L"VALKYR", 20, 400, LAB), x = CX - (n + 36) / 2; logo(x + 13, OY + 24, 27); label(L"VALKYR", rc(x + 36, OY + 4, n + 20, 26), 20, C_TEXT); }
    // window buttons and the sensor lamps
    well(rc(R - 118, T + 15, 82, 28), 8); G.line(R - 77, T + 19, R - 77, T + 39, 0xFFFFFF, .12f);
    if (tab == 0) {
        ID2D1EllipseGeometry* e = 0; g_d2d->CreateEllipseGeometry(D2D1::Ellipse({ CX, DY }, 118, 118), &e); G.gradient(e, { 0,DY - 118 }, { 0,DY + 118 }, { {0,0x6E7884,1},{.5f,0x2B3037,1},{1,0x101215,1} }); e->Release();       // the round gauge: rim, then face
        g_d2d->CreateEllipseGeometry(D2D1::Ellipse({ CX, DY }, 112, 112), &e); G.gradient(e, { 0,DY - 112 }, { 0,DY + 112 }, { {0,0x040506,1},{1,0x171A1F,1} }); G.gradient(e, { 0,DY - 112 }, { 0,DY + 112 }, { {0,0x000000,1},{1,0x4C555F,1} }, 1.4f); e->Release();
        for (int i = 0; i < 5; i++) { float y = OY + 84 + 36 * i; well(rc(L + 92, y, 156, 24), 5); well(rc(L + 254, y, 64, 24), 5); well(rc(R - 352, y, 64, 24), 5); well(rc(R - 248, y, 156, 24), 5); }
    }
    RF q = tab == 0 ? rc(PX, PY, PW, PH) : rc(PX, OY + 70, PW, OY + 650 - OY - 70);        // the big framed area
    { Poly a = chamfer(q, 16); ID2D1PathGeometry* g = Gfx::geo(a, true); G.gradient(g, { 0,q.top }, { 0,q.bottom }, { {0,0x000000,.34f},{1,0x000000,.22f} }); G.gradient(g, { 0,q.top }, { 0,q.bottom }, { {0,0x000000,.9f},{1,0x000000,.7f} }, 2.f); g->Release(); a = chamfer(rc(q.left + 1.5f, q.top + 1.5f, q.right - q.left - 3, q.bottom - q.top - 3), 15); edge(a, q.top, q.bottom, 1.f, 0xFFFFFF, .16f, 0xFFFFFF, .30f); }
    if (tab == 0) {
        groove(PX + 4, PY + 36, PX + PW - 4, PY + 36); groove(PX + CW, PY + 6, PX + CW, PY + PH - 8); groove(PX + CW * 2, PY + 6, PX + CW * 2, PY + PH - 8);
        for (int c : { 0, 2 }) for (int i = 0; i < 6; i++) well(rc(PX + CW * c + 100, PY + 44 + 49 * i, CW - 114, 41), 5, 0x0D1013);
        float x = PX + CW + 12, wd = CW - 24; well(rc(x, PY + 44, wd, 32), 6); for (int i = 0; i < 3; i++) well(rc(x + (wd + 8) / 3 * i, PY + 98, (wd + 8) / 3 - 8, 26), 5); well(rc(x, PY + 146, wd, 76), 6, 0x0D1013); well(rc(x, PY + 244, wd, 76), 6, 0x0D1013);
        label(L"FRAME MS", rc(x, PY + 80, 90, 16), 9.5f, C_DIM, L_); label(L"1% LOW", rc(x + (wd + 8) / 3, PY + 80, 90, 16), 9.5f, C_DIM, L_); label(L"SCREEN HZ", rc(x + (wd + 8) / 3 * 2, PY + 80, 95, 16), 9.5f, C_DIM, L_);
    }
}
// ---------------------------------------------------------------- live parts ----
static const float A0 = 135, SW = 270;
static void segbar(RF r, float f, UINT c) {                        // slanted segments, brighter towards the end
    const int n = 26; float w0 = (r.right - r.left) / n; int on = ok(f) ? (int)ceilf(clamp01(f) * n - .001f) : 0; G.rt->SetTransform(D2D1::Matrix3x2F::Skew(-16, 0, { r.left, r.bottom }));
    for (int i = 0; i < n; i++) G.fill(rc(r.left + w0 * i, r.top, w0 - 1.8f, r.bottom - r.top), i < on ? c : 0xFFFFFF, i < on ? .35f + .65f * i / n + (i == on - 1 ? .2f : 0) : .055f); G.rt->SetTransform(D2D1::Matrix3x2F::Identity());
}
static void readout(int i, bool left, const wchar_t* name, float frac, int m, const std::wstring& num, const wchar_t* unit) {
    float y = OY + 84 + 36 * i, v = g.s.v[m]; UINT c = heat(m, v); float bx = left ? L + 92 : R - 248, dx = left ? L + 254 : R - 352, ux = dx + 69;
    label(name, left ? rc(L + 14, y, 72, 24) : rc(R - 86, y, 74, 24), 12.5f, C_TEXT, left ? R_ : L_, .88f); segbar(rc(bx + 8, y + 7, 141, 10), frac, c);
    G.text(ok(v) ? num : g.warm ? L"..." : L"n/a", rc(dx, y, 58, 24), 19, ok(v) ? (c == C_HOT ? C_HOT : C_TEXT) : C_FAINT, R_, 700); label(unit, rc(ux, y + 1, 36, 24), 10.5f, C_DIM, L_);
}
static float fpsScale() {
    float need = std::max((float)g.refresh * 1.08f, ok(g.h[M_FPS].mx) ? g.h[M_FPS].mx * 1.05f : 0);
    for (float s : { 75.f,100.f,150.f,200.f,250.f,300.f,400.f,500.f,750.f,1000.f,2000.f,4000.f }) if (s >= need) return s; return 10000;
}
static void dial() {
    float cx = CX, cy = DY, top = fpsScale(), f = g.f.fps; bool on = g.f.live; const int major = 5, minor = 5;
    G.arc(cx, cy, 103, A0, SW, 9, 0x23282E); if (on) { float a = clamp01(f / top); G.arc(cx, cy, 103, A0, SW * a, 9, C_GPU, .95f); }
    for (int i = 0; i <= major * minor; i++) { float a = A0 + SW * i / (major * minor); bool J = i % minor == 0; PF p = Gfx::pol(cx, cy, 95, a), q = Gfx::pol(cx, cy, J ? 85.f : 90.f, a); G.line(p.x, p.y, q.x, q.y, J ? C_TEXT : C_DIM, J ? .95f : .6f, J ? 1.8f : 1.f); if (J) { PF t = Gfx::pol(cx, cy, 73, a); G.text(fmt(L"%.0f", top * i / (major * minor)), rc(t.x - 18, t.y - 8, 36, 16), 11.5f, C_DIM, C_); } }
    float hz = A0 + SW * clamp01(g.refresh / top); PF h0 = Gfx::pol(cx, cy, 98, hz), h1 = Gfx::pol(cx, cy, 109, hz); G.line(h0.x, h0.y, h1.x, h1.y, C_CPU, 1, 3);                 // orange mark = the screen's refresh rate
    if (on) { float a = A0 + SW * clamp01(f / top); PF p = Gfx::pol(cx, cy, 60, a), q = Gfx::pol(cx, cy, 107, a); G.line(p.x, p.y, q.x, q.y, C_HOT, .25f, 7); G.line(p.x, p.y, q.x, q.y, C_HOT, 1, 3); }
    G.text(on ? val(M_FPS, f) : L"--", rc(cx - 60, cy - 36, 120, 60), on ? (f >= 1000 ? 40.f : 54.f) : 44.f, on ? C_TEXT : C_FAINT, C_, 700); label(L"FPS", rc(cx - 40, cy + 23, 80, 20), 14, C_DIM, C_);
    label(on ? g.f.api : L"NO GAME", rc(cx - 60, cy + 78, 120, 16), 9, C_DIM, C_);
}
static RF plot(RF r) { return D2D1::RectF(r.left + 5, r.top + 4, r.right - 5, r.bottom - 4); }
static void grid(RF r, int cols) { for (int i = 1; i < cols; i++) { float x = r.left + (r.right - r.left) * i / cols; G.line(x, r.top, x, r.bottom, 0xFFFFFF, .045f); } float y = (r.top + r.bottom) / 2; G.line(r.left, y, r.right, y, 0xFFFFFF, .045f); }
static void history(int col, int i, const wchar_t* name, int m) {
    const Hist& hs = g.h[m]; float v = g.s.v[m], x = PX + CW * col + 14, y = PY + 44 + 49 * i; bool big = m == M_VRAM || m == M_GVRAM || m == M_RAM; auto sh = [&](float q) { return big ? fmt(L"%.1f", q / 1024) : val(m, q, false); };
    label(name, rc(x, y + 4, 86, 18), 11.5f, C_TEXT);
    std::wstring s = m == M_GVRAM ? (!g.t.pid ? L"no game yet" : ok(v) ? fmt(L"%.1f GB", v / 1024) : L"unavailable") : ok(hs.mn) ? sh(hs.mn) + L" to " + sh(hs.mx) : L"unavailable"; G.text(s, rc(x, y + 21, 86, 16), 12, C_DIM);
    RF p = plot(rc(PX + CW * col + 100, y, CW - 114, 41)); grid(p, 6); float lo = 0, hi = MI[m].top; if (m == M_GTEMP || m == M_CTEMP) lo = 20;
    if (hi == 0) hi = (m == M_VRAM || m == M_GVRAM) ? g.s.vramTotal : m == M_RAM ? g.s.ramTotal : m == M_GPWR && ok(g.s.gpuPwrLimit) ? std::max(g.s.gpuPwrLimit, hs.mx) : hs.mx * 1.15f; if (ok(hi)) G.graph(p, std::min(hs.n, 120), lo, hi, heat(m, v), hget, &hs, 120, true);
}
static void threads() {
    const Sensors& s = g.s; float x = PX + CW * 2 + 14, y = PY + 44, mx = 0; for (int i = 0; i < s.cores; i++) if (ok(s.core[i])) mx = std::max(mx, s.core[i]);
    label(L"THREADS", rc(x, y + 4, 86, 18), 11.5f, C_TEXT); G.text(s.cores ? fmt(L"top one %.0f%%", mx) : L"unavailable", rc(x, y + 21, 86, 16), 12, C_DIM); if (!s.cores) return;
    RF p = plot(rc(PX + CW * 2 + 100, y, CW - 114, 41)); float bw = (p.right - p.left + 2) / s.cores;
    for (int i = 0; i < s.cores; i++) { float f = ok(s.core[i]) ? clamp01(s.core[i] / 100) : 0, X = p.left + bw * i; G.fill(rc(X, p.top, bw - 2, p.bottom - p.top), 0xFFFFFF, .05f); G.fill(rc(X, p.bottom - (p.bottom - p.top) * f, bw - 2, (p.bottom - p.top) * f), f > .9f ? C_HOT : C_CPU, .9f); }
}
// the game draws exactly as often as the screen while the graphics card still has room: something (V-Sync, nearly always) makes it wait for the screen
static bool atHz() { float f = g.f.fps, u = g.s.v[M_GPU]; return g.f.live && ok(f) && ok(u) && u < 90 && fabsf(f - g.refresh) < g.refresh * .015f && g.c.fpsCap == 0; }
static std::wstring capText() {
    std::wstring s; if (boost::needsAdmin()) s = L"This game needs admin"; else if (boost::needsRestart()) s = L"Reopen the game once"; else if (g.caps.nvMaxFps > 0 && !gameHasNv()) s = fmt(L"NVIDIA limit: %d FPS", g.caps.nvMaxFps); else if (g.caps.hzMax > g.refresh + 1) s = fmt(L"Screen at %d of %d Hz", g.refresh, g.caps.hzMax); else if (atHz()) s = fmt(L"Waits for the %d Hz screen", g.refresh); return s;
}
static void frames() {
    float x = PX + CW + 12, wd = CW - 24, bw = (wd + 8) / 3; bool a = g.c.pick.empty(), on = g.f.live; RF p = rc(x, PY + 44, wd, 32); if (hot(H_PICK) || popup) G.fill(rc(x + 3, p.top + 3, wd - 6, 26), 0xFFFFFF, .06f);
    label(a ? L"AUTO" : L"PICKED", rc(x + 10, p.top, 60, 32), 10, a ? C_GPU : C_HOT); G.text(g.t.pid ? g.t.exe : a ? L"follows the game in front" : g.c.pick + L" (not open)", rc(x + (a ? 52 : 66), p.top, wd - 92, 32), 15, g.t.pid ? C_TEXT : C_DIM, L_, 600); G.text(L"\xE70D", rc(p.right - 28, p.top, 20, 32), 10, C_DIM, C_, 400, 1); hit(p, H_PICK);
    auto num = [&](int i, const std::wstring& s, bool lit) { G.text(s, rc(x + bw * i, PY + 98, bw - 15, 26), 19, lit ? C_TEXT : C_FAINT, R_, 700); };
    num(0, on ? val(M_FT, g.f.ft, false) : L"--", on); num(1, on ? (ok(g.f.low1) ? val(M_LOW, g.f.low1, false) : L"...") : L"--", on && ok(g.f.low1)); num(2, fmt(L"%d", g.refresh), true);
    const Hist& fh = g.h[M_FPS]; label(fmt(L"FPS, %d MIN", g.c.period == 500 ? 1 : g.c.period / 500), rc(x, PY + 128, 120, 16), 9.5f, C_DIM); if (ok(fh.mn)) G.text(fmt(L"%.0f to %.0f", fh.mn, fh.mx), rc(x + wd - 140, PY + 128, 140, 16), 12, C_DIM, R_);
    RF q = plot(rc(x, PY + 146, wd, 76)); grid(q, 8); G.graph(q, std::min(fh.n, 120), 0, fpsScale(), C_FPS, hget, &fh, 120, true);
    label(L"EVERY FRAME", rc(x, PY + 226, 120, 16), 9.5f, C_DIM); G.text(L"flat is smooth, spikes are stutter", rc(x + wd - 200, PY + 226, 200, 16), 12, C_DIM, R_); RF z = plot(rc(x, PY + 244, wd, 76));
    const auto& v = g.f.recent; int n = (int)std::min<size_t>(v.size(), (size_t)(z.right - z.left)); const float* d = v.empty() ? nullptr : v.data() + v.size() - n; float hi = 0; for (int i = 0; i < n; i++) hi = std::max(hi, d[i]); float lim = std::max(20.f, hi * 1.15f);
    for (float ms : { 16.67f, 33.33f, 100.f }) if (on && ms < lim) { float yy = z.bottom - (z.bottom - z.top) * ms / lim; G.line(z.left, yy, z.right, yy, 0xFFFFFF, .10f); G.text(fmt(L"%.0f fps", 1000 / ms), rc(z.left + 2, yy - 13, 50, 13), 10, C_FAINT); }
    if (n > 1) G.graph(z, n, 0, lim, C_FPS, fget, d, n, false);
    if (!on && !g.etwErr && !g.exclusive) G.text(g.t.pid ? g.t.exe + L" is not drawing frames now" : a ? L"Open a game, it shows up by itself" : L"Waiting for " + g.c.pick, z, 13, C_DIM, C_);
    if (g.exclusive) G.text(L"Exclusive fullscreen: overlay can't show. Use Borderless.", z, 12.5f, C_HOT, C_, 600);
    if (g.etwErr) { bool perm = g.etwErr == ERROR_ACCESS_DENIED; G.text(perm ? L"Windows needs an admin OK to count frames" : fmt(L"FPS counting failed, Windows error %lu", g.etwErr), rc(z.left, z.top + 2, z.right - z.left, 24), 13, C_TEXT, C_, 600); if (perm) { RF b = rc(CX - 90, z.top + 32, 180, 28); raised(b, 6, hot(H_ADMIN)); G.text(L"Restart as administrator", b, 13, C_TEXT, C_, 600); hit(b, H_ADMIN); } }
}
static void columnHead(int c, const wchar_t* t, const std::wstring& sub, UINT col) { float x = PX + CW * c; label(t, rc(x + 14, PY + 3, 110, 32), 17, col); G.text(sub, rc(x + 90, PY + 4, CW - 104, 32), 13, C_DIM, R_); }
static void pageMonitor() {
    const Sensors& s = g.s; auto fr = [](float v, float t) { return ok(v) && ok(t) && t > 0 ? v / t : NA; }; const Hist* h = g.h; auto gb = [](float v) { return fmt(L"%.1f", v / 1024); };
    readout(0, true, L"LOAD", s.v[M_GPU] / 100, M_GPU, val(M_GPU, s.v[M_GPU], false), L"%"); readout(1, true, L"CLOCK", fr(s.v[M_GCLK], s.gpuClkMax), M_GCLK, val(M_GCLK, s.v[M_GCLK], false), L"MHZ"); readout(2, true, L"TEMP", s.v[M_GTEMP] / 100, M_GTEMP, val(M_GTEMP, s.v[M_GTEMP], false), L"\x00B0\x43");
    readout(3, true, L"POWER", fr(s.v[M_GPWR], s.gpuPwrLimit), M_GPWR, val(M_GPWR, s.v[M_GPWR], false), L"W"); readout(4, true, L"VRAM", fr(s.v[M_VRAM], s.vramTotal), M_VRAM, gb(s.v[M_VRAM]), L"GB");
    readout(0, false, L"LOAD", s.v[M_CPU] / 100, M_CPU, val(M_CPU, s.v[M_CPU], false), L"%"); readout(1, false, L"CLOCK", fr(s.v[M_CCLK], std::max(5100.f, h[M_CCLK].mx)), M_CCLK, val(M_CCLK, s.v[M_CCLK], false), L"MHZ"); readout(2, false, L"TEMP", s.v[M_CTEMP] / 100, M_CTEMP, val(M_CTEMP, s.v[M_CTEMP], false), L"\x00B0\x43");
    readout(3, false, L"POWER", fr(s.v[M_CPWR], std::max(65.f, h[M_CPWR].mx)), M_CPWR, val(M_CPWR, s.v[M_CPWR], false), L"W"); readout(4, false, L"RAM", fr(s.v[M_RAM], s.ramTotal), M_RAM, gb(s.v[M_RAM]), L"GB");
    dial(); columnHead(0, L"GPU", g.specs.gpu, C_GPU); columnHead(1, L"FRAMES", L"", C_TEXT); columnHead(2, L"CPU", g.specs.cpu, C_CPU);
    history(0, 0, L"LOAD", M_GPU); history(0, 1, L"CLOCK", M_GCLK); history(0, 2, L"TEMP", M_GTEMP); history(0, 3, L"POWER", M_GPWR); history(0, 4, L"VRAM", M_VRAM); history(0, 5, L"IN GAME", M_GVRAM);
    threads(); history(2, 1, L"LOAD", M_CPU); history(2, 2, L"CLOCK", M_CCLK); history(2, 3, L"TEMP", M_CTEMP); history(2, 4, L"POWER", M_CPWR); history(2, 5, L"RAM", M_RAM); frames();
}
// ---- overlay settings ----
static void check(float x, float y, float wd, const wchar_t* s, bool on, UINT c, int id) {
    RF r = rc(x, y, wd, 30); if (hot(id)) G.fill(r, 0xFFFFFF, .05f); well(rc(x + 8, y + 6, 18, 18), 4); if (on) { ID2D1PathGeometry* g1 = Gfx::geo(chamfer(rc(x + 11.5f, y + 9.5f, 11, 11), 2.5f), true); G.rt->FillGeometry(g1, G.col(c)); g1->Release(); }
    G.text(s, rc(x + 36, y, wd - 36, 30), 14.5f, on ? C_TEXT : C_DIM); hit(r, id);
}
static void seg(float x, float y, float wd, const std::vector<std::wstring>& v, int sel, int id) {
    float c = wd / v.size(); well(rc(x, y, wd, 34), 7); for (size_t i = 0; i < v.size(); i++) { RF r = rc(x + c * i, y, c, 34); bool s = (int)i == sel; if (s) raised(rc(r.left + 3, r.top + 3, c - 6, 28), 5, true); G.text(v[i], r, 13.5f, s ? C_GPU : hot(id + (int)i) ? C_TEXT : C_DIM, C_, 600); hit(r, id + (int)i); }
}
static void head(const wchar_t* s, float x, float y) { label(s, rc(x, y, 320, 22), 13, C_TEXT); }
static void pageOverlay() {
    float y = OY + 88, x = PX + 22; head(L"SHOW IN GAME", x, y); static const int order[] = { M_FPS, M_FT, M_LOW, -1, M_GPU, M_GTEMP, M_GCLK, M_GPWR, M_VRAM, M_CPU, M_CTEMP, M_CCLK, M_CPWR, M_RAM }; int i = 0;
    for (int m : order) { float yy = y + 30 + 34 * i++; if (m < 0) check(x - 8, yy, 230, L"Frame time graph", (g.c.items & ITEM_GRAPH) != 0, C_FPS, H_ITEM + 31); else check(x - 8, yy, 230, MI[m].name, (g.c.items >> m) & 1, MI[m].col, H_ITEM + m); }
    float x2 = x + 262, w2 = 300; head(L"CORNER", x2, y); seg(x2, y + 28, w2, { L"Top left", L"Top right", L"Low left", L"Low right" }, g.c.corner, H_CORNER);
    y += 84; head(L"SIZE", x2, y); seg(x2, y + 28, w2, { L"Small", L"Medium", L"Large" }, g.c.size, H_SIZE); y += 84; head(L"DARK BACKGROUND", x2, y); int al = g.c.alpha <= 10 ? 0 : g.c.alpha <= 50 ? 1 : g.c.alpha <= 80 ? 2 : 3; seg(x2, y + 28, w2, { L"None", L"Light", L"Medium", L"Solid" }, al, H_ALPHA);
    y += 84; head(L"KEYS TO SHOW OR HIDE", x2, y); RF b = rc(x2, y + 28, w2, 36); raised(b, 8, hot(H_HOTKEY) || recording); G.text(recording ? L"Press the new keys now, Esc to cancel" : hotkeyText(), b, 15, recording ? C_HOT : C_TEXT, C_, 600); hit(b, H_HOTKEY);
    if (!recording) G.text(g.hotkeyOk ? L"Click to change them" : L"Another app already uses these keys. Click to pick others.", rc(x2, y + 68, w2, 18), 13, g.hotkeyOk ? C_DIM : C_HOT);
    y += 104; check(x2 - 8, y, w2 + 8, L"Also show it on the desktop", g.c.onDesktop, C_FPS, H_DESK); G.text(L"The overlay is a normal see-through window on top of the game. It never touches the game itself. It can't show over exclusive fullscreen, so use Borderless or Windowed in the game's video settings.", rc(x2, y + 36, w2, 90), 13, C_DIM, L_, 400, 2);
    float x3 = x2 + w2 + 34, w3 = PX + PW - x3 - 20; y = OY + 88; head(L"PREVIEW", x3, y); if (!g.c.items) return; float ow, oh, k = g.c.size == 0 ? .8f : g.c.size == 1 ? 1.f : 1.25f; drawOverlay(G, 0, 0, k, &ow, &oh, true); if (ow > w3) { k *= w3 / ow; drawOverlay(G, 0, 0, k, &ow, &oh, true); }
    G.fill(rc(x3, y + 30, ow, oh), 0x59636F); drawOverlay(G, x3, y + 30, k, &ow, &oh, false);
}
static void button(RF r, const std::wstring& s, int id, UINT c);
static void pageSpecs() {
    float y = OY + 86, x = PX + 22, wd = PW - 44; head(L"WHAT IS HOLDING FPS BACK", x, y); y += 26; std::vector<std::wstring> v;
    if (g.caps.nvMaxFps > 0) v.push_back(fmt(L"NVIDIA's global \"Max frame rate\" is %d. Every game stops at %d FPS. Gaming mode lifts it while it is on.", g.caps.nvMaxFps, g.caps.nvMaxFps)); if (g.caps.vsyncForced) v.push_back(L"V-Sync is forced on for every game in NVIDIA's global settings, so FPS can't go over your screen's Hz.");
    if (g.caps.hzMax > g.refresh + 1) v.push_back(fmt(L"The screen runs at %d Hz but can do %d Hz. Gaming mode switches it while it is on.", g.refresh, g.caps.hzMax)); if (v.empty() && atHz()) v.push_back(fmt(L"This game waits for your %d Hz screen (V-Sync), the card has room left. MOST FPS on the ADVANCED page lifts it.", g.refresh)); if (v.empty()) v.push_back(L"Nothing found: no global FPS limit, and the screen is at its fastest setting.");
    for (auto& s : v) { bool good = v.size() == 1 && !atHz() && g.caps.nvMaxFps <= 0 && !g.caps.vsyncForced && g.caps.hzMax <= g.refresh + 1; G.fill(rc(x + 2, y + 11, 7, 7), good ? C_GPU : C_HOT); G.text(s, rc(x + 20, y, wd - 20, 28), 14.5f, C_TEXT); y += 28; }
    y += 12; head(L"THIS PC", x, y); y += 26; for (auto& r : g.specs.rows) { G.line(x, floorf(y) + .5f, x + wd, floorf(y) + .5f, 0xFFFFFF, .08f); G.text(r.first, rc(x, y, 170, 27), 14, C_DIM); G.text(r.second, rc(x + 180, y, wd - 180, 27), 15, C_TEXT); y += 27; }
    std::wstring n = L"FPS comes from Windows' own frame events, NVIDIA numbers from NVML, CPU temperature and power from the AMD driver already on this PC. This app adds no driver."; if (ok(g.s.vramReserved)) n += fmt(L" The NVIDIA driver also keeps %.0f MB of VRAM for itself, not counted in VRAM used.", g.s.vramReserved); G.text(n, rc(x, y + 6, wd, 40), 12.5f, C_DIM, L_, 400, 2);
    y = OY + 578; G.line(x, y - 8.5f, x + wd, y - 8.5f, 0xFFFFFF, .08f); static const bool old = !oldApp().empty(); head(old ? L"THE OLD HEADROOM" : L"GAMING MODE", x, y); y += 24;
    G.text(old ? L"Headroom is a part of Valkyr now, and your settings were taken over. The old app is still on this PC. You can remove it: it asks first and puts its own changes back." : g.c.stay ? L"It stays in memory (about 12 MB), because the overlay is to be shown in every game. Switch that off on the OVERLAY page, then it only runs while it is needed." : L"It only runs while this window is open, while it is switched on, or while one of your saved games runs. After that it takes no memory at all.", rc(x, y, wd - 210, 40), 14, C_TEXT, L_, 400, 2); if (old) button(rc(x + wd - 190, y, 190, 36), L"Remove old Headroom", H_OLD, C_DIM);
}
// ---- gaming mode ----
static UINT stateCol(int st) { return st == 2 || st == 3 ? C_HOT : st == 1 ? C_CPU : C_DIM; }
static void tick(float x, float y, bool on, UINT c) { well(rc(x, y, 18, 18), 4); if (on) { ID2D1PathGeometry* p = Gfx::geo(chamfer(rc(x + 3.5f, y + 3.5f, 11, 11), 2.5f), true); G.rt->FillGeometry(p, G.col(c)); p->Release(); } }
static void button(RF r, const std::wstring& s, int id, UINT c = C_TEXT) { raised(r, 7, hot(id)); G.text(s, r, 14, c, C_, 600); hit(r, id); }
static void pageBoost() {
    static const wchar_t* N[] = { L"Windows power mode", L"Screen speed", L"NVIDIA FPS limit", L"Game Mode", L"The game goes first", L"Other apps step back" }; boost::Row r[B_COUNT]; boost::status(r); bool on = boost::active();
    float x = PX + 22, y = OY + 84, wl = 430; head(L"WHAT GAMING MODE DOES", x, y); y += 26;
    for (int i = 0; i < B_COUNT; i++, y += 44) { RF q = rc(x - 8, y, wl + 8, 42); if (hot(H_BITEM + i)) G.fill(q, 0xFFFFFF, .05f); bool w = (g.c.boost >> i & 1) != 0; tick(x, y + 12, w, on && r[i].st == 2 ? C_HOT : C_GPU); G.text(N[i], rc(x + 30, y + 3, wl - 30, 20), 15.5f, w ? C_TEXT : C_DIM, L_, 600); G.text(w ? r[i].text : L"Left as it is", rc(x + 30, y + 21, wl - 30, 18), 13, w ? stateCol(r[i].st) : C_FAINT); hit(q, H_BITEM + i); }
    y += 4; std::wstring m; bool bad = true; if (boost::needsAdmin()) m = L"This game runs as administrator, so Windows only lets an administrator put it first."; else if (boost::needsRestart()) m = L"Close the game and open it again once. NVIDIA reads its FPS limit only when a game starts."; else if (boost::battery()) m = L"Running on battery. Plug in the charger: a laptop holds the graphics card far back without it."; else { m = boost::message(); bad = false; } static const bool omen = [] { for (auto& r : g.specs.rows) if (r.second.find(L"Victus") != std::wstring::npos || r.second.find(L"OMEN") != std::wstring::npos) return true; return false; }(); bool hp = m.empty() && omen; if (hp) { m = L"HP's own Performance and fan setting is separate, Valkyr can't change it."; button(rc(x + wl - 116, y + 2, 116, 30), L"Open OMEN", H_OMEN, C_CPU); }
    G.text(m, rc(x, y, hp ? wl - 130 : wl, 36), 13.5f, bad ? C_HOT : C_DIM, L_, bad ? 600 : 400, 2); y += 42; if (boost::needsAdmin()) { button(rc(x, y, 210, 28), L"Restart as administrator", H_ADMIN); }
    y = OY + 436; groove(x, y - 8, x + wl, y - 8); bool has = !g.prof.empty(); std::wstring e = has ? g.prof : g.t.pid ? g.t.exe : L"";
    head(e.empty() ? L"THIS GAME" : L"THIS GAME:", x, y); if (!e.empty()) G.text(e, rc(x + 104, y, wl - 104, 22), 15, C_GPU, L_, 600); y += 26;
    if (e.empty()) G.text(L"Open a game and it shows up here. You can then save its own settings.", rc(x, y, wl, 24), 13.5f, C_DIM);
    else { RF q = rc(x - 8, y, wl + 8, 30); if (hot(H_PROFILE)) G.fill(q, 0xFFFFFF, .05f); tick(x, y + 6, has, C_GPU); G.text(L"Turn on by itself every time this game opens", rc(x + 30, y, wl - 30, 30), 15, has ? C_TEXT : C_DIM, L_, 600); hit(q, H_PROFILE); }
    G.text(L"Also saves this game's own overlay and boost choices, tells Windows to use the fast graphics card for it, and lifts the NVIDIA limit for it alone. Those last two start with the game's next launch and stay until you untick this.", rc(x, y + 30, wl, 56), 12.5f, C_DIM, L_, 400, 2);
    y = OY + 556; auto pr = profiles(); if (!pr.empty()) { label(L"SAVED GAMES, CLICK TO REMOVE", rc(x, y, wl, 16), 9.5f, C_DIM); float cx = x; y += 19; for (int i = 0; i < (int)pr.size() && i < 6; i++) { float w = Gfx::width(pr[i], 13, 600) + 34; if (cx + w > x + wl) break; RF q = rc(cx, y, w, 25); raised(q, 5, hot(H_DELPROF + i)); G.text(pr[i], rc(cx + 9, y, w, 25), 13, hot(H_DELPROF + i) ? C_HOT : C_TEXT, L_, 600); G.text(L"\xE8BB", rc(cx + w - 22, y, 16, 25), 8, C_DIM, C_, 400, 1); hit(q, H_DELPROF + i); cx += w + 6; } }
    button(rc(x, OY + 608, 250, 32), L"Put everything back, saved games too", H_UNDO);
    // the other apps
    static ULONGLONG at = 0; if (GetTickCount64() - at > 1900) { at = GetTickCount64(); boost::scan(); } const auto& all = boost::apps(); const int rows = 15; scrollTop = std::max(0, std::min(scrollTop, (int)all.size() - rows)); float xr = x + wl + 34, wr = PX + PW - xr - 20, sx = xr + wr - 168; y = OY + 84; groove(xr - 18, OY + 84, xr - 18, OY + 640);
    head(L"OTHER OPEN APPS", xr, y); label(L"CPU", rc(sx - 116, y + 3, 40, 18), 9.5f, C_DIM, R_); label(L"RAM", rc(sx - 66, y + 3, 54, 18), 9.5f, C_DIM, R_); label(L"IN GAMING MODE", rc(sx - 4, y + 3, 172, 18), 9.5f, C_DIM, C_); y += 28; seen.clear(); static const wchar_t* AN[] = { L"Leave", L"Slow", L"Close" };
    for (int i = scrollTop; i < (int)all.size() && i < scrollTop + rows; i++, y += 31) { const BgApp& a = all[i]; int n = (int)seen.size(), act = boost::act(a); if (act == A_CLOSE && !a.window) act = A_SLOW; seen.push_back(a); if (n) G.line(xr, y - 1.5f, xr + wr, y - 1.5f, 0xFFFFFF, .05f); G.text(a.name, rc(xr, y, sx - xr - 118, 28), 14, C_TEXT); G.text(fmt(L"%.1f%%", a.cpu), rc(sx - 116, y, 40, 28), 13.5f, a.cpu >= 2 ? C_CPU : C_DIM, R_); G.text(a.mb >= 1000 ? fmt(L"%.1f GB", a.mb / 1024) : fmt(L"%.0f MB", a.mb), rc(sx - 72, y, 60, 28), 13.5f, a.mb >= 1000 ? C_CPU : C_DIM, R_);
        well(rc(sx, y + 2, 168, 24), 5); for (int k = 0; k < 3; k++) { RF q = rc(sx + 56 * k, y + 2, 56, 24); bool can = k < 2 || a.window; int id = H_ACT + n * 3 + k; if (k == act) raised(rc(q.left + 2, q.top + 2, 52, 20), 4, true); G.text(AN[k], q, 12.5f, k == act ? (k == 0 ? C_TEXT : k == 1 ? C_GPU : C_HOT) : can ? (hot(id) ? C_TEXT : C_DIM) : 0x3A424C, C_, 600); if (can) hit(q, id); } }
    if ((int)all.size() > rows) { float h = 31.f * rows, t = OY + 112 + h * scrollTop / all.size(); G.fill(rc(xr + wr + 6, OY + 112, 3, h), 0xFFFFFF, .06f); G.fill(rc(xr + wr + 6, t, 3, h * rows / all.size()), C_GPU, .8f); }
    G.text(L"Slow is Windows' own efficiency mode. Close presses the app's X for you and opens it again afterwards. Windows, security, sound and mouse programs are never touched.", rc(xr, OY + 584, wr, 54), 12.5f, C_DIM, L_, 400, 2);
}
// ---- before and after ----
static void pageTest() {
    const TestState& t = test::state(); bool run = test::running(); float x = PX + 22, y = OY + 84, wl = 300; head(L"BEFORE AND AFTER", x, y); y += 30;
    static const wchar_t* S[] = { L"Open your game and stand in one spot. A spot that always looks the same is best.", L"Press START, then go back to the game.", L"30 seconds are recorded with gaming mode off.", L"If NVIDIA's limit was on, you are asked to close and open the game once.", L"30 seconds are recorded with gaming mode on." };
    for (int i = 0; i < 5; i++) { G.text(fmt(L"%d", i + 1), rc(x, y, 20, 38), 20, C_GPU, L_, 700); G.text(S[i], rc(x + 26, y, wl - 26, 38), 13.5f, C_TEXT, L_, 400, 2); y += 45; } y += 6;
    G.text(L"Don't move, and don't change the game's settings in between. The gain depends on the game. It is often small when the graphics card is already the limit.", rc(x, y, wl, 56), 12.5f, C_DIM, L_, 400, 2); y += 66;
    if (run || g.t.pid) button(rc(x, y, wl, 38), run ? L"STOP THE TEST" : L"START with " + g.t.exe, H_TEST, run ? C_HOT : C_GPU); else { well(rc(x, y, wl, 38), 7); G.text(L"Open a game first", rc(x, y, wl, 38), 14, C_DIM, C_); } y += 52;
    if (run) { std::wstring s = test::line(); if (!s.compare(0, 6, L"TEST: ")) { s = s.substr(6); s[0] = towupper(s[0]); } G.text(s, rc(x, y, wl, 26), 17, C_HOT, L_, 700); G.text(t.redo ? L"You left the game, so that part starts again." : L"The overlay in the game shows the same countdown.", rc(x, y + 26, wl, 20), 13, C_DIM); if (t.st == T_RESTART) button(rc(x, y + 54, wl, 30), L"Skip, test without closing it", H_SKIP); }
    float xr = x + wl + 40, wr = PX + PW - xr - 24; groove(xr - 20, OY + 84, xr - 20, OY + 636); y = OY + 84; head(L"RESULT", xr, y); if (!t.game.empty()) G.text(t.game, rc(xr + 90, y, wr - 90, 22), 15, C_DIM, R_); y += 34; float c0 = wr * .34f, cw = (wr - c0) / 3; bool A = ok(t.a.fps), Bb = ok(t.b.fps);
    label(L"MODE OFF", rc(xr + c0, y, cw - 14, 18), 11, C_DIM, R_); label(L"MODE ON", rc(xr + c0 + cw, y, cw - 14, 18), 11, C_HOT, R_); label(L"CHANGE", rc(xr + c0 + cw * 2, y, cw - 6, 18), 11, C_DIM, R_); y += 24;
    struct Ln { const wchar_t* n; float a, b, d, noise; const wchar_t* f; bool up; } L3[] = { { L"Average FPS", t.a.fps, t.b.fps, t.dFps, t.nFps, L"%.1f", true }, { L"1% low", t.a.low, t.b.low, t.dLow, t.nLow, L"%.1f", true }, { L"Frame time, ms", t.a.ft, t.b.ft, t.b.ft - t.a.ft, ok(t.nFps) && A ? t.a.ft * t.nFps / t.a.fps : NA, L"%.2f", false } };
    for (auto& l : L3) { well(rc(xr + c0, y, cw - 8, 42), 6); well(rc(xr + c0 + cw, y, cw - 8, 42), 6); G.text(l.n, rc(xr, y, c0, 42), 16, C_TEXT, L_, 600); auto sh = [&](float v, float cx) { G.text(ok(v) ? fmt(l.f, v) : L"--", rc(cx, y, cw - 20, 42), 27, ok(v) ? C_TEXT : C_FAINT, R_, 700); }; sh(l.a, xr + c0); sh(l.b, xr + c0 + cw);
        bool real = ok(l.d) && ok(l.noise) && fabsf(l.d) > l.noise; G.text(!ok(l.d) ? L"--" : !real ? L"same" : fmt(l.f[2] == L'2' ? L"%+.2f" : L"%+.1f", l.d), rc(xr + c0 + cw * 2, y, cw - 6, 42), 20, !real ? C_DIM : (l.d > 0) == l.up ? C_GPU : C_HOT, R_, 700); y += 50; }
    y += 8; G.text(!t.verdict.empty() ? t.verdict : run ? L"Recording. The result comes at the end." : L"No test yet.", rc(xr, y, wr, 56), 15, t.verdict.empty() ? C_DIM : C_TEXT, L_, 600, 2); y += 66;
    label(L"FPS IN EVERY SECOND", rc(xr, y, 200, 16), 9.5f, C_DIM); label(L"MODE OFF", rc(xr + wr - 190, y, 90, 16), 9.5f, C_TEXT, R_); label(L"MODE ON", rc(xr + wr - 90, y, 90, 16), 9.5f, C_HOT, R_); y += 20; RF fr = rc(xr, y, wr, OY + 636 - y); well(fr, 8, 0x0D1013); RF p = D2D1::RectF(fr.left + 40, fr.top + 10, fr.right - 10, fr.bottom - 10); float hi = 0, lo = 1e9f; for (auto v : { &t.a.sec, &t.b.sec }) for (float f : *v) { hi = std::max(hi, f); lo = std::min(lo, f); }
    if (hi > 0) { float pad = std::max((hi - lo) * .25f, hi * .05f); hi += pad; lo = std::max(0.f, lo - pad); for (int i = 0; i <= 2; i++) { float yy = p.bottom - (p.bottom - p.top) * i / 2; G.line(p.left, yy, p.right, yy, 0xFFFFFF, .08f); G.text(fmt(L"%.0f", lo + (hi - lo) * i / 2), rc(fr.left, yy - 8, 34, 16), 11.5f, C_DIM, R_); }
        G.graph(p, (int)t.a.sec.size(), lo, hi, C_TEXT, fget, t.a.sec.data(), std::max<int>(2, (int)t.a.sec.size()), false); G.graph(p, (int)t.b.sec.size(), lo, hi, C_HOT, fget, t.b.sec.data(), std::max<int>(2, (int)t.b.sec.size()), false); } else G.text(L"The two recordings are drawn here", fr, 13, C_FAINT, C_); (void)Bb;
}
// ---- overclock ----
static void slide(int i, float x) { RF t = trk[i]; if (t.right <= t.left || oc::view().finding) return; int lo = i ? oc::MEM_LO : oc::CORE_LO, hi = i ? oc::MEM_HI : oc::CORE_HI, st = i ? 10 : 5; float f = clamp01((x - t.left) / (t.right - t.left)); int v = (int)roundf((lo + f * (hi - lo)) / st) * st; if (abs(v) < (hi - lo) / 45) v = 0; (i ? g.c.ocMem : g.c.ocCore) = v; ui::repaint(); }
static void ocRow(int i, float x, float y, float wl, const wchar_t* name, int v, int nowV, bool can) {
    int lo = i ? oc::MEM_LO : oc::CORE_LO, hi = i ? oc::MEM_HI : oc::CORE_HI; UINT c = i ? C_CPU : C_GPU; label(name, rc(x, y, 190, 24), 12.5f, C_TEXT); G.text(!can && !nowV ? L"" : nowV ? fmt(L"card is at %+d now", nowV) : std::wstring(L"card is at normal now"), rc(x + 130, y, 140, 24), 13, nowV ? C_HOT : C_DIM, R_);
    well(rc(x + wl - 148, y - 2, 104, 28), 5); G.text(fmt(v ? L"%+d" : L"%d", v), rc(x + wl - 148, y - 2, 96, 28), 21, v ? C_TEXT : C_DIM, R_, 700); label(L"MHZ", rc(x + wl - 38, y, 40, 24), 10.5f, C_DIM);
    for (int k = 0; k < 2; k++) { RF b = rc(k ? x + wl - 30 : x, y + 32, 30, 28); raised(b, 5, hot(H_SM + i * 2 + k)); G.text(k ? L"+" : L"\x2013", b, 18, C_TEXT, C_, 600); if (can) hit(b, H_SM + i * 2 + k); }
    RF t = trk[i] = rc(x + 50, y + 32, wl - 100, 28); auto at = [&](int q) { return t.left + (t.right - t.left) * (q - lo) / (hi - lo); }; well(rc(t.left - 8, y + 41, t.right - t.left + 16, 10), 3); float z = at(0), k = at(v); G.fill(rc(std::min(z, k), y + 43.5f, fabsf(k - z), 5), c, .9f);
    for (int q : { lo, 0, hi }) { G.line(at(q), y + 54, at(q), y + 60, 0xFFFFFF, .25f); G.text(q ? fmt(L"%+d", q) : L"normal", rc(at(q) - 30, y + 60, 60, 15), 11.5f, C_FAINT, C_); }
    raised(rc(k - 8, y + 33, 16, 26), 4, hot(H_SL + i) || drag == i); G.line(k, y + 38, k, y + 54, c, 1, 2); if (can) hit(rc(t.left - 8, t.top, t.right - t.left + 16, 28), H_SL + i);
}
static void pageClocks() {
    oc::View v = oc::view(); const Sensors& s = g.s; float x = PX + 22, y = OY + 84, wl = 430; bool busy = v.finding || v.waiting, same = v.core == g.c.ocCore && v.mem == g.c.ocMem; head(L"GRAPHICS CARD CLOCKS", x, y);
    ocRow(0, x, OY + 120, wl, L"CORE CLOCK", g.c.ocCore, v.core, v.can && !busy); ocRow(1, x, OY + 206, wl, L"MEMORY CLOCK", g.c.ocMem, v.mem, v.can && !busy); y = OY + 294; groove(x, y, x + wl, y); y += 8;
    auto lock = [&](const wchar_t* n, const std::wstring& a) { G.text(L"\xE72E", rc(x, y, 18, 26), 12, C_FAINT, C_, 400, 1); label(n, rc(x + 26, y, 150, 26), 11, C_DIM); G.text(a, rc(x + 150, y, wl - 150, 26), 13.5f, C_DIM, R_); y += 27; };
    lock(L"POWER LIMIT", (ok(s.gpuPwrLimit) ? fmt(L"%.0f W now, ", s.gpuPwrLimit) : L"") + std::wstring(L"set by the laptop, can't be changed")); lock(L"HEAT LIMIT", (ok(s.gpuHeatLimit) ? fmt(L"%.0f\x00B0, ", s.gpuHeatLimit) : L"") + std::wstring(L"set by the laptop, can't be changed")); lock(L"VOLTAGE", L"never touched by Headroom"); y += 6;
    { RF q = rc(x - 8, y, wl + 8, 30); if (hot(H_OCAUTO)) G.fill(q, 0xFFFFFF, .05f); tick(x, y + 6, g.c.ocAuto, C_GPU); G.text(L"Use this overclock whenever gaming mode is on", rc(x + 30, y, wl - 30, 30), 15, g.c.ocAuto ? C_TEXT : C_DIM, L_, 600); hit(q, H_OCAUTO); } y += 40;
    bool canApply = v.can && !busy && !(v.on && same); RF b1 = rc(x, y, wl / 2 - 5, 36), b2 = rc(x + wl / 2 + 5, y, wl / 2 - 5, 36); if (canApply) button(b1, L"APPLY", H_OCAPPLY, C_GPU); else { well(b1, 7); G.text(v.on && same ? L"APPLIED" : L"APPLY", b1, 14, C_FAINT, C_, 600); }
    if (v.on || v.core || v.mem) button(b2, L"BACK TO NORMAL", H_OCRESET, C_HOT); else { well(b2, 7); G.text(L"BACK TO NORMAL", b2, 14, C_FAINT, C_, 600); } y += 44;
    std::wstring m = !v.can ? L"This graphics card or its driver does not allow clock changes." : !v.msg.empty() ? v.msg : v.finding ? L"The test below is changing the clocks now." : v.on ? fmt(L"Overclocked: core %+d MHz, memory %+d MHz.", v.core, v.mem) : v.core || v.mem ? L"These clocks were not set by Valkyr just now. Another program may have done it." : L"The card runs at its normal clocks."; G.text(m, rc(x, y, wl, 40), 14, v.on ? C_GPU : v.msg.empty() ? C_DIM : C_TEXT, L_, 600, 2); y += 46;
    G.text(L"NVIDIA only lets an administrator change clocks, so Windows asks you once. The clocks go back to normal when gaming mode ends, even after a crash, and after every restart. Too high makes games crash or the screen go black for a moment: press BACK TO NORMAL and go lower. Your processor is locked by AMD, so there is no CPU overclock here.", rc(x, y, wl, 92), 12.5f, C_DIM, L_, 400, 2);
    // right side: what limits the card, and the finder
    float xr = x + wl + 34, wr = PX + PW - xr - 20; groove(xr - 18, OY + 84, xr - 18, OY + 640); y = OY + 84; head(L"WHAT HOLDS THE CARD BACK NOW", xr, y); y += 30;
    bool pw = (s.why & 0x8C) != 0, ht = (s.why & 0x60) != 0, idle = (s.why & 1) != 0; auto lmp = [&](float cx, const wchar_t* n, bool lit, UINT c) { G.rt->FillEllipse(D2D1::Ellipse({ cx + 7, y + 11 }, 7.5f, 7.5f), G.col(lit ? c : 0x000000, lit ? .3f : .4f)); G.rt->FillEllipse(D2D1::Ellipse({ cx + 7, y + 11 }, 4, 4), G.col(lit ? c : 0x3A424C)); label(n, rc(cx + 22, y, 90, 22), 11, lit ? C_TEXT : C_DIM); };
    lmp(xr, L"POWER", s.whyOk && pw, C_HOT); lmp(xr + 105, L"HEAT", s.whyOk && ht, C_HOT); lmp(xr + 195, L"NOTHING", s.whyOk && !pw && !ht, C_GPU); y += 28;
    G.text(!s.whyOk ? L"The driver does not say." : ht ? L"The card slows itself down to stay cool. More air helps more than an overclock: raise the back of the laptop, set the fans to max in OMEN Gaming Hub." : pw ? L"The card already uses all the power the laptop gives it. An overclock can still help: a bit more speed from the same power." : idle ? L"It is resting. Open a game to see what limits it." : L"No limit is reached right now.", rc(xr, y, wr, 56), 13.5f, C_DIM, L_, 400, 2); y += 62;
    { const struct { const wchar_t* n; std::wstring t; } W[] = { { L"CORE", ok(s.v[M_GCLK]) ? fmt(L"%.0f", s.v[M_GCLK]) : g.warm ? L"..." : L"n/a" }, { L"MEMORY", ok(s.gpuMemClk) ? fmt(L"%.0f", s.gpuMemClk) : g.warm ? L"..." : L"n/a" }, { L"TEMP", ok(s.v[M_GTEMP]) ? fmt(L"%.0f\x00B0", s.v[M_GTEMP]) : g.warm ? L"..." : L"n/a" }, { L"WATTS", ok(s.v[M_GPWR]) ? fmt(L"%.0f", s.v[M_GPWR]) : g.warm ? L"..." : L"n/a" } }; float cw = (wr + 8) / 4; for (int i = 0; i < 4; i++) { label(W[i].n, rc(xr + cw * i, y, cw, 14), 9.5f, C_DIM); well(rc(xr + cw * i, y + 16, cw - 8, 28), 5); G.text(W[i].t, rc(xr + cw * i, y + 16, cw - 16, 28), 19, C_TEXT, R_, 700); } } y += 58;
    groove(xr, y, xr + wr, y); y += 10; head(L"FIND A SAFE OVERCLOCK FOR ME", xr, y); y += 26; int st = v.stage; bool done = st == oc::F_DONE && !busy;
    G.text(L"Raises the clocks step by step. At each step the card does heavy maths and every answer is checked. It stops at the first mistake, goes back a safe distance and checks that again. About 4 minutes. Save your work and close games first: at the last step the screen can go black for a moment.", rc(xr, y, wr, 76), 12.5f, C_DIM, L_, 400, 2); y += 82;
    RF fb = rc(xr, y, wr, 34); if (busy) button(fb, L"STOP", H_OCFIND, C_HOT); else if (v.can && !g.f.live) button(fb, L"START THE TEST", H_OCFIND, C_GPU); else { well(fb, 7); G.text(g.f.live ? L"Close the game first" : L"Not possible on this card", fb, 14, C_FAINT, C_, 600); } y += 42;
    std::wstring l = v.finding ? (st == oc::F_BASE ? std::wstring(L"Measuring the normal speed") : st == oc::F_CORE ? fmt(L"Core clock, now at %+d MHz", v.core) : st == oc::F_MEM ? fmt(L"Memory clock, now at %+d MHz", v.mem) : fmt(L"Last long check: core %+d, memory %+d", v.core, v.mem)) + fmt(L". Up to %d:%02d left.", v.left / 60, v.left % 60) : done && !g.c.ocCore && !g.c.ocMem ? L"No safe overclock was found on this card. It stays at normal clocks." : done ? fmt(L"Safe here: core %+d, memory %+d MHz. The same work ran %+.1f%% faster on the core and %+.1f%% in memory.", g.c.ocCore, g.c.ocMem, v.gainCore, v.gainMem) : L"No test yet.";
    G.text(l, rc(xr, y, wr, 38), 14, done || v.finding ? C_TEXT : C_DIM, L_, 600, 2); y += 44; RF f = rc(xr, y, wr, OY + 638 - y); well(f, 8, 0x0D1013); if (!v.n) { G.text(L"Every step is drawn here", f, 13, C_FAINT, C_); return; }
    float bw = std::min(30.f, (f.right - f.left - 16) / v.n), bx = f.left + 8, bot = f.bottom - 20, top = f.top + 8; float base[2] = { 0,0 }; for (int i = 0; i < v.n; i++) { const oc::Step& q = v.step[i]; if (!q.off && !base[q.mem]) base[q.mem] = q.score; float h = base[q.mem] > 0 && q.score > 0 ? clamp01((q.score / base[q.mem] - .94f) / .2f) : 1; UINT c = !q.good ? C_HOT : q.mem ? C_CPU : C_GPU; float hh = std::max(3.f, (bot - top) * h); G.fill(rc(bx + bw * i + 1.5f, bot - hh, bw - 3, hh), c, q.good ? .85f : .55f); G.text(q.off ? fmt(L"%d", q.off) : q.mem ? L"MEM" : L"CORE", rc(bx + bw * i - 4, bot + 2, bw + 8, 14), 9.5f, C_DIM, C_); }
}
// ---- advanced choices ----
static std::vector<int> capList() { int top = std::max(g.caps.hzMax, g.refresh); std::vector<int> v = { 0 }; if (top > 64) v.push_back(top - 4); for (int q : { 120, 90, 60, 45, 30 }) if (q < top - 4 && v.size() < 5) v.push_back(q); return v; }
static std::wstring nowIs[5];                                      // what the PC has right now, so a choice that changes nothing can be seen
static void advNow() {
    unsigned v; bool game = gameHasNv(); for (auto& t : nowIs) t.clear(); if (!game && nv::present()) {
        nowIs[0] = g.caps.nvMaxFps > 0 ? fmt(L"now %d FPS", g.caps.nvMaxFps) : L"now no limit"; nowIs[1] = !nv::get(0x00A879CF, v) || v == 0x60925292 ? L"now the game decides" : v == 0x08416747 ? L"now off" : v == 0x47814940 ? L"now on" : L"now a special NVIDIA mode";
        nowIs[2] = !nv::get(0x007BA09E, v) || !v ? L"now the game decides" : v == 1 ? L"now on" : fmt(L"now %u frames ahead", v); nowIs[3] = !nv::get(0x00CE2691, v) || !v ? L"now normal" : v == 0xA ? L"now faster" : v == 0x14 ? L"now fastest" : L"now extra sharp"; }
    int t = boost::turboNow(); if (t >= 0) nowIs[4] = t == 0 ? L"now off" : t == 2 ? L"now full" : L"now on";
}
static void advSet(int row, int k) {
    Config& c = g.c; if (row == 6) { static const int P[] = { 500, 1000, 2000 }; if (k < 3) { c.period = P[k]; sensors::period(c.period); for (auto& h : g.h) h = Hist(); saveConfig(); } return; }
    if (row == 0) { auto v = capList(); if (k < (int)v.size()) c.fpsCap = v[k]; } else (row == 1 ? c.vsync : row == 2 ? c.lat : row == 3 ? c.tex : row == 4 ? c.turbo : c.prio) = k; boost::advChanged(); advNow();
}
static void pageAdvanced() {
    const Config& c = g.c; float x = PX + 22, y = OY + 84, wd = PW - 44; bool on = boost::active(); static bool was = false; if (on != was) { was = on; advNow(); } head(L"USED WHILE GAMING MODE IS ON", x, y); if (!g.prof.empty()) G.text(L"saved for " + g.prof, rc(x + 330, y, wd - 640, 22), 14, C_GPU, L_, 600);
    { bool most = !c.fpsCap && c.vsync == 1 && !c.lat && c.tex == 2 && c.turbo == 1, def = !c.fpsCap && !c.vsync && !c.lat && !c.tex && !c.turbo && !c.prio; RF a = rc(x + wd - 300, y - 5, 146, 28), b = rc(x + wd - 146, y - 5, 146, 28); if (most) { well(a, 6); G.text(L"MOST FPS IS SET", a, 13, C_GPU, C_, 600); } else button(a, L"MOST FPS", H_MOST, C_HOT); if (def) { well(b, 6); G.text(L"DEFAULTS", b, 13, C_FAINT, C_, 600); } else button(b, L"DEFAULTS", H_DEF); } y += 28;
    std::vector<std::wstring> caps; int sel = -1; { auto v = capList(); for (int i = 0; i < (int)v.size(); i++) { caps.push_back(v[i] ? fmt(L"%d", v[i]) : L"No limit"); if (v[i] == c.fpsCap) sel = i; } }
    struct Rw { const wchar_t* n, * d; std::vector<std::wstring> o; int sel; } R7[] = {
        { L"FPS limit", L"No limit is fastest. A limit just under your screen's Hz runs cooler and feels steadier.", caps, sel },
        { L"V-Sync", L"Off gives the least delay, but the picture can tear. On is smooth but adds delay.", { L"Leave", L"Off", L"On" }, c.vsync },
        { L"Low latency", L"The processor prepares only one frame ahead. The mouse feels quicker, FPS can drop a little.", { L"Leave", L"On" }, c.lat },
        { L"Texture speed", L"NVIDIA draws textures a bit less sharp to save work. A small gain, mostly at long distance.", { L"Leave", L"Faster", L"Fastest" }, c.tex },
        { L"Processor turbo", L"Off keeps the laptop much cooler, but games that need the processor get slower. Try it with the test.", { L"Leave", L"Full", L"Off" }, c.turbo },
        { L"Game priority", L"High pushes harder. If sound crackles or Discord stutters, go back.", { L"Above normal", L"High" }, c.prio } };
    for (int i = 0; i < 6; i++, y += 55) { auto& w = R7[i]; if (i) G.line(x, y - 7, x + wd, y - 7, 0xFFFFFF, .06f); G.text(w.n, rc(x, y - 1, 480, 22), 16, C_TEXT, L_, 600); if (i < 5) G.text(nowIs[i], rc(x + 134, y, 300, 22), 13, C_CPU); G.text(w.d, rc(x, y + 20, 520, 18), 13, C_DIM); float sw = 86.f * w.o.size(); if (i == 5) sw = 220; if (i == 0) sw = 76.f * w.o.size(); seg(x + wd - sw, y + 2, sw, w.o, w.sel, H_ADV + i * 6); }
    G.text(on ? L"Gaming mode is on. The first four are NVIDIA's own settings: a game reads them when it starts, so open it again after a change." : L"Gaming mode is off, so none of these are active now. The first four are NVIDIA's own settings: a game reads them when it starts.", rc(x, y - 5, wd, 22), 13, on ? C_TEXT : C_DIM); y += 28;
    groove(x, y, x + wd, y); y += 12; head(L"GAMING MODE ITSELF", x, y); y += 30; G.text(L"Read the sensors every", rc(x, y - 1, 400, 22), 16, C_TEXT, L_, 600); G.text(L"Faster shows short spikes, slower uses a bit less of the processor.", rc(x, y + 20, 520, 18), 13, C_DIM); seg(x + wd - 258, y + 2, 258, { L"0.5 s", L"1 s", L"2 s" }, c.period == 500 ? 0 : c.period == 2000 ? 2 : 1, H_ADV + 36); y += 48;
    check(x - 8, y, wd / 2, L"Show the overlay in every game (stays in memory, about 12 MB)", c.stay, C_GPU, H_RUN); check(x + wd / 2, y, wd / 2, g.log ? (L"Saving to data\\game\\" + g.logName).c_str() : L"Save every reading to a file", g.log != nullptr, C_GPU, H_LOG);
}
// ---- frame around the pages: rails, badge, crest ----
static void railButton(bool left, int i, const wchar_t* icon, const wchar_t* name, bool on, int id) {
    float x = left ? OX + 1 : 2 * CX - OX - 57, TH = left ? LTH : TABH, y = railT(left) + TH * i; RF r = rc(x, y, 56, TH); UINT c = left ? C_GPU : C_CPU; if (i) groove(x + 4, y, x + 52, y); if (on) { G.fill(rc(x + 2, y + 3, 52, TH - 6), 0, .35f); strip({ left ? x + 3.f : x + 53.f, y + 12 }, { left ? x + 3.f : x + 53.f, y + TH - 12 }, c); }
    float iy = left ? y + 7 : y + 12; G.text(icon, rc(x, iy, 56, 30), 21, on ? c : hot(id) ? C_TEXT : C_DIM, C_, 400, 1); static std::map<std::wstring, float> fit; float& fs = fit[name]; if (!fs) fs = std::min(9.f, 9.f * 53 / std::max(1.f, Gfx::width(name, 9, 400, LAB))); label(name, rc(x - 4, iy + 32, 64, 16), fs, on || hot(id) ? C_TEXT : C_DIM, C_); hit(r, id);
}
static void lamp(float x, const wchar_t* s, bool good) { float y = T + 29; UINT c = good ? C_GPU : g.warm ? C_DIM : C_HOT; G.rt->FillEllipse(D2D1::Ellipse({ x, y }, 6.5f, 6.5f), G.col(c, .22f)); G.rt->FillEllipse(D2D1::Ellipse({ x, y }, 3.2f, 3.2f), G.col(c)); label(s, rc(x + 11, y - 9, 50, 18), 9.5f, C_DIM); }
static void chrome() {
    float by = OY + 724; bool boosted = boost::active(); UINT s1 = boosted ? C_HOT : C_GPU, s2 = boosted ? C_HOT : C_CPU; strip({ CX - 179, OY + 5 }, { CX - 143, OY + 47 }, s1); strip({ CX + 179, OY + 5 }, { CX + 143, OY + 47 }, s2); strip({ CX - 238, by - 56 }, { CX - 282, by - 5 }, s1); strip({ CX + 238, by - 56 }, { CX + 282, by - 5 }, s2);
    if (hot(H_LOGO)) { ID2D1PathGeometry* p = Gfx::geo(crestTop(3), true); G.rt->FillGeometry(p, G.col(0xFFFFFF, .07f)); p->Release(); } label(hot(H_LOGO) ? L"BACK TO THE DECK" : boosted ? L"GAMING MODE ON" : L"GAMING MODE", rc(CX - 120, OY + 30, 240, 13), 8.5f, hot(H_LOGO) ? C_TEXT : boosted ? C_HOT : C_DIM, C_); hit(rc(CX - 142, OY + 3, 284, 44), H_LOGO);
    lamp(L + 52, L"FPS", g.etwErr == 0); lamp(L + 108, L"GPU", ok(g.s.v[M_GTEMP])); lamp(L + 164, L"CPU", ok(g.s.v[M_CTEMP]));
    RF m = rc(R - 118, T + 15, 41, 28), c = rc(R - 77, T + 15, 41, 28); if (hot(H_MIN)) G.fill(m, 0xFFFFFF, .12f); if (hot(H_CLOSE)) G.fill(c, 0xC42B1C); G.text(L"\xE921", m, 11, C_TEXT, C_, 400, 1); G.text(L"\xE8BB", c, 11, C_TEXT, C_, 400, 1); hit(m, H_MIN); hit(c, H_CLOSE);
    static const wchar_t* TI[] = { L"\xE9D9", L"\xE945", L"\xEC4A", L"\xE9E9", L"\xE916", L"\xE7F4", L"\xE977" }, * TN[] = { L"MONITOR", L"BOOST", L"CLOCKS", L"ADVANCED", L"TEST", L"OVERLAY", L"MY PC" }; for (int i = 0; i < NTAB; i++) railButton(true, i, TI[i], TN[i], tab == i, H_TAB + i);
    railButton(false, 0, L"\xE718", L"ON TOP", g.c.onTop, H_PIN); railButton(false, 1, L"\xE72C", L"RESET", false, H_RESET); railButton(false, 2, L"\xE740", L"SIZE", g.c.zoom < 100, H_ZOOM);
    RF pf = rc(CX - 226, by - 50, 222, 42); raised(pf, 10, hot(H_PERF) || boosted); G.text(L"\xE945", rc(pf.left + 9, pf.top + 1, 32, 40), 20, boosted ? C_HOT : C_DIM, C_, 400, 1); label(L"GAMING MODE", rc(pf.left + 46, pf.top + 4, 174, 20), 13, boosted ? C_HOT : C_TEXT);
    int gr = boost::graceLeft(); G.text(!boosted ? L"off, press to turn on" : gr ? fmt(L"game closed, back to normal in %d:%02d", gr / 60, gr % 60) : L"on, press to put everything back", rc(pf.left + 46, pf.top + 22, 176, 16), 12.f, C_DIM); hit(pf, H_PERF);
    RF o = rc(CX + 4, by - 50, 222, 42); bool on = g.c.overlay; raised(o, 10, hot(H_OVERLAY)); G.rt->FillEllipse(D2D1::Ellipse({ o.left + 25, o.top + 21 }, 9, 9), G.col(on ? C_GPU : 0, on ? .25f : .4f)); G.rt->FillEllipse(D2D1::Ellipse({ o.left + 25, o.top + 21 }, 4.5f, 4.5f), G.col(on ? C_GPU : C_FAINT)); label(on ? L"OVERLAY ON" : L"OVERLAY OFF", rc(o.left + 44, o.top + 4, 200, 20), 13, C_TEXT); G.text(hotkeyText(), rc(o.left + 44, o.top + 22, 200, 16), 12.5f, C_DIM); hit(o, H_OVERLAY);
    G.text(ok(g.selfCpu) ? fmt(L"Uses %.1f%% CPU, %.0f MB", g.selfCpu, g.selfMB) : L"", rc(L + 34, by - 48, 176, 22), 13, C_DIM); std::wstring s = capText(); if (!s.empty()) { int to = H_TAB + (s[0] == L'W' ? P_ADV : P_BOOST); RF q = rc(R - 214, by - 48, 180, 22); G.text(s, q, 13, hot(to) ? C_TEXT : C_HOT, R_, 600); hit(q, to); }
    if (!popup) return;
    int n = (int)std::min<size_t>(g.apps.size(), 6); float rh = 34, x = PX + CW + 12, wd = CW - 24, hh = rh * (n + 2) + 32; RF q = rc(x, PY + 78, wd, hh); hit(rc(0, 0, W, H), H_NONE); raised(q, 8, true); G.fill(rc(x + 2, q.top + 9, wd - 4, hh - 18), 0x15181C); float yy = q.top + 5; bool a = g.c.pick.empty();
    auto item = [&](const std::wstring& s, const std::wstring& r, int id, bool sel) { RF t = rc(x + 5, yy, wd - 10, rh - 2); if (hot(id)) G.fill(t, 0xFFFFFF, .10f); G.text(s, rc(t.left + 8, yy, wd - 90, rh - 2), 14.5f, sel ? C_GPU : C_TEXT, L_, 600); G.text(r, rc(t.right - 88, yy, 80, rh - 2), 13, C_DIM, R_); hit(t, id); yy += rh; };
    item(L"Auto: follow the game in front", a ? L"on" : L"", H_POPAUTO, a); label(L"DRAWING FRAMES NOW", rc(x + 13, yy, 240, 22), 9.5f, C_DIM); yy += 22; for (int i = 0; i < n; i++) item(g.appNames[i], fmt(L"%.0f FPS", g.apps[i].fps), H_POPAPP + i, !_wcsicmp(g.appNames[i].c_str(), g.c.pick.c_str())); item(L"Choose a game's .exe file", L"", H_POPBROWSE, false);
}
// ---------------------------------------------------------------- window plumbing ----
static HBITMAP dib(HDC dc, int cx, int cy) { BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), cx, -cy, 1, 32, BI_RGB }; void* b; HBITMAP h = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &b, 0, 0); if (h) SelectObject(dc, h); return h; }
static void release() { G.drop(); if (rt) rt->Release(); rt = 0; if (dcP) DeleteDC(dcP); if (dcW) DeleteDC(dcW); if (bmP) DeleteObject(bmP); if (bmW) DeleteObject(bmW); dcP = dcW = 0; bmP = bmW = 0; plateDirty = true; }
static bool target() {
    if (rt) return true; auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96 * K, 96 * K);
    if (!g_d2d || FAILED(g_d2d->CreateDCRenderTarget(&p, &rt))) return false; rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); G.attach(rt); return true;
}
static void freshTarget() { G.drop(); if (rt) rt->Release(); rt = 0; overlay::drop(); newD2D(); }
static bool covered() {                                             // the game is in front and hides the whole window: no need to draw it
    HWND f = GetForegroundWindow(); if (!f || f == w || f != g.t.hwnd || g.c.onTop) return false; RECT a, b, i; return GetWindowRect(f, &a) && GetWindowRect(w, &b) && IntersectRect(&i, &a, &b) && EqualRect(&i, &b);
}
static void render() {
    queued = false; if (!ui::visible()) return;
    if (!dcP) { dcP = CreateCompatibleDC(0); dcW = CreateCompatibleDC(0); bmP = dib(dcP, pw, ph); bmW = dib(dcW, pw, ph); if (!bmP || !bmW) { release(); return; } }
    if (!target()) { release(); return; }
    RECT r = { 0,0,pw,ph }; if (plateDirty) { rt->BindDC(dcP, &r); rt->BeginDraw(); rt->Clear(D2D1::ColorF(0, 0)); drawPlate(); if (FAILED(rt->EndDraw())) { release(); return; } GdiFlush(); plateDirty = false; freshTarget(); if (!target()) { release(); return; } }     // the metal needs a lot of work memory once
    BitBlt(dcW, 0, 0, pw, ph, dcP, 0, 0, SRCCOPY); hits.clear(); rt->BindDC(dcW, &r); rt->BeginDraw(); if (tab == P_MON) pageMonitor(); else if (tab == P_BOOST) pageBoost(); else if (tab == P_CLOCK) pageClocks(); else if (tab == P_ADV) pageAdvanced(); else if (tab == P_TEST) pageTest(); else if (tab == P_OVER) pageOverlay(); else pageSpecs(); chrome(); if (FAILED(rt->EndDraw())) { release(); return; } GdiFlush();
    POINT z = { 0,0 }; SIZE s = { pw, ph }; BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(w, 0, 0, &s, dcW, &z, 0, &bf, ULW_ALPHA);
}
static void setScale(bool center) {                                // window size setting, never bigger than the screen
    MONITORINFO mi = { sizeof mi }; GetMonitorInfoW(MonitorFromWindow(w, MONITOR_DEFAULTTOPRIMARY), &mi); RECT a = mi.rcWork; K = GetDpiForWindow(w) / 96.f * g.c.zoom / 100.f; K = std::min(K, std::min((a.right - a.left) / W, (a.bottom - a.top) / H)); int nw = (int)(W * K), nh = (int)(H * K); RECT r; GetWindowRect(w, &r);
    int x = center ? (a.left + a.right - nw) / 2 : r.left + (pw - nw) / 2, y = center ? (a.top + a.bottom - nh) / 2 : r.top + (ph - nh) / 2; pw = nw; ph = nh; release(); SetWindowPos(w, g.c.onTop ? HWND_TOPMOST : HWND_NOTOPMOST, x, y, nw, nh, SWP_NOACTIVATE); ui::repaint();
}
static void browse() {
    wchar_t f[1024] = L""; OPENFILENAMEW o = { sizeof o }; o.hwndOwner = w; o.lpstrFilter = L"Programs (*.exe)\0*.exe\0"; o.lpstrFile = f; o.nMaxFile = 1024; o.lpstrTitle = L"Choose the game's .exe"; o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (GetOpenFileNameW(&o)) { const wchar_t* q = wcsrchr(f, L'\\'); setPick(q ? q + 1 : f); }
}
static void openPicker() {                                          // list the apps that are drawing frames right now
    std::vector<ActiveApp> all, keep; etw::active(all); g.appNames.clear(); DWORD me = GetCurrentProcessId(); for (auto& a : all) { std::wstring n = exeOfPid(a.pid); if (a.pid != me && !n.empty() && a.fps >= 1) { keep.push_back(a); g.appNames.push_back(n); } } g.apps = keep; popup = true;
}
/** The X: gaming mode goes on without its window as long as it has something to do, otherwise it ends. */
static void leave() {
    oc::View o = oc::view(); bool on = boost::active(); if (on || test::running() || o.on || o.finding || o.waiting || g.log || g.c.stay || remote::looking()) { ShowWindow(w, SW_HIDE); ui::rest(); if (on) remote::tray(2); } else DestroyWindow(w);
}
static void click(int id) {
    if (recording && id != H_HOTKEY) { recording = false; bindHotkey(); }
    if (popup) { popup = false; if (id == H_POPAUTO) setPick(L""); else if (id == H_POPBROWSE) browse(); else if (id >= H_POPAPP && id < H_POPAPP + 8 && id - H_POPAPP < (int)g.appNames.size()) setPick(g.appNames[id - H_POPAPP]); ui::repaint(); return; }
    Config& c = g.c; bool save = true;
    if (id == H_CLOSE) { leave(); return; }
    else if (id == H_LOGO) { ::openWindow(); leave(); return; }
    else if (id == H_MIN) { ShowWindow(w, SW_MINIMIZE); return; }
    else if (id >= H_TAB && id < H_TAB + NTAB) { if (tab != id - H_TAB) { tab = id - H_TAB; plateDirty = true; scrollTop = 0; if (tab == P_BOOST) boost::scan(); if (tab == P_CLOCK) oc::read(); if (tab == P_ADV) advNow(); } save = false; }
    else if (id == H_OVERLAY) c.overlay = !c.overlay;
    else if (id == H_PERF) { ui::perf(!boost::active()); save = false; }
    else if (id >= H_BITEM && id < H_BITEM + B_COUNT) { boost::toggleItem(id - H_BITEM); save = false; }
    else if (id == H_PROFILE) { setProfile(g.prof.empty()); save = false; }
    else if (id >= H_DELPROF && id < H_DELPROF + 6) { auto v = profiles(); if (id - H_DELPROF < (int)v.size()) dropProfile(v[id - H_DELPROF]); save = false; }
    else if (id == H_UNDO) { if (test::running()) test::stop(); boost::off(true); oc::reset(); for (auto& p : profiles()) dropProfile(p); save = false; }
    else if (id == H_TEST) { if (test::running()) test::stop(); else test::start(); save = false; }
    else if (id == H_SKIP) { test::skipRestart(); save = false; }
    else if (id >= H_ACT && id < H_ACT + 60) { int i = (id - H_ACT) / 3, a = (id - H_ACT) % 3; if (i < (int)seen.size()) { setApp(seen[i].exe, a); boost::appChanged(seen[i]); } save = false; }
    else if (id == H_PICK) { openPicker(); save = false; }
    else if (id >= H_SM && id < H_SM + 4) { int m = (id - H_SM) / 2, d = (id - H_SM) % 2 ? 1 : -1; int& v = m ? c.ocMem : c.ocCore; v = std::min(m ? (int)oc::MEM_HI : (int)oc::CORE_HI, std::max(m ? (int)oc::MEM_LO : (int)oc::CORE_LO, v + d * (m ? 50 : 15))); }
    else if (id == H_OCAPPLY) { saveConfig(); oc::apply(); save = false; }
    else if (id == H_OCRESET) { oc::reset(); save = false; }
    else if (id == H_OCAUTO) c.ocAuto = !c.ocAuto;
    else if (id == H_OCFIND) { oc::View v = oc::view(); if (v.finding || v.waiting) oc::stopFind(); else oc::find(); save = false; }
    else if (id >= H_ADV && id < H_ADV + 42) { advSet((id - H_ADV) / 6, (id - H_ADV) % 6); save = false; }
    else if (id == H_MOST || id == H_DEF) { ui::most(id == H_MOST); save = false; }
    else if (id == H_OMEN) { ShellExecuteW(w, 0, L"shell:AppsFolder\\AD2F1837.OMENCommandCenter_v10z8vjag6ke6!AD2F1837.OMENCommandCenter", 0, 0, SW_SHOWNORMAL); save = false; }
    else if (id == H_OLD) { ShellExecuteW(w, 0, oldApp().c_str(), L"/uninstall", 0, SW_SHOWNORMAL); save = false; }
    else if (id == H_RUN) c.stay = !c.stay;
    else if (id == H_LOG) { setLog(g.log == nullptr); save = false; }
    else if (id == H_PIN) { c.onTop = !c.onTop; SetWindowPos(w, c.onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE); }
    else if (id == H_RESET) { for (auto& h : g.h) h = Hist(); save = false; }
    else if (id == H_ZOOM) { c.zoom = c.zoom > 95 ? 85 : c.zoom > 80 ? 70 : 100; setScale(false); }
    else if (id >= H_ITEM && id < H_ITEM + 32) c.items ^= 1u << (id - H_ITEM);
    else if (id >= H_CORNER && id < H_CORNER + 4) c.corner = id - H_CORNER;
    else if (id >= H_SIZE && id < H_SIZE + 3) c.size = id - H_SIZE;
    else if (id >= H_ALPHA && id < H_ALPHA + 4) { static const int a[] = { 0, 45, 72, 100 }; c.alpha = a[id - H_ALPHA]; }
    else if (id == H_DESK) c.onDesktop = !c.onDesktop;
    else if (id == H_HOTKEY) { recording = !recording; if (recording) UnregisterHotKey(w, 1); else bindHotkey(); save = false; }
    else if (id == H_ADMIN) { wchar_t p[1024]; GetModuleFileNameW(0, p, 1024); bool was = boost::active(); boost::off(false); if ((INT_PTR)ShellExecuteW(w, L"runas", p, was ? L"--game /restart /boost" : L"--game /restart", 0, SW_SHOWNORMAL) > 32) { DestroyWindow(w); return; } if (was) boost::on(false); save = false; }
    else save = false;
    if (save) saveConfig(); overlay::update(); ui::repaint();
}
static void menu() {
    HMENU u = CreatePopupMenu(); AppendMenuW(u, boost::active() ? MF_CHECKED : 0, 4, L"Gaming mode"); AppendMenuW(u, g.c.overlay ? MF_CHECKED : 0, 2, L"Overlay"); AppendMenuW(u, 0, 5, L"Back to the deck"); AppendMenuW(u, 0, 3, L"Close");
    POINT p; GetCursorPos(&p); SetForegroundWindow(w); int c = TrackPopupMenu(u, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, w, 0); DestroyMenu(u); if (c == 2) setOverlay(!g.c.overlay); if (c == 4) click(H_PERF); if (c == 3) leave(); if (c == 5) click(H_LOGO);
}
static void recordKey(UINT vk) {
    if (vk == VK_ESCAPE) { recording = false; bindHotkey(); }
    else if (vk != VK_CONTROL && vk != VK_MENU && vk != VK_SHIFT && vk != VK_LWIN && vk != VK_RWIN) {
        UINT md = (GetKeyState(VK_CONTROL) < 0 ? MOD_CONTROL : 0) | (GetKeyState(VK_MENU) < 0 ? MOD_ALT : 0) | (GetKeyState(VK_SHIFT) < 0 ? MOD_SHIFT : 0);
        if (md || (vk >= VK_F1 && vk <= VK_F24)) { g.c.hkMod = md; g.c.hkVk = vk; recording = false; bindHotkey(); saveConfig(); }   // a plain letter would be stolen from the game, so it needs Ctrl, Alt or Shift
    }
    ui::repaint();
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    auto dip = [&](LPARAM l, float& x, float& y) { x = GET_X_LPARAM(l) / K; y = GET_Y_LPARAM(l) / K; };
    switch (m) {
    case WM_NCHITTEST: { POINT p = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ScreenToClient(h, &p); return hitAt(p.x / K, p.y / K) ? HTCLIENT : HTCAPTION; }     // drag it by any bare metal
    case WM_NCLBUTTONDBLCLK: return 0;
    case WM_NCRBUTTONUP: menu(); return 0;
    case WM_CLOSE: leave(); return 0;
    case WM_COPYDATA: return remote::got((COPYDATASTRUCT*)lp) ? 1 : 0;
    case WM_SIZE: if (wp == SIZE_MINIMIZED) ui::rest(); else { if (ui::visible()) sensors::need(true); ui::repaint(); } return 0;      // the readings start with the window, not half a second later
    case WM_ACTIVATE: if (LOWORD(wp)) ui::capsOld = true; break;
    case WM_DPICHANGED: setScale(false); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(h, &ps); EndPaint(h, &ps); ui::repaint(); return 0; }
    case WM_LBUTTONDOWN: { float x, y; dip(lp, x, y); int i = hitAt(x, y); if (i == H_SL || i == H_SL + 1) { drag = i - H_SL; SetCapture(h); slide(drag, x); } return 0; }
    case WM_CAPTURECHANGED: if (drag >= 0) { drag = -1; saveConfig(); ui::repaint(); } return 0;
    case WM_MOUSEMOVE: { float x, y; dip(lp, x, y); if (drag >= 0) { slide(drag, x); return 0; } int i = hitAt(x, y); if (i != hover) { hover = i; ui::repaint(); } TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); SetCursor(LoadCursorW(0, i && i != H_NONE ? IDC_HAND : IDC_ARROW)); return 0; }
    case WM_SETCURSOR: if (LOWORD(lp) == HTCLIENT) return 1; break;
    case WM_MOUSELEAVE: hover = 0; ui::repaint(); return 0;
    case WM_LBUTTONUP: { float x, y; dip(lp, x, y); if (drag >= 0) { ReleaseCapture(); return 0; } if (int i = hitAt(x, y); i == H_SL || i == H_SL + 1) { slide(i - H_SL, x); saveConfig(); return 0; } if (int i = hitAt(x, y)) click(i); return 0; }
    case WM_MOUSEWHEEL: if (tab == P_BOOST) { scrollTop -= GET_WHEEL_DELTA_WPARAM(wp) / WHEEL_DELTA * 2; ui::repaint(); } return 0;
    case WM_ENDSESSION: if (wp) boost::off(false); return 0;
    case WM_KEYDOWN: case WM_SYSKEYDOWN: if (recording) { recordKey((UINT)wp); return 0; } if (popup && wp == VK_ESCAPE) { popup = false; ui::repaint(); return 0; } break;
    case WM_HOTKEY: setOverlay(!g.c.overlay); return 0;
    case WM_TIMER: if (wp == 1) { etw::flush(); SetTimer(h, 2, 25, 0); } else { KillTimer(h, 2); onTick(); } return 0;
    case WM_APP + 1: onSensors(); return 0;
    case WM_APP + 3: render(); return 0;
    case WM_APP + 9: if (wp & 2) ui::perf(true); if (wp & 1) ui::show((wp & 4) != 0); return 0;          // started once more: 1 show the window, 2 switch on, 4 the phone asked
    case WM_APP + 10: if (wp == 9) DestroyWindow(h); else ui::perf(wp == 3 ? !boost::active() : wp == 1); return 0;      // from Valkyr's menu near the clock
    case WM_APP + 11: return 1 | (boost::active() ? 2 : 0) | (ui::open() ? 4 : 0);
    case WM_DESTROY: KillTimer(h, 1); release(); w = 0; PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}
bool ui::create(int show) {
    WNDCLASSEXW c = { sizeof c }; c.lpfnWndProc = proc; c.hInstance = g_inst; c.lpszClassName = GAMEWND; c.hIcon = LoadIconW(g_inst, MAKEINTRESOURCEW(1)); RegisterClassExW(&c);
    w = CreateWindowExW(WS_EX_LAYERED | WS_EX_APPWINDOW, c.lpszClassName, L"Valkyr gaming mode", WS_POPUP | WS_MINIMIZEBOX | WS_SYSMENU, 0, 0, 100, 100, 0, 0, g_inst, 0); if (!w) return false;
    for (UINT m : { (UINT)WM_COPYDATA, (UINT)WM_APP + 9, (UINT)WM_APP + 10, (UINT)WM_APP + 11 }) ChangeWindowMessageFilterEx(w, m, MSGFLT_ALLOW, 0);          // Valkyr's other parts may still talk to it when it runs as administrator
    sensors::readSpecs(g.specs); setScale(true); if (show != SW_HIDE) ShowWindow(w, show); return true;
}
/** A game fills the screen: a window in front of it would throw the player out. */
static bool gameFront() { HWND f = GetForegroundWindow(); if (!f || f == w) return false; if (g.t.pid && f == g.t.hwnd) return true; QUERY_USER_NOTIFICATION_STATE q; return SUCCEEDED(SHQueryUserNotificationState(&q)) && (q == QUNS_BUSY || q == QUNS_RUNNING_D3D_FULL_SCREEN || q == QUNS_PRESENTATION_MODE); }
HWND ui::hwnd() { return w; }
void ui::repaint() { if (w && !queued) { queued = true; PostMessageW(w, WM_APP + 3, 0, 0); } }
void ui::show(bool quiet) {
#ifdef DH_TEST
    ShowWindow(w, SW_SHOWNOACTIVATE); SetWindowPos(w, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); repaint(); (void)quiet; (void)&gameFront;     // checks must not get in the way
#else
    if (!quiet) { ShowWindow(w, SW_RESTORE); SetForegroundWindow(w); } else if (!gameFront()) { ShowWindow(w, IsIconic(w) ? SW_RESTORE : SW_SHOWNOACTIVATE); if (!g.c.onTop) for (HWND z : { HWND_TOPMOST, HWND_NOTOPMOST }) SetWindowPos(w, z, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); } repaint();
#endif
}
bool ui::open() { return w && IsWindowVisible(w); }
void ui::perf(bool on) { if (test::running()) test::stop(); if (on == boost::active()) return; if (on) boost::on(false); else boost::off(true); overlay::update(); ui::repaint(); }
bool ui::isMost() { const Config& c = g.c; return !c.fpsCap && c.vsync == 1 && !c.lat && c.tex == 2 && c.turbo == 1; }
void ui::most(bool m) { Config& c = g.c; c.fpsCap = 0; c.vsync = m ? 1 : 0; c.lat = 0; c.tex = m ? 2 : 0; c.turbo = m ? 1 : 0; if (!m) c.prio = 0; boost::advChanged(); if (tab == P_ADV) advNow(); repaint(); }
std::wstring ui::holdsBack() { return capText(); }
bool ui::clocksOpen() { return tab == P_CLOCK && ui::visible(); }
bool ui::visible() { return w && IsWindowVisible(w) && !IsIconic(w) && !covered(); }
bool ui::capsOld = false;
void ui::rest() { if (!dcP) return; release(); overlay::drop(); newD2D(); }
}
