// dhlight.exe RRGGBB | off | info - sets the light of an HP Victus / OMEN laptop keyboard. Does this one thing only.
// Needs administrator rights, because HP's own interface (hpqBIntM) asks for them. Same commands as the Linux hp-wmi driver.
#ifndef UNICODE
#define UNICODE
#endif
#include <windows.h>
#include <wbemidl.h>
#include <comdef.h>
#include <stdio.h>
#pragma comment(lib,"wbemuuid.lib")
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
#pragma comment(lib,"comsuppw.lib")
static IWbemServices* sv; static IWbemClassObject* cls, * dcls;
static VARIANT arr(const BYTE* d, ULONG n) { VARIANT v; VariantInit(&v); v.vt = VT_ARRAY | VT_UI1; v.parray = SafeArrayCreateVector(VT_UI1, 0, n); void* p; SafeArrayAccessData(v.parray, &p); memcpy(p, d, n); SafeArrayUnaccessData(v.parray); return v; }
static int call(int cmd, int type, const BYTE* in, int n, int outN, BYTE* out) {                // 0 = ok
    wchar_t m[32]; swprintf_s(m, L"hpqBIOSInt%d", outN); IWbemClassObject* sig = 0, * ip = 0, * d = 0, * op = 0; int rc = -1; const BYTE S[4] = { 'S','E','C','U' };
    if (SUCCEEDED(cls->GetMethod(m, 0, &sig, 0)) && sig && SUCCEEDED(sig->SpawnInstance(0, &ip)) && SUCCEEDED(dcls->SpawnInstance(0, &d))) {
        _variant_t c((long)cmd), t((long)type), z((long)n); VARIANT s = arr(S, 4), b = arr(in, n); d->Put(L"Sign", 0, &s, 0); d->Put(L"Command", 0, &c, 0); d->Put(L"CommandType", 0, &t, 0); d->Put(L"Size", 0, &z, 0); d->Put(L"hpqBData", 0, &b, 0); VariantClear(&s); VariantClear(&b);
        _variant_t u((IUnknown*)d); ip->Put(L"InData", 0, &u, 0);
        if (SUCCEEDED(sv->ExecMethod(_bstr_t(L"hpqBIntM.InstanceName=\"ACPI\\\\PNP0C14\\\\0_0\""), _bstr_t(m), 0, 0, ip, &op, 0)) && op) { _variant_t o; if (SUCCEEDED(op->Get(L"OutData", 0, &o, 0, 0)) && o.vt == VT_UNKNOWN) { IWbemClassObject* x = 0; o.punkVal->QueryInterface(&x); _variant_t r, dt; x->Get(L"rwReturnCode", 0, &r, 0, 0); rc = r.lVal; if (out && SUCCEEDED(x->Get(L"Data", 0, &dt, 0, 0)) && (dt.vt & VT_ARRAY)) { LONG hi = 0; SafeArrayGetUBound(dt.parray, 1, &hi); void* p; SafeArrayAccessData(dt.parray, &p); memcpy(out, p, hi + 1 < outN ? hi + 1 : outN); SafeArrayUnaccessData(dt.parray); } x->Release(); } op->Release(); }
    } if (d) d->Release(); if (ip) ip->Release(); if (sig) sig->Release(); return rc;
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR a, int) {
    while (*a == L' ' || *a == L'"') a++; wchar_t w[512]; wcsncpy_s(w, a, _TRUNCATE); for (wchar_t* p = w + wcslen(w); p > w && (p[-1] == L' ' || p[-1] == L'"'); ) *--p = 0; wchar_t* file = 0; bool info = !wcsncmp(w, L"info ", 5); if (info) file = w + 5;
    bool off = !wcscmp(w, L"off"); DWORD c = 0; if (!off && !info) { if (wcslen(w) != 6) return 2; for (int i = 0; i < 6; i++) { if (!iswxdigit(w[i])) return 2; } c = wcstoul(w, 0, 16); }
    CoInitializeEx(0, COINIT_MULTITHREADED); CoInitializeSecurity(0, -1, 0, 0, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE, 0); IWbemLocator* l = 0;
    if (FAILED(CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l->ConnectServer(_bstr_t(L"root\\wmi"), 0, 0, 0, 0, 0, 0, &sv))) return 3; CoSetProxyBlanket(sv, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, 0, RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE);
    if (FAILED(sv->GetObject(_bstr_t(L"hpqBIntM"), 0, 0, &cls, 0)) || FAILED(sv->GetObject(_bstr_t(L"hpqBDataIn"), 0, 0, &dcls, 0))) return 4;
    BYTE z[4] = {}, t[128] = {}, st[4] = {}; int r1 = call(0x20009, 2, z, 4, 128, t), r2 = call(0x20009, 4, z, 4, 4, st);
    if (info) { BYTE k[4] = {}, s[4] = {}; int r3 = call(0x20008, 0x2B, z, 4, 4, k), r4 = call(0x20009, 1, z, 4, 4, s); FILE* f; if (_wfopen_s(&f, file, L"w")) return 5; fprintf(f, "keyboard type %d (code %d)\nsupport %d (code %d)\nlight %02X (code %d)\ncolours code %d:", k[0], r3, s[0], r4, st[0], r2, r1); for (BYTE b : t) fprintf(f, " %02X", b); fprintf(f, "\n"); fclose(f); return r1; }
    if (r1) return 10 + r1; if (off) { BYTE v[4] = { 0x64 }; return call(0x20009, 5, v, 4, 0, 0); }
    if (st[0] != 0xE4) { BYTE v[4] = { 0xE4 }; call(0x20009, 5, v, 4, 0, 0); }
    for (int i = 0; i < 4; i++) { t[25 + i * 3] = (BYTE)(c >> 16); t[26 + i * 3] = (BYTE)(c >> 8); t[27 + i * 3] = (BYTE)c; } return call(0x20009, 3, t, 128, 0, 0);
}
