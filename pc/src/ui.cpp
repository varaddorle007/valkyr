// How Valkyr's window looks and feels: dark metal, cut corners, everything drawn here. Nothing is drawn while nothing changes, and all of it is gone from memory once the window is closed.
#include "ui.h"
#include <map>
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"shlwapi.lib")
#pragma comment(lib,"dwmapi.lib")
extern "C" __declspec(dllimport) struct IStream* __stdcall SHCreateMemStream(const BYTE* p, UINT n);
std::vector<Hit> ui::hits; HWND ui::win; float ui::K = 1, ui::mx = -1, ui::my = -1; int ui::hover = -1, ui::press = -1, ui::focus = -1; Graphics* ui::g; static const wchar_t* FACE = L"Bahnschrift"; static bool pending;
struct Area { RectF r; float off = 0, full = 0; bool live = false; }; static std::map<int, Area> areas; static int inA = -1; static GraphicsState saved;

void ui::begin() { ULONG_PTR tk; GdiplusStartupInput si; GdiplusStartup(&tk, &si, 0); FontFamily f(FACE); if (!f.IsAvailable()) FACE = L"Segoe UI"; }
void ui::redraw() { if (!pending) { pending = true; PostMessageW(win, WM_DRAW, 0, 0); } }

// ---- colours and shapes ----
DWORD ui::mix(DWORD a, DWORD b, float t) { DWORD o = 0; for (int s = 0; s < 32; s += 8) { int x = a >> s & 255, y = b >> s & 255; o |= (DWORD)(x + (y - x) * t + .5f) << s; } return o; }
DWORD ui::al(DWORD c, float a) { return (c & 0xFFFFFF) | (DWORD)((c >> 24) * (a < 0 ? 0 : a > 1 ? 1 : a) + .5f) << 24; }
float ui::lum(DWORD c) { return ((c >> 16 & 255) * .299f + (c >> 8 & 255) * .587f + (c & 255) * .114f) / 255; }
void ui::poly(GraphicsPath& p, const std::vector<PointF>& t) { p.AddPolygon(t.data(), (INT)t.size()); }
void ui::cutp(GraphicsPath& p, float x, float y, float w, float h, float k) { k = std::min(k, std::min(w, h) / 2); PointF t[] = { {x + k,y},{x + w - k,y},{x + w,y + k},{x + w,y + h - k},{x + w - k,y + h},{x + k,y + h},{x,y + h - k},{x,y + k} }; p.AddPolygon(t, 8); }
void ui::grad(GraphicsPath& p, float y, float h, DWORD a, DWORD b) { LinearGradientBrush q(PointF(0, y - 1), PointF(0, y + h + 1), Color(a), Color(b)); g->FillPath(&q, &p); }
void ui::box(float x, float y, float w, float h, float k, DWORD a, DWORD b) { GraphicsPath p; cutp(p, x, y, w, h, k); if (a == b) { SolidBrush q((Color(a))); g->FillPath(&q, &p); } else grad(p, y, h, a, b); }
void ui::edge(float x, float y, float w, float h, float k, float t, DWORD c) { GraphicsPath p; cutp(p, x, y, w, h, k); Pen q(Color(c), t); g->DrawPath(&q, &p); }
void ui::well(float x, float y, float w, float h, float k) { box(x - 2, y - 2, w + 4, h + 4, k + 1, 0xFF020304, 0xFF4A535F); box(x, y, w, h, k, 0xFF06080B, 0xFF0D1116); }
void ui::line(float a, float b, float x, float y, float w, DWORD c) { Pen p(Color(c), w); g->DrawLine(&p, a, b, x, y); }
void ui::plate(float x, float y, float w, float h, float k, DWORD a, DWORD b) { box(x - 2, y - 2, w + 4, h + 5, k + 1, 0xE0040507, 0xE0040507); box(x, y, w, h, k, a, b); line(x + k + 1, y + 1, x + w - k - 1, y + 1, 1.2f, 0x48FFFFFF); line(x + 1, y + k + .5f, x + k + .5f, y + 1, 1.2f, 0x30FFFFFF); line(x + k, y + h - 1, x + w - k, y + h - 1, 1.2f, 0x70000000); }
void ui::hex(float x, float y, float r, DWORD c) { float q = r * .5f, v = r * .866f; PointF t[] = { {x - r,y},{x - q,y - v},{x + q,y - v},{x + r,y},{x + q,y + v},{x - q,y + v} }; SolidBrush b((Color(c))); g->FillPolygon(&b, t, 6); }
void ui::glow(float x, float y, float r, DWORD c, float q) { if (!q) q = r; GraphicsPath p; p.AddEllipse(x - r, y - q, 2 * r, 2 * q); PathGradientBrush b(&p); b.SetCenterColor(Color(c)); Color e(c & 0xFFFFFF); int n = 1; b.SetSurroundColors(&e, &n); g->FillPath(&b, &p); }

// ---- text ----
static Font* font(float s, bool b) { static FontFamily* f = new FontFamily(FACE); static std::map<int, Font*> all; Font*& p = all[(int)(s * 10 + .5f) * 2 + b]; if (!p) p = new Font(f, s, b ? FontStyleBold : FontStyleRegular, UnitPixel); return p; }
static StringFormat& plain() { static StringFormat* f = [] { auto q = new StringFormat(StringFormat::GenericTypographic()); q->SetFormatFlags(q->GetFormatFlags() | StringFormatFlagsNoWrap | StringFormatFlagsNoClip | StringFormatFlagsMeasureTrailingSpaces); q->SetLineAlignment(StringAlignmentCenter); return q; }(); return *f; }
float ui::textW(const W& t, float s, bool b) { RectF r; g->MeasureString(t.c_str(), -1, font(s, b), PointF(0, 0), &plain(), &r); return r.Width; }
W ui::fitW(const W& t, float s, bool b, float room) { if (textW(t, s, b) <= room) return t; size_t a = 0, z = t.size(); while (a + 1 < z) { size_t m = (a + z) / 2; if (textW(t.substr(0, m) + L"\x2026", s, b) <= room) a = m; else z = m; } W o = t.substr(0, a); while (!o.empty() && o.back() == L' ') o.pop_back(); return o + L"\x2026"; }
/** Text, centred on y. al: -1 left, 0 middle, 1 right. Shrinks a little when there is no room, then it is shortened. */
void ui::text(const W& t, float x, float y, float s, DWORD c, int a, bool b, float room) { W u = t; if (room > 0) { float w = textW(t, s, b); if (w > room) { s = std::max(s * room / w, s * .82f); u = fitW(t, s, b, room); } } float w = a < 0 ? 0 : textW(u, s, b); SolidBrush q((Color(c))); g->DrawString(u.c_str(), -1, font(s, b), PointF(a < 0 ? x : a ? x - w : x - w / 2, y + s * .06f), &plain(), &q); }
float ui::para(const W& t, float x, float y, float s, DWORD c, float w, bool b) { StringFormat q(StringFormat::GenericTypographic()); RectF r; g->MeasureString(t.c_str(), -1, font(s, b), RectF(0, 0, w, 900), &q, &r); SolidBrush u((Color(c))); g->DrawString(t.c_str(), -1, font(s, b), RectF(x, y, w + 2, r.Height + 4), &q, &u); return y + r.Height; }

// ---- pictures ----
/** One shape of an icon, written like in SVG files. */
static void shape(GraphicsPath& P, const char* s) {
    P.SetFillMode(*s == '!' ? FillModeAlternate : FillModeWinding); if (*s == '!') s++; float x = 0, y = 0, sx = 0, sy = 0, cx = 0, cy = 0; char c = 0, was = 0;
    auto skip = [&] { while (*s == ' ' || *s == ',') s++; }; auto num = [&] { skip(); char* e; float v = strtof(s, &e); if (e == s) s++; else s = e; return v; }; auto flag = [&] { skip(); return *s ? *s++ == '1' : false; }; auto to = [&](float a, float b) { P.AddLine(x, y, a, b); x = a; y = b; };
    while (skip(), *s && *s != '\t' && *s != '\n') {
        if (isalpha((BYTE)*s)) c = *s++; else if (c == 'm') c = 'l'; else if (c == 'M') c = 'L'; else if (c == 'z' || c == 'Z' || !c) return; bool r = c >= 'a'; float ox = r ? x : 0, oy = r ? y : 0;
        switch (c | 32) { case 'm': x = num() + ox; y = num() + oy; sx = x; sy = y; P.StartFigure(); break; case 'l': { float a = num() + ox, b = num() + oy; to(a, b); break; } case 'h': to(num() + ox, y); break; case 'v': to(x, num() + oy); break; case 'z': P.CloseFigure(); x = sx; y = sy; break;
        case 'c': case 's': { float a, b; if ((c | 32) == 'c') { a = num() + ox; b = num() + oy; } else if ((was | 32) == 'c' || (was | 32) == 's') { a = 2 * x - cx; b = 2 * y - cy; } else { a = x; b = y; } cx = num() + ox; cy = num() + oy; float e = num() + ox, f = num() + oy; P.AddBezier(x, y, a, b, cx, cy, e, f); x = e; y = f; break; }
        case 'a': { double rx = fabs(num()), ry = fabs(num()), ph = num() * 3.14159265 / 180; bool big = flag(), sw = flag(); double ex = num() + ox, ey = num() + oy, co = cos(ph), si = sin(ph), dx = (x - ex) / 2, dy = (y - ey) / 2, x1 = co * dx + si * dy, y1 = -si * dx + co * dy; if (!rx || !ry) { to((float)ex, (float)ey); break; } double l = x1 * x1 / (rx * rx) + y1 * y1 / (ry * ry); if (l > 1) { rx *= sqrt(l); ry *= sqrt(l); }
            double d = rx * rx * y1 * y1 + ry * ry * x1 * x1, k = d ? sqrt(fmax(0, (rx * rx * ry * ry - d) / d)) * (big == sw ? -1 : 1) : 0, c1 = k * rx * y1 / ry, c2 = -k * ry * x1 / rx, mxx = co * c1 - si * c2 + (x + ex) / 2, myy = si * c1 + co * c2 + (y + ey) / 2, a0 = atan2((y1 - c2) / ry, (x1 - c1) / rx), a1 = atan2((-y1 - c2) / ry, (-x1 - c1) / rx) - a0; if (sw && a1 < 0) a1 += 6.2831853; if (!sw && a1 > 0) a1 -= 6.2831853;
            int n = (int)ceil(fabs(a1) / 1.5708 - 1e-6); if (n < 1) n = 1; double st = a1 / n, q = 4. / 3 * tan(st / 4); auto pt = [&](double u, double v) { return PointF((float)(mxx + co * rx * u - si * ry * v), (float)(myy + si * rx * u + co * ry * v)); }; for (int i = 0; i < n; i++) { double u = a0 + i * st, v = u + st; P.AddBezier(pt(cos(u), sin(u)), pt(cos(u) - q * sin(u), sin(u) + q * cos(u)), pt(cos(v) + q * sin(v), sin(v) - q * cos(v)), pt(cos(v), sin(v))); } x = (float)ex; y = (float)ey; break; }
        default: return; } was = c;
    }
}
static std::map<S, const char*>& pack() { static std::map<S, const char*> m; if (m.empty()) { HRSRC r = FindResourceW(0, L"ICONS", RT_RCDATA); HGLOBAL h = r ? LoadResource(0, r) : 0; if (h) { auto p = (const char*)LockResource(h), e = p + SizeofResource(0, r); while (p < e) { auto t = (const char*)memchr(p, '\t', e - p), z = (const char*)memchr(p, '\n', e - p); if (!t || !z) break; m[S(p, t)] = t; p = z + 1; } } m[""] = 0; } return m; }
const std::vector<S>& ui::icons() { static std::vector<S> v; if (v.empty()) for (auto& i : pack()) if (i.second) v.push_back(i.first); return v; }
void ui::icon(const S& n, float x, float y, float s, DWORD c) { static std::map<S, std::vector<GraphicsPath*>> all; auto f = all.find(n); if (f == all.end()) { f = all.emplace(n, std::vector<GraphicsPath*>()).first; auto i = pack().find(n); if (i != pack().end()) for (auto p = i->second; p && *p == '\t'; ) { p++; auto q = new GraphicsPath(); shape(*q, p); f->second.push_back(q); while (*p != '\t' && *p != '\n') p++; } } if (f->second.empty()) return; Matrix m; g->GetTransform(&m); g->TranslateTransform(x - s / 2, y - s / 2); g->ScaleTransform(s / 24, s / 24); SolidBrush b((Color(c))); for (auto p : f->second) g->FillPath(&b, p); g->SetTransform(&m); }
// The logo, the same shapes as in logo/make_logo.py and G.java.
void ui::logo(float cx, float cy, float s) {
    static const float O[3][8] = { {7,13,50,86,50,77.5f,18.2f,21}, {24.5f,13,50,58,50,51.5f,31.2f,18.6f}, {38,13,50,34,50,29,41.6f,14.8f} }, I[3][10] = { {7,13,27.5f,23.5f,50,63.5f,50,77.5f,18.2f,21}, {24.5f,13,36,19,50,43.5f,50,51.5f,31.2f,18.6f}, {38,13,46.2f,17.2f,50,23.8f,50,29,41.6f,14.8f} };
    float k = s / 86, x = cx - 50 * k, y = cy - 49.5f * k; auto side = [&](const float* q, int n, DWORD a, DWORD b, float end) { for (int m = 0; m < 2; m++) { PointF t[5]; for (int i = 0; i < n; i++) t[i] = { x + (m ? 100 - q[2 * i] : q[2 * i]) * k, y + q[2 * i + 1] * k }; GraphicsPath p; p.AddPolygon(t, n); grad(p, y + 13 * k, (end - 13) * k, a, b); } };
    for (int n = 0; n < 3; n++) { bool hot = n == 2; side(I[n], 5, hot ? mix(ACC, 0xFFFFFFFF, .36f) : 0xFFFCFDFF, hot ? ACC : 0xFFA8B4C4, O[n][3]); side(O[n], 4, hot ? mix(ACC, 0xFF000000, .08f) : 0xFFB0BBCA, hot ? mix(ACC, 0xFF000000, .4f) : 0xFF545F6F, O[n][3]); }
}
/** The picture of a program or file, fetched from Windows beside the window. Null until it is there. */
static std::map<S, Bitmap*> pics; static std::vector<S> wish; static SRWLOCK pl = SRWLOCK_INIT; static bool busy;
static DWORD WINAPI fetch(void*) {
    CoInitializeEx(0, COINIT_MULTITHREADED); for (;;) { S id; AcquireSRWLockExclusive(&pl); if (wish.empty()) { busy = false; ReleaseSRWLockExclusive(&pl); break; } id = wish.back(); wish.pop_back(); ReleaseSRWLockExclusive(&pl);
        Bytes png; Bitmap* o = 0; if (act::icon(id, png)) if (IStream* s = SHCreateMemStream(png.data(), (UINT)png.size())) { Bitmap in(s); if (in.GetLastStatus() == Ok && in.GetWidth()) { o = new Bitmap(96, 96, PixelFormat32bppPARGB); Graphics q(o); q.SetInterpolationMode(InterpolationModeHighQualityBicubic); q.DrawImage(&in, 0, 0, 96, 96); } s->Release(); } AcquireSRWLockExclusive(&pl); pics[id] = o; ReleaseSRWLockExclusive(&pl); PostMessageW(win, WM_DESK, 3, 0); }
    CoUninitialize(); return 0;
}
Bitmap* ui::pic(const S& id) { if (id.compare(0, 4, "app:") && id.compare(0, 5, "file:")) return 0; AcquireSRWLockExclusive(&pl); auto i = pics.find(id); Bitmap* b = i == pics.end() ? 0 : i->second; bool go = false; if (i == pics.end()) { auto w = std::find(wish.begin(), wish.end(), id); if (w != wish.end()) wish.erase(w); wish.push_back(id); if (wish.size() > 60) wish.erase(wish.begin()); if (!busy) go = busy = true; } ReleaseSRWLockExclusive(&pl); if (go) { HANDLE h = CreateThread(0, 262144, fetch, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); if (h) CloseHandle(h); else busy = false; } return b; }
void ui::image(Bitmap* b, float x, float y, float s, float a) { if (!b) return; if (a >= 1) { g->DrawImage(b, RectF(x, y, s, s)); return; } ColorMatrix m = { { {1,0,0,0,0},{0,1,0,0,0},{0,0,1,0,0},{0,0,0,a,0},{0,0,0,0,1} } }; ImageAttributes t; t.SetColorMatrix(&m); g->DrawImage(b, RectF(x, y, s, s), 0, 0, (float)b->GetWidth(), (float)b->GetHeight(), UnitPixel, &t); }

// ---- things to click ----
void ui::hit(float x, float y, float w, float h, int id, Fn f, Dg d) {
    RectF r(x, y, w, h); if (inA >= 0) { Area& a = areas[inA]; r.Y -= a.off; RectF c; if (!RectF::Intersect(c, r, a.r)) return; r = c; } hits.push_back({ r, id, f, d }); if (focus == id) edge(x - 3, y - 3, w + 6, h + 6, 8, 1.5f, 0xFFFFFFFF); }
void ui::button(float x, float y, float w, float h, const W& t, int id, bool on, Fn f, const S& ic, bool able) {
    float k = press == id ? 1.5f : 0; bool o = hover == id && able; DWORD a = on ? mix(0xFF2A2F37, ACC, .86f) : 0xFF3B434E, b = on ? mix(0xFF14171C, ACC, .55f) : 0xFF21262E, c = !able ? FAINT : on ? 0xFFFFFFFF : TXT; if (o) { a = mix(a, 0xFFFFFFFF, .1f); b = mix(b, 0xFFFFFFFF, .07f); } y += k; plate(x, y, w, h, std::min(h * .28f, 11.f), a, b); float s = std::min(16.f, h * .44f), q = ic.empty() ? 0 : s * 1.35f;
    if (t.empty()) icon(ic, x + w / 2, y + h / 2, std::min(h * .56f, 22.f), c); else { float room = w - 16 - (q ? q + 6 : 0), n = std::min(textW(t, s, true), room), l = x + (w - n - (q ? q + 6 : 0)) / 2; if (q) icon(ic, l + q / 2, y + h / 2, q, c); text(t, l + (q ? q + 6 : 0) + (n < room ? 0 : 0), y + h / 2, s, c, -1, true, room); } if (able) hit(x, y - k, w, h, id, f); }
void ui::toggle(float x, float y, float w, const W& t, const W& sub, bool on, int id, Fn f, bool able) {
    float h = sub.empty() ? 40.f : 58.f; if (hover == id) box(x - 10, y - 8, w + 20, h, 10, 0x12FFFFFF, 0x12FFFFFF); text(t, x, y + (sub.empty() ? 12 : 10), 17, able ? TXT : FAINT, -1, true, w - 74); if (!sub.empty()) text(sub, x, y + 32, 13.5f, DIM, -1, false, w - 74);
    float X = x + w - 58, Y = y + (sub.empty() ? 0 : 8); well(X, Y, 58, 25, 12.5f); if (on) box(X + 2, Y + 2, 54, 21, 10.5f, mix(0xFF14171C, ACC, .9f), mix(0xFF14171C, ACC, .55f)); float c = X + (on ? 43 : 15); hex(c, Y + 13, 13.5f, 0xFF050607); { GraphicsPath p; float r = 12, q = 6, v = 10.4f; poly(p, { {c - r,Y + 12.5f},{c - q,Y + 12.5f - v},{c + q,Y + 12.5f - v},{c + r,Y + 12.5f},{c + q,Y + 12.5f + v},{c - q,Y + 12.5f + v} }); grad(p, Y + 2, 21, 0xFFC6CED9, 0xFF5D6774); } if (able) hit(x - 10, y - 8, w + 20, h, id, f); }
static bool fresh, inSheet;
void ui::field(float x, float y, float w, float h, const W& now, const W& hint, int id, std::function<void(const W&)> done, std::function<void(const W&)> live, bool many) {
    if (fresh && inSheet) { fresh = false; PostMessageW(win, WM_DESK, 4, id); }        // the first field of a new sheet is ready to type in
    well(x, y, w, h, 8); if (hover == id) edge(x, y, w, h, 8, 1.2f, 0xFF5A6472); W one = now; for (auto& c : one) if (c < 32) c = L' '; text(one.empty() ? hint : one, x + 12, y + h / 2, 15, one.empty() ? FAINT : TXT, -1, false, w - 24); float oy = inA >= 0 ? areas[inA].off : 0; hit(x, y, w, h, id, [=] { typing(x, y - oy, w, many ? std::max(h, 92.f) : h, now, many, done, live); }); }

// ---- long lists ----
float ui::scroll(int id, float x, float y, float w, float h, float full) { Area& a = areas[id]; a.r = RectF(x, y, w, h); a.full = full; a.live = true; a.off = std::max(0.f, std::min(a.off, std::max(0.f, full - h))); inA = id; saved = g->Save(); g->SetClip(a.r); g->TranslateTransform(0, -a.off); return a.off; }
bool ui::seen(float y, float h) { if (inA < 0) return true; Area& a = areas[inA]; return y + h - a.off > a.r.Y && y - a.off < a.r.Y + a.r.Height; }
void ui::endScroll() { int id = inA; if (id < 0) return; Area& a = areas[id]; inA = -1; g->Restore(saved); if (a.full <= a.r.Height + 1) return; float x = a.r.X + a.r.Width + 3, H = a.r.Height, b = std::max(28.f, H * H / a.full), s = a.full - H, t = a.r.Y + (H - b) * a.off / s; box(x, a.r.Y, 7, H, 3.5f, 0xFF06080B, 0xFF0D1116); int hid = 900000 + id; bool on = hover == hid || press == hid; box(x + 1, t, 5, b, 2.5f, on ? ACC : 0xFF5A6472, on ? ACC : 0xFF39424E); float y0 = a.r.Y; hit(x - 4, a.r.Y, 14, H, hid, nullptr, [=](int, float, float my) { areas[id].off = std::max(0.f, std::min(s, (my - y0 - b / 2) / (H - b) * s)); redraw(); }); }
void ui::wheel(float x, float y, float d) { Area* f = 0; for (auto& a : areas) if (a.second.live && a.second.r.Contains(x, y) && (!f || a.second.r.Width * a.second.r.Height < f->r.Width * f->r.Height)) f = &a.second; if (!f) return; float o = f->off; f->off = std::max(0.f, std::min(std::max(0.f, f->full - f->r.Height), f->off - d * 74)); if (o != f->off) redraw(); }
void ui::rewind(int id) { areas[id].off = 0; }

// ---- plates above the page ----
struct Sheet { float w, h; W title; std::function<void(float, float, float, float)> body; }; static std::vector<Sheet> stack;
void ui::sheet(float w, float h, const W& t, const std::function<void(float, float, float, float)>& body) { stack.push_back({ w, h, t, body }); fresh = true; focus = -1; redraw(); }
bool ui::closeSheet() { typed(); if (stack.empty()) return false; stack.pop_back(); fresh = false; focus = -1; redraw(); return true; }
bool ui::sheets() { return !stack.empty(); }
void ui::drawSheets(float w, float h) {
    if (stack.empty()) return; hits.clear(); for (auto& a : areas) a.second.live = false; Sheet s = stack.back(); float H = std::min(s.h, h - 104), x = (w - s.w) / 2, y = 82 + (h - 102 - H) / 2; box(22, 82, w - 44, h - 104, 22, 0xC4050608, 0xC4050608); hit(22, 82, w - 44, h - 104, 899999, [] { closeSheet(); }); hit(x - 5, y - 5, s.w + 10, H + 12, 899995, nullptr); box(x - 5, y - 5, s.w + 10, H + 12, 24, 0x50000000, 0x50000000);
    box(x, y, s.w, H, 20, 0xFF3A424D, 0xFF1B2027); box(x + 3, y + 3, s.w - 6, H - 6, 18, 0xFF1C2128, 0xFF12161B); edge(x + .5f, y + .5f, s.w - 1, H - 1, 20, 1, 0x40FFFFFF); line(x + 26, y + 1, x + 150, y + 1, 2.5f, ACC); text(s.title, x + 28, y + 32, 20, TXT, -1, true, s.w - 100); button(x + s.w - 54, y + 15, 34, 32, L"", 899998, false, [] { closeSheet(); }, "close"); inSheet = true; s.body(x + 28, y + 64, s.w - 56, H - 64 - 24); inSheet = fresh = false;
}
void ui::sure(const W& t, const W& s, const W& yes, Fn f) { sheet(500, 230, t, [=](float x, float y, float w, float h) { para(s, x, y, 16, DIM, w); button(x, y + h - 42, w / 2 - 7, 42, L"Cancel", 899997, false, [] { closeSheet(); }); button(x + w / 2 + 7, y + h - 42, w / 2 - 7, 42, yes, 899996, true, [=] { closeSheet(); f(); }); }); }
static W said; static bool saidBad; static ULONGLONG saidTill; void ui::say(const W& s, bool bad) { said = s; saidBad = bad; saidTill = GetTickCount64() + 3600; SetTimer(win, 3, 3700, 0); redraw(); }
void ui::drawSay(float w, float h) { if (GetTickCount64() > saidTill) return; float n = std::min(textW(said, 16, true) + 60, w - 120), x = (w - n) / 2, y = h - 76; plate(x, y, n, 42, 12, saidBad ? 0xFF5A2A26 : 0xFF2B323C, saidBad ? 0xFF321614 : 0xFF181C22); edge(x, y, n, 42, 12, 1.4f, saidBad ? BAD : ACC); text(said, w / 2, y + 21, 16, TXT, 0, true, n - 40); }

// ---- typing: a small window of its own lies over the field while something is typed ----
static HWND ed, edw; static std::function<void(const W&)> edDone, edLive; static bool edMany; static HFONT edf; static HBRUSH edb; static WNDPROC edOld;
static W edText() { int n = GetWindowTextLengthW(ed); W s(n, 0); if (n) GetWindowTextW(ed, &s[0], n + 1); W o; for (wchar_t c : s) if (c != L'\r') o += c; return o; }
static void edEnd(bool ok) { if (!edw) return; W s = edText(); auto f = edDone; HWND w = edw; edw = ed = 0; edDone = edLive = nullptr; DestroyWindow(w); if (ok && f) f(s); redraw(); }
static LRESULT CALLBACK edProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_KEYDOWN && (w == VK_ESCAPE || w == VK_TAB || w == VK_RETURN && (!edMany || GetKeyState(VK_CONTROL) < 0))) { edEnd(w != VK_ESCAPE); SetForegroundWindow(win); if (w == VK_RETURN) PostMessageW(win, WM_DESK, 5, 0); return 0; } if (m == WM_CHAR && (w == VK_ESCAPE || w == VK_TAB || w == VK_RETURN && !edMany || w == 10)) return 0; if (m == WM_KEYDOWN && w == 'A' && GetKeyState(VK_CONTROL) < 0) { SendMessageW(h, EM_SETSEL, 0, -1); return 0; } return CallWindowProcW(edOld, h, m, w, l); }
static LRESULT CALLBACK edwProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_CTLCOLOREDIT) { SetTextColor((HDC)w, RGB(237, 241, 247)); SetBkColor((HDC)w, RGB(7, 9, 12)); return (LRESULT)edb; } if (m == WM_COMMAND && HIWORD(w) == EN_KILLFOCUS && edw == h) { PostMessageW(h, WM_APP, 0, 0); return 0; } if (m == WM_APP) { edEnd(true); return 0; } if (m == WM_COMMAND && HIWORD(w) == EN_CHANGE && edLive && ed) { auto f = edLive; f(edText()); redraw(); return 0; } if (m == WM_ERASEBKGND) { RECT r; GetClientRect(h, &r); FillRect((HDC)w, &r, edb); HBRUSH b = CreateSolidBrush(RGB(255, 90, 54)); FrameRect((HDC)w, &r, b); DeleteObject(b); return 1; } return DefWindowProcW(h, m, w, l); }
bool ui::typed() { if (!edw) return false; edEnd(true); return true; }
void ui::typing(float x, float y, float w, float h, const W& now, bool many, std::function<void(const W&)> done, std::function<void(const W&)> live) {
    typed(); static bool reg; HINSTANCE in = GetModuleHandleW(0); if (!reg) { reg = true; edb = CreateSolidBrush(RGB(7, 9, 12)); WNDCLASSW c = {}; c.lpfnWndProc = edwProc; c.hInstance = in; c.lpszClassName = L"ValkyrEdit" TAG; c.hCursor = LoadCursorW(0, IDC_IBEAM); RegisterClassW(&c); } edDone = done; edLive = nullptr; edMany = many; RECT r; GetWindowRect(win, &r); int X = r.left + (int)((x + M) * K), Y = r.top + (int)((y + M) * K), W_ = (int)(w * K), H = (int)(h * K), f = (int)(15.5f * K), p = (int)(10 * K);
    if (edf) DeleteObject(edf); edf = CreateFontW(-f, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, FACE); edw = CreateWindowExW(WS_EX_TOOLWINDOW, L"ValkyrEdit" TAG, L"", WS_POPUP | WS_CLIPCHILDREN, X, Y, W_, H, win, 0, in, 0); int lh = f * 13 / 10, t = many ? (int)(6 * K) : (H - lh) / 2; W s; for (wchar_t c : now) { if (c == L'\n') s += L'\r'; s += c; }
    ed = CreateWindowExW(0, L"EDIT", s.c_str(), WS_CHILD | WS_VISIBLE | (many ? ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN : ES_AUTOHSCROLL), p, t, W_ - 2 * p, many ? H - 2 * t : lh, edw, 0, in, 0); edOld = (WNDPROC)SetWindowLongPtrW(ed, GWLP_WNDPROC, (LONG_PTR)edProc); SendMessageW(ed, WM_SETFONT, (WPARAM)edf, 0); SendMessageW(ed, EM_LIMITTEXT, 4000, 0); SendMessageW(ed, EM_SETSEL, 0, -1); edLive = live;
#ifdef DH_TEST
    ShowWindow(edw, SW_SHOWNOACTIVATE);
#else
    ShowWindow(edw, SW_SHOW); SetForegroundWindow(edw); SetFocus(ed);
#endif
}

// ---- mouse and keys ----
static Hit* at(float x, float y) { for (size_t i = hits.size(); i--;) if (hits[i].r.Contains(x, y)) return &hits[i]; return 0; }
static Dg drag; static Fn click; static float dx, dy; static bool moved;
static void run(int id) { for (auto& h : hits) if (h.id == id && h.f) { Fn f = h.f; f(); break; } redraw(); }
LRESULT ui::mouse(UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSELEAVE) { if (!drag) { hover = -1; mx = my = -1; redraw(); } return 0; } if (m == WM_MOUSEWHEEL) { POINT p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) }; ScreenToClient(win, &p); if (typed()) return 0; wheel(p.x / K - M, p.y / K - M, GET_WHEEL_DELTA_WPARAM(w) / 120.f); return 0; }
    mx = GET_X_LPARAM(l) / K - M; my = GET_Y_LPARAM(l) / K - M; Hit* h = at(mx, my); int id = h && (h->f || h->d) ? h->id : -1;
    if (m == WM_MOUSEMOVE) { if (drag) { if (!moved && fabs(mx - dx) + fabs(my - dy) > 6) moved = true; if (moved) { Dg d = drag; d(1, mx, my); redraw(); } } else if (id != hover) { hover = id; redraw(); TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, win }; TrackMouseEvent(&t); } return 0; }
    if (m == WM_LBUTTONDOWN) { typed(); press = id; focus = -1; moved = false; dx = mx; dy = my; drag = h ? h->d : nullptr; click = h ? h->f : nullptr; SetCapture(win); if (drag) { Dg d = drag; d(0, mx, my); } redraw(); return 0; }
    if (m == WM_LBUTTONUP) { int p = press; Dg d = drag; Fn f = click; drag = nullptr; click = nullptr; press = -1; ReleaseCapture(); if (d && (moved || !f)) d(2, mx, my); else if (id >= 0 && id == p && f) f(); redraw(); } return 0;
}
void ui::tab(bool back) { std::vector<int> v; for (auto& h : hits) if (h.f) v.push_back(h.id); if (v.empty()) return; int n = (int)v.size(), i = (int)(std::find(v.begin(), v.end(), focus) - v.begin()); if (i == n) i = back ? 0 : -1; focus = v[(i + (back ? n - 1 : 1)) % n]; redraw(); }

// ---- the window itself: only its own shape is there, with a soft shadow; what is beside it stays free ----
void ui::present(float w, float h, const std::function<void(GraphicsPath&)>& shape, const std::function<void()>& still, const std::function<void()>& live) {
    pending = false; if (IsIconic(win)) return; int X = (int)ceilf((w + 2 * M) * K), Y = (int)ceilf((h + 2 * M) * K); static HDC md; static HBITMAP bm; static BYTE* bits; static int bw, bh; static std::vector<DWORD> back; auto prep = [&](Graphics& q) { q.SetSmoothingMode(SmoothingModeAntiAlias); q.SetPixelOffsetMode(PixelOffsetModeHalf); q.SetTextRenderingHint(TextRenderingHintAntiAlias); q.SetInterpolationMode(InterpolationModeHighQualityBilinear); q.ScaleTransform(K, K); q.TranslateTransform(M, M); };
    if (bw != X || bh != Y) {
        if (!md) md = CreateCompatibleDC(0); BITMAPINFO b = {}; b.bmiHeader = { sizeof b.bmiHeader, X, -Y, 1, 32 }; HBITMAP n = CreateDIBSection(md, &b, 0, (void**)&bits, 0, 0); if (!n) return; SelectObject(md, n); if (bm) DeleteObject(bm); bm = n; bw = X; bh = Y; back.assign((size_t)X * Y, 0);
        std::vector<DWORD> metal((size_t)X * Y); unsigned s = 7; for (int y = 0; y < Y; y++) { DWORD c = mix(0xFF434C58, 0xFF15191F, (float)y / Y); int x = 0; while (x < X) { s = s * 1103515245 + 12345; int l = (int)((14 + (s >> 16 & 127)) * K), a = s >> 8 & 15; DWORD v = mix(c, s & 0x800000 ? 0xFFFFFFFF : 0xFF000000, a / 255.f); for (int e = std::min(X, x + l); x < e; x++) metal[(size_t)y * X + x] = v; } }      // brushed metal
        Bitmap mb(X, Y, X * 4, PixelFormat32bppRGB, (BYTE*)metal.data()), bk(X, Y, X * 4, PixelFormat32bppPARGB, (BYTE*)back.data()); Graphics q(&bk); prep(q); g = &q; GraphicsPath p(FillModeWinding); shape(p); for (int i = 12; i > 0; i--) { Pen t(Color(9 + (12 - i) / 2, 0, 0, 0), i * 2.f); t.SetLineJoin(LineJoinRound); q.DrawPath(&t, &p); }
        { Matrix m(K, 0, 0, K, M * K, M * K); GraphicsPath* d = p.Clone(); d->Transform(&m); q.ResetTransform(); TextureBrush t(&mb); q.FillPath(&t, d); delete d; q.ResetTransform(); q.ScaleTransform(K, K); q.TranslateTransform(M, M); } { Pen t(Color(0xFF040506), 1.6f); q.DrawPath(&t, &p); } still(); g = 0;
    }
    memcpy(bits, back.data(), back.size() * 4); { Bitmap d(X, Y, X * 4, PixelFormat32bppPARGB, bits); Graphics q(&d); prep(q); g = &q; hits.clear(); for (auto& a : areas) a.second.live = false; live(); g = 0; }
    SIZE z = { X, Y }; POINT o = {}; BLENDFUNCTION f = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(win, 0, 0, &z, md, &o, 0, &f, ULW_ALPHA);
}
