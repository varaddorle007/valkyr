// Small Direct2D helper used by the window and the overlay. Everything is drawn by the CPU, so no VRAM is taken from the game.
#pragma once
#include "app.h"
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <map>
namespace hr {
typedef D2D1_RECT_F RF; typedef D2D1_POINT_2F PF;
inline RF rc(float x, float y, float w, float h) { return D2D1::RectF(x, y, x + w, y + h); }
enum : UINT { C_BG = 0x111418, C_PANEL = 0x181C22, C_RAISE = 0x222831, C_LINE = 0x2A313B, C_TEXT = 0xE8ECF1, C_DIM = 0x98A2B0, C_FAINT = 0x66707E,
              C_GPU = 0x35D0BA, C_CPU = 0xF0A13A, C_FPS = 0xF3F6FA, C_MEM = 0x35D0BA, C_RAM = 0xF0A13A, C_HOT = 0xFF5136 };
enum Al { L_, C_, R_ };
struct Gfx {
    ID2D1RenderTarget* rt = nullptr; ID2D1SolidColorBrush* br = nullptr;
    void attach(ID2D1RenderTarget* t) { rt = t; if (rt) rt->CreateSolidColorBrush(D2D1::ColorF(0), &br); }
    void drop() { if (br) br->Release(); br = nullptr; rt = nullptr; }
    ID2D1SolidColorBrush* col(UINT c, float a = 1) { br->SetColor(D2D1::ColorF(c, a)); return br; }
    static const wchar_t* wide() {                                                  // BankGothic when the PC has it, else Bahnschrift
        static const wchar_t* n = nullptr; if (n) return n; n = L"Bahnschrift"; IDWriteFontCollection* c = 0;
        if (SUCCEEDED(g_dw->GetSystemFontCollection(&c))) { UINT32 i; BOOL e = FALSE; c->FindFamilyName(L"BankGothic Md BT", &i, &e); if (e) n = L"BankGothic Md BT"; c->Release(); } return n;
    }
    static ID2D1PathGeometry* geo(const std::vector<PF>& p, bool closed) {
        ID2D1PathGeometry* g = 0; ID2D1GeometrySink* s = 0; g_d2d->CreatePathGeometry(&g); g->Open(&s); s->BeginFigure(p[0], D2D1_FIGURE_BEGIN_FILLED); s->AddLines(p.data() + 1, (UINT32)p.size() - 1); s->EndFigure(closed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN); s->Close(); s->Release(); return g;
    }
    struct Stop { float at; UINT c; float a; };
    void gradient(ID2D1Geometry* g, PF a, PF b, std::initializer_list<Stop> v, float stroke = 0) {   // stroke 0 = fill
        std::vector<D2D1_GRADIENT_STOP> s; for (auto& x : v) s.push_back({ x.at, D2D1::ColorF(x.c, x.a) }); ID2D1GradientStopCollection* c = 0; ID2D1LinearGradientBrush* l = 0;
        rt->CreateGradientStopCollection(s.data(), (UINT32)s.size(), &c); rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, b), c, &l); if (stroke > 0) rt->DrawGeometry(g, l, stroke); else rt->FillGeometry(g, l); l->Release(); c->Release();
    }
    static IDWriteTextFormat* font(float size, int weight, int al, int fam) {     // fam 0 Bahnschrift, 1 icons, 2 Segoe UI
        static std::map<uint64_t, IDWriteTextFormat*> m; uint64_t k = ((uint64_t)(size * 8) << 32) | (weight << 8) | (al << 4) | fam;
        auto it = m.find(k); if (it != m.end()) return it->second; IDWriteTextFormat* f = 0;
        const wchar_t* n[] = { L"Bahnschrift", L"Segoe Fluent Icons", L"Segoe UI", wide() };
        g_dw->CreateTextFormat(n[fam], 0, (DWRITE_FONT_WEIGHT)weight, DWRITE_FONT_STYLE_NORMAL, fam == 0 ? DWRITE_FONT_STRETCH_SEMI_CONDENSED : DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f);
        f->SetTextAlignment(al == L_ ? DWRITE_TEXT_ALIGNMENT_LEADING : al == C_ ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
        f->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); f->SetWordWrapping(fam == 2 ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
        if (fam == 0 && al == L_) { DWRITE_TRIMMING t = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 }; IDWriteInlineObject* e = 0; if (SUCCEEDED(g_dw->CreateEllipsisTrimmingSign(f, &e))) { f->SetTrimming(&t, e); e->Release(); } }
        return m[k] = f;
    }
    void text(const std::wstring& s, RF r, float size, UINT c, Al al = L_, int weight = 400, int fam = 0, float a = 1) {
        rt->DrawText(s.c_str(), (UINT32)s.size(), font(size, weight, al, fam), r, col(c, a), D2D1_DRAW_TEXT_OPTIONS_NONE);   // clipping every text costs 6 MB
    }
    static float width(const std::wstring& s, float size, int weight = 400, int fam = 0) {
        IDWriteTextLayout* l = 0; if (FAILED(g_dw->CreateTextLayout(s.c_str(), (UINT32)s.size(), font(size, weight, L_, fam), 4000, 100, &l))) return 0;
        DWRITE_TEXT_METRICS m; l->GetMetrics(&m); l->Release(); return m.widthIncludingTrailingWhitespace;
    }
    void fill(RF r, UINT c, float a = 1) { rt->FillRectangle(r, col(c, a)); }
    void round(RF r, float rad, UINT c, float a = 1) { rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), col(c, a)); }
    void frame(RF r, float rad, UINT c, float a = 1, float w = 1) { r.left += .5f; r.top += .5f; r.right -= .5f; r.bottom -= .5f; rt->DrawRoundedRectangle(D2D1::RoundedRect(r, rad, rad), col(c, a), w); }
    void line(float x0, float y0, float x1, float y1, UINT c, float a = 1, float w = 1) { rt->DrawLine({ x0,y0 }, { x1,y1 }, col(c, a), w); }
    static PF pol(float cx, float cy, float r, float deg) { float a = deg * 3.14159265f / 180; return { cx + r * cosf(a), cy + r * sinf(a) }; }
    void arc(float cx, float cy, float r, float a0, float sweep, float w, UINT c, float a = 1) {
        if (sweep < .2f) return; ID2D1PathGeometry* g = 0; ID2D1GeometrySink* s = 0; g_d2d->CreatePathGeometry(&g); g->Open(&s);
        s->BeginFigure(pol(cx, cy, r, a0), D2D1_FIGURE_BEGIN_HOLLOW);
        s->AddArc(D2D1::ArcSegment(pol(cx, cy, r, a0 + sweep), { r,r }, 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, sweep > 180 ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
        s->EndFigure(D2D1_FIGURE_END_OPEN); s->Close(); rt->DrawGeometry(g, col(c, a), w); s->Release(); g->Release();
    }
    // a scrolling graph: breaks the line where a value was unavailable
    void graph(RF r, int n, float lo, float hi, UINT c, float (*get)(const void*, int), const void* ctx, int slots, bool area) {
        if (n < 2 || hi <= lo) return; float w = r.right - r.left, h = r.bottom - r.top, dx = w / (slots - 1), x0 = r.right - dx * (n - 1);
        for (int pass = area ? 0 : 1; pass < 2; pass++) {
            ID2D1PathGeometry* g = 0; ID2D1GeometrySink* s = 0; g_d2d->CreatePathGeometry(&g); g->Open(&s); bool open = false; float lx = 0;
            for (int i = 0; i <= n; i++) { float v = i < n ? get(ctx, i) : NA;
                if (!ok(v)) { if (open) { if (!pass) s->AddLine({ lx, r.bottom }); s->EndFigure(pass ? D2D1_FIGURE_END_OPEN : D2D1_FIGURE_END_CLOSED); open = false; } continue; }
                float t = (v - lo) / (hi - lo); t = t < 0 ? 0 : t > 1 ? 1 : t; PF p = { x0 + dx * i, r.bottom - t * h };
                if (!open) { if (pass) s->BeginFigure(p, D2D1_FIGURE_BEGIN_HOLLOW); else { s->BeginFigure({ p.x, r.bottom }, D2D1_FIGURE_BEGIN_FILLED); s->AddLine(p); } open = true; } else s->AddLine(p);
                lx = p.x; }
            s->Close(); if (pass) rt->DrawGeometry(g, col(c), 1.4f); else rt->FillGeometry(g, col(c, .13f)); s->Release(); g->Release();
        }
    }
};
struct MetricInfo { const wchar_t* name; const wchar_t* tag; const wchar_t* unit; UINT col; float top; };   // top 0 = automatic scale
extern const MetricInfo MI[M_COUNT];
std::wstring val(int m, float v, bool unit = true);
UINT heat(int m, float v);                       // metric colour, or a warning colour when a temperature is high
void drawOverlay(Gfx& g, float x, float y, float k, float* outW, float* outH, bool measure);
}
