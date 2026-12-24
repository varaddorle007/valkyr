// Valkyr's own window on the PC, and the question when a new phone wants to connect. Both run only while they are open.
#include "dh.h"
#include <windowsx.h>
#include <objidl.h>
#include <algorithm>
namespace Gdiplus { using std::min; using std::max; }
#include <gdiplus.h>
#include <dwmapi.h>
#include <tlhelp32.h>
#include <psapi.h>
#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"user32.lib")
using namespace Gdiplus; typedef std::function<void()> Fn;
static const DWORD TXT = 0xFFEDF1F7, DIM = 0xFF9BA6B5, FAINT = 0xFF707B8A, ACC = 0xFFFF5A36, GOOD = 0xFF3BE07A, WARN = 0xFFFFB02E;
struct Hit { RectF r; int id; Fn f; }; static std::vector<Hit> hits; static HWND win; static float K = 1; static int hover = -1, press = -1, focus = -1, cw, ch; static Graphics* g; static Bitmap* back; static const wchar_t* FACE = L"Bahnschrift"; static bool ask, atStart = true; static W askName, askCode;

// ---- the same metal look as on the phone ----
static DWORD mix(DWORD a, DWORD b, float t) { DWORD o = 0; for (int s = 0; s < 32; s += 8) { int x = a >> s & 255, y = b >> s & 255; o |= (DWORD)(x + (y - x) * t + .5f) << s; } return o; }
static void round(GraphicsPath& p, float x, float y, float w, float h, float r) { float d = r * 2; p.AddArc(x, y, d, d, 180, 90); p.AddArc(x + w - d, y, d, d, 270, 90); p.AddArc(x + w - d, y + h - d, d, d, 0, 90); p.AddArc(x, y + h - d, d, d, 90, 90); p.CloseFigure(); }
static void cutp(GraphicsPath& p, float x, float y, float w, float h, float k) { PointF t[] = { {x + k,y},{x + w - k,y},{x + w,y + k},{x + w,y + h - k},{x + w - k,y + h},{x + k,y + h},{x,y + h - k},{x,y + k} }; p.AddPolygon(t, 8); }
static void grad(GraphicsPath& p, float y, float h, DWORD a, DWORD b) { LinearGradientBrush q(PointF(0, y - 1), PointF(0, y + h + 1), Color(a), Color(b)); g->FillPath(&q, &p); }
static void box(float x, float y, float w, float h, float r, DWORD a, DWORD b) { GraphicsPath p; round(p, x, y, w, h, r); grad(p, y, h, a, b); }
static void well(float x, float y, float w, float h, float r) { box(x - 2, y - 2, w + 4, h + 4, r + 2, 0xFF020304, 0xFF4A535F); box(x, y, w, h, r, 0xFF06080B, 0xFF0D1116); }
static void line(float a, float b, float x, float y, float w, DWORD c) { Pen p(Color(c), w); g->DrawLine(&p, a, b, x, y); }
static void plate(float x, float y, float w, float h, float k, DWORD a, DWORD b) { { GraphicsPath p; cutp(p, x - 2, y - 2, w + 4, h + 5, k + 1); SolidBrush q(Color(0xE0040507)); g->FillPath(&q, &p); } GraphicsPath p; cutp(p, x, y, w, h, k); grad(p, y, h, a, b); line(x + k + 1, y + 1, x + w - k - 1, y + 1, 1.2f, 0x40FFFFFF); line(x + k, y + h - 1, x + w - k, y + h - 1, 1.2f, 0x70000000); }
static void dot(float x, float y, float r, DWORD c) { SolidBrush b((Color(c))); g->FillEllipse(&b, x - r, y - r, 2 * r, 2 * r); }
static void glow(float x, float y, float r, DWORD c) { GraphicsPath p; p.AddEllipse(x - r, y - r, 2 * r, 2 * r); PathGradientBrush b(&p); b.SetCenterColor(Color(c)); Color e(c & 0xFFFFFF); int n = 1; b.SetSurroundColors(&e, &n); g->FillPath(&b, &p); }
static float textW(const W& t, float s, bool b) { FontFamily f(FACE); Font n(&f, s, b ? FontStyleBold : FontStyleRegular, UnitPixel); RectF r; g->MeasureString(t.c_str(), -1, &n, PointF(0, 0), StringFormat::GenericTypographic(), &r); return r.Width; }
/** Text, centred on y. al: -1 left, 0 middle, 1 right. Shrinks a little when there is no room. */
static void text(const W& t, float x, float y, float s, DWORD c, int al = -1, bool b = false, float room = 0) { if (room > 0) { float w = textW(t, s, b); if (w > room) s = std::max(s * room / w, s * .6f); } FontFamily f(FACE); Font n(&f, s, b ? FontStyleBold : FontStyleRegular, UnitPixel); StringFormat q(StringFormat::GenericTypographic()); q.SetAlignment(al < 0 ? StringAlignmentNear : al ? StringAlignmentFar : StringAlignmentCenter); q.SetLineAlignment(StringAlignmentCenter); q.SetFormatFlags(q.GetFormatFlags() | StringFormatFlagsNoWrap | StringFormatFlagsNoClip); SolidBrush u((Color(c))); g->DrawString(t.c_str(), -1, &n, PointF(x, y + s * .06f), &q, &u); }
static float para(const W& t, float x, float y, float s, DWORD c, float w, bool b = false) { FontFamily f(FACE); Font n(&f, s, b ? FontStyleBold : FontStyleRegular, UnitPixel); StringFormat q(StringFormat::GenericTypographic()); RectF r; g->MeasureString(t.c_str(), -1, &n, RectF(0, 0, w, 900), &q, &r); SolidBrush u((Color(c))); g->DrawString(t.c_str(), -1, &n, RectF(x, y, w + 2, r.Height + 4), &q, &u); return y + r.Height; }
static void hit(float x, float y, float w, float h, int id, Fn f) { hits.push_back({ RectF(x, y, w, h), id, f }); if (focus == id) { Pen p(Color(0xFFFFFFFF), 1.5f); GraphicsPath q; round(q, x - 4, y - 4, w + 8, h + 8, 8); g->DrawPath(&p, &q); } }
// The logo, the same shapes as in logo/make_logo.py and G.java.
static void logo(float cx, float cy, float s) {
    static const float O[3][8] = { {7,13,50,86,50,77.5f,18.2f,21}, {24.5f,13,50,58,50,51.5f,31.2f,18.6f}, {38,13,50,34,50,29,41.6f,14.8f} }, I[3][10] = { {7,13,27.5f,23.5f,50,63.5f,50,77.5f,18.2f,21}, {24.5f,13,36,19,50,43.5f,50,51.5f,31.2f,18.6f}, {38,13,46.2f,17.2f,50,23.8f,50,29,41.6f,14.8f} };
    float k = s / 86, x = cx - 50 * k, y = cy - 49.5f * k; auto side = [&](const float* q, int n, DWORD a, DWORD b, float end) { for (int m = 0; m < 2; m++) { PointF t[5]; for (int i = 0; i < n; i++) t[i] = { x + (m ? 100 - q[2 * i] : q[2 * i]) * k, y + q[2 * i + 1] * k }; GraphicsPath p; p.AddPolygon(t, n); grad(p, y + 13 * k, (end - 13) * k, a, b); } };
    for (int n = 0; n < 3; n++) { bool hot = n == 2; side(I[n], 5, hot ? mix(ACC, 0xFFFFFFFF, .36f) : 0xFFFCFDFF, hot ? ACC : 0xFFA8B4C4, O[n][3]); side(O[n], 4, hot ? mix(ACC, 0xFF000000, .08f) : 0xFFB0BBCA, hot ? mix(ACC, 0xFF000000, .4f) : 0xFF545F6F, O[n][3]); }
}
static void button(float x, float y, float w, float h, const W& t, int id, bool on, Fn f) { float k = press == id ? 1.f : 0; bool o = hover == id; DWORD a = on ? mix(0xFF2A2F37, ACC, .86f) : 0xFF3B434E, b = on ? mix(0xFF14171C, ACC, .55f) : 0xFF21262E; if (o) { a = mix(a, 0xFFFFFFFF, .1f); b = mix(b, 0xFFFFFFFF, .07f); } plate(x, y + k * 1.5f, w, h, 7, a, b); text(t, x + w / 2, y + h / 2 + k * 1.5f, 16, on ? 0xFFFFFFFF : TXT, 0, true, w - 20); hit(x, y, w, h, id, f); }
static void toggle(float x, float y, float w, const W& t, const W& sub, bool on, int id, Fn f, bool able = true) { if (hover == id) box(x - 10, y - 8, w + 20, 58, 9, 0x12FFFFFF, 0x12FFFFFF); text(t, x, y + 10, 17, able ? TXT : FAINT, -1, true, w - 70); text(sub, x, y + 32, 13.5f, DIM, -1, false, w - 70); float X = x + w - 52, Y = y + 8; well(X, Y, 52, 26, 13); if (on) box(X + 2, Y + 2, 48, 22, 11, mix(0xFF14171C, ACC, .85f), mix(0xFF14171C, ACC, .6f)); float c = X + (on ? 39 : 13); dot(c, Y + 13, 10.5f, 0xFF050607); box(c - 9.5f, Y + 3.5f, 19, 19, 9.4f, 0xFFB9C2CE, 0xFF5D6774); hit(x - 10, y - 8, w + 20, 58, id, f); }

static const unsigned long long QR[37] = { 0x1fcd55a57full,0x10414acb41ull,0x175177955dull,0x17507b5c5dull,0x175127215dull,0x105f25de41ull,0x1fd555557full,0x17038500ull,0x17c2a65c7cull,0x1e943029aaull,0x344055ee3ull,0x1913d2e781ull,0x9da8a5ed7ull,0x2079e6820ull,0x448690efbull,0x1a214fd073ull,0x6e0b04ed7ull,0x638efc92aull,0x12c2b00707ull,0x91a24a5f1ull,0x8777978dcull,0x18a9d62988ull,0x4e77497fbull,0x4b390f3f1ull,0x4ebc55ed6ull,0x198a7b78a0ull,0x12e74ddef3ull,0x122bd08772ull,0x1fecc94ff4ull,0x188aad18ull,0x1fcaa80d57ull,0x105d4c951bull,0x1757b01ff7ull,0x17546fa2d9ull,0x175cb4cf07ull,0x104ce3d159ull,0x1fd0bb1c9full };      // leads to Valkyr.apk in the newest release
static void qr(float x, float y, float s) { box(x, y, s, s, 8, 0xFFFFFFFF, 0xFFFFFFFF); auto old = g->GetSmoothingMode(); g->SetSmoothingMode(SmoothingModeNone); int m = (int)(s * K / 45); float X = floorf((x * K + (s * K - m * 37) / 2)), Y = floorf((y * K + (s * K - m * 37) / 2)); g->ResetTransform(); SolidBrush b((Color(0xFF000000))); for (int r = 0; r < 37; r++) for (int c = 0; c < 37; c++) if (QR[r] >> (36 - c) & 1) g->FillRectangle(&b, (int)X + c * m, (int)Y + r * m, m, m); g->ScaleTransform(K, K); g->SetSmoothingMode(old); }

// ---- what is going on ----
static int state; static W phone; static bool hpLap, scrOk, autoOn, lapOn, agOn; static W agErr; static double cpu = -1, ram = -1; static ULONGLONG lastCpu, lastAt; static int cores = 1;
static HWND trayWnd() { return FindWindowW(L"ValkyrTray" TAG, 0); }
static void look() {
    HWND t = trayWnd(); DWORD_PTR r = 0; state = t && SendMessageTimeoutW(t, WM_APP + 3, 0, 0, SMTO_ABORTIFHUNG, 300, &r) ? (int)r : -1; Store s; s.load(); phone = s.phones.empty() ? L"" : s.phones.back().name; for (auto& p : s.phones) SecureZeroMemory(p.key, 32); scrOk = GetFileAttributesW(dataFile(L"screen-off.txt").c_str()) == INVALID_FILE_ATTRIBUTES; autoOn = autoStart(); lapOn = lightThere(); agOn = hooks::on();
    ULONGLONG c = 0; double m = 0; wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W exe = me; exe = exe.substr(exe.rfind(L'\\') + 1); HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32W e = { sizeof e }; for (BOOL k = Process32FirstW(h, &e); k; k = Process32NextW(h, &e)) if (e.th32ProcessID != GetCurrentProcessId() && !_wcsicmp(e.szExeFile, exe.c_str())) if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, 0, e.th32ProcessID)) { FILETIME a, b, x, y; if (GetProcessTimes(p, &a, &b, &x, &y)) c += (((ULONGLONG)x.dwHighDateTime << 32) | x.dwLowDateTime) + (((ULONGLONG)y.dwHighDateTime << 32) | y.dwLowDateTime); PROCESS_MEMORY_COUNTERS_EX q = { sizeof q }; if (GetProcessMemoryInfo(p, (PROCESS_MEMORY_COUNTERS*)&q, sizeof q)) m += std::min(q.PrivateUsage, q.WorkingSetSize) / 1048576.0; CloseHandle(p); } CloseHandle(h);
    ULONGLONG now = GetTickCount64(); static double sm = -1; if (lastAt && now > lastAt && c >= lastCpu) { double v = (c - lastCpu) / 1e4 / (now - lastAt) / cores * 100; sm = sm < 0 ? v : sm * .8 + v * .2; cpu = sm; } lastCpu = c; lastAt = now; ram = m;
}
static void tell(int c) { if (HWND t = trayWnd()) PostMessageW(t, WM_APP + 4, c, 0); SetTimer(win, 2, 250, 0); }
static void step(float x, float y, const W& n, const W& t, const W& s, float w) { dot(x + 15, y + 15, 16, 0xFF050607); dot(x + 15, y + 15, 14, ACC); text(n, x + 15, y + 15, 18, 0xFFFFFFFF, 0, true); text(t, x + 44, y + 8, 17, TXT, -1, true, w - 44); para(s, x + 44, y + 20, 14, DIM, w - 44); }

static void metal(float w, float h) {                      // the part that never changes is drawn once
    LinearGradientBrush b(PointF(0, -1), PointF(0, h + 1), Color(0xFF3A424D), Color(0xFF161A20)); g->FillRectangle(&b, 0.f, 0.f, w, h); unsigned s = 7; for (float y = 0; y < h; y += 1 / K) { float x = 0; while (x < w) { s = s * 1103515245 + 12345; float l = 20 + (s >> 16 & 127); int a = s >> 8 & 15; Pen p(Color(a, s & 0x800000 ? 255 : 0, s & 0x800000 ? 255 : 0, s & 0x800000 ? 255 : 0), 1 / K); g->DrawLine(&p, x, y, x + l, y); x += l + (s >> 20 & 31); } }
    for (int i = 0; i < 4; i++) { float x = i % 2 ? w - 17 : 17, y = i / 2 ? h - 17 : 17; dot(x, y + 1, 6.5f, 0xFF050607); box(x - 5.5f, y - 5.5f, 11, 11, 5.4f, 0xFF737D8B, 0xFF2B3139); line(x - 3.5f, y - 2.f, x + 3.5f, y + 2.f, 1.6f, 0xFF0C0E11); }
}
static void drawMain(float w, float h) {
    float m = w / 2; plate(m - 130, 10, 260, 40, 12, 0xFF4B5461, 0xFF242A32); { float n = textW(L"VALKYR", 24, true) / 2; logo(m - n - 3, 30, 27); text(L"VALKYR", m + 17, 30, 24, 0xFFF4F7FB, 0, true); } { GraphicsPath p; cutp(p, 22, 62, w - 44, h - 84, 16); grad(p, 62, h - 84, 0xFF0B0D11, 0xFF14181E); Pen q(Color(0xFF030405), 2); g->DrawPath(&q, &p); }
    bool up = state > 0 && state & 1, pairing = state > 0 && state & 2, any = state > 0 && state & 8, scr = state > 0 && state & 4; float x = 46, y = 88, lw = 392; DWORD led = up ? GOOD : any || pairing ? WARN : 0xFFFF4530; if (up) glow(x + 9, y + 10, 26, 0x8C3BE07A); dot(x + 9, y + 10, 8, 0xFF050607); dot(x + 9, y + 10, 5.5f, led);
    W t = state < 0 ? L"Valkyr is not running" : up ? phone + L" is connected" : pairing ? L"Ready to pair" : any ? L"Waiting for " + phone : L"No phone yet"; text(t, x + 30, y + 10, 23, TXT, -1, true, lw - 30);
    if (state < 0) { para(L"Start Valkyr.exe again.", x, y + 40, 15, DIM, lw); }
    else if ((!any || pairing) && !up) {
        float s = 186, X = x + lw - s; step(x, y + 48, L"1", L"Get the app", L"Scan the square with the phone's camera and install the app.", lw - s - 18); step(x, y + 146, L"2", L"Same Wi-Fi", L"Phone and PC use the same Wi-Fi.", lw - s - 18); qr(X, y + 46, s); text(L"github.com/varaddorle007/valkyr", x + lw, y + 246, 13, FAINT, 1); step(x, y + 268, L"3", L"Open Valkyr on the phone", L"The same number shows on both. Say yes on both, and it is done.", lw);
        if (!pairing) button(x, y + 342, lw, 44, L"Pair a phone", 10, true, [] { tell(1); }); else { float t2 = any ? lw - 134 : lw; text(L"Waiting for the phone\x2026", x + t2 / 2, y + 364, 16, WARN, 0, true); if (any) button(x + lw - 120, y + 342, 120, 44, L"Cancel", 12, false, [] { tell(3); }); } }
    else {
        para(up ? scr ? L"The phone shows this PC's screen now." : L"Everything works. Phone and PC talk directly to each other, encrypted. None of your data goes to the internet." : L"Open Valkyr on the phone, on the same Wi-Fi. It connects by itself.", x, y + 36, 15, scr && up ? WARN : DIM, lw);
        float Y = y + 112; text(L"WHAT VALKYR USES NOW", x, Y - 16, 13, DIM, -1, true); const wchar_t* n[] = { L"Processor", L"Memory" }; W v[] = { cpu < 0 ? W(L"--") : wfmt(cpu < .095 ? L"%.2f" : L"%.1f", cpu), ram < 0 ? W(L"--") : wfmt(L"%.0f", ram) }; const wchar_t* u[] = { L"%", L"MB" }; float bw = (lw - 14) / 2; for (int i = 0; i < 2; i++) { float X = x + i * (bw + 14); well(X, Y, bw, 96, 10); text(n[i], X + 16, Y + 20, 14, DIM); float a = textW(v[i], 40, true); text(v[i], X + 16, Y + 60, 40, TXT, -1, true); text(u[i], X + 24 + a, Y + 67, 18, DIM); }
        para(L"Measured now, all parts of Valkyr together, without this window.", x, Y + 106, 13, FAINT, lw); button(x, y + 290, lw, 44, L"Pair another phone or tablet", 10, false, [] { tell(1); }); button(x, y + 342, lw, 44, L"Forget all phones", 11, false, [] { if (MessageBoxW(win, L"Forget every paired phone? You can pair them again later.", APPNAME, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) tell(2); }); }
    line(462, 84, 462, h - 44, 1.4f, 0xFF242A32); float X = 488, W2 = w - 46 - X; y = 92; text(L"SETTINGS", X, y, 13, DIM, -1, true); y += 26;
    toggle(X, y, W2, L"Start with Windows", L"Then the phone always connects by itself.", autoOn, 20, [] { setAuto(!autoOn); }); y += 66; toggle(X, y, W2, L"The phone may show this screen", L"See this PC on the phone and use it from there.", scrOk, 21, [] { W f = dataFile(L"screen-off.txt"); if (scrOk) writeFile(f, "off", 3); else DeleteFileW(f.c_str()); }); y += 66;
    toggle(X, y, W2, L"Answer AI agents from the phone", agErr.empty() ? L"Claude, Codex, Antigravity ask there too." : agErr, agOn, 23, [] { S e; hooks::set(!agOn, e); agErr = wide(e); }); y += 66;
    if (hpLap) { toggle(X, y, W2, L"Colour the laptop keyboard", L"Windows asks for permission once.", lapOn, 22, [] { askAdmin(win, !lapOn); }); y += 66; } text(L"GOOD TO KNOW", X, y + 12, 13, DIM, -1, true); y = para(L"Close this window whenever you like. Valkyr keeps waiting for the phone; its icon is near the clock.", X, y + 28, 14.5f, DIM, W2); if (y < h - 130) y = para(L"For more lights (keyboards, fans, memory), start the free program OpenRGB and switch on its SDK Server. Valkyr finds it by itself.", X, y + 10, 14.5f, DIM, W2);
    text(L"Version 1.2", w - 46, h - 40, 12, FAINT, 1);
}
static void drawAsk(float w, float h) {
    { GraphicsPath p; cutp(p, 18, 18, w - 36, h - 36, 14); grad(p, 18, h - 36, 0xFF0B0D11, 0xFF14181E); Pen q(Color(0xFF030405), 2); g->DrawPath(&q, &p); } float m = w / 2; text(askName + L" wants to connect", m, 56, 22, TXT, 0, true, w - 90); text(L"Does the phone show the same number?", m, 88, 16, DIM, 0); well(m - 150, 110, 300, 84, 12); text(askCode.substr(0, 3) + L" " + askCode.substr(3), m, 154, 54, TXT, 0, true);
    float y = 210; bool o = hover == 30; box(m - 150, y, 24, 24, 6, 0xFF020304, o ? 0xFF5A6472 : 0xFF3A424D); box(m - 148, y + 2, 20, 20, 5, 0xFF0B0E12, 0xFF12161B); if (atStart) { Pen p(Color(ACC), 3); PointF t[] = { {m - 144,y + 12},{m - 139,y + 17},{m - 131,y + 7} }; g->DrawLines(&p, t, 3); } text(L"Start Valkyr with Windows", m - 116, y + 12, 15, TXT); hit(m - 154, y - 4, 312, 32, 30, [] { atStart = !atStart; });
    button(m - 226, h - 84, 220, 46, L"No", 31, false, [] { PostQuitMessage(IDNO); }); button(m + 6, h - 84, 220, 46, L"Yes, the same number", 32, true, [] { if (atStart) setAuto(true); PostQuitMessage(IDYES); });
}
static void paint(HDC dc) {
    RECT r; GetClientRect(win, &r); if (r.right < 1 || r.bottom < 1) return; float w = r.right / K, h = r.bottom / K; HDC md = CreateCompatibleDC(dc); HBITMAP bm = CreateCompatibleBitmap(dc, r.right, r.bottom); HGDIOBJ old = SelectObject(md, bm);
    if (!back || (int)back->GetWidth() != r.right || (int)back->GetHeight() != r.bottom) { delete back; back = new Bitmap(r.right, r.bottom, PixelFormat32bppRGB); Graphics q(back); q.SetSmoothingMode(SmoothingModeAntiAlias); q.ScaleTransform(K, K); g = &q; metal(w, h); g = 0; }
    { Graphics q(md); q.DrawImage(back, 0, 0, r.right, r.bottom); q.SetSmoothingMode(SmoothingModeAntiAlias); q.SetPixelOffsetMode(PixelOffsetModeHalf); q.SetTextRenderingHint(TextRenderingHintAntiAlias); q.ScaleTransform(K, K); g = &q; hits.clear(); if (ask) drawAsk(w, h); else drawMain(w, h); g = 0; } BitBlt(dc, 0, 0, r.right, r.bottom, md, 0, 0, SRCCOPY); SelectObject(md, old); DeleteObject(bm); DeleteDC(md);
}
static int at(LPARAM l) { float x = GET_X_LPARAM(l) / K, y = GET_Y_LPARAM(l) / K; for (size_t i = hits.size(); i--;) if (hits[i].r.Contains(x, y)) return hits[i].id; return -1; }
static void run(int id) { for (auto& h : hits) if (h.id == id) { Fn f = h.f; f(); break; } if (!ask) look(); InvalidateRect(win, 0, 0); }
static void size(HWND h, int dpi, bool centre) { K = dpi / 96.f; RECT r = { 0, 0, (LONG)(cw * K), (LONG)(ch * K) }; AdjustWindowRectExForDpi(&r, GetWindowLongW(h, GWL_STYLE), 0, GetWindowLongW(h, GWL_EXSTYLE), dpi); int w = r.right - r.left, hh = r.bottom - r.top; MONITORINFO m = { sizeof m }; GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTOPRIMARY), &m); SetWindowPos(h, 0, centre ? (m.rcWork.left + m.rcWork.right - w) / 2 : 0, centre ? (m.rcWork.top + m.rcWork.bottom - hh) / 2 : 0, w, hh, SWP_NOZORDER | SWP_NOACTIVATE | (centre ? 0 : SWP_NOMOVE)); }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) { case WM_PAINT: { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); paint(d); EndPaint(h, &p); return 0; } case WM_ERASEBKGND: return 1; case WM_TIMER: if (w == 2) KillTimer(h, 2); if (!IsIconic(h)) { look(); InvalidateRect(h, 0, 0); } return 0;
    case WM_MOUSEMOVE: { int i = at(l); if (i != hover) { hover = i; InvalidateRect(h, 0, 0); TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, h }; TrackMouseEvent(&t); } return 0; } case WM_MOUSELEAVE: hover = -1; InvalidateRect(h, 0, 0); return 0; case WM_SETCURSOR: if (LOWORD(l) == HTCLIENT) { SetCursor(LoadCursorW(0, hover >= 0 ? IDC_HAND : IDC_ARROW)); return TRUE; } break;
    case WM_LBUTTONDOWN: press = at(l); focus = -1; SetCapture(h); InvalidateRect(h, 0, 0); return 0; case WM_LBUTTONUP: { int i = at(l), p = press; press = -1; ReleaseCapture(); InvalidateRect(h, 0, 0); if (i >= 0 && i == p) run(i); return 0; }
    case WM_KEYDOWN: if (w == VK_ESCAPE) { if (ask) PostQuitMessage(IDNO); else DestroyWindow(h); } else if (w == VK_TAB && !hits.empty()) { int at = -1; for (size_t i = 0; i < hits.size(); i++) if (hits[i].id == focus) at = (int)i; int n = (int)hits.size(); at = GetKeyState(VK_SHIFT) < 0 ? (at <= 0 ? n - 1 : at - 1) : (at + 1) % n; focus = hits[at].id; InvalidateRect(h, 0, 0); } else if ((w == VK_SPACE || w == VK_RETURN) && focus >= 0) run(focus); return 0;
    case WM_DPICHANGED: { K = HIWORD(w) / 96.f; auto r = (RECT*)l; SetWindowPos(h, 0, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); InvalidateRect(h, 0, 0); return 0; } case WM_CLOSE: if (ask) { PostQuitMessage(IDNO); return 0; } break; case WM_DESTROY: if (!ask) PostQuitMessage(0); return 0; } return DefWindowProcW(h, m, w, l);
}
static int show(int w, int h, const wchar_t* title, DWORD ex) {
    ULONG_PTR tk; GdiplusStartupInput si; GdiplusStartup(&tk, &si, 0); { FontFamily f(FACE); if (!f.IsAvailable()) FACE = L"Segoe UI"; } cw = w; ch = h; HINSTANCE in = GetModuleHandleW(0); WNDCLASSW c = {}; c.lpfnWndProc = proc; c.hInstance = in; c.lpszClassName = ask ? L"ValkyrAsk" : L"ValkyrWindow" TAG; c.hIcon = LoadIconW(in, MAKEINTRESOURCEW(1)); RegisterClassW(&c); win = CreateWindowExW(ex, c.lpszClassName, title, WS_CAPTION | WS_SYSMENU | (ask ? 0 : WS_MINIMIZEBOX), CW_USEDEFAULT, 0, 400, 300, 0, 0, in, 0);
    BOOL dark = TRUE; DwmSetWindowAttribute(win, 20, &dark, sizeof dark); COLORREF cap = 0x4D423A; DwmSetWindowAttribute(win, 35, &cap, sizeof cap); size(win, GetDpiForWindow(win), true); if (!ask) { SYSTEM_INFO s; GetSystemInfo(&s); cores = s.dwNumberOfProcessors; wchar_t b[256] = L""; DWORD n = sizeof b; RegGetValueW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"SystemProductName", RRF_RT_REG_SZ, 0, b, &n); hpLap = wcsstr(b, L"Victus") || wcsstr(b, L"OMEN"); look(); SetTimer(win, 1, 1000, 0); }
#ifdef DH_TEST
    ShowWindow(win, SW_SHOWNOACTIVATE); SetWindowPos(win, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);     // checks must not get in the way
#else
    ShowWindow(win, SW_SHOW); SetForegroundWindow(win);
#endif
    MSG m; while (GetMessageW(&m, 0, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } return (int)m.wParam;
}
int window(const W&) { CoInitializeEx(0, COINIT_APARTMENTTHREADED); return show(900, 530, L"Valkyr", 0); }
// args: number name
int pairAsk(const W& a) { ask = true; askCode = a.substr(0, 6); askName = a.size() > 7 ? a.substr(7) : W(L"A phone"); if (askCode.size() < 6) return IDNO; if (askName.size() > 40) askName.resize(40); atStart = true; return show(520, 350, L"Valkyr - new phone", WS_EX_TOPMOST); }
