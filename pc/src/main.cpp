// Valkyr for the PC. This part only waits for the phone: one tiny network packet every two seconds, nothing else.
// When the phone answers, a second copy of this program (the worker) does the job and leaves again with the phone.
#include "dh.h"
#include <shellapi.h>
#include <shlobj.h>
#include <iphlpapi.h>
#include <sddl.h>
#include <taskschd.h>
#include <comdef.h>
#include <psapi.h>
#include <wrl/client.h>
#pragma comment(lib,"ws2_32.lib")
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"advapi32.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
using Microsoft::WRL::ComPtr;
#define WM_TRAY (WM_APP+1)
static HWND wnd; static NOTIFYICONDATAW ni = { sizeof ni }; static SOCKET us; static Store st; static HANDLE wk; static bool pairing, up, wkPair; static ULONGLONG pairEnd, nextBeat, holdOff; static std::vector<sockaddr_in> to; static volatile LONG netChanged = 1; static UINT tbMsg; static HANDLE evUp; static bool onScr, gameOn;
static const wchar_t* TASK = L"Valkyr keyboard light"; static const wchar_t* RUNKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";

// ---- laptop keyboard: this part runs once, as administrator, after the owner said yes ----
W progDir() { wchar_t b[MAX_PATH]; SHGetFolderPathW(0, CSIDL_PROGRAM_FILES, 0, 0, b); return W(b) + L"\\Valkyr"; }
static bool tasks(ComPtr<ITaskService>& s, ComPtr<ITaskFolder>& f) { return SUCCEEDED(CoCreateInstance(CLSID_TaskScheduler, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&s))) && SUCCEEDED(s->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t())) && SUCCEEDED(s->GetFolder(_bstr_t(L"\\"), &f)); }
void dropTask(const wchar_t* n) { ComPtr<ITaskService> s; ComPtr<ITaskFolder> f; if (tasks(s, f)) f->DeleteTask(_bstr_t(n), 0); }
/** Lets one helper in Program Files run with administrator rights, whenever this user's Valkyr asks for it. Nobody else may start or change it. */
int makeTask(const wchar_t* name, const W& exe, const W& sid, const wchar_t* about, const wchar_t* many, const wchar_t* limit) {
    PSID ps; if (!ConvertStringSidToSidW(sid.c_str(), &ps)) return 2; LocalFree(ps); ComPtr<ITaskService> s; ComPtr<ITaskFolder> f; ComPtr<IRegisteredTask> t; if (!tasks(s, f)) return 4;
    W x = W(L"<?xml version=\"1.0\" encoding=\"UTF-16\"?><Task version=\"1.4\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\"><RegistrationInfo><Description>") + about + L"</Description></RegistrationInfo><Principals><Principal id=\"Author\"><UserId>" + sid + L"</UserId><LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals><Settings><MultipleInstancesPolicy>" + many + L"</MultipleInstancesPolicy><DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries><AllowStartOnDemand>true</AllowStartOnDemand><Enabled>true</Enabled><ExecutionTimeLimit>" + limit + L"</ExecutionTimeLimit><Priority>5</Priority></Settings><Actions Context=\"Author\"><Exec><Command>\"" + exe + L"\"</Command><Arguments>$(Arg0)</Arguments></Exec></Actions></Task>";
    W sd = L"D:P(A;;FA;;;BA)(A;;FA;;;SY)(A;;FRFX;;;" + sid + L")"; return FAILED(f->RegisterTask(_bstr_t(name), _bstr_t(x.c_str()), TASK_CREATE_OR_UPDATE, _variant_t(), _variant_t(), TASK_LOGON_INTERACTIVE_TOKEN, _variant_t(sd.c_str()), &t)) ? 5 : 0;
}
static W pf(bool old = false) { wchar_t b[MAX_PATH]; SHGetFolderPathW(0, CSIDL_PROGRAM_FILES, 0, 0, b); return W(b) + (old ? L"\\Deckhand" : L"\\Valkyr"); }      // up to version 1.1 the program was called Deckhand
static int installLight(const W& sid) {
    PSID ps; if (!ConvertStringSidToSidW(sid.c_str(), &ps)) return 2; LocalFree(ps); W d = pf(), exe = d + L"\\dhlight.exe"; CreateDirectoryW(d.c_str(), 0); { HRSRC r = FindResourceW(0, L"DHLIGHT", RT_RCDATA); HGLOBAL g = r ? LoadResource(0, r) : 0; if (!g || !writeFile(exe, LockResource(g), SizeofResource(0, r))) return 3; }   // Program Files: other programs can't swap the file
    CoInitializeEx(0, COINIT_MULTITHREADED); if (int r = makeTask(TASK, exe, sid, L"Sets the laptop keyboard colour that was picked in Valkyr. Remove it from the Valkyr menu near the clock.", L"Queue", L"PT1M")) return r;
    W c = L"\"" + exe + L"\" info " + d + L"\\keyboard.txt"; STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; if (!CreateProcessW(exe.c_str(), &c[0], 0, 0, 0, CREATE_NO_WINDOW, 0, d.c_str(), &si, &pi)) return 6; WaitForSingleObject(pi.hProcess, 15000); DWORD r = 99; GetExitCodeProcess(pi.hProcess, &r); return r ? 20 : 0;
}
static int removeLight() { CoInitializeEx(0, COINIT_MULTITHREADED); dropTask(TASK); dropTask(L"Deckhand keyboard light"); for (W d : { pf(), pf(true) }) { DeleteFileW((d + L"\\dhlight.exe").c_str()); DeleteFileW((d + L"\\keyboard.txt").c_str()); RemoveDirectoryW(d.c_str()); } return 0; }
bool lightThere() { for (bool old : { false, true }) if (GetFileAttributesW((pf(old) + L"\\dhlight.exe").c_str()) != INVALID_FILE_ATTRIBUTES) return true; return false; }
W userSid() { HANDLE tk; W sid; if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tk)) { BYTE b[256]; DWORD n; LPWSTR s; if (GetTokenInformation(tk, TokenUser, b, sizeof b, &n) && ConvertSidToStringSidW(((TOKEN_USER*)b)->User.Sid, &s)) { sid = s; LocalFree(s); } CloseHandle(tk); } return sid; }
/** Starts Valkyr once more with administrator rights. Windows asks the owner. */
DWORD elevate(HWND wnd, const W& a, DWORD ms) { wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); SHELLEXECUTEINFOW s = { sizeof s }; s.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC; s.lpVerb = L"runas"; s.lpFile = me; s.lpParameters = a.c_str(); s.hwnd = wnd; if (!ShellExecuteExW(&s) || !s.hProcess) return NOTASKED; WaitForSingleObject(s.hProcess, ms); DWORD r = 99; GetExitCodeProcess(s.hProcess, &r); CloseHandle(s.hProcess); return r; }
void askAdmin(HWND wnd, bool on, bool quiet) {
    DWORD r = elevate(wnd, on ? L"--install-light " + userSid() : L"--remove-light", 40000); if (r == NOTASKED) return;
    if (on && (r || !quiet)) MessageBoxW(wnd, r == 0 ? L"Done. The laptop keyboard can now be coloured from the phone." : r == 20 ? L"The keyboard's light did not answer. This laptop may not have a colour keyboard." : L"That did not work. Nothing was changed.", APPNAME, MB_OK | (r ? MB_ICONWARNING : MB_ICONINFORMATION));
}
// ---- waiting for the phone ----
static void targets() {
    to.clear(); auto add = [](ULONG ip) { for (auto& t : to) if (t.sin_addr.s_addr == ip) return; sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons(PORT_UDP); a.sin_addr.s_addr = ip; to.push_back(a); };
    ULONG n = 16384; Bytes b(n); auto p = (IP_ADAPTER_ADDRESSES*)b.data(); ULONG fl = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS; ULONG r = GetAdaptersAddresses(AF_INET, fl, 0, p, &n); if (r == ERROR_BUFFER_OVERFLOW) { b.resize(n); p = (IP_ADAPTER_ADDRESSES*)b.data(); r = GetAdaptersAddresses(AF_INET, fl, 0, p, &n); }
    if (!r) for (; p; p = p->Next) { if (p->OperStatus != IfOperStatusUp || p->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue; for (auto u = p->FirstUnicastAddress; u; u = u->Next) { ULONG ip = ((sockaddr_in*)u->Address.lpSockaddr)->sin_addr.s_addr; if (u->OnLinkPrefixLength >= 16 && u->OnLinkPrefixLength <= 30) { ULONG m = htonl(0xFFFFFFFFu << (32 - u->OnLinkPrefixLength)); add(ip | ~m); } } for (auto g = p->FirstGatewayAddress; g; g = g->Next) add(((sockaddr_in*)g->Address.lpSockaddr)->sin_addr.s_addr); }   // the gateway is the phone itself when it shares its own hotspot
    for (auto& x : st.phones) { IN_ADDR a; if (InetPtonW(AF_INET, x.ip.c_str(), &a) == 1) add(a.s_addr); }
#ifdef DH_TEST
    to.clear(); add(htonl(INADDR_LOOPBACK));
#endif
}
static Bytes beacon() { char h[64]; DWORD n = 64; GetComputerNameExA(ComputerNamePhysicalDnsHostname, h, &n); Bytes b; auto c = [&](const void* p, size_t k) { b.insert(b.end(), (const BYTE*)p, (const BYTE*)p + k); }; c("DHB1", 4); c(st.me, 16); if (!pairing) n = 0; b.push_back(pairing ? 1 : 0); b.push_back((BYTE)n);       // the name of the PC is only called out while it looks for a new phone
     c(h, n); return b; }
static void beat() { if (InterlockedExchange(&netChanged, 0)) targets(); Bytes b = beacon(); for (auto& a : to) sendto(us, (char*)b.data(), (int)b.size(), 0, (sockaddr*)&a, sizeof a); }
static void sweep() { targets(); Bytes b = beacon(); auto all = to; for (auto& a : all) { ULONG h = ntohl(a.sin_addr.s_addr); if ((h & 255) != 255) continue; for (ULONG i = 1; i < 255; i++) { sockaddr_in t = a; t.sin_addr.s_addr = htonl((h & ~255u) | i); sendto(us, (char*)b.data(), (int)b.size(), 0, (sockaddr*)&t, sizeof t); if (i % 32 == 0) Sleep(1); } } }     // some routers drop the group packet, so ask each address once
static void tip() { W s = gameOn ? L"Valkyr - gaming mode is on" : up && onScr ? L"Valkyr - the phone shows this screen" : up ? L"Valkyr - phone connected" : pairing ? L"Valkyr - waiting to pair. Open Valkyr on the phone" : st.phones.empty() ? L"Valkyr - no phone paired" : L"Valkyr - waiting for the phone"; ni.uFlags = NIF_TIP | NIF_SHOWTIP; wcscpy_s(ni.szTip, s.c_str()); Shell_NotifyIconW(NIM_MODIFY, &ni); }
static void balloon(const wchar_t* t, const wchar_t* m) { ni.uFlags = NIF_INFO; wcscpy_s(ni.szInfoTitle, t); wcscpy_s(ni.szInfo, m); ni.dwInfoFlags = NIIF_USER; Shell_NotifyIconW(NIM_MODIFY, &ni); }
static void trim() { SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
static void openPairing() { pairing = true; pairEnd = GetTickCount64() + 300000; sweep(); tip(); }
static ULONGLONG onlyNew;                                 // while a new phone is being added, the known one has to wait
static void onPacket() {
    BYTE b[128]; sockaddr_in f; int fl = sizeof f, n; while ((n = recvfrom(us, (char*)b, sizeof b, 0, (sockaddr*)&f, &fl)) != SOCKET_ERROR) {
        if (n < 23 || memcmp(b, "DHR1", 4) || wk || GetTickCount64() < holdOff) continue; S id; for (int i = 0; i < 16; i++) id += fmt("%02x", b[4 + i]); int port = b[20] << 8 | b[21]; bool knowsMe = b[22] & 1, mine = st.find(id) != 0, pr = !(knowsMe && mine); if (pr && !pairing || !pr && pairing && GetTickCount64() < onlyNew) continue;
        wchar_t ip[64], me[MAX_PATH]; InetNtopW(AF_INET, &f.sin_addr, ip, 64); GetModuleFileNameW(0, me, MAX_PATH); W c = wfmt(L"\"%s\" --worker %s %d %s %d", me, ip, port, wide(id).c_str(), pr ? 1 : 0); STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; ResetEvent(evUp); if (CreateProcessW(me, &c[0], 0, 0, FALSE, 0, 0, exeDir().c_str(), &si, &pi)) { CloseHandle(pi.hThread); wk = pi.hProcess; wkPair = pr; }
    }
}
bool autoStart() { return RegGetValueW(HKEY_CURRENT_USER, RUNKEY, APPNAME TAG, RRF_RT_REG_SZ, 0, 0, 0) == 0; }
void setAuto(bool on) { if (on) { wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W v = W(L"\"") + me + L"\" --quiet"; RegSetKeyValueW(HKEY_CURRENT_USER, RUNKEY, APPNAME TAG, REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2); } else RegDeleteKeyValueW(HKEY_CURRENT_USER, RUNKEY, APPNAME TAG); }
void openWindow() {                                 // Valkyr's window is a program part of its own, so it takes no memory once it is closed
    HWND w = FindWindowW(L"ValkyrWindow" TAG, 0); if (w) { ShowWindow(w, SW_RESTORE); SetForegroundWindow(w); return; } wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W c = W(L"\"") + me + L"\" --window"; STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; if (CreateProcessW(me, &c[0], 0, 0, FALSE, 0, 0, exeDir().c_str(), &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
// ---- gaming mode (the folder game). It is a program part of its own and only runs while it is needed; this part starts it and watches over it ----
static std::vector<W> saved; static bool gameStay; static HANDLE gameProc, gameWait; static HWINEVENTHOOK gameHook; static HWND gameWnd() { return FindWindowW(GAMEWND, 0); }
void gameStart(const W& a) { wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); W c = W(L"\"") + me + L"\" --game " + a; STARTUPINFOW si = { sizeof si }; PROCESS_INFORMATION pi; if (CreateProcessW(me, &c[0], 0, 0, FALSE, NORMAL_PRIORITY_CLASS, 0, exeDir().c_str(), &si, &pi)) { AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } }
/** It crashed or the PC went off while settings were changed: they are put back at once. */
static void gameRepair() { static ULONGLONG at; ULONGLONG t = GetTickCount64(); if (gameWnd() || GetFileAttributesW(dataFile(L"game\\restore.txt").c_str()) == INVALID_FILE_ATTRIBUTES || (at && t - at < 600000)) return; at = t; gameStart(L"/restore"); }
static void CALLBACK gameEnded(void*, BOOLEAN) { PostMessageW(wnd, WM_APP + 5, 6, 0); }
/** A saved game came to the front: gaming mode starts by itself. Windows calls this only when another program comes to the front. */
static void CALLBACK gameFront(HWINEVENTHOOK, DWORD, HWND h, LONG, LONG, DWORD, DWORD) { if (saved.empty() || gameWnd()) return; DWORD p = 0; GetWindowThreadProcessId(h, &p); HANDLE q = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, p); if (!q) return; wchar_t b[1024]; DWORD n = 1024; W s; if (QueryFullProcessImageNameW(q, 0, b, &n)) s = b; CloseHandle(q); s = s.substr(s.rfind(L'\\') + 1); for (auto& x : saved) if (!_wcsicmp(x.c_str(), s.c_str())) { gameStart(L"/tray"); return; } }
static void gameSaved() { saved = hr::savedGames(gameStay); if (saved.empty() && gameHook) { UnhookWinEvent(gameHook); gameHook = 0; } if (!saved.empty() && !gameHook) gameHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, gameFront, 0, 0, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS); }
static void startPairing() { if (wk && up) TerminateProcess(wk, 0); onlyNew = st.phones.empty() ? 0 : GetTickCount64() + 120000; openPairing(); }
static void forget() { if (wk) TerminateProcess(wk, 0); st.phones.clear(); st.save(); openPairing(); }
static void menu() {
    HMENU m = CreatePopupMenu(); AppendMenuW(m, MF_GRAYED, 0, up ? L"Phone connected" : pairing ? L"Waiting to pair: open Valkyr on the phone" : L"Waiting for the phone"); AppendMenuW(m, MF_SEPARATOR, 0, 0); AppendMenuW(m, 0, 6, L"Open Valkyr"); SetMenuDefaultItem(m, 6, FALSE); AppendMenuW(m, gameOn ? MF_CHECKED : 0, 7, L"Gaming mode"); AppendMenuW(m, 0, 1, L"Pair a phone"); if (!st.phones.empty()) AppendMenuW(m, 0, 2, L"Forget all phones"); if (lights::hpKeyboard() || lightThere()) AppendMenuW(m, 0, 3, lightThere() ? L"Remove laptop keyboard colours" : L"Allow laptop keyboard colours (asks once)"); AppendMenuW(m, autoStart() ? MF_CHECKED : 0, 4, L"Start with Windows"); AppendMenuW(m, MF_SEPARATOR, 0, 0); AppendMenuW(m, 0, 5, L"Exit");
    POINT p; GetCursorPos(&p); SetForegroundWindow(wnd); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, wnd, 0); DestroyMenu(m);
    if (c == 1) { startPairing(); openWindow(); } if (c == 6) openWindow(); if (c == 2 && MessageBoxW(wnd, L"Forget every paired phone? You can pair them again later.", APPNAME, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) forget();
    if (c == 3) askAdmin(wnd, !lightThere()); if (c == 4) setAuto(!autoStart()); if (c == 5) DestroyWindow(wnd); if (c == 7) { if (HWND g = gameWnd()) PostMessageW(g, WM_APP + 10, gameOn ? 2 : 1, 0); else gameStart(L"/boost"); } trim();
}
static void trayAdd() { ni.hWnd = wnd; ni.uID = 1; ni.uCallbackMessage = WM_TRAY; ni.hIcon = (HICON)LoadImageW(GetModuleHandleW(0), MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); ni.uFlags = NIF_ICON | NIF_MESSAGE; Shell_NotifyIconW(NIM_ADD, &ni); tip(); }
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_TRAY && l == WM_RBUTTONUP) { menu(); return 0; } if (m == WM_TRAY && l == WM_LBUTTONUP) { openWindow(); return 0; }
    if (m == WM_APP + 2) { onScr = w != 0; tip(); static bool told[2]; if (onScr && !told[w == 2]) { told[w == 2] = true; if (w == 2) balloon(L"The phone is a second screen now", L"Push a window over the right edge of this screen, and it is on the phone."); else balloon(L"The phone shows this screen", L"You can switch this off in Valkyr's window."); } return 0; }     // from the part that shows the screen
    if (m == WM_APP + 3) return (up ? 1 : 0) | (pairing ? 2 : 0) | (up && onScr ? 4 : 0) | (st.phones.empty() ? 0 : 8); if (m == WM_APP + 4) { if (w == 1) startPairing(); if (w == 2) forget(); if (w == 3) { pairing = false; onlyNew = 0; nextBeat = 0; tip(); } return 0; }      // from Valkyr's window
    if (m == WM_APP + 5) {                                 // from gaming mode
        if (w == 1) { if (gameWait) UnregisterWait(gameWait); gameWait = 0; if (gameProc) CloseHandle(gameProc); gameProc = OpenProcess(SYNCHRONIZE, 0, (DWORD)l); if (gameProc) RegisterWaitForSingleObject(&gameWait, gameProc, gameEnded, 0, INFINITE, WT_EXECUTEONLYONCE); }
        if (w == 2) { static bool told; if (!told) { told = true; balloon(L"Gaming mode stays on", L"It ends when the game closes. You can also switch it off here or on the phone."); } }
        if (w == 3) gameSaved(); if (w >= 4) { gameOn = w == 4; tip(); } if (w == 6) { if (gameWait) UnregisterWait(gameWait); gameWait = 0; if (gameProc) CloseHandle(gameProc); gameProc = 0; gameRepair(); gameSaved(); trim(); } return 0; }
    if (m == WM_DESTROY) { if (HWND g = gameWnd()) PostMessageW(g, WM_APP + 10, 9, 0); Shell_NotifyIconW(NIM_DELETE, &ni); if (wk) TerminateProcess(wk, 0); PostQuitMessage(0); return 0; } if (m == tbMsg && tbMsg) { trayAdd(); return 0; } if (m == WM_POWERBROADCAST && w == PBT_APMRESUMEAUTOMATIC) { netChanged = 1; nextBeat = 0; } return DefWindowProcW(h, m, w, l); }
static void WINAPI onNet(PVOID, PMIB_UNICASTIPADDRESS_ROW, MIB_NOTIFICATION_TYPE) { InterlockedExchange(&netChanged, 1); }

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR args, int) {
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_DEFAULT_DIRS); W a = args; { W c = GetCommandLineW(); size_t h = c.rfind(L" --hook "); if (h != W::npos) { W k = c.substr(h + 8); while (!k.empty() && k.back() <= L' ') k.pop_back(); if (k == L"claude" || k == L"codex" || k == L"antigravity") return hookRun(k); } }      // Antigravity starts it without quotes around the path
    if (!a.compare(0, 16, L"--install-light ")) return installLight(a.substr(16)); if (a == L"--remove-light") return removeLight(); if (!a.compare(0, 17, L"--install-screen ")) return second::install(a.substr(17)); if (a == L"--remove-screen") return second::remove(); if (a == L"--update-screen") return second::renew();
    if (a == L"--term") return termRun(); WSADATA wd; WSAStartup(MAKEWORD(2, 2), &wd); SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); if (!a.compare(0, 9, L"--worker ")) return worker(a.substr(9)); if (!a.compare(0, 9, L"--screen ")) return screen(a.substr(9)); if (!a.compare(0, 7, L"--pair ")) return pairAsk(a.substr(7)); if (a == L"--window") return window(a); if (!a.compare(0, 6, L"--game")) return hr::run(inst, a.c_str());
    HANDLE one = CreateMutexW(0, TRUE, L"Local\\ValkyrPC" TAG); if (GetLastError() == ERROR_ALREADY_EXISTS) { openWindow(); return 0; } (void)one;
#ifndef DH_TEST
    if (HWND o = FindWindowW(L"DeckhandTray", 0)) { PostMessageW(o, WM_CLOSE, 0, 0); Sleep(600); } if (RegGetValueW(HKEY_CURRENT_USER, RUNKEY, L"Deckhand", RRF_RT_REG_SZ, 0, 0, 0) == 0) { setAuto(true); RegDeleteKeyValueW(HKEY_CURRENT_USER, RUNKEY, L"Deckhand"); }      // takes over from the version with the old name
#endif
    { wchar_t v[600]; DWORD n = sizeof v; if (RegGetValueW(HKEY_CURRENT_USER, RUNKEY, APPNAME TAG, RRF_RT_REG_SZ, 0, v, &n) == 0) { wchar_t me[MAX_PATH]; GetModuleFileNameW(0, me, MAX_PATH); if (!wcsstr(v, me) || !wcsstr(v, L"--quiet")) setAuto(true); } }      // the program was moved to another folder: start with Windows from there
    st.load(); evUp = CreateEventW(0, TRUE, FALSE, L"Local\\ValkyrUp" TAG); us = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP); BOOL t = TRUE; setsockopt(us, SOL_SOCKET, SO_BROADCAST, (char*)&t, sizeof t); sockaddr_in any = {}; any.sin_family = AF_INET; bind(us, (sockaddr*)&any, sizeof any); DWORD off = 0, g; WSAIoctl(us, _WSAIOW(IOC_VENDOR, 12), &off, sizeof off, 0, 0, &g, 0, 0); WSAEVENT ev = WSACreateEvent(); WSAEventSelect(us, ev, FD_READ);
    WNDCLASSW wc = {}; wc.lpfnWndProc = proc; wc.hInstance = inst; wc.lpszClassName = L"ValkyrTray" TAG; RegisterClassW(&wc); wnd = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, APPNAME, WS_POPUP, 0, 0, 0, 0, 0, 0, inst, 0); tbMsg = RegisterWindowMessageW(L"TaskbarCreated"); trayAdd(); HANDLE nh; NotifyUnicastIpAddressChange(AF_INET, onNet, 0, FALSE, &nh);
    if (st.phones.empty()) openPairing(); hr::takeOver(); gameSaved(); if (gameStay && !gameWnd()) gameStart(L"/tray"); else gameRepair();
#ifndef DH_TEST
    if (a != L"--quiet") openWindow();
#endif
    trim(); ULONGLONG born = GetTickCount64(); bool trimmed = false;
    for (;;) {
        ULONGLONG now = GetTickCount64(); if (pairing && now > pairEnd) { pairing = false; tip(); } if (!wk && now >= nextBeat) { beat(); nextBeat = now + (st.phones.empty() && !pairing ? 30000 : 2000); } if (!trimmed && now - born > 8000) { trimmed = true; trim(); }
        HANDLE h[3] = { ev, evUp, wk }; DWORD n = wk ? 3 : 1; if (wk && up) { h[1] = wk; n = 2; } DWORD ms = wk ? (pairing ? 5000 : INFINITE) : (DWORD)(nextBeat > now ? nextBeat - now : 1); DWORD r = MsgWaitForMultipleObjects(n, h, FALSE, ms, QS_ALLINPUT);
        if (r == WAIT_OBJECT_0) { WSANETWORKEVENTS e; WSAEnumNetworkEvents(us, ev, &e); onPacket(); }
        else if (r < WAIT_OBJECT_0 + n) { HANDLE x = h[r - WAIT_OBJECT_0]; if (x == evUp) { ResetEvent(evUp); up = true; if (wkPair) st.load(); if (wkPair) pairing = false; tip(); trim(); }
            else { bool was = up; CloseHandle(wk); wk = 0; up = onScr = false; st.load(); holdOff = GetTickCount64() + (was ? 500 : wkPair ? 4000 : 2000); nextBeat = 0; tip(); trim(); } }
        MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) return 0; TranslateMessage(&m); DispatchMessageW(&m); }
    }
}
