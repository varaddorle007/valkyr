// Voicemod: its voices, sounds and switches, over the connection Voicemod itself offers to other programs on this PC (control-api.voicemod.net).
// It needs a free key that Voicemod gives to its user. Runs only while the page is open on the phone, and a few seconds after a key was pressed.
#include "dh.h"
#include <iphlpapi.h>
#include <wincrypt.h>
#include <dpapi.h>
#include <objbase.h>
#include <deque>
#pragma comment(lib,"crypt32.lib")
#pragma comment(lib,"iphlpapi.lib")
namespace voice {
    static SRWLOCK lk = SRWLOCK_INIT; static HANDLE ev; static std::atomic<bool> shown{ false }, fresh{ false }; static std::atomic<ULONGLONG> hold{ 0 }; static bool runs; static std::deque<S> todo, pics;
    enum { Wait, Off, NoKey, Bad, Ok }; static std::atomic<int> state{ Wait }; static const char* const SAY[] = { "wait", "off", "nokey", "bad", "ok" };
    static S cur, voices, boards; static int sw[4] = { -1, -1, -1, -1 }; static bool newV, newB, newS;                 // voice changer, hear myself, mute, background: -1 = not known
    static const char* const ASK[4] = { "getVoiceChangerStatus", "getHearMyselfStatus", "getMuteMicStatus", "getBackgroundEffectStatus" }; static const char* const TURN[4] = { "toggleVoiceChanger", "toggleHearMyVoice", "toggleMuteMic", "toggleBackground" }; static const char* const NAME[4] = { "voice", "hear", "mute", "bg" };
    struct Hold { Hold() { AcquireSRWLockExclusive(&lk); } ~Hold() { ReleaseSRWLockExclusive(&lk); } };
    static bool want() { return !linkDown && (shown || GetTickCount64() < hold); }

    // ---- the key: kept on this PC only, readable only by this Windows account ----
    static S key() { Bytes b; S k; if (readFile(dataFile(L"voicemod.dat"), b) && !b.empty()) { DATA_BLOB in = { (DWORD)b.size(), b.data() }, out; if (CryptUnprotectData(&in, 0, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &out)) { k.assign((char*)out.pbData, out.cbData); SecureZeroMemory(out.pbData, out.cbData); LocalFree(out.pbData); } } return k; }
    bool keep(bool on, S& err) {
        if (!on) DeleteFileW(dataFile(L"voicemod.dat").c_str()); else {
            W c;
#ifdef DH_TEST
            { Bytes b; readFile(dataFile(L"clip.txt"), b); c = wide(S((char*)b.data(), b.size())); }                      // checks leave the real clipboard alone
#else
            for (int i = 0; i < 10 && !OpenClipboard(0); i++) Sleep(20); if (HANDLE h = GetClipboardData(CF_UNICODETEXT)) if (auto p = (const wchar_t*)GlobalLock(h)) { c.assign(p, wcsnlen(p, 600)); GlobalUnlock(h); } CloseClipboard();
#endif
            while (!c.empty() && c.back() <= L' ') c.pop_back(); while (!c.empty() && c[0] <= L' ') c.erase(0, 1); bool ok = c.size() >= 6 && c.size() <= 400; for (wchar_t x : c) if (x <= 32 || x > 126) ok = false; if (!ok) { err = "The text copied on the PC does not look like a key"; return false; }
            S k = utf8(c); DATA_BLOB in = { (DWORD)k.size(), (BYTE*)k.data() }, out; if (!CryptProtectData(&in, L"Valkyr", 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &out)) { err = "The key could not be saved"; return false; } writeFile(dataFile(L"voicemod.dat"), out.pbData, out.cbData); LocalFree(out.pbData); SecureZeroMemory(&k[0], k.size()); }
        state = Wait; fresh = true; SetEvent(ev); return true;
    }

    // ---- what the phone gets ----
    static void tell(bool all) {
        S s; { Hold h; s = S("{\"t\":\"vm\",\"st\":\"") + SAY[state] + "\",\"cur\":" + jstr(cur); for (int i = 0; i < 4; i++) s += fmt(",\"%s\":%d", NAME[i], sw[i]); if (state == Ok) { if (all || newV) s += ",\"v\":[" + voices + "]"; if (all || newB) s += ",\"b\":[" + boards + "]"; } newV = newB = newS = false; } if (shown) sendJson(s + "}");
    }
    static void now(int s) { if (state.exchange(s) != s || fresh.exchange(false)) tell(true); }
    static const S& one(const J& j, const char* a, const char* b) { return j.has(a) ? j[a].s : j[b].s; }
    static int flag(const J& j, const char* a, const char* b, int d) { return j.has(a) ? j[a].i(d) : j[b].i(d); }
    static bool unbase(const S& s, Bytes& o) { DWORD n = 0; size_t c = s.find(','); const char* p = s.c_str() + (s.compare(0, 5, "data:") || c == S::npos ? 0 : c + 1); return CryptStringToBinaryA(p, 0, CRYPT_STRING_BASE64, 0, &n, 0, 0) && n && (o.resize(n), CryptStringToBinaryA(p, 0, CRYPT_STRING_BASE64, o.data(), &n, 0, 0)); }

    // ---- the connection: a small WebSocket client ----
    static SOCKET so = INVALID_SOCKET; static S in, whole; static bool gone; static int seq; static S pic; static ULONGLONG picAt;
    static void put(int op, const S& d) { S f(1, (char)(0x80 | op)); size_t n = d.size(); if (n < 126) f += (char)(0x80 | n); else if (n < 65536) { f += (char)0xFE; f += (char)(n >> 8); f += (char)n; } else return; BYTE m[4]; cr::rnd(m, 4); f.append((char*)m, 4); for (size_t i = 0; i < n; i++) f += (char)(d[i] ^ m[i & 3]); for (size_t a = 0; a < f.size(); ) { int k = send(so, f.data() + a, (int)(f.size() - a), 0); if (k > 0) a += k; else if (WSAGetLastError() == WSAEWOULDBLOCK) Sleep(5); else { gone = true; return; } } }
    static void ask(const char* action, const S& payload = "") { put(1, S("{\"action\":\"") + action + fmt("\",\"id\":\"dh%d\",\"payload\":{", ++seq) + payload + "}}"); }
    static void lists() { ask("getVoices"); ask("getAllSoundboard"); for (auto a : ASK) ask(a); }
    static void got(const S& text) {
        J m; if (!J::parse(text, m)) return; S t = one(m, "actionType", "action"); const J& o = m.has("actionObject") ? m["actionObject"] : m["payload"];
        if (t == "registerClient") { int c = m["payload"]["status"]["code"].i(); if (c == 200) { state = Ok; fresh = false; lists(); tell(true); } else if (c) { now(Bad); gone = true; } return; } if (state != Ok) return;
        if (t == "getVoices" && o.has("voices")) { S v; int n = 0; for (auto& x : o["voices"].a) { const S& id = x["id"].s; if (id.empty() || id == "nofx" || n++ > 600) continue; v += (v.empty() ? "[" : ",[") + jstr(id) + "," + jstr(one(x, "friendlyName", "name")) + fmt(",%d]", (x["favorited"].i() ? 1 : 0) | (x["isCustom"].i() ? 2 : 0) | (x["enabled"].i(1) ? 4 : 0)); } Hold h; if (v != voices) { voices = v; newV = true; } if (o["currentVoice"].s != cur) { cur = o["currentVoice"].s; newS = true; } }
        else if (t == "getAllSoundboard") { S b; int n = 0; for (auto& x : o["soundboards"].a) { S l; for (auto& y : x[x.has("sounds") ? "sounds" : "Sounds"].a) { const S& id = one(y, "id", "Id"); if (id.empty() || !flag(y, "enabled", "Enabled", 1) || n++ > 1500) continue; l += (l.empty() ? "[" : ",[") + jstr(id) + "," + jstr(one(y, "name", "Name")) + "]"; } if (!l.empty()) b += (b.empty() ? "[" : ",[") + jstr(one(x, "name", "Name")) + ",[" + l + "]]"; } Hold h; if (b != boards) { boards = b; newB = true; } }
        else if (t == "voiceChangedEvent" || t == "getCurrentVoice" || t == "loadVoice") { const S& v = o.has("voiceID") ? o["voiceID"].s : o["voiceId"].s; if (!v.empty()) { Hold h; if (v != cur) { cur = v; newS = true; } } }
        else if (t == "voiceChangerEnabledEvent" || t == "voiceChangerDisabledEvent") { Hold h; sw[0] = t == "voiceChangerEnabledEvent"; newS = true; }
        else if (t == "getBitmap") { const J& r = o.has("result") ? o["result"] : o; const S& d = r.has("transparent") ? r["transparent"].s : r.has("image") ? r["image"].s : r["default"].s; Bytes b, p; if (!pic.empty()) { if (unbase(d, b)) shrinkImage(b, 160, p, true); sendBlob("i:vm:" + pic, p); pic.clear(); } }
        else for (int i = 0; i < 4; i++) if (t == TURN[i] || t == ASK[i] || i == 2 && t == "toggleMute") { const J& v = o.has("value") ? o["value"] : o["enabled"]; if (v.t == J::Bool || v.t == J::Num) { Hold h; if (sw[i] != v.i()) { sw[i] = v.i(); newS = true; } } }
    }
    static void parse() {
        for (;;) { size_t n = in.size(), h = 2; if (n < 2) return; BYTE a = in[0], b = in[1]; uint64_t l = b & 127; if (l == 126) { if (n < 4) return; l = (BYTE)in[2] << 8 | (BYTE)in[3]; h = 4; } else if (l == 127) { if (n < 10) return; l = 0; for (int i = 2; i < 10; i++) l = l << 8 | (BYTE)in[i]; h = 10; } if (b & 128 || l > 32000000) { gone = true; return; } if (n < h + l) return;
            S d = in.substr(h, (size_t)l); in.erase(0, h + (size_t)l); int op = a & 15; if (op == 8) { gone = true; return; } if (op == 9) { put(10, d); continue; } if (op == 10) continue; whole += d; if (whole.size() > 32000000) { gone = true; return; } if (a & 128) { S w; w.swap(whole); got(w); } }
    }
    /** The place where Voicemod listens. The key is only ever given to a program that is called voicemod... */
    static int find(bool& six) {
#ifdef DH_TEST
        six = false; const char* e = getenv("DH_VM"); SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons((u_short)(e ? atoi(e) : 0)); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); bool ok = e && !connect(s, (sockaddr*)&a, sizeof a); closesocket(s); return ok ? atoi(e) : 0;
#else
        static const int P[] = { 59129, 20000, 39273, 42152, 43782, 46667, 35679, 37170, 38501, 33952, 30546 };
        auto ours = [](DWORD port, DWORD pid) { int p = ntohs((u_short)port); for (int q : P) if (p == q) { HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); wchar_t b[MAX_PATH]; DWORD n = MAX_PATH; bool ok = false; if (h) { if (QueryFullProcessImageNameW(h, 0, b, &n)) { const wchar_t* e = wcsrchr(b, L'\\'); ok = e && !_wcsnicmp(e + 1, L"voicemod", 8); } CloseHandle(h); } return ok ? p : 0; } return 0; };
        for (int f = 0; f < 2; f++) { DWORD n = 0; ULONG af = f ? AF_INET6 : AF_INET; GetExtendedTcpTable(0, &n, FALSE, af, TCP_TABLE_OWNER_PID_LISTENER, 0); Bytes b(n + 4096); n = (DWORD)b.size(); if (GetExtendedTcpTable(b.data(), &n, FALSE, af, TCP_TABLE_OWNER_PID_LISTENER, 0)) continue; six = f != 0;
            if (f) { auto t = (MIB_TCP6TABLE_OWNER_PID*)b.data(); for (DWORD i = 0; i < t->dwNumEntries; i++) if (int p = ours(t->table[i].dwLocalPort, t->table[i].dwOwningPid)) return p; } else { auto t = (MIB_TCPTABLE_OWNER_PID*)b.data(); for (DWORD i = 0; i < t->dwNumEntries; i++) if (int p = ours(t->table[i].dwLocalPort, t->table[i].dwOwningPid)) return p; } } return 0;
#endif
    }
    static bool dial(int port, bool six) {
        in.clear(); whole.clear(); gone = false; pic.clear(); so = socket(six ? AF_INET6 : AF_INET, SOCK_STREAM, IPPROTO_TCP); sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons((u_short)port); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); sockaddr_in6 b = {}; b.sin6_family = AF_INET6; b.sin6_port = a.sin_port; b.sin6_addr = in6addr_loopback; DWORD to = 4000; setsockopt(so, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to);
        if (connect(so, six ? (sockaddr*)&b : (sockaddr*)&a, six ? sizeof b : sizeof a)) return false; BYTE r[16]; cr::rnd(r, 16); char k[32]; DWORD n = 32; CryptBinaryToStringA(r, 16, CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, k, &n);
        S q = fmt("GET /v1 HTTP/1.1\r\nHost: localhost:%d\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n", port, k); send(so, q.data(), (int)q.size(), 0); size_t e; char c[2048]; while ((e = in.find("\r\n\r\n")) == S::npos) { int g = recv(so, c, sizeof c, 0); if (g <= 0 || in.size() > 16000) return false; in.append(c, g); } bool ok = in.compare(0, 9, "HTTP/1.1 ") == 0 && in.compare(9, 3, "101") == 0; in.erase(0, e + 4); return ok;
    }
    static void talk(int port, bool six, const S& k) {
        if (!dial(port, six)) { closesocket(so); now(Wait); return; } HANDLE se = WSACreateEvent(); WSAEventSelect(so, se, FD_READ | FD_CLOSE); ask("registerClient", "\"clientKey\":" + jstr(k)); ULONGLONG again = GetTickCount64() + 60000, start = GetTickCount64(); parse();
        while (!gone && want()) { HANDLE w[2] = { se, ev }; WaitForMultipleObjects(2, w, FALSE, 1000); WSANETWORKEVENTS ne; WSAEnumNetworkEvents(so, se, &ne); char c[16384]; for (int g; (g = recv(so, c, sizeof c, 0)) != 0; ) { if (g < 0) { if (WSAGetLastError() != WSAEWOULDBLOCK) gone = true; break; } in.append(c, g); parse(); if (gone) break; } if (ne.lNetworkEvents & FD_CLOSE) gone = true;
            ULONGLONG t = GetTickCount64(); if (state != Ok) { if (t - start > 6000) { now(Wait); break; } continue; }
            for (;;) { S s; { Hold h; if (todo.empty()) break; s = todo.front(); todo.pop_front(); } put(1, s); } if (!pic.empty() && t - picAt > 4000) { sendBlob("i:vm:" + pic, {}); pic.clear(); } if (pic.empty()) { { Hold h; if (!pics.empty()) { pic = pics.front(); pics.pop_front(); picAt = t; } } if (!pic.empty()) ask("getBitmap", (pic[0] == 's' ? "\"memeId\":" : "\"voiceID\":") + jstr(pic.substr(2))); }
            if (t > again && shown) { again = t + 60000; lists(); } bool all = fresh.exchange(false), n; { Hold h; n = newV || newB || newS; } if (all || n) tell(all); }
        closesocket(so); so = INVALID_SOCKET; WSACloseEvent(se); for (int& x : sw) x = -1; if (state == Ok) state = Wait;
    }
    static DWORD WINAPI loop(void*) {
        CoInitializeEx(0, COINIT_MULTITHREADED); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
        for (;;) { { Hold h; if (!want()) { runs = false; todo.clear(); pics.clear(); state = Wait; break; } } bool six = false; int p = find(six); S k; if (!p) now(Off); else if ((k = key()).empty()) now(NoKey); else if (state != Bad) { talk(p, six, k); SecureZeroMemory(&k[0], k.size()); if (state == Wait) WaitForSingleObject(ev, 1000); continue; } else now(Bad); WaitForSingleObject(ev, 2500); }
        CoUninitialize(); return 0;
    }
    static void wakeUp() { Hold h; if (!ev) ev = CreateEventW(0, 0, 0, 0); if (!runs) { runs = true; CloseHandle(CreateThread(0, 131072, loop, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0)); } SetEvent(ev); }
    void show(bool on) { bool was = shown.exchange(on); if (on) { if (!was) { fresh = true; if (state == Bad) state = Wait; } wakeUp(); } else if (was && ev) SetEvent(ev); }
    /** A picture of a voice ("v:<id>") or a sound ("s:<id>"). It is sent when Voicemod has answered. */
    void picture(const S& id) { if (state != Ok || id.size() < 3) { sendBlob("i:vm:" + id, {}); return; } { Hold h; pics.push_back(id); } SetEvent(ev); }
    /** What a key does: "voice:<id>", "sound:<id>", "toggle:voice|hear|mute|bg", "random", "stop", "beep:1|0". */
    bool act(const S& v, S& err) {
        hold = GetTickCount64() + 20000; wakeUp(); for (int i = 0; i < 60 && state == Wait; i++) Sleep(50);
        if (state != Ok) { err = state == NoKey ? "Voicemod first needs its key. Open its page here" : state == Bad ? "Voicemod does not accept the key" : "Voicemod is not running on the PC"; return false; }
        size_t c = v.find(':'); S k = v.substr(0, c), x = c == S::npos ? "" : v.substr(c + 1), a, p; std::vector<std::pair<S, S>> l;
        if (k == "voice") { S to; int on; { Hold h; to = x == cur ? "nofx" : x; on = sw[0]; } if (to != "nofx" && on == 0) l.push_back({ TURN[0], "" }); l.push_back({ "loadVoice", "\"voiceID\":" + jstr(to) }); }
        else if (k == "sound") { l.push_back({ "playMeme", "\"FileName\":" + jstr(x) + ",\"IsKeyDown\":true" }); l.push_back({ "playMeme", "\"FileName\":" + jstr(x) + ",\"IsKeyDown\":false" }); }
        else if (k == "toggle") { for (int i = 0; i < 4; i++) if (x == NAME[i]) l.push_back({ TURN[i], "" }); } else if (k == "random") l.push_back({ "selectRandomVoice", "" }); else if (k == "stop") l.push_back({ "stopAllMemeSounds", "" }); else if (k == "beep") l.push_back({ "setBeepSound", "\"badLanguage\":" + S(x == "1" ? "1" : "0") });
        if (l.empty()) { err = "That is not known here"; return false; } { Hold h; for (auto& q : l) todo.push_back("{\"action\":\"" + q.first + fmt("\",\"id\":\"dk%u\",\"payload\":{", (unsigned)GetTickCount()) + q.second + "}}"); } SetEvent(ev); return true;
    }
}
