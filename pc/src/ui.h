// The parts Valkyr's window is drawn with (ui.cpp). window.cpp holds the window and its first page, desk.cpp the pages that change the phone.
#pragma once
#include "dh.h"
#include <windowsx.h>
#include <objidl.h>
#include <shellapi.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
using namespace Gdiplus; typedef std::function<void()> Fn; typedef std::function<void(int, float, float)> Dg;      // a drag: 0 begins, 1 moves, 2 let go
namespace ui {
    const DWORD TXT = 0xFFEDF1F7, DIM = 0xFF9BA6B5, FAINT = 0xFF707B8A, ACC = 0xFFFF5A36, GOOD = 0xFF3BE07A, WARN = 0xFFFFB02E, BAD = 0xFFFF4530, NIGHT = 0xFF0B0D11;
    struct Hit { RectF r; int id; Fn f; Dg d; };
    extern std::vector<Hit> hits; extern HWND win; extern float K, mx, my; extern int hover, press, focus; extern Graphics* g; const float M = 14;      // K: pixels per unit. M: the room around the window for its shadow
    void begin(); void redraw(); void present(float w, float h, const std::function<void(GraphicsPath&)>& shape, const std::function<void()>& still, const std::function<void()>& live);
    DWORD mix(DWORD a, DWORD b, float t); DWORD al(DWORD c, float a); float lum(DWORD c);
    void poly(GraphicsPath& p, const std::vector<PointF>& t); void cutp(GraphicsPath& p, float x, float y, float w, float h, float k); void grad(GraphicsPath& p, float y, float h, DWORD a, DWORD b);
    void box(float x, float y, float w, float h, float k, DWORD a, DWORD b); void edge(float x, float y, float w, float h, float k, float t, DWORD c); void well(float x, float y, float w, float h, float k); void plate(float x, float y, float w, float h, float k, DWORD a, DWORD b); void line(float a, float b, float x, float y, float w, DWORD c); void hex(float x, float y, float r, DWORD c); void glow(float x, float y, float r, DWORD c, float ry = 0);
    float textW(const W& t, float s, bool b = false); W fitW(const W& t, float s, bool b, float room); void text(const W& t, float x, float y, float s, DWORD c, int al = -1, bool b = false, float room = 0); float para(const W& t, float x, float y, float s, DWORD c, float w, bool b = false);
    void icon(const S& n, float x, float y, float s, DWORD c); const std::vector<S>& icons(); void logo(float cx, float cy, float s); Bitmap* pic(const S& id); void image(Bitmap* b, float x, float y, float s, float a = 1);
    void hit(float x, float y, float w, float h, int id, Fn f, Dg d = nullptr); void button(float x, float y, float w, float h, const W& t, int id, bool on, Fn f, const S& ic = "", bool able = true); void toggle(float x, float y, float w, const W& t, const W& sub, bool on, int id, Fn f, bool able = true);
    void field(float x, float y, float w, float h, const W& now, const W& hint, int id, std::function<void(const W&)> done, std::function<void(const W&)> live = nullptr, bool many = false); void typing(float x, float y, float w, float h, const W& now, bool many, std::function<void(const W&)> done, std::function<void(const W&)> live); bool typed();
    float scroll(int id, float x, float y, float w, float h, float full); void endScroll(); bool seen(float y, float h); void wheel(float x, float y, float d); void rewind(int id);
    void sheet(float w, float h, const W& title, const std::function<void(float, float, float, float)>& body); bool closeSheet(); bool sheets(); void drawSheets(float w, float h); void sure(const W& t, const W& s, const W& yes, Fn f); void say(const W& s, bool bad = false); void drawSay(float w, float h);
    LRESULT mouse(UINT m, WPARAM w, LPARAM l); void tab(bool back); void quit();
}
using namespace ui;
// the pages DECK, SHORTCUTS and PHONE (desk.cpp)
#define WM_DRAW (WM_APP + 20)
#define WM_DESK (WM_APP + 21)
namespace desk { void page(int tab); void tick(); void got(const COPYDATASTRUCT* c); void news(WPARAM w, LPARAM l); void end(); bool key(WPARAM vk); void drop(HDROP d); W lyrics(); }
