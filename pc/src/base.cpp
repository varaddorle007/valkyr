#include "dh.h"
#include <bcrypt.h>
#include <dpapi.h>
#include <stdarg.h>
#pragma comment(lib,"bcrypt.lib")
#pragma comment(lib,"crypt32.lib")
W wide(const S& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0); W w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n); return w; }
S utf8(const W& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), 0, 0, 0, 0); S s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, 0, 0); return s; }
S fmt(const char* f, ...) { char b[2048]; va_list a; va_start(a, f); int n = _vsnprintf_s(b, sizeof b, _TRUNCATE, f, a); va_end(a); if (n >= 0) return S(b, n); va_start(a, f); n = _vscprintf(f, a); va_end(a); if (n < 0) return S(b); S r(n + 1, 0); va_start(a, f); vsnprintf_s(&r[0], n + 1, _TRUNCATE, f, a); va_end(a); r.resize(n); return r; }
W wfmt(const wchar_t* f, ...) { wchar_t b[2048]; va_list a; va_start(a, f); _vsnwprintf_s(b, 2048, _TRUNCATE, f, a); va_end(a); return b; }
S jstr(const S& s) { S r = "\""; for (unsigned char c : s) { if (c == '"' || c == '\\') { r += '\\'; r += c; } else if (c < 32) r += fmt("\\u%04x", c); else r += c; } return r + "\""; }

static bool val(const char*& p, const char* e, J& o, int depth);
static void ws(const char*& p, const char* e) { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
static bool str(const char*& p, const char* e, S& o) {
    if (p >= e || *p != '"') return false; p++;
    while (p < e && *p != '"') {
        if (*p != '\\') { o += *p++; continue; }
        if (++p >= e) return false; char c = *p++;
        if (c == 'u') { auto hex = [&](unsigned& v) { if (e - p < 4) return false; v = 0; for (int i = 0; i < 4; i++) { char h = *p++; int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1; if (d < 0) return false; v = v * 16 + d; } return true; };
            unsigned a, b; if (!hex(a)) return false; W w(1, (wchar_t)a); if (a >= 0xD800 && a < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') { p += 2; if (!hex(b)) return false; w += (wchar_t)b; } o += utf8(w); }
        else o += c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
    }
    if (p >= e) return false; p++; return true;
}
static bool val(const char*& p, const char* e, J& o, int d) {
    ws(p, e); if (p >= e || d > 12) return false;
    if (*p == '{') { o.t = J::Obj; p++; ws(p, e); if (p < e && *p == '}') { p++; return true; }
        for (;;) { ws(p, e); S k; if (!str(p, e, k)) return false; ws(p, e); if (p >= e || *p++ != ':') return false; if (!val(p, e, o.o[k], d + 1)) return false; ws(p, e); if (p >= e) return false; if (*p == ',') { p++; continue; } if (*p++ == '}') return true; return false; } }
    if (*p == '[') { o.t = J::Arr; p++; ws(p, e); if (p < e && *p == ']') { p++; return true; }
        for (;;) { o.a.emplace_back(); if (o.a.size() > 4096 || !val(p, e, o.a.back(), d + 1)) return false; ws(p, e); if (p >= e) return false; if (*p == ',') { p++; continue; } if (*p++ == ']') return true; return false; } }
    if (*p == '"') { o.t = J::Str; return str(p, e, o.s); }
    if (e - p >= 4 && !strncmp(p, "true", 4)) { o.t = J::Bool; o.n = 1; p += 4; return true; }
    if (e - p >= 5 && !strncmp(p, "false", 5)) { o.t = J::Bool; p += 5; return true; }
    if (e - p >= 4 && !strncmp(p, "null", 4)) { p += 4; return true; }
    char* q; o.n = strtod(p, &q); if (q == p) return false; o.t = J::Num; p = q; return p <= e;
}
bool J::parse(const S& in, J& out) { const char* p = in.c_str(); return val(p, p + in.size(), out, 0); }

W exeDir() { wchar_t b[MAX_PATH]; GetModuleFileNameW(0, b, MAX_PATH); W s = b; return s.substr(0, s.rfind(L'\\') + 1); }
W dataFile(const wchar_t* n) {                           // "data" next to the program if it is there already, otherwise the place Windows has for this
    static W d; if (d.empty()) { d = exeDir() + L"data"; DWORD a = GetFileAttributesW(d.c_str());
#ifndef DH_TEST
        if (a == INVALID_FILE_ATTRIBUTES) { wchar_t b[MAX_PATH]; if (GetEnvironmentVariableW(L"LOCALAPPDATA", b, MAX_PATH)) { d = W(b) + L"\\Valkyr"; if (GetFileAttributesW(d.c_str()) == INVALID_FILE_ATTRIBUTES) MoveFileW((W(b) + L"\\Deckhand").c_str(), d.c_str()); } }      // up to version 1.1 the program was called Deckhand
#endif
        CreateDirectoryW(d.c_str(), 0); (void)a; } return d + L"\\" + n; }
bool readFile(const W& p, Bytes& b) { HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return false; DWORD n = GetFileSize(f, 0), g = 0; if (n > 8000000) { CloseHandle(f); return false; } b.resize(n); BOOL k = ReadFile(f, b.data(), n, &g, 0); CloseHandle(f); return k && g == n; }
bool writeFile(const W& p, const void* d, size_t n) { W t = p + L".tmp"; HANDLE f = CreateFileW(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (f == INVALID_HANDLE_VALUE) return false; DWORD g; BOOL k = WriteFile(f, d, (DWORD)n, &g, 0) && FlushFileBuffers(f); CloseHandle(f); return k && MoveFileExW(t.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING); }

// ---- crypto, all from Windows itself ----
void cr::rnd(void* p, size_t n) { BCryptGenRandom(0, (PUCHAR)p, (ULONG)n, BCRYPT_USE_SYSTEM_PREFERRED_RNG); }
void cr::sha(const Bytes& in, BYTE out[32]) { BCryptHash(BCRYPT_SHA256_ALG_HANDLE, 0, 0, (PUCHAR)in.data(), (ULONG)in.size(), out, 32); }
void cr::hmac(const BYTE* key, size_t kn, const Bytes& in, BYTE out[32]) { BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE, (PUCHAR)key, (ULONG)kn, (PUCHAR)in.data(), (ULONG)in.size(), out, 32); }
bool cr::make(Pair& p) {
    BCRYPT_KEY_HANDLE k; if (BCryptGenerateKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, &k, 256, 0) || BCryptFinalizeKeyPair(k, 0)) return false;
    BYTE b[8 + 64]; ULONG n; if (BCryptExportKey(k, 0, BCRYPT_ECCPUBLIC_BLOB, b, sizeof b, &n, 0)) return false; p.key = k; p.pub[0] = 4; memcpy(p.pub + 1, b + 8, 64); return true;
}
bool cr::agree(Pair& p, const BYTE peer[65], BYTE out[32]) {
    if (peer[0] != 4) return false; BYTE b[8 + 64]; auto h = (BCRYPT_ECCKEY_BLOB*)b; h->dwMagic = BCRYPT_ECDH_PUBLIC_P256_MAGIC; h->cbKey = 32; memcpy(b + 8, peer + 1, 64);
    BCRYPT_KEY_HANDLE k; if (BCryptImportKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, 0, BCRYPT_ECCPUBLIC_BLOB, &k, b, sizeof b, 0)) return false;   // Windows checks the point is on the curve
    BCRYPT_SECRET_HANDLE s; bool ok = false; if (!BCryptSecretAgreement(p.key, k, &s, 0)) { BCryptBuffer bf = { sizeof(BCRYPT_SHA256_ALGORITHM), KDF_HASH_ALGORITHM, (PVOID)BCRYPT_SHA256_ALGORITHM }; BCryptBufferDesc d = { BCRYPTBUFFER_VERSION, 1, &bf }; ULONG n; ok = !BCryptDeriveKey(s, BCRYPT_KDF_HASH, &d, out, 32, &n, 0) && n == 32; BCryptDestroySecret(s); }
    BCryptDestroyKey(k); return ok;
}
void cr::drop(Pair& p) { if (p.key) BCryptDestroyKey(p.key); p.key = 0; }
void cr::Gcm::init(const BYTE key[32]) { close(); BCRYPT_KEY_HANDLE h = 0; BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &h, 0, 0, (PUCHAR)key, 32, 0); k = h; n = 0; }
void cr::Gcm::close() { if (k) BCryptDestroyKey(k); k = 0; }
static void nonce(uint64_t n, BYTE o[12]) { memset(o, 0, 12); for (int i = 0; i < 8; i++) o[11 - i] = (BYTE)(n >> (8 * i)); }
void cr::Gcm::seal(const BYTE* in, size_t len, Bytes& out) { BYTE iv[12]; nonce(n++, iv); out.resize(len + 16); BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO a; BCRYPT_INIT_AUTH_MODE_INFO(a); a.pbNonce = iv; a.cbNonce = 12; a.pbTag = out.data() + len; a.cbTag = 16; ULONG g; BCryptEncrypt(k, (PUCHAR)in, (ULONG)len, &a, 0, 0, out.data(), (ULONG)len, &g, 0); }
bool cr::Gcm::open(const BYTE* in, size_t len, Bytes& out) { if (len < 16) return false; BYTE iv[12]; nonce(n++, iv); out.resize(len - 16); BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO a; BCRYPT_INIT_AUTH_MODE_INFO(a); a.pbNonce = iv; a.cbNonce = 12; a.pbTag = (PUCHAR)in + len - 16; a.cbTag = 16; ULONG g; BYTE none; return !BCryptDecrypt(k, (PUCHAR)in, (ULONG)(len - 16), &a, 0, 0, len > 16 ? out.data() : &none, (ULONG)(len - 16), &g, 0); }

// ---- paired phones: data\phones.dat, locked to this Windows account ----
static S hex(const void* p, size_t n) { S s; for (size_t i = 0; i < n; i++) s += fmt("%02x", ((const BYTE*)p)[i]); return s; }
static void unhex(const S& s, BYTE* o, size_t n) { for (size_t i = 0; i < n && i * 2 + 1 < s.size(); i++) o[i] = (BYTE)strtoul(s.substr(i * 2, 2).c_str(), 0, 16); }
Phone* Store::find(const S& id) { for (auto& p : phones) if (p.id == id) return &p; return 0; }
void Store::load() {
    phones.clear(); Bytes b; W f = dataFile(L"phones.dat"); J j; bool good = false;
    if (readFile(f, b) && !b.empty()) { DATA_BLOB in = { (DWORD)b.size(), b.data() }, out; if (CryptUnprotectData(&in, 0, 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &out)) { good = J::parse(S((char*)out.pbData, out.cbData), j); SecureZeroMemory(out.pbData, out.cbData); LocalFree(out.pbData); } }
    if (!good) { cr::rnd(me, 16); save(); return; }
    unhex(j["me"].s, me, 16); for (auto& x : j["phones"].a) { Phone p; p.id = x["id"].s; p.name = wide(x["name"].s); p.ip = wide(x["ip"].s); unhex(x["key"].s, p.key, 32); phones.push_back(p); }
}
void Store::save() {
    S s = "{\"me\":\"" + hex(me, 16) + "\",\"phones\":["; for (size_t i = 0; i < phones.size(); i++) { auto& p = phones[i]; s += (i ? "," : "") + S("{\"id\":") + jstr(p.id) + ",\"name\":" + jstr(p.name) + ",\"ip\":" + jstr(p.ip) + ",\"key\":\"" + hex(p.key, 32) + "\"}"; } s += "]}";
    DATA_BLOB in = { (DWORD)s.size(), (BYTE*)s.data() }, out; if (CryptProtectData(&in, L"Valkyr", 0, 0, 0, CRYPTPROTECT_UI_FORBIDDEN, &out)) { writeFile(dataFile(L"phones.dat"), out.pbData, out.cbData); LocalFree(out.pbData); }
}
