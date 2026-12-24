// Gaming mode - shared types. This part of Valkyr was the program Headroom before; it runs as a process of its own (Valkyr.exe --game) and only while it is needed.
#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"d2d1.lib")
#pragma comment(lib,"dwrite.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"pdh.lib")
#pragma comment(lib,"psapi.lib")
#pragma comment(lib,"version.lib")
#pragma comment(lib,"uuid.lib")
#ifndef TAG
#ifdef DH_TEST
#define TAG L"Test"
#else
#define TAG L""
#endif
#endif
#ifndef GAMEWND
#define GAMEWND L"ValkyrGame" TAG           // the window of gaming mode. It is there, maybe hidden, as long as gaming mode runs
#endif
struct IDWriteFactory; struct ID2D1Factory;
std::wstring dataFile(const wchar_t* n); void openWindow();                 // from Valkyr itself: where settings are kept, and its normal window
namespace hr {
int run(HINSTANCE inst, const wchar_t* cmd); void takeOver(); std::vector<std::wstring> savedGames(bool& stay);

enum Metric { M_FPS, M_FT, M_LOW, M_GPU, M_GCLK, M_GTEMP, M_GPWR, M_VRAM, M_GVRAM,
              M_CPU, M_CCLK, M_CTEMP, M_CPWR, M_RAM, M_COUNT };
#define NA NAN                     // every value we cannot read stays NaN and is shown as unavailable
inline bool ok(float v) { return !isnan(v); }

// ---------- frames (etw.cpp) ----------
struct FrameSnap {
    bool live = false;             // app presented a frame in the last 2 seconds
    float fps = NA, ft = NA, low1 = NA;
    const wchar_t* api = L"";
    std::vector<float> recent;     // raw frame times (ms), oldest first, about the last 5 seconds
};
struct ActiveApp { DWORD pid; float fps; };
namespace etw {
    ULONG start();                 // 0 = ok, 5 = Windows said access denied
    void  flush();                 // ask Windows to hand over the frames it has buffered
    void  stop();
    bool  snapshot(const std::vector<DWORD>& pids, FrameSnap& out);
    float fpsOf(const std::vector<DWORD>& pids);
    void  active(std::vector<ActiveApp>& out);
    // every frame time after a QPC moment; used by the before/after test
    // adds nothing twice: give back the returned moment as the next `from`. 0 = no new frame
    int64_t range(const std::vector<DWORD>& pids, int64_t from, std::vector<float>& ms);
}

// ---------- sensors (sensors.cpp) ----------
struct Sensors {
    float v[M_COUNT];
    float core[64]; int cores = 0;
    float vramTotal = NA, vramReserved = NA, ramTotal = NA;   // MB
    float gpuPwrLimit = NA, gpuClkMax = NA, gpuMemClk = NA, gpuHeatLimit = NA;
    unsigned why = 0; bool whyOk = false;                     // NVIDIA's own reasons for not running faster
    int ocState = 0, ocCore = 0, ocMem = 0;                   // clock offsets the card has now, MHz like Afterburner. ocState 0 = not read yet, 1 = read, -1 = this card has none
    Sensors() { for (float& x : v) x = NA; for (float& x : core) x = NA; }
};
struct Specs { std::vector<std::pair<std::wstring, std::wstring>> rows; std::wstring gpu, cpu; };
struct Caps { int nvMaxFps = 0; bool vsyncForced = false; int hzMax = 0; };      // things that hold FPS back; only read, never changed
namespace sensors {
    // The readings come from a small second Valkyr.exe that only runs while something needs them. NVIDIA's, AMD's and Windows' counter
    // libraries take about 25 MB and never leave a program once loaded; ending the helper is the only way to give that back.
    int  child(const wchar_t* cmd);  // the helper itself. -1 = this start is not the helper
    void start(HWND notify, UINT msg, int periodMs);
    void stop();
    bool need(bool now);           // call twice a second; true = the helper was just let go, so the last readings are old
    HANDLE helper();
    void get(Sensors& out);
    void watchPid(DWORD pid);      // which app to read "game VRAM" for
    void readSpecs(Specs& s);
    void readCaps(Caps& c);
    void period(int ms);
}

// ---------- NVIDIA driver settings (nv.cpp) ----------
namespace nv {
    struct Want { unsigned id, v; bool adv; }; std::vector<Want> want();                   // what gaming mode asks for, from the user's choices
    bool present(); bool get(unsigned id, unsigned& v); bool set(unsigned id, bool has, unsigned v);          // for every program
    std::wstring gameOn(const std::wstring& path); bool gameOff(const std::wstring& path, const std::wstring& old);   // for one game
}
// ---------- gaming mode (boost.cpp) ----------
enum { B_POWER, B_HZ, B_NV, B_GAME, B_PRIO, B_APPS, B_COUNT, B_ADV = B_COUNT };     // B_ADV: the choices on the ADVANCED page
enum { A_LEAVE, A_SLOW, A_CLOSE };
struct BgApp { std::wstring exe, name, path; std::vector<DWORD> pids; float cpu = 0, mb = 0; bool window = false; int kind = 2; };
namespace boost {
    struct Row { std::wstring text; int st; };                   // st: 0 nothing to do, 1 will change, 2 changed now, 3 refused, 4 waiting for a game, 5 switched off by the user
    void init(); bool active(); void on(bool byProfile); void off(bool reopenApps); void tick(bool hold); void toggleItem(int i); void advChanged(); int turboNow(); void status(Row* r);
    void scan(); const std::vector<BgApp>& apps(); int act(const BgApp& a); void appChanged(BgApp a);
    bool holding(); bool needsRestart(); bool needsAdmin(); bool battery(); int graceLeft(); const std::wstring& message();
    void gameSettings(const std::wstring& path, std::wstring& gpuOld, std::wstring& nvOld); void gameUndo(const std::wstring& path, const std::wstring& gpuOld, const std::wstring& nvOld);
}
// ---------- overclock (oc.cpp) ----------
namespace oc {
    enum { CORE_LO = -200, CORE_HI = 250, MEM_LO = -500, MEM_HI = 1000, CORE_STEP = 30, MEM_STEP = 100, STEPS = 48 };        // MHz. Fixed limits, checked again by the helper
    enum { F_NONE, F_BASE, F_CORE, F_MEM, F_CHECK, F_DONE, F_STOPPED, F_CANT };
    struct Step { int mem, off, good; float score, mhz; };
    struct View { bool can = false, on = false, waiting = false, finding = false; int core = 0, mem = 0, stage = 0, left = 0, n = 0; const Step* step = nullptr; float gainCore = 0, gainMem = 0; std::wstring msg; };
    int child(const wchar_t* cmd); void read(); void tick(bool look); void apply(); void reset(); void modeOn(bool byItself); void modeOff(); void find(); void stopFind(); void done(); View view();
}
// ---------- before/after test (test.cpp) ----------
enum { T_IDLE, T_WAIT_A, T_REC_A, T_RESTART, T_WAIT_B, T_REC_B, T_DONE };
struct TestRun { std::vector<float> ms, sec, pf, pl; float fps = NA, low = NA, ft = NA; };
struct TestState { int st = T_IDLE, left = 0; bool front = false, redo = false, capLeft = false, sameProc = false; TestRun a, b; float dFps = NA, dLow = NA, nFps = NA, nLow = NA; std::wstring verdict, game; };
namespace test { void start(); void stop(); void skipRestart(); void tick(); bool running(); const TestState& state(); std::wstring line(); }

// ---------- history ----------
struct Hist {
    static const int N = 180;
    float r[N]; int head = 0, n = 0; float mn = NA, mx = NA;
    void push(float v) { r[head] = v; head = (head + 1) % N; if (n < N) n++;
        if (ok(v)) { if (!ok(mn) || v < mn) mn = v; if (!ok(mx) || v > mx) mx = v; } }
    float at(int i) const { return r[(head - n + i + 2 * N) % N]; }   // 0 = oldest
};

// ---------- app state (main.cpp) ----------
struct Config {
    std::wstring pick;             // empty = follow the app in front, else exe name
    bool overlay = true, onDesktop = false;
    int corner = 0;                // 0 TL, 1 TR, 2 BL, 3 BR
    int size = 1;                  // 0 S, 1 M, 2 L
    int alpha = 72;                // plate opacity %
    int zoom = 100; bool onTop = false;
    uint32_t items = 0;            // bitmask of Metric, bit 31 = frame graph
    uint32_t boost = (1u << B_COUNT) - 1;   // which parts of gaming mode are wanted
    int fpsCap = 0, vsync = 0, lat = 0, tex = 0, turbo = 0, prio = 0;       // ADVANCED page. fpsCap in FPS, the others: 0 = leave it (prio: 0 above normal, 1 high)
    int period = 1000, ocCore = 0, ocMem = 0; bool ocAuto = false;
    UINT hkMod = MOD_CONTROL | MOD_ALT, hkVk = 'F'; bool stay = false;      // stay: keep running for the overlay in every game
};
#define ITEM_GRAPH 0x80000000u
struct Target { DWORD pid = 0; HWND hwnd = 0; std::wstring exe, path; std::vector<DWORD> pids; };
struct State {
    Sensors s; FrameSnap f; Hist h[M_COUNT]; Target t; Config c; Specs specs; Caps caps;
    ULONG etwErr = 0; bool hotkeyOk = false, exclusive = false, overlayShown = false;
    bool warm = true;              // the sensor helper is starting: numbers are on their way, not unreadable
    float selfCpu = NA, selfMB = NA; int refresh = 60;
    std::wstring prof;             // exe name of the game whose own saved settings are in use, empty = the normal ones
    FILE* log = nullptr; std::wstring logName; std::vector<ActiveApp> apps; std::vector<std::wstring> appNames;
};
extern State g;
extern HINSTANCE g_inst;
std::wstring exeOfPid(DWORD pid, std::wstring* path = nullptr);
void saveConfig(); int iniInt(const wchar_t* key, int def);
void setLog(bool on); std::wstring dataDir(); std::wstring niceName(const std::wstring& path, const std::wstring& exe);
void setPick(const std::wstring& exe);
void setOverlay(bool on);
bool bindHotkey();
std::wstring hotkeyText();
void readHz();
int  appSetting(const std::wstring& exe, int def); void setApp(const std::wstring& exe, int act);
void closeOld(); void setProfile(bool on); void dropProfile(const std::wstring& exe); std::vector<std::wstring> profiles();
void saveGame(const std::wstring& path, const std::wstring& gpuOld, const std::wstring& nvOld); bool gameHasNv(); void refreshGameNv();
std::wstring fmt(const wchar_t* f, ...);

// ---------- drawing (ui.cpp / overlay.cpp) ----------
extern ID2D1Factory* g_d2d; extern IDWriteFactory* g_dw;
namespace ui {
    bool create(int show); HWND hwnd(); void repaint(); void show(bool quiet = false); bool visible(); bool open(); bool clocksOpen(); void rest(); void perf(bool on); void most(bool on); bool isMost(); std::wstring holdsBack(); extern bool capsOld;
}
// ---------- the phone and Valkyr's other parts (link.cpp) ----------
namespace remote { void tick(); void numbers(); bool looking(); bool got(const COPYDATASTRUCT* c); void bye(); void tray(int what, LPARAM l = 0); }
namespace overlay { bool create(); void update(); void destroy(); void drop(); }
bool newD2D();                       // starts Direct2D again: this is the only way it gives its work memory back
std::wstring oldApp();               // the old program Headroom, if it is still on this PC
}
