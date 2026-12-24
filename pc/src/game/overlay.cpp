// The in-game overlay: a normal see-through, click-through window that sits on top. It never touches the game process.
#include "draw.h"
#include <algorithm>
namespace hr {
static HWND w; static HDC mem; static HBITMAP bmp; static int bw, bh; static ID2D1DCRenderTarget* rt; static Gfx gx;

static float ftGet(const void* c, int i) { return ((const float*)c)[i]; }
void drawOverlay(Gfx& G, float x, float y, float k, float* outW, float* outH, bool measure) {
    const Config& c = g.c; auto on = [&](int m) { return (c.items >> m) & 1; };
    auto cur = [&](int m) { return m == M_FPS ? g.f.fps : m == M_FT ? g.f.ft : m == M_LOW ? g.f.low1 : g.s.v[m]; };
    struct Ln { const wchar_t* tag; UINT col; int m[4]; };
    static const Ln L[] = { { L"FRAME", C_FPS, { M_FT, M_LOW, -1, -1 } }, { L"GPU", C_GPU, { M_GPU, M_GTEMP, M_GCLK, M_GPWR } }, { L"VRAM", C_MEM, { M_VRAM, -1, -1, -1 } },
                            { L"CPU", C_CPU, { M_CPU, M_CTEMP, M_CCLK, M_CPWR } }, { L"RAM", C_RAM, { M_RAM, -1, -1, -1 } } };
    const float pad = 9 * k, lab = 44 * k, cw[4] = { 46 * k, 46 * k, 68 * k, 46 * k }, lh = 18 * k, fs = 13.5f * k;
    float width = lab + 92 * k, h = pad; int col[2] = { 0,0 }; (void)col;
    if (on(M_FPS)) h += 34 * k;
    for (auto& l : L) { bool any = false; float ww = lab; for (int i = 0; i < 4; i++) if (l.m[i] >= 0 && on(l.m[i])) { any = true; ww += (l.m[i] == M_VRAM || l.m[i] == M_RAM) ? 100 * k : l.m[i] == M_LOW ? 92 * k : l.m[i] == M_FT ? 58 * k : cw[i]; } if (any) { h += lh; width = std::max(width, ww); } }
    std::wstring tl = measure || test::running() ? test::line() : L""; if (!tl.empty()) { h += lh + 3 * k; width = std::max(width, Gfx::width(tl, fs, 600) + 4 * k); } bool gr = (c.items & ITEM_GRAPH) != 0; if (gr) h += 38 * k; width += pad * 2; h += pad; *outW = width; *outH = h; if (measure) return;
    float cc = 9 * k; ID2D1PathGeometry* pg = Gfx::geo({ {x + cc,y},{x + width,y},{x + width,y + h - cc},{x + width - cc,y + h},{x,y + h},{x,y + cc} }, true); G.rt->FillGeometry(pg, G.col(0x0A0C10, c.alpha / 100.f)); pg->Release();
    if (c.alpha > 10) { G.line(x + cc, y + .6f * k, x + width, y + .6f * k, 0xFFFFFF, .22f, 1.2f * k); G.line(x + .6f * k, y + cc, x + cc, y + .6f * k, C_GPU, 1, 1.6f * k); G.line(x + width - .6f * k, y + h - cc, x + width - cc, y + h - .6f * k, C_CPU, 1, 1.6f * k); }
    float ty = y + pad - 1 * k, tx = x + pad;
    if (!tl.empty()) { G.text(tl, rc(tx, ty, width, lh), fs, C_HOT, L_, 600); ty += lh + 3 * k; }
    if (on(M_FPS)) { std::wstring s = val(M_FPS, cur(M_FPS), false); G.text(s, rc(tx, ty - 1 * k, 90 * k, 34 * k), 32 * k, C_FPS, L_, 600);
        G.text(L"FPS", rc(tx + G.width(s, 32 * k, 600) + 6 * k, ty + 10 * k, 40 * k, 20 * k), 13 * k, C_DIM, L_, 600); ty += 34 * k; }
    for (auto& l : L) { bool any = false; for (int m : l.m) if (m >= 0 && on(m)) any = true; if (!any) continue;
        G.text(l.tag, rc(tx, ty, lab, lh), 12 * k, l.col, L_, 600); float cx = tx + lab;
        for (int i = 0; i < 4; i++) { int m = l.m[i]; if (m < 0 || !on(m)) continue; float v = cur(m), wd = (m == M_VRAM || m == M_RAM) ? 100 * k : m == M_LOW ? 92 * k : m == M_FT ? 58 * k : cw[i];
            std::wstring s = !ok(v) ? (g.warm ? L"..." : L"n/a") : m == M_VRAM ? fmt(L"%.1f / %.1f GB", v / 1024, g.s.vramTotal / 1024) : m == M_RAM ? fmt(L"%.1f / %.1f GB", v / 1024, g.s.ramTotal / 1024) : m == M_LOW ? L"1% low " + val(m, v, false) : val(m, v);
            G.text(s, rc(cx, ty, wd, lh), fs, ok(v) ? ((m == M_GTEMP || m == M_CTEMP) && heat(m, v) != MI[m].col ? heat(m, v) : C_TEXT) : C_FAINT, L_, 400); cx += wd; }
        ty += lh; }
    if (gr) { RF r = rc(tx, ty + 6 * k, width - pad * 2, 30 * k); G.line(r.left, r.bottom, r.right, r.bottom, 0xFFFFFF, .16f);
        const auto& a = g.f.recent; int n = (int)std::min<size_t>(a.size(), 150); if (n > 1) { const float* p = a.data() + a.size() - n; float hi = 0; for (int i = 0; i < n; i++) hi = std::max(hi, p[i]); hi = std::max(hi * 1.1f, g.f.ft * 2); G.graph(r, n, 0, hi, C_FPS, ftGet, p, 150, false); } }
}
bool overlay::create() {
    WNDCLASSW c = {}; c.lpfnWndProc = DefWindowProcW; c.hInstance = g_inst; c.lpszClassName = L"ValkyrGameOverlay" TAG; RegisterClassW(&c);
    w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, c.lpszClassName, L"Valkyr overlay", WS_POPUP, 0, 0, 10, 10, 0, 0, g_inst, 0);
    return w != 0;
}
static bool surface(int W, int H) {
    if (bmp && bw == W && bh == H) return true;
    if (!mem) mem = CreateCompatibleDC(0);
    BITMAPINFO bi = {}; bi.bmiHeader = { sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB }; void* bits; HBITMAP b = CreateDIBSection(mem, &bi, DIB_RGB_COLORS, &bits, 0, 0); if (!b) return false;
    SelectObject(mem, b); if (bmp) DeleteObject(bmp); bmp = b; bw = W; bh = H;
    if (!rt) { D2D1_RENDER_TARGET_PROPERTIES p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        if (FAILED(g_d2d->CreateDCRenderTarget(&p, &rt))) return false; rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); gx.attach(rt); }
    RECT r = { 0,0,W,H }; return SUCCEEDED(rt->BindDC(mem, &r));
}
void overlay::drop() { gx.drop(); if (rt) rt->Release(); rt = 0; if (mem) DeleteDC(mem); mem = 0; if (bmp) DeleteObject(bmp); bmp = 0; }
void overlay::update() {
    HWND fg = GetForegroundWindow(); bool front = g.t.hwnd && fg == g.t.hwnd;
    bool want = (g.c.overlay || test::running()) && !g.exclusive && ((g.f.live && front) || g.c.onDesktop) && (g.c.items != 0 || test::running());
    static int idle = 0; if (want) idle = 0;
    if (!want) { if (g.overlayShown) ShowWindow(w, SW_HIDE); g.overlayShown = false; if (++idle == 20 && rt) { drop(); if (!ui::visible()) newD2D(); } return; }      // not needed for 10 seconds: give its memory back
    MONITORINFO mi = { sizeof mi }; HMONITOR mon = MonitorFromWindow(front ? g.t.hwnd : 0, MONITOR_DEFAULTTOPRIMARY); GetMonitorInfoW(mon, &mi);
    RECT a = mi.rcMonitor; if (front) { RECT cr; POINT o = { 0,0 }; if (GetClientRect(g.t.hwnd, &cr) && ClientToScreen(g.t.hwnd, &o) && cr.right > 200) a = { o.x, o.y, o.x + cr.right, o.y + cr.bottom }; }
    float mh = (float)(mi.rcMonitor.bottom - mi.rcMonitor.top), k = mh / 1080.f * (g.c.size == 0 ? .95f : g.c.size == 1 ? 1.2f : 1.6f), W, H;
    drawOverlay(gx, 0, 0, k, &W, &H, true); int iw = (int)ceilf(W), ih = (int)ceilf(H); if (!surface(iw, ih)) return;
    rt->BeginDraw(); rt->Clear(D2D1::ColorF(0, 0)); drawOverlay(gx, 0, 0, k, &W, &H, false); if (FAILED(rt->EndDraw())) { gx.drop(); rt->Release(); rt = 0; DeleteObject(bmp); bmp = 0; return; }
    int m = (int)(14 * mh / 1080); POINT p = { (g.c.corner & 1) ? a.right - iw - m : a.left + m, (g.c.corner & 2) ? a.bottom - ih - m : a.top + m }, z = { 0,0 }; SIZE s = { iw, ih };
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(w, 0, &p, &s, mem, &z, 0, &bf, ULW_ALPHA);
    SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER); g.overlayShown = true;
}
void overlay::destroy() { if (w) DestroyWindow(w); w = 0; }
}
