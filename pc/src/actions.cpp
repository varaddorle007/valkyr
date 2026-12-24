// What a key on the phone can do on the PC.
#include "dh.h"
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <propkey.h>
#include <powrprof.h>
#include <winioctl.h>
#include <ntddvdeo.h>
#include <wrl/client.h>
#include <appmodel.h>
#include <algorithm>
#include <set>
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"powrprof.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"propsys.lib")
using Microsoft::WRL::ComPtr; bool pngFromBitmap(HBITMAP b, Bytes& out);
static WORD vkOf(S k) {
    static const std::map<S, WORD> M = { {"ctrl",VK_CONTROL},{"shift",VK_SHIFT},{"alt",VK_MENU},{"win",VK_LWIN},{"enter",VK_RETURN},{"esc",VK_ESCAPE},{"tab",VK_TAB},{"space",VK_SPACE},{"backspace",VK_BACK},{"delete",VK_DELETE},{"insert",VK_INSERT},{"home",VK_HOME},{"end",VK_END},{"pageup",VK_PRIOR},{"pagedown",VK_NEXT},{"up",VK_UP},{"down",VK_DOWN},{"left",VK_LEFT},{"right",VK_RIGHT},{"printscreen",VK_SNAPSHOT},{"pause",VK_PAUSE},{"capslock",VK_CAPITAL},{"numlock",VK_NUMLOCK},{"numplus",VK_ADD},{"numminus",VK_SUBTRACT},{"nummul",VK_MULTIPLY},{"numdiv",VK_DIVIDE},{"numdot",VK_DECIMAL},{"scrolllock",VK_SCROLL},{"menu",VK_APPS},
        {"plus",VK_OEM_PLUS},{"minus",VK_OEM_MINUS},{"comma",VK_OEM_COMMA},{"period",VK_OEM_PERIOD},{"slash",VK_OEM_2},{"semicolon",VK_OEM_1},{"quote",VK_OEM_7},{"backslash",VK_OEM_5},{"grave",VK_OEM_3},{"[",VK_OEM_4},{"]",VK_OEM_6},{"playpause",VK_MEDIA_PLAY_PAUSE},{"nexttrack",VK_MEDIA_NEXT_TRACK},{"prevtrack",VK_MEDIA_PREV_TRACK},{"stop",VK_MEDIA_STOP},{"volumeup",VK_VOLUME_UP},{"volumedown",VK_VOLUME_DOWN},{"mute",VK_VOLUME_MUTE} };
    for (auto& c : k) c = (char)tolower((unsigned char)c); auto i = M.find(k); if (i != M.end()) return i->second; if (k.size() == 1 && isalnum((unsigned char)k[0])) return (WORD)toupper(k[0]);
    if (k[0] == 'f' && k.size() > 1) { int n = atoi(k.c_str() + 1); if (n >= 1 && n <= 24) return (WORD)(VK_F1 + n - 1); } if (k.size() == 4 && !k.compare(0, 3, "num") && isdigit((unsigned char)k[3])) return (WORD)(VK_NUMPAD0 + k[3] - '0'); return 0;
}
bool act::known(const S& k) { return !k.empty() && vkOf(k) != 0; }
static void key(WORD v, bool up) { INPUT i = {}; i.type = INPUT_KEYBOARD; i.ki.wVk = v; i.ki.wScan = (WORD)MapVirtualKeyW(v, MAPVK_VK_TO_VSC); bool ext = (v >= VK_PRIOR && v <= VK_DOWN) || v == VK_INSERT || v == VK_DELETE || v == VK_LWIN || v == VK_APPS || v == VK_SNAPSHOT || v == VK_NUMLOCK || v == VK_DIVIDE || (v >= VK_VOLUME_MUTE && v <= VK_MEDIA_PLAY_PAUSE); i.ki.dwFlags = (up ? KEYEVENTF_KEYUP : 0) | (ext ? KEYEVENTF_EXTENDEDKEY : 0); SendInput(1, &i, sizeof i); }
bool act::keys(const S& combo, S& err) {
    std::vector<WORD> v; size_t p = 0; while (p <= combo.size()) { size_t e = combo.find('+', p); if (e == S::npos) e = combo.size(); S k = combo.substr(p, e - p); if (!k.empty()) { WORD c = vkOf(k); if (!c) { err = "Unknown key: " + k; return false; } v.push_back(c); } p = e + 1; }
    if (v.empty()) { err = "No keys set"; return false; } for (WORD c : v) key(c, false); Sleep(35); for (size_t i = v.size(); i--;) key(v[i], true); return true;   // held for 35 ms, so games notice it too
}
void act::mouse(int dx, int dy) { INPUT i = {}; i.type = INPUT_MOUSE; i.mi.dx = dx; i.mi.dy = dy; i.mi.dwFlags = MOUSEEVENTF_MOVE; SendInput(1, &i, sizeof i); }
void act::click(int b, int d) { static const DWORD D[] = { MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_RIGHTDOWN, MOUSEEVENTF_MIDDLEDOWN }, U[] = { MOUSEEVENTF_LEFTUP, MOUSEEVENTF_RIGHTUP, MOUSEEVENTF_MIDDLEUP }; if (b < 0 || b > 2) return; INPUT i[2] = {}; i[0].type = i[1].type = INPUT_MOUSE; i[0].mi.dwFlags = d == 0 ? U[b] : D[b]; i[1].mi.dwFlags = U[b]; SendInput(d == 2 ? 2 : 1, i, sizeof(INPUT)); }
void act::scroll(int v, int h) { INPUT i = {}; i.type = INPUT_MOUSE; if (v) { i.mi.mouseData = v; i.mi.dwFlags = MOUSEEVENTF_WHEEL; SendInput(1, &i, sizeof i); } if (h) { i.mi.mouseData = h; i.mi.dwFlags = MOUSEEVENTF_HWHEEL; SendInput(1, &i, sizeof i); } }
void act::text(const W& w) { std::vector<INPUT> v; for (wchar_t c : w) { INPUT i = {}; i.type = INPUT_KEYBOARD; if (c == L'\n') { key(VK_RETURN, false); key(VK_RETURN, true); continue; } i.ki.wScan = c; i.ki.dwFlags = KEYEVENTF_UNICODE; SendInput(1, &i, sizeof i); i.ki.dwFlags |= KEYEVENTF_KEYUP; SendInput(1, &i, sizeof i); } }
static bool open(const W& what, S& err) {
    INPUT i[2] = {}; i[0].type = i[1].type = INPUT_KEYBOARD; i[0].ki.wVk = i[1].ki.wVk = 0xE8; i[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, i, sizeof(INPUT)); AllowSetForegroundWindow(ASFW_ANY);     // an unused key: lets the opened window come to the front
    SHELLEXECUTEINFOW s = { sizeof s }; s.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC; s.lpFile = what.c_str(); s.nShow = SW_SHOWNORMAL; wchar_t home[MAX_PATH]; if (GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH)) s.lpDirectory = home; if (ShellExecuteExW(&s)) return true; err = "Windows could not open it"; return false;
}
static bool brightness(int step, S& err) {
    HANDLE h = CreateFileW(L"\\\\.\\LCD", GENERIC_READ | GENERIC_WRITE, 3, 0, OPEN_EXISTING, 0, 0); DISPLAY_BRIGHTNESS b = {}; DWORD n; bool ok = h != INVALID_HANDLE_VALUE && DeviceIoControl(h, IOCTL_VIDEO_QUERY_DISPLAY_BRIGHTNESS, 0, 0, &b, sizeof b, &n, 0);
    if (ok) { int v = std::min(100, std::max(5, (int)b.ucACBrightness + step)); b.ucDisplayPolicy = DISPLAYPOLICY_BOTH; b.ucACBrightness = b.ucDCBrightness = (UCHAR)v; ok = DeviceIoControl(h, IOCTL_VIDEO_SET_DISPLAY_BRIGHTNESS, &b, sizeof b, 0, 0, &n, 0); } if (h != INVALID_HANDLE_VALUE) CloseHandle(h); if (!ok) err = "This screen's brightness can't be changed"; return ok;
}
static bool power(const GUID& g, S& err) { static auto f = (DWORD(WINAPI*)(GUID))GetProcAddress(LoadLibraryW(L"powrprof.dll"), "PowerSetActiveOverlayScheme"); if (f && !f(g)) return true; err = "Windows did not change the power mode"; return false; }
static bool shut(UINT how, S& err) { HANDLE t; if (OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &t)) { TOKEN_PRIVILEGES p = { 1 }; LookupPrivilegeValueW(0, SE_SHUTDOWN_NAME, &p.Privileges[0].Luid); p.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED; AdjustTokenPrivileges(t, 0, &p, 0, 0, 0); CloseHandle(t); } if (ExitWindowsEx(how, SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_FLAG_PLANNED)) return true; err = "Windows refused"; return false; }   // never forces apps to close, so unsaved work is asked for
/** The name of the exe behind a shortcut, in small letters. */
static W target(IShellItem* i) { ComPtr<IShellItem2> s; W r; if (!i || FAILED(i->QueryInterface(IID_PPV_ARGS(&s)))) return r; LPWSTR t = 0; if (SUCCEEDED(s->GetString(PKEY_Link_TargetParsingPath, &t)) && t) { r = t; CoTaskMemFree(t); r = r.substr(r.rfind(L'\\') + 1); for (auto& c : r) c = towlower(c); if (r.size() < 5 || r.compare(r.size() - 4, 4, L".exe")) r.clear(); } return r; }
HWND act::raised;                                          // the window that came to the front instead of a new one
/** Shows a program that runs already instead of starting it a second time. x: the exe names the phone knows for it. */
static bool runs(const W& item, const S& x) { ComPtr<IShellItem> i; SHCreateItemFromParsingName(item.c_str(), 0, IID_PPV_ARGS(&i)); S own = utf8(target(i.Get())), l = x; if (own == "update.exe") own.clear(); if (!own.empty() && (x.empty() || own.find("launcher") == S::npos && ("|" + x + "|").find("|" + own + "|") == S::npos)) l = own; if (l.empty() || act::front(l) != 1) return false; act::raised = GetForegroundWindow(); return true; }
bool act::run(const J& a, S& err) {
    const S& k = a["k"].s; const S& v = a["v"].s;
    if (k == "hotkey") return shortcut(a, err); if (k == "text") { text(wide(v)); return true; } 
    if (k == "app") { W w = L"shell:AppsFolder\\" + wide(v); return runs(w, a["x"].s) || open(w, err); }
    if (k == "url") { size_t c = v.find("://"); if (c == S::npos || !_strnicmp(v.c_str(), "file", 4)) { err = "That is not a web address"; return false; } return open(wide(v), err); }
    if (k == "file") { W p = wide(v); if (GetFileAttributesW(p.c_str()) == INVALID_FILE_ATTRIBUTES) { err = "That file is not there any more"; return false; } const wchar_t* q = wcsrchr(p.c_str(), L'.'); return q && (!_wcsicmp(q, L".lnk") || !_wcsicmp(q, L".exe")) && runs(p, a["x"].s) || open(p, err); }
    if (k == "vm") return voice::act(v, err);
    if (k != "sys") { err = "Unknown action"; return false; }
    static const std::map<S, S> K = { {"desktop","win+d"},{"tasks","ctrl+shift+esc"},{"snip","win+shift+s"},{"shot","win+printscreen"},{"clip","win+alt+g"},{"record","win+alt+r"},{"explorer","win+e"},{"settings","win+i"},{"close","alt+f4"},{"play","playpause"},{"next","nexttrack"},{"prev","prevtrack"},{"volup","volumeup"},{"voldown","volumedown"},{"mute","mute"},{"clipboard","win+v"},{"taskview","win+tab"},{"emoji","win+period"} };
    auto i = K.find(v); if (i != K.end()) return keys(i->second, err); if (v == "lock") return LockWorkStation() != 0; if (v == "micmute") { audio::mute("mic", 2); return true; } if (v == "nextout") { W n = audio::nextOut(); if (n.empty()) { err = "This PC has only one sound output"; return false; } sendJson("{\"t\":\"say\",\"s\":" + jstr(n) + "}"); return true; }
    if (v == "screenoff") { Sleep(300); return SendNotifyMessageW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, 2) != 0; } if (v == "sleep") { CloseHandle(CreateThread(0, 0, [](void*) -> DWORD { Sleep(400); SetSuspendState(FALSE, FALSE, FALSE); return 0; }, 0, 0, 0)); return true; }
    if (v == "brightup") return brightness(10, err); if (v == "brightdown") return brightness(-10, err); if (v == "shutdown") return shut(EWX_POWEROFF, err); if (v == "restart") return shut(EWX_REBOOT, err);
    static const GUID best = { 0xded574b5,0x45a0,0x4f42,{0x87,0x37,0x46,0x34,0x5c,0x09,0xc2,0x38} }, bal = {}, eco = { 0x961cc777,0x2547,0x4f9d,{0x81,0x74,0x7d,0x86,0x18,0x1b,0x8a,0x7a} }; if (v == "powermax") return power(best, err); if (v == "powerbal") return power(bal, err); if (v == "powereco") return power(eco, err);
    err = "Unknown action"; return false;
}
bool act::toFront(HWND w) { if (IsIconic(w)) ShowWindow(w, SW_RESTORE); INPUT i[2] = {}; i[0].type = i[1].type = INPUT_KEYBOARD; i[0].ki.wVk = i[1].ki.wVk = 0xE8; i[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, i, sizeof(INPUT)); SetForegroundWindow(w); return true; }     // the unused key lets the window come to the front
S act::apps() {
    S o = "{\"t\":\"apps\",\"l\":["; ComPtr<IShellItem> f; ComPtr<IEnumShellItems> e; if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, 0, IID_PPV_ARGS(&f))) || FAILED(f->BindToHandler(0, BHID_EnumItems, IID_PPV_ARGS(&e)))) return o + "]}";
    ComPtr<IShellItem> x; bool any = false; std::set<W> names; while (e->Next(1, x.ReleaseAndGetAddressOf(), 0) == S_OK) { LPWSTR n = 0, p = 0; if (SUCCEEDED(x->GetDisplayName(SIGDN_NORMALDISPLAY, &n)) && SUCCEEDED(x->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &p))) { W ln = n; for (auto& c : ln) c = towlower(c); if (!wcsstr(p, L"://") && ln.find(L"uninstall") == W::npos && ln.find(L"documentation") == W::npos && ln.find(L"release notes") == W::npos) { o += (any ? ",[" : "[") + jstr(W(p)) + "," + jstr(W(n)) + "," + jstr(target(x.Get())) + "]"; any = true; names.insert(ln); } } CoTaskMemFree(n); CoTaskMemFree(p); }
    for (auto id : { FOLDERID_Desktop, FOLDERID_PublicDesktop }) { PWSTR d; if (FAILED(SHGetKnownFolderPath(id, 0, 0, &d))) continue; W dir = d; CoTaskMemFree(d); WIN32_FIND_DATAW fd; HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd); if (h == INVALID_HANDLE_VALUE) continue; do { W n = fd.cFileName, ln = n; for (auto& c : ln) c = towlower(c); if (n.size() < 5 || ln.compare(ln.size() - 4, 4, L".lnk") && ln.compare(ln.size() - 4, 4, L".url")) continue; n.resize(n.size() - 4); ln.resize(ln.size() - 4); if (ln.find(L"uninstall") != W::npos || !names.insert(ln).second) continue; W path = dir + L"\\" + fd.cFileName; ComPtr<IShellItem> s; SHCreateItemFromParsingName(path.c_str(), 0, IID_PPV_ARGS(&s)); o += (any ? ",[" : "[") + jstr(path) + "," + jstr(n) + "," + jstr(target(s.Get())) + "]"; any = true; } while (FindNextFileW(h, &fd)); FindClose(h); }      // some programs (Fusion, games) only have an icon on the desktop
    return o + "]}";
}
/** The file of a program from the Store ("family!name"), as it stands in the program's own description. */
S act::storeExe(const S& id) {
    size_t p = id.find('!'); if (p == S::npos) return ""; W fam = wide(id.substr(0, p)); UINT32 n = 0, len = 0; if (GetPackagesByPackageFamily(fam.c_str(), &n, 0, &len, 0) != ERROR_INSUFFICIENT_BUFFER || !n) return ""; std::vector<PWSTR> names(n); W buf(len, 0); if (GetPackagesByPackageFamily(fam.c_str(), &n, names.data(), &len, &buf[0])) return "";
    wchar_t dir[1024]; UINT32 dl = 1024; if (GetPackagePathByFullName(names[0], &dl, dir)) return ""; HANDLE h = CreateFileW((W(dir) + L"\\AppxManifest.xml").c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return ""; S x(std::min<DWORD>(GetFileSize(h, 0), 1 << 20), 0); DWORD got = 0; ReadFile(h, &x[0], (DWORD)x.size(), &got, 0); CloseHandle(h); x.resize(got);
    size_t a = x.find("<Application "); while (a != S::npos) { size_t e = x.find('>', a); S t = x.substr(a, e - a); if (t.find(" Id=\"" + id.substr(p + 1) + "\"") != S::npos) { size_t q = t.find(" Executable=\""); if (q == S::npos) return ""; q += 13; S r = t.substr(q, t.find('"', q) - q); r = r.substr(r.find_last_of("\\/") + 1); for (auto& c : r) c = (char)tolower(c); return r; } a = x.find("<Application ", a + 1); } return "";
}
bool act::icon(const S& id, Bytes& png) {                    // id: "app:<name from apps()>" or "file:<path>"
    ComPtr<IShellItem> it; ComPtr<IShellItemImageFactory> f; HRESULT h = !id.compare(0, 4, "app:") ? SHCreateItemFromParsingName((L"shell:AppsFolder\\" + wide(id.substr(4))).c_str(), 0, IID_PPV_ARGS(&it)) : !id.compare(0, 5, "file:") ? SHCreateItemFromParsingName(wide(id.substr(5)).c_str(), 0, IID_PPV_ARGS(&it)) : E_FAIL;
    if (FAILED(h) || FAILED(it.As(&f))) return false; HBITMAP b = 0; SIZE s = { 128,128 }; if (FAILED(f->GetImage(s, SIIGBF_ICONONLY | SIIGBF_BIGGERSIZEOK | SIIGBF_RESIZETOFIT, &b)) || !b) return false; bool ok = pngFromBitmap(b, png); DeleteObject(b); return ok;
}
