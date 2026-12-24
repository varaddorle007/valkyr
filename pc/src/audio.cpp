// Volume per app, main volume, microphone and output device, through Windows' own mixer.
#include "dh.h"
#include <mmdeviceapi.h>
#include <audiopolicy.h>
#include <endpointvolume.h>
#include <functiondiscoverykeys_devpkey.h>
#include <wrl/client.h>
#include <algorithm>
#pragma comment(lib,"version.lib")
using Microsoft::WRL::ComPtr;
struct __declspec(uuid("f8679f50-850a-41cf-9c72-430f290290c8")) IPolicyConfig : IUnknown {   // what Windows' own sound settings use to switch the output
    virtual HRESULT STDMETHODCALLTYPE a() = 0; virtual HRESULT STDMETHODCALLTYPE b() = 0; virtual HRESULT STDMETHODCALLTYPE c() = 0; virtual HRESULT STDMETHODCALLTYPE d() = 0; virtual HRESULT STDMETHODCALLTYPE e() = 0;
    virtual HRESULT STDMETHODCALLTYPE f() = 0; virtual HRESULT STDMETHODCALLTYPE g() = 0; virtual HRESULT STDMETHODCALLTYPE h() = 0; virtual HRESULT STDMETHODCALLTYPE i() = 0; virtual HRESULT STDMETHODCALLTYPE j() = 0;
    virtual HRESULT STDMETHODCALLTYPE SetDefaultEndpoint(PCWSTR id, ERole role) = 0; };
static const CLSID CLSID_Policy = { 0x870af99c,0x171d,0x4f9e,{0xaf,0x0d,0xe6,0x3d,0xf4,0x0c,0x2b,0xc9} };
struct Ch { S id; W exe, name; std::vector<ComPtr<ISimpleAudioVolume>> v; std::vector<ComPtr<IAudioMeterInformation>> m; bool active = false; };
static SRWLOCK lk = SRWLOCK_INIT; namespace { struct Lock { Lock() { AcquireSRWLockExclusive(&lk); } ~Lock() { ReleaseSRWLockExclusive(&lk); } }; }
static ComPtr<IMMDeviceEnumerator> en; static std::vector<Ch> chs; static ComPtr<IAudioEndpointVolume> master, mic; static ComPtr<IAudioMeterInformation> mMeter, micMeter; static W outId;
static std::map<W, W> names;
void audio::init() { CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, IID_PPV_ARGS(&en)); }
void audio::quit() { Lock l; chs.clear(); master.Reset(); mic.Reset(); mMeter.Reset(); micMeter.Reset(); en.Reset(); }
static SRWLOCK nk = SRWLOCK_INIT;
static W niceName(const W& exe) {
    struct N { N() { AcquireSRWLockExclusive(&nk); } ~N() { ReleaseSRWLockExclusive(&nk); } } nl; auto it = names.find(exe); if (it != names.end()) return it->second; W n; DWORD h, k = GetFileVersionInfoSizeW(exe.c_str(), &h);
    if (k) { Bytes b(k); struct { WORD l, c; }*t; UINT u; if (GetFileVersionInfoW(exe.c_str(), 0, k, b.data()) && VerQueryValueW(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &u) && u >= 4) { wchar_t* v; if (VerQueryValueW(b.data(), wfmt(L"\\StringFileInfo\\%04x%04x\\FileDescription", t->l, t->c).c_str(), (void**)&v, &u) && u > 1) n = v; } }
    while (!n.empty() && n.back() == ' ') n.pop_back(); if (n.empty() || n.size() > 26) { n = exe.substr(exe.rfind(L'\\') + 1); size_t d = n.rfind(L'.'); if (d != W::npos) n.resize(d); if (!n.empty()) n[0] = towupper(n[0]); }
    return names[exe] = n;
}
W audio::nice(const W& exe) { return niceName(exe); }
static void refresh() {                                     // lock held
    chs.clear(); master.Reset(); mic.Reset(); mMeter.Reset(); micMeter.Reset(); if (!en) return; ComPtr<IMMDevice> d;
    if (SUCCEEDED(en->GetDefaultAudioEndpoint(eCapture, eConsole, &d))) { d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)mic.GetAddressOf()); d->Activate(__uuidof(IAudioMeterInformation), CLSCTX_ALL, 0, (void**)micMeter.GetAddressOf()); }
    d.Reset(); if (FAILED(en->GetDefaultAudioEndpoint(eRender, eConsole, &d))) return; LPWSTR id; if (SUCCEEDED(d->GetId(&id))) { outId = id; CoTaskMemFree(id); }
    d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)master.GetAddressOf()); d->Activate(__uuidof(IAudioMeterInformation), CLSCTX_ALL, 0, (void**)mMeter.GetAddressOf());
    ComPtr<IAudioSessionManager2> sm; if (FAILED(d->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, 0, (void**)sm.GetAddressOf()))) return; ComPtr<IAudioSessionEnumerator> se; if (FAILED(sm->GetSessionEnumerator(&se))) return; int n = 0; se->GetCount(&n);
    for (int i = 0; i < n; i++) { ComPtr<IAudioSessionControl> c; ComPtr<IAudioSessionControl2> c2; if (FAILED(se->GetSession(i, &c)) || FAILED(c.As(&c2))) continue; AudioSessionState st; c->GetState(&st); if (st == AudioSessionStateExpired) continue;
        DWORD pid = 0; c2->GetProcessId(&pid); W exe, nm; S key; if (c2->IsSystemSoundsSession() == S_OK) { key = "sys"; nm = L"System sounds"; }
        else { HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, pid); if (!p) continue; wchar_t b[MAX_PATH]; DWORD k = MAX_PATH; if (QueryFullProcessImageNameW(p, 0, b, &k)) exe = b; CloseHandle(p); if (exe.empty()) continue; key = utf8(exe); for (auto& x : key) if (x > 0) x = (char)tolower(x); nm = niceName(exe); }
        auto it = std::find_if(chs.begin(), chs.end(), [&](Ch& x) { return x.id == key; }); if (it == chs.end()) { chs.push_back({ key, exe, nm }); it = chs.end() - 1; } it->active |= st == AudioSessionStateActive;
        ComPtr<ISimpleAudioVolume> v; ComPtr<IAudioMeterInformation> m; if (SUCCEEDED(c.As(&v))) it->v.push_back(v); if (SUCCEEDED(c.As(&m))) it->m.push_back(m); }
    std::stable_sort(chs.begin(), chs.end(), [](const Ch& a, const Ch& b) { int x = a.id == "sys", y = b.id == "sys"; return x != y ? x < y : _wcsicmp(a.name.c_str(), b.name.c_str()) < 0; });
}
static S one(const S& id, const W& n, float v, BOOL m, bool on) { return "{\"id\":" + jstr(id) + ",\"n\":" + jstr(n) + fmt(",\"v\":%d,\"m\":%d,\"a\":%d}", (int)(v * 100 + .5f), m ? 1 : 0, on ? 1 : 0); }
S audio::list() {
    Lock l; refresh(); S o = "{\"t\":\"mix\",\"ch\":["; float v; BOOL m; bool any = false;
    if (master && SUCCEEDED(master->GetMasterVolumeLevelScalar(&v)) && SUCCEEDED(master->GetMute(&m))) { o += one("master", L"Master", v, m, true); any = true; }
    if (mic && SUCCEEDED(mic->GetMasterVolumeLevelScalar(&v)) && SUCCEEDED(mic->GetMute(&m))) { o += (any ? "," : "") + one("mic", L"Microphone", v, m, true); any = true; }
    for (auto& c : chs) if (!c.v.empty() && SUCCEEDED(c.v[0]->GetMasterVolume(&v)) && SUCCEEDED(c.v[0]->GetMute(&m))) { o += (any ? "," : "") + one(c.id, c.name, v, m, c.active); any = true; }
    o += "],\"out\":["; ComPtr<IMMDeviceCollection> dc; UINT n = 0; if (en && SUCCEEDED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &dc))) dc->GetCount(&n);
    for (UINT i = 0; i < n; i++) { ComPtr<IMMDevice> d; dc->Item(i, &d); LPWSTR id; if (FAILED(d->GetId(&id))) continue; ComPtr<IPropertyStore> p; PROPVARIANT pv; PropVariantInit(&pv); W nm = L"Speaker"; if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &p)) && SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &pv)) && pv.vt == VT_LPWSTR) nm = pv.pwszVal; PropVariantClear(&pv);
        o += (i ? ",{\"id\":" : "{\"id\":") + jstr(W(id)) + ",\"n\":" + jstr(nm) + fmt(",\"d\":%d}", outId == id); CoTaskMemFree(id); }
    return o + "]}";
}
int audio::level() {                                        // only the loudness of what plays now, for the wave on the phone
    static ComPtr<IAudioMeterInformation> m; static ULONGLONG at; ULONGLONG t = GetTickCount64();
#ifdef DH_TEST
    if (getenv("DH_DEMO")) { double x = t % 100000 / 1000.0, b = fmod(x, .52), c = fmod(x + .26, 1.04); return (int)(100 * (.22 + .5 * exp(-b * 7) + .28 * exp(-c * 5) + .06 * sin(x * 9))); }      // a made-up beat for pictures
#endif
    if (!en) return 0; if (!m || t - at > 4000) { at = t; m.Reset(); ComPtr<IMMDevice> d; if (SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &d))) d->Activate(__uuidof(IAudioMeterInformation), CLSCTX_ALL, 0, (void**)m.GetAddressOf()); } float p = 0; if (m) m->GetPeakValue(&p); return (int)(p * 100); }
S audio::peaks() { Lock l; S o = "{\"t\":\"pk\",\"p\":["; float p = 0; if (mMeter) mMeter->GetPeakValue(&p); o += fmt("%d", (int)(p * 100)); p = 0; if (micMeter) { micMeter->GetPeakValue(&p); o += fmt(",%d", (int)(p * 100)); } for (auto& c : chs) { float b = 0; for (auto& m : c.m) if (SUCCEEDED(m->GetPeakValue(&p)) && p > b) b = p; o += fmt(",%d", (int)(b * 100)); } return o + "]}"; }
void audio::vol(const S& id, int v) { Lock l; if (!master && chs.empty()) refresh(); float f = std::min(100, std::max(0, v)) / 100.f; if (id == "master") { if (master) master->SetMasterVolumeLevelScalar(f, 0); } else if (id == "mic") { if (mic) mic->SetMasterVolumeLevelScalar(f, 0); } else for (auto& c : chs) if (c.id == id) for (auto& x : c.v) x->SetMasterVolume(f, 0); }
void audio::mute(const S& id, int m) {                     // 0 off, 1 on, 2 switch
    Lock l; refresh(); BOOL b = m == 1; auto ep = [&](ComPtr<IAudioEndpointVolume>& e) { if (!e) return; if (m == 2) { BOOL c = 0; e->GetMute(&c); b = !c; } e->SetMute(b, 0); };
    if (id == "master") ep(master); else if (id == "mic") ep(mic); else for (auto& c : chs) if (c.id == id && !c.v.empty()) { if (m == 2) { BOOL x = 0; c.v[0]->GetMute(&x); b = !x; } for (auto& x : c.v) x->SetMute(b, 0); }
}
S audio::master_() { Lock l; if (!master) refresh(); float f = 0; BOOL b = 0; if (!master) return "-1"; master->GetMasterVolumeLevelScalar(&f); master->GetMute(&b); return fmt("%d,\"mm\":%d", (int)(f * 100 + .5f), b ? 1 : 0); }
bool audio::micMuted() { Lock l; if (!mic) refresh(); BOOL b = 0; if (mic) mic->GetMute(&b); return b; }
void audio::device(const S& id) { ComPtr<IPolicyConfig> p; if (FAILED(CoCreateInstance(CLSID_Policy, 0, CLSCTX_ALL, __uuidof(IPolicyConfig), (void**)p.GetAddressOf()))) return; W w = wide(id); for (int r = 0; r < 3; r++) p->SetDefaultEndpoint(w.c_str(), (ERole)r); }
/** The next speaker or headphone in the list, for one key that switches between them. */
W audio::nextOut() {
    ComPtr<IMMDeviceCollection> dc; ComPtr<IMMDevice> cur; UINT n = 0; LPWSTR id = 0; W now; if (!en) init(); if (!en || FAILED(en->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &dc))) return L""; dc->GetCount(&n); if (SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &cur)) && SUCCEEDED(cur->GetId(&id))) { now = id; CoTaskMemFree(id); } int at = -1; std::vector<W> ids(n), nm(n);
    for (UINT i = 0; i < n; i++) { ComPtr<IMMDevice> d; dc->Item(i, &d); if (FAILED(d->GetId(&id))) continue; ids[i] = id; CoTaskMemFree(id); if (ids[i] == now) at = i; ComPtr<IPropertyStore> p; PROPVARIANT pv; PropVariantInit(&pv); if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &p)) && SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &pv)) && pv.vt == VT_LPWSTR) nm[i] = pv.pwszVal; PropVariantClear(&pv); }
    if (n < 2) return L""; int to = (at + 1) % n; device(utf8(ids[to])); Lock l; refresh(); return nm[to].empty() ? W(L"Speaker") : nm[to];
}
W audio::exeFor(const S& id) { Lock l; for (auto& c : chs) if (c.id == id) return c.exe; return L""; }
