// A small bar that moves in the bottom right corner of the main screen, new with every refresh of the monitor. It takes no focus and no clicks. For tests/rates.js. Usage: bar.exe seconds
#include <windows.h>
#include <d3d11_1.h>
#include <dxgi1_3.h>
#include <stdio.h>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"user32.lib")
int main(int n, char** v) {
    double sec = n > 1 ? atof(v[1]) : 30; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); WNDCLASSW c = {}; c.lpfnWndProc = DefWindowProcW; c.hInstance = GetModuleHandleW(0); c.lpszClassName = L"RateBar"; RegisterClassW(&c);
    int W = GetSystemMetrics(SM_CXSCREEN), H = GetSystemMetrics(SM_CYSCREEN); HWND h = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"RateBar", L"", WS_POPUP, W - 220, H - 120, 200, 40, 0, 0, c.hInstance, 0); ShowWindow(h, SW_SHOWNOACTIVATE);
    ID3D11Device* d; ID3D11DeviceContext* x; if (FAILED(D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, 0, 0, 0, D3D11_SDK_VERSION, &d, 0, &x))) return 1; IDXGIFactory2* f; CreateDXGIFactory2(0, IID_PPV_ARGS(&f)); DXGI_SWAP_CHAIN_DESC1 s = {}; s.Width = 200; s.Height = 40; s.Format = DXGI_FORMAT_R8G8B8A8_UNORM; s.SampleDesc.Count = 1; s.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; s.BufferCount = 2; s.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD; IDXGISwapChain1* sc; if (FAILED(f->CreateSwapChainForHwnd(d, h, &s, 0, 0, &sc))) return 2;
    ID3D11DeviceContext1* x1; x->QueryInterface(IID_PPV_ARGS(&x1)); ULONGLONG t0 = GetTickCount64(); int k = 0; while (GetTickCount64() - t0 < sec * 1000) { MSG m; while (PeekMessageW(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageW(&m); ID3D11Texture2D* b; sc->GetBuffer(0, IID_PPV_ARGS(&b)); ID3D11RenderTargetView* r; d->CreateRenderTargetView(b, 0, &r); float g[4] = { .12f,.13f,.15f,1 }, o[4] = { .75f,.3f,.2f,1 }; x->ClearRenderTargetView(r, g); int p = (k * 2) % 180; D3D11_RECT q = { p, 8, p + 20, 32 }; x1->ClearView(r, o, &q, 1); r->Release(); b->Release(); sc->Present(1, 0); k++; }
    printf("%.0f new pictures a second on the monitor\n", k / sec); }
