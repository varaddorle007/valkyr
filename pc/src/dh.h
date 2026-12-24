// Valkyr (PC side) - shared types
#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <math.h>
#include <string>
#include <vector>
#include <map>
#include <atomic>
#include <functional>
typedef std::string S; typedef std::wstring W; typedef std::vector<BYTE> Bytes;
#define APPNAME L"Valkyr"
#ifdef DH_TEST
#define TAG L"Test"       // so the test build and the real one do not meet
bool dry(const std::string& what);
#else
#define TAG L""
#endif
#define GAMEWND L"ValkyrGame" TAG                      // the window of gaming mode, there as long as it runs
#define PORT_TCP 47815
#define PORT_UDP 47816

// ---- text ----
W wide(const S& s); S utf8(const W& w); S fmt(const char* f, ...); W wfmt(const wchar_t* f, ...);
S jstr(const S& s);                                   // a quoted JSON string
inline S jstr(const W& w) { return jstr(utf8(w)); }
struct J {                                            // small JSON reader
    enum T { Nul, Bool, Num, Str, Arr, Obj } t = Nul; double n = 0; S s; std::vector<J> a; std::map<S, J> o;
    const J& operator[](const char* k) const { static J z; auto i = o.find(k); return i == o.end() ? z : i->second; }
    bool has(const char* k) const { return o.count(k) != 0; }
    int i(int d = 0) const { return t == Num || t == Bool ? (int)n : d; }
    static bool parse(const S& in, J& out);
};
W exeDir(); W dataFile(const wchar_t* n);              // where Valkyr keeps its few settings
bool lightThere(); void askAdmin(HWND w, bool on, bool quiet = false); bool autoStart(); void setAuto(bool on);     // main.cpp
#define NOTASKED 0xFFFFFFFE                            // the owner did not say yes to Windows
W progDir(); W userSid(); DWORD elevate(HWND w, const W& args, DWORD ms); int makeTask(const wchar_t* name, const W& exe, const W& sid, const wchar_t* about, const wchar_t* many, const wchar_t* limit); void dropTask(const wchar_t* name);
namespace second { bool possible(); bool installed(); int state(); W name(bool* attached); bool on(int w, int h, int hz, const std::function<bool()>& stop, S& err); int hz(); bool old(); int renew(); int update(HWND w, const std::function<void(int)>& now); void off(bool said); int setup(HWND w, const std::function<void(int)>& now); int drop(HWND w); const char* why(int e); int install(const W& a); int remove(); }      // the phone as a second monitor (second.cpp)
namespace hr { int run(HINSTANCE inst, const wchar_t* cmd); void takeOver(); std::vector<W> savedGames(bool& stay); } void gameStart(const W& args); void openWindow();      // gaming mode (the folder game)
bool viaWindow(UINT msg, int secs, const std::function<void(int)>& now, int& res);      // Valkyr's window asks Windows for a permission (lights.cpp)
bool readFile(const W& p, Bytes& b); bool writeFile(const W& p, const void* d, size_t n);

// ---- crypto ----
namespace cr {
    void rnd(void* p, size_t n);
    void sha(const Bytes& in, BYTE out[32]);
    void hmac(const BYTE* key, size_t kn, const Bytes& in, BYTE out[32]);
    struct Pair { void* key = 0; BYTE pub[65]; };                  // P-256
    bool make(Pair& p); bool agree(Pair& p, const BYTE peer[65], BYTE out[32]); void drop(Pair& p);
    struct Gcm { void* k = 0; uint64_t n = 0; void init(const BYTE key[32]); void close();
        void seal(const BYTE* in, size_t len, Bytes& out); bool open(const BYTE* in, size_t len, Bytes& out); };
}
// ---- paired phones ----
struct Phone { S id; W name; BYTE key[32]; W ip; };
struct Store { BYTE me[16]; std::vector<Phone> phones; void load(); void save(); Phone* find(const S& id); };

// ---- worker parts ----
void sendJson(const S& s); void sendBlob(const S& id, const Bytes& b);
namespace stats { void start(); void rest(); void stop(); S read(bool fps); S hello(); bool mainGpu(LUID& id); extern int gpuTemp, cpuTemp; }
namespace etw { ULONG start(); void flush(); void stop(); std::vector<DWORD> live(); struct Snap { bool live = false; float fps = 0, ft = 0, low1 = 0; }; bool snapshot(const std::vector<DWORD>& pids, Snap& o); }
namespace audio { void init(); void quit(); S list(); S peaks(); int level(); void vol(const S& id, int v); void mute(const S& id, int m); void device(const S& id); W nextOut(); bool micMuted(); S master_(); W exeFor(const S& id); W nice(const W& exe); }
namespace top { void show(const S& kind, int ms, bool ping, bool internet); S net(); void end(); void clean(); W exe(const S& icon); bool app(const S& icon, bool close, S& err); }      // which programs use the most, and the network (top.cpp)
namespace media { void start(); void stop(); void cmd(const S& a, double v); void resend(); }
namespace lights { bool portable(); bool hpKeyboard(); void allowLaptop(); S list(); bool set(const S& dev, const S& fx, DWORD rgb, int bright, bool save, S& err); }
#define DH_SAYS "The user typed this on their phone (Valkyr) as the next message:"
namespace agents { bool pending(); bool busy(); bool prompt(const S& kind, const S& id, const S& s, bool& now, bool& later, S& err); bool mine(const S& kind); bool idle(const S& kind, const S& id); DWORD pidOf(const S& kind, const S& id); bool front(const S& kind, const S& id); void show(bool on, const S& sel); bool visible(); void end(); S poll(bool& more); }                    // what the AI agents are doing (agents.cpp)
namespace hooks { void start(); void stop(); void rest(); S state(); bool set(bool on, S& err); bool on(); void repair(); void answer(const J& m); bool send(const S& agent, const S& id, const S& text, bool& now, S& err); bool waiting(const S& agent, const S& id); bool asking(const S& agent, const S& id); S queued(const S& agent, const S& id); }
namespace voice { void show(bool on); void picture(const S& id); bool act(const S& v, S& err); bool keep(bool on, S& err); }     // Voicemod (voice.cpp)
int hookRun(const W& agent); int termRun();
namespace term { int state(DWORD pid, bool deep, S& q, uint64_t& still); void watch(DWORD pid, const S& id); void type(DWORD pid, const S& text, const S& key, bool go, const S& id); DWORD seen(const S& id); void rest(); }     // the terminal of an agent (term.cpp)
namespace act { bool toFront(HWND w); bool run(const J& a, S& err); void mouse(int dx, int dy); void click(int b, int down); void scroll(int v, int h); void text(const W& w); bool keys(const S& combo, S& err); S apps(); S storeExe(const S& id); bool icon(const S& id, Bytes& png); bool known(const S& key); int front(const S& exes); bool shortcut(const J& a, S& err); S owned(const S& app); extern HWND raised; }      // actions.cpp, appkeys.cpp
namespace mover { void start(bool (*where)(RECT&)); void finger(int x, int y, bool down); void open(const J& a); }      // what is opened on the phone's screen stays there (mover.cpp)
bool pngFromIcon(HICON ic, Bytes& out); bool shrinkImage(const Bytes& in, int side, Bytes& out, bool png = false);
int worker(const W& args); int screen(const W& args); int window(const W& args); int pairAsk(const W& args);
// the encrypted connection to the phone (worker.cpp). mode 0 = control, 1 = pairing, 2 = screen
extern std::atomic<bool> linkDown; int linkTo(const W& ip, int port, const S& phone, BYTE mode, Store& st); void linkEnd(); void frame(const Bytes& b); bool recvFrame(Bytes& out);
