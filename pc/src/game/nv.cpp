// NVIDIA's own driver settings (the same ones NVIDIA App shows), through nvapi64.dll that comes with the driver.
// The driver reads these only when a game starts.
#include "app.h"
namespace hr {
struct Val { union { unsigned u; BYTE raw[4100]; }; };
struct Setting { unsigned version; wchar_t name[2048]; unsigned id, type, loc, isPre, preValid; Val pre, cur; };
struct NvApp { unsigned version, isPre; wchar_t name[2048], friendly[2048], launcher[2048], folder[2048]; unsigned bits; wchar_t cmd[2048]; };
struct NvProf { unsigned version; wchar_t name[2048]; unsigned gpu, isPre, apps, sets; };
static_assert(sizeof(Setting) == 0x3020 && sizeof(NvApp) == 20492 && sizeof(NvProf) == 4116, "layout");
static void* (*qi)(unsigned);
template<class F> static F fn(unsigned id) { return (F)qi(id); }
static bool up() {
    static int st = -1; if (st >= 0) return st == 1; HMODULE h = LoadLibraryExW(L"nvapi64.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); qi = h ? (void* (*)(unsigned))GetProcAddress(h, "nvapi_QueryInterface") : nullptr; st = 0; if (!qi) return false;
    for (unsigned id : { 0x0150E828u,0x0694D52Eu,0x375DBD6Bu,0x617BFF9Fu,0x73BF8338u,0xDAD9CFF8u,0x577DD202u,0xFCBC7E14u,0xE4A26362u,0xEEE566B2u,0xCC176068u,0x4347A9DEu,0x17093206u,0x61CD6FD6u }) if (!qi(id)) return false;
    if (fn<int(*)()>(0x0150E828)()) return false; st = 1; return true;
}
struct Ses {
    void* s = 0; bool good = false; Ses() { good = up() && !fn<int(*)(void**)>(0x0694D52E)(&s) && !fn<int(*)(void*)>(0x375DBD6B)(s); } ~Ses() { if (s) fn<int(*)(void*)>(0xDAD9CFF8)(s); }
    void* global() { void* p = 0; return good && !fn<int(*)(void*, void**)>(0x617BFF9F)(s, &p) ? p : nullptr; }
    void* game(const std::wstring& path) { static NvApp a; ZeroMemory(&a, sizeof a); a.version = sizeof a | 4 << 16; void* p = 0; std::vector<wchar_t> n(2048); wcscpy_s(n.data(), 2048, path.c_str()); return good && !fn<int(*)(void*, wchar_t*, void**, NvApp*)>(0xEEE566B2)(s, n.data(), &p, &a) ? p : nullptr; }
    bool get(void* p, unsigned id, unsigned& v, bool own) { static Setting e; ZeroMemory(&e, sizeof e); e.version = sizeof e | 1 << 16; if (!p || fn<int(*)(void*, void*, unsigned, Setting*)>(0x73BF8338)(s, p, id, &e) || (own && e.loc)) return false; v = e.cur.u; return true; }
    bool set(void* p, unsigned id, bool has, unsigned v) { if (!p) return false; if (!has) return !fn<int(*)(void*, void*, unsigned)>(0xE4A26362)(s, p, id); static Setting e; ZeroMemory(&e, sizeof e); e.version = sizeof e | 1 << 16; e.id = id; e.cur.u = v; return !fn<int(*)(void*, void*, Setting*)>(0x577DD202)(s, p, &e); }
    bool save() { return !fn<int(*)(void*)>(0xFCBC7E14)(s); }
};
std::vector<nv::Want> nv::want() {                                // names as this driver itself gives them: Frame Rate Limiter, Power management mode, Vertical Sync, Maximum pre-rendered frames, Texture filtering - Quality
    const Config& c = g.c; std::vector<Want> v = { { 0x10835002, (unsigned)c.fpsCap, false }, { 0x1057EB71, 1, false } }; if (c.vsync) v.push_back({ 0x00A879CF, c.vsync == 1 ? 0x08416747u : 0x47814940u, true }); if (c.lat) v.push_back({ 0x007BA09E, 1, true }); if (c.tex) v.push_back({ 0x00CE2691, c.tex == 1 ? 0xAu : 0x14u, true }); return v;
}
bool nv::present() { return up(); }
bool nv::get(unsigned id, unsigned& v) { Ses x; return x.get(x.global(), id, v, false); }
bool nv::set(unsigned id, bool has, unsigned v) { Ses x; return x.set(x.global(), id, has, v) && x.save(); }
static std::wstring slashes(std::wstring p) { for (auto& c : p) c = c == L'\\' ? L'/' : towlower(c); return p; }
// Gives one game its own entry. Returns what has to be remembered to undo it, empty when it failed.
std::wstring nv::gameOn(const std::wstring& path) {
    Ses x; if (!x.good) return L""; std::wstring n = slashes(path), old; void* p = x.game(n);
    if (!p) {
        static NvProf f; ZeroMemory(&f, sizeof f); f.version = sizeof f | 1 << 16; swprintf_s(f.name, L"Valkyr: %s", n.c_str() + n.rfind(L'/') + 1); if (fn<int(*)(void*, NvProf*, void**)>(0xCC176068)(x.s, &f, &p)) return L"";
        static NvApp a; ZeroMemory(&a, sizeof a); a.version = sizeof a | 4 << 16; wcscpy_s(a.name, n.c_str()); wcscpy_s(a.friendly, n.c_str() + n.rfind(L'/') + 1); if (fn<int(*)(void*, void*, NvApp*)>(0x4347A9DE)(x.s, p, &a)) return L""; old = L"created";
    } else for (auto& w : want()) { unsigned v; old += fmt(L"%X:", w.id) + (x.get(p, w.id, v, true) ? fmt(L"%X", v) : L"none") + fmt(L":%X,", w.v); }
    for (auto& w : want()) if (!x.set(p, w.id, true, w.v)) return L""; return x.save() ? old : L"";
}
bool nv::gameOff(const std::wstring& path, const std::wstring& old) {
    Ses x; if (!x.good) return false; void* p = x.game(slashes(path)); if (!p) return true;
    if (old == L"created") { static NvProf f; ZeroMemory(&f, sizeof f); f.version = sizeof f | 1 << 16; if (fn<int(*)(void*, void*, NvProf*)>(0x61CD6FD6)(x.s, p, &f) || (wcsncmp(f.name, L"Valkyr: ", 8) && wcsncmp(f.name, L"Headroom: ", 10))) return true; return !fn<int(*)(void*, void*)>(0x17093206)(x.s, p) && x.save(); }
    for (size_t a = 0, b; (b = old.find(L',', a)) != std::wstring::npos; a = b + 1) { unsigned id, now, v; wchar_t o[20]; if (swscanf_s(old.substr(a, b - a).c_str(), L"%X:%19[^:]:%X", &id, o, 20, &now) == 3 && x.get(p, id, v, true) && v == now) x.set(p, id, wcscmp(o, L"none") != 0, wcstoul(o, 0, 16)); } return x.save();       // each part is id:old:ours
}
}
