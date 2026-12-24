// dhscreen.exe WIDTH HEIGHT - switches the phone's screen on in Windows, sleeps while Valkyr shows it, and switches it off again. Does this one thing only.
// Needs administrator rights, because Windows lets nobody else switch a device on or off. Windows' task scheduler starts it.
#ifndef UNICODE
#define UNICODE
#endif
#include "vdd.h"
#include <cfgmgr32.h>
#pragma comment(lib,"cfgmgr32.lib")
#pragma comment(lib,"advapi32.lib")
static DEVINST d;
static bool on() { ULONG s = 0, p = 0; return CM_Get_DevNode_Status(&s, &p, d, 0) == CR_SUCCESS && (s & DN_STARTED); }
static bool file(const std::wstring& p, const std::string& s) {       // true: it had other contents
    std::string o; HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, 1, 0, OPEN_EXISTING, 0, 0); if (f != INVALID_HANDLE_VALUE) { char b[4096]; DWORD n = 0; ReadFile(f, b, sizeof b, &n, 0); o.assign(b, n); CloseHandle(f); } if (o == s) return false;
    f = CreateFileW(p.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (f != INVALID_HANDLE_VALUE) { DWORD n; WriteFile(f, s.data(), (DWORD)s.size(), &n, 0); CloseHandle(f); } return true;
}
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR a, int) {
    while (*a == L' ' || *a == L'"') a++; int w = 0, h = 0; if (swscanf_s(a, L"%d %d", &w, &h) != 2 || w < 640 || w > 3840 || h < 360 || h > 2160 || w % 2 || h % 2) return 2;
    wchar_t id[400], me[MAX_PATH]; DWORD n = sizeof id; if (RegGetValueW(HKEY_LOCAL_MACHINE, VDD_KEY, VDD_VAL, RRF_RT_REG_SZ, 0, id, &n) || CM_Locate_DevNodeW(&d, id, CM_LOCATE_DEVNODE_NORMAL) != CR_SUCCESS) return 3;
    HANDLE next = CreateEventW(0, FALSE, FALSE, L"Local\\ValkyrScreenNext"), one = CreateMutexW(0, FALSE, L"Local\\ValkyrScreenHelper"); if (WaitForSingleObject(one, 0) == WAIT_TIMEOUT) { SetEvent(next); if (WaitForSingleObject(one, 15000) == WAIT_TIMEOUT) return 4; } ResetEvent(next);      // a newer one takes over from the one before
    GetModuleFileNameW(0, me, MAX_PATH); std::wstring p = me; p = p.substr(0, p.rfind(L'\\')) + L"\\screen\\vdd_settings.xml"; bool other = file(p, vddXml(w, h)); if (other || !on()) { if (on()) { CM_Disable_DevNode(d, CM_DISABLE_UI_NOT_OK); Sleep(300); } CONFIGRET r = CM_Enable_DevNode(d, 0); if (r != CR_SUCCESS) return 100 + (int)r; }
    { ULONG f = 0, z = sizeof f, t = 0; CM_Get_DevNode_Registry_PropertyW(d, CM_DRP_CONFIGFLAGS, &t, &f, &z, 0); f |= 1; CM_Set_DevNode_Registry_PropertyW(d, CM_DRP_CONFIGFLAGS, &f, sizeof f, 0); }      // "off at the next start of Windows": if the power goes now, no invisible screen stays behind
    HANDLE bye = 0; ULONGLONG end = GetTickCount64() + 15000;
    while (GetTickCount64() < end) {
        if (!bye) bye = OpenEventW(SYNCHRONIZE, 0, VDD_BYE); HANDLE x = OpenMutexW(SYNCHRONIZE, 0, VDD_ALIVE); if (x && WaitForSingleObject(x, 0) == WAIT_TIMEOUT) { HANDLE q[2] = { next, x }; if (WaitForMultipleObjects(2, q, FALSE, INFINITE) == WAIT_OBJECT_0) return 0; ReleaseMutex(x); end = GetTickCount64() + (bye && WaitForSingleObject(bye, 0) == WAIT_OBJECT_0 ? 1200 : 10000); }      // asleep here for as long as the phone looks. A lost Wi-Fi gets ten seconds to come back
        else if (x) ReleaseMutex(x); if (x) CloseHandle(x); if (WaitForSingleObject(next, 200) == WAIT_OBJECT_0) return 0;
    }
    CM_Disable_DevNode(d, CM_DISABLE_PERSIST | CM_DISABLE_UI_NOT_OK); return 0;
}
