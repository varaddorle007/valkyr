// The terminal of an agent, on the phone: reads the text that stands in it and types into it.
// This works for every agent that runs in a terminal, whatever it is called. A small helper process does it, because only a
// program that belongs to a terminal may read it, and Windows ends such a program together with the terminal.
#include "dh.h"
#include <mutex>
#include <algorithm>
namespace {
// ---- the helper (Valkyr.exe --term) ----
bool all(HANDLE h, void* d, DWORD n, bool out) { auto p = (BYTE*)d; while (n) { DWORD g = 0; if (!(out ? WriteFile(h, p, n, &g, 0) : ReadFile(h, p, n, &g, 0)) || !g) return false; p += g; n -= g; } return true; }
BOOL WINAPI stay(DWORD) { return TRUE; }
S readIt() {
    HANDLE h = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return "{\"ok\":0}"; CONSOLE_SCREEN_BUFFER_INFO b; if (!GetConsoleScreenBufferInfo(h, &b)) { CloseHandle(h); return "{\"ok\":0}"; }
    int w = std::min(b.srWindow.Right - b.srWindow.Left + 1, 260), n = std::min(b.srWindow.Bottom - b.srWindow.Top + 1, 90); S l, a; std::vector<wchar_t> t(w); std::vector<WORD> at(w); int runs = 0;
    for (int y = 0; y < n; y++) { COORD c = { b.srWindow.Left, (SHORT)(b.srWindow.Top + y) }; DWORD g = 0, k = 0; ReadConsoleOutputCharacterW(h, t.data(), w, c, &g); ReadConsoleOutputAttribute(h, at.data(), w, c, &k); W s(t.data(), g); for (auto& x : s) if (x < 32) x = L' ';
        size_t e = s.find_last_not_of(L' '); s.resize(e == W::npos ? 0 : e + 1); l += (y ? "," : "") + jstr(s); int x = 0; while (x < (int)k && runs < 700) { int z = x; while (z < (int)k && at[z] == at[x]) z++; int f = at[x] & 15, q = at[x] >> 4 & 15; if (at[x] & COMMON_LVB_REVERSE_VIDEO) std::swap(f, q); if (q || f != 7 && x < (int)s.size()) { a += (a.empty() ? "" : ",") + fmt("[%d,%d,%d,%d,%d]", y, x, z - x, f, q); runs++; } x = z; } }
    S r = fmt("{\"ok\":1,\"w\":%d,\"h\":%d,\"cx\":%d,\"cy\":%d,\"l\":[", w, n, b.dwCursorPosition.X - b.srWindow.Left, b.dwCursorPosition.Y - b.srWindow.Top) + l + "],\"a\":[" + a + "]}"; CloseHandle(h); return r;
}
void press(std::vector<INPUT_RECORD>& v, WORD vk, wchar_t c, DWORD st) { INPUT_RECORD r = {}; r.EventType = KEY_EVENT; auto& k = r.Event.KeyEvent; k.wRepeatCount = 1; k.wVirtualKeyCode = vk; k.wVirtualScanCode = (WORD)MapVirtualKeyW(vk, MAPVK_VK_TO_VSC); k.uChar.UnicodeChar = c; k.dwControlKeyState = st; k.bKeyDown = TRUE; v.push_back(r); k.bKeyDown = FALSE; v.push_back(r); }
bool put(HANDLE h, std::vector<INPUT_RECORD>& v) { for (size_t i = 0; i < v.size();) { DWORD g = 0, n = 0; if (!WriteConsoleInputW(h, &v[i], (DWORD)std::min<size_t>(v.size() - i, 256), &g) || !g) return false; i += g; for (int k = 0; k < 300 && GetNumberOfConsoleInputEvents(h, &n) && n > 64; k++) Sleep(5); } return true; }
bool typeIt(const W& s, const S& key, bool go) {
    HANDLE h = CreateFileW(L"CONIN$", GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; std::vector<INPUT_RECORD> v; bool k = true;
    auto one = [&](wchar_t c) { SHORT q = VkKeyScanW(c); bool plain = q != -1 && !(q >> 8 & 6); press(v, plain ? (WORD)(q & 255) : 0, c, plain && (q >> 8 & 1) ? SHIFT_PRESSED : 0); }; for (wchar_t c : s) one(c); if (!v.empty()) k = put(h, v); if (k && go) { DWORD n; for (int i = 0; i < 200 && GetNumberOfConsoleInputEvents(h, &n) && n; i++) Sleep(10); Sleep(300); }      // some agents take a quick Enter for a line break in pasted text
    v.clear(); struct { const char* n; WORD vk; wchar_t c; DWORD st; } ks[] = { { "enter", VK_RETURN, 13, 0 }, { "esc", VK_ESCAPE, 27, 0 }, { "tab", VK_TAB, 9, 0 }, { "btab", VK_TAB, 9, SHIFT_PRESSED }, { "back", VK_BACK, 8, 0 }, { "space", VK_SPACE, L' ', 0 }, { "up", VK_UP, 0, ENHANCED_KEY }, { "down", VK_DOWN, 0, ENHANCED_KEY }, { "left", VK_LEFT, 0, ENHANCED_KEY }, { "right", VK_RIGHT, 0, ENHANCED_KEY } };
    S n = go ? "enter" : key; bool named = false; for (auto& x : ks) if (n == x.n) { press(v, x.vk, x.c, x.st); named = true; } if (!named && !n.empty()) { W c = wide(n); if (c.size() == 1) one(c[0]); } if (k && !v.empty()) k = put(h, v); CloseHandle(h); return k;
}

// ---- the worker's side ----
struct Scr { int tty = -1; ULONGLONG at = 0, want = 0, still = 0; size_t mark = 0; S ask, raw; bool deep = false; }; struct Job { DWORD pid; S s, key, id; bool go; };
std::mutex mu, line; std::map<DWORD, Scr> scr; std::vector<Job> jobs; DWORD eye = 0; S eyeId, sent; HANDLE ev = 0, pr = 0, wr = 0, rd = 0; bool off = true;
void drop() { if (wr) CloseHandle(wr); if (rd) CloseHandle(rd); if (pr) { if (WaitForSingleObject(pr, 300) == WAIT_TIMEOUT) TerminateProcess(pr, 0); CloseHandle(pr); } wr = rd = pr = 0; }
bool begin() {
    if (pr && WaitForSingleObject(pr, 0) == WAIT_TIMEOUT) return true; drop(); static HANDLE job; if (!job) { job = CreateJobObjectW(0, 0); JOBOBJECT_EXTENDED_LIMIT_INFORMATION l = {}; l.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; SetInformationJobObject(job, JobObjectExtendedLimitInformation, &l, sizeof l); }
    HANDLE a = 0, b = 0; if (!CreatePipe(&a, &wr, 0, 1 << 16) || !CreatePipe(&rd, &b, 0, 1 << 18)) return false; SetHandleInformation(a, 1, 1); SetHandleInformation(b, 1, 1); wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W c = W(L"\"") + me + L"\" --term";
    SIZE_T n = 0; InitializeProcThreadAttributeList(0, 1, 0, &n); std::vector<BYTE> m(n); STARTUPINFOEXW si = {}; si.StartupInfo.cb = sizeof si; si.StartupInfo.dwFlags = STARTF_USESTDHANDLES; si.StartupInfo.hStdInput = a; si.StartupInfo.hStdOutput = b; si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)m.data(); HANDLE hs[2] = { a, b }; InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &n); UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, hs, sizeof hs, 0, 0);
    PROCESS_INFORMATION pi; BOOL k = CreateProcessW(me, &c[0], 0, 0, TRUE, CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT, 0, exeDir().c_str(), &si.StartupInfo, &pi); DeleteProcThreadAttributeList(si.lpAttributeList); CloseHandle(a); CloseHandle(b); if (!k) { drop(); return false; } AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread); pr = pi.hProcess; return true;
}
bool ask(const S& q, S& r, DWORD most) {
    std::lock_guard<std::mutex> g(line); if (!begin()) return false; DWORD n = (DWORD)q.size(); S m((char*)&n, 4); m += q; if (!all(wr, &m[0], (DWORD)m.size(), true)) { drop(); return false; } ULONGLONG t = GetTickCount64() + most; DWORD av = 0;
    while (PeekNamedPipe(rd, 0, 0, 0, &av, 0) && av < 4 && GetTickCount64() < t) Sleep(av ? 1 : 3); if (av < 4 || !all(rd, &n, 4, false) || n > 1 << 20) { TerminateProcess(pr, 0); drop(); return false; } r.resize(n); if (!all(rd, &r[0], n, false)) { drop(); return false; } return true;
}
/** Does it look like a list to choose from? Then the first line of the question comes back. */
S choice(const J& j) {
    std::vector<W> v; for (auto& x : j["l"].a) { W s = wide(x.s), r; for (wchar_t c : s) r += c >= 0x2500 && c < 0x25A0 || c == L'|' ? L' ' : c; size_t a = r.find_first_not_of(L' '), b = r.find_last_not_of(L' '); r = a == W::npos ? W() : r.substr(a, b - a + 1); if (!r.empty()) v.push_back(r); } if (v.size() > 26) v.erase(v.begin(), v.end() - 26);
    int marks = 0, opts = 0, first = -1, last = -1; for (size_t i = 0; i < v.size(); i++) { W s = v[i]; bool m = false; if (wcschr(L"\u276F\u203A>\u25CF\u25C9\u25B6\u2192\u25B8\u25CB\u25EF", s[0])) { m = !wcschr(L"\u25CB\u25EF", s[0]); size_t a = s.find_first_not_of(L' ', 1); s = a == W::npos ? W() : s.substr(a); } W low = s; for (auto& c : low) c = towlower(c); auto is = [&](const wchar_t* w) { return !low.compare(0, wcslen(w), w); };
        bool num = s.size() > 3 && s[0] > L'0' && s[0] <= L'9' && (s[1] == L'.' || s[1] == L')') && s[2] == L' '; bool word = low.size() < 90 && (is(L"yes") || is(L"no,") || low == L"no" || is(L"allow") || is(L"approve") || is(L"reject") || is(L"deny") || is(L"cancel") || is(L"don't") || is(L"trust") || is(L"always allow") || is(L"run ") && m); int inLine = 0; for (auto w : { L"allow once", L"allow always", L"always allow", L"reject", L"deny", L"approve" }) if (low.find(w) != W::npos) inLine++;
        { int all = 0, but = 0; size_t q = 0; while (q < low.size()) { size_t e = low.find(L"  ", q); if (e == W::npos) e = low.size(); W w = low.substr(q, e - q); while (!w.empty() && w[0] == L' ') w.erase(0, 1); if (!w.empty()) { all++; for (auto b : { L"skip", L"confirm", L"cancel", L"accept", L"yes", L"no", L"ok", L"allow", L"continue", L"exit", L"trust" }) if (w == b) but++; } q = e + 2; } if (all > 1 && all == but) inLine = 2; } bool yn = i + 5 > v.size() && (low.find(L"(y/n)") != W::npos || low.find(L"[y/n]") != W::npos || low.find(L"(y)es/(n)o") != W::npos); if (num || word || inLine > 1 || yn) { if (first < 0 || (int)i > last + 6) { first = (int)i; opts = marks = 0; } last = (int)i; opts += inLine > 1 || yn ? 2 : 1; if (m || inLine > 1 || yn) marks++; } }
    if (opts < 2 || !marks || last + 10 < (int)v.size()) return ""; for (int i = first - 1; i >= 0 && i > first - 12; i--) if (v[i].back() == L'?') return utf8(v[i]); return first > 0 ? utf8(v[first - 1]) : utf8(v[first]);
}
bool look(DWORD pid, Scr& s, J& j) { S r; bool k = ask(fmt("{\"c\":\"read\",\"pid\":%lu}", pid), r, 1500) && J::parse(r, j); s.at = GetTickCount64(); bool empty = true; for (auto& x : j["l"].a) if (!x.s.empty()) empty = false; s.tty = !k ? s.tty : j["ok"].i() ? empty ? 0 : 1 : j["why"].i() == ERROR_ACCESS_DENIED ? 2 : 0; s.ask = s.tty == 1 ? choice(j) : S(); s.raw = s.tty == 1 ? r : S(); return s.tty == 1; }
void keep(Scr& o, const Scr& s) { size_t m = std::hash<S>()(s.raw); if (!o.still) o.still = s.at - 5000; else if (m != o.mark) o.still = s.at; o.mark = m; o.tty = s.tty; o.at = s.at; o.ask = s.ask; }
DWORD WINAPI hand(void*) {
    for (;;) { DWORD gap = INFINITE; { std::lock_guard<std::mutex> g(mu); if (eye) gap = 250; else if (!off && !scr.empty()) gap = 500; } WaitForSingleObject(ev, gap); std::vector<Job> now; std::vector<DWORD> see; DWORD e; bool stop;
        { std::lock_guard<std::mutex> g(mu); now.swap(jobs); e = eye; stop = off && !e && now.empty(); ULONGLONG t = GetTickCount64(); for (auto i = scr.begin(); i != scr.end();) if (t - i->second.want > 15000 && i->first != e) i = scr.erase(i); else { if (i->first != e && t < i->second.want + 4000 && (i->second.tty < 0 || i->second.tty == 1 && i->second.deep && t - i->second.at > 1900)) see.push_back(i->first); ++i; } if (stop) scr.clear(); } if (stop) { std::lock_guard<std::mutex> g(line); drop(); continue; }
        for (auto& x : now) { Scr s; J j; S r; bool k = look(x.pid, s, j); S err = s.tty == 2 ? "This agent runs as administrator, so Windows lets nobody else type there" : !k ? "Its terminal is not there any more" : ""; if (k && !x.id.empty() && !s.ask.empty()) { k = false; err = "It asks something first. Open its terminal here and answer that"; }
            if (k) { J q; k = ask("{\"c\":\"type\",\"pid\":" + fmt("%lu", x.pid) + ",\"s\":" + jstr(x.s) + ",\"k\":" + jstr(x.key) + fmt(",\"go\":%d}", x.go), r, 20000) && J::parse(r, q) && q["ok"].i(); if (!k) err = "The PC could not type in its terminal"; } if (!x.id.empty()) sendJson(fmt("{\"t\":\"agsent\",\"ok\":%d,\"now\":1,\"off\":0,\"e\":", k) + jstr(err) + ",\"id\":" + jstr(x.id) + "}"); else if (!k) { std::lock_guard<std::mutex> g(mu); sendJson("{\"t\":\"term\",\"id\":" + jstr(eyeId) + ",\"e\":" + jstr(err) + "}"); } if (x.key.size() || x.go) Sleep(60); }
        for (DWORD p : see) { Scr s; J j; look(p, s, j); std::lock_guard<std::mutex> g(mu); auto i = scr.find(p); if (i != scr.end()) { keep(i->second, s); } }
        if (e) { Scr s; J j; bool k = look(e, s, j); std::lock_guard<std::mutex> g(mu); Scr& o = scr[e]; keep(o, s); if (e != eye) continue; S m = "{\"t\":\"term\",\"id\":" + jstr(eyeId) + ","; m += k ? s.raw.substr(1) : "\"e\":" + jstr(s.tty == 2 ? "This agent runs as administrator, so Windows lets nobody else look there" : "Its terminal is not there any more") + "}"; if (m != sent) { sent = m; sendJson(m); } } }
}
void wake() { if (!ev) { ev = CreateEventW(0, FALSE, FALSE, 0); HANDLE t = CreateThread(0, 131072, hand, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); if (t) CloseHandle(t); } SetEvent(ev); }
}
namespace term {
/** What is known about the terminal of this process: 1 there, 0 none, 2 not allowed, -1 not looked yet. `deep`: also watch it for a question; `still`: for how long nothing has moved in it. */
int state(DWORD pid, bool deep, S& q, uint64_t& still) { q.clear(); still = 0; if (!pid) return 0; std::lock_guard<std::mutex> g(mu); off = false; Scr& s = scr[pid]; s.want = GetTickCount64(); bool n = s.tty < 0 || deep && !s.deep; s.deep = deep; if (n) wake(); if (deep) { q = s.ask; if (s.still) still = s.at - s.still; } return s.tty; }
void watch(DWORD pid, const S& id) { std::lock_guard<std::mutex> g(mu); eye = pid; eyeId = id; sent.clear(); if (pid) scr[pid].want = GetTickCount64(); if (pid || ev) wake(); }
void type(DWORD pid, const S& text, const S& key, bool go, const S& id) { S s = text; for (auto& c : s) if (c == '\n' || c == '\r' || c == '\t') c = ' '; std::lock_guard<std::mutex> g(mu); jobs.push_back({ pid, s, key, id, go }); wake(); }
/** The process whose terminal the phone looks at. Its row may have got another name since then. */
DWORD seen(const S& id) { std::lock_guard<std::mutex> g(mu); return eyeId == id ? eye : 0; }
void rest() { std::lock_guard<std::mutex> g(mu); off = true; eye = 0; if (ev) SetEvent(ev); }
}
int termRun() {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE), out = GetStdHandle(STD_OUTPUT_HANDLE); SetConsoleCtrlHandler(stay, TRUE); SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    for (;;) { DWORD n; if (!all(in, &n, 4, false) || n > 1 << 20) return 0; S q(n, 0); if (!all(in, &q[0], n, false)) return 0; J j; J::parse(q, j); S r; FreeConsole(); if (!AttachConsole((DWORD)j["pid"].n)) r = fmt("{\"ok\":0,\"why\":%lu}", GetLastError()); else { SetConsoleCtrlHandler(stay, TRUE); r = j["c"].s == "read" ? readIt() : fmt("{\"ok\":%d}", typeIt(wide(j["s"].s), j["k"].s, j["go"].i() != 0)); FreeConsole(); }
        n = (DWORD)r.size(); S m((char*)&n, 4); m += r; if (!all(out, &m[0], (DWORD)m.size(), true)) return 0; }
}
