// Draws frames nobody sees, at a known rate, to check the FPS reading. No window. Usage: present.exe fps seconds pidfile
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_3.h>
#include <stdio.h>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
int main(int n, char** v) { double fps = atof(v[1]), sec = atof(v[2]); FILE* f; fopen_s(&f, v[3], "w"); fprintf(f, "%lu", GetCurrentProcessId()); fclose(f); ID3D11Device* d; ID3D11DeviceContext* c; if (FAILED(D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT, 0, 0, D3D11_SDK_VERSION, &d, 0, &c))) return 1; IDXGIFactory2* fa; CreateDXGIFactory2(0, IID_PPV_ARGS(&fa)); DXGI_SWAP_CHAIN_DESC1 s = {}; s.Width = s.Height = 64; s.Format = DXGI_FORMAT_B8G8R8A8_UNORM; s.SampleDesc.Count = 1; s.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; s.BufferCount = 2; s.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; s.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED; IDXGISwapChain1* sc; if (FAILED(fa->CreateSwapChainForComposition(d, &s, 0, &sc))) return 2;
    LARGE_INTEGER q, t0, t; QueryPerformanceFrequency(&q); QueryPerformanceCounter(&t0); timeBeginPeriod(1); int k = 0; for (;;) { double due = k / fps; for (;;) { QueryPerformanceCounter(&t); double e = (t.QuadPart - t0.QuadPart) / (double)q.QuadPart; if (e >= due) break; Sleep(due - e > .003 ? 1 : 0); } if (due > sec) break; ID3D11Texture2D* b; sc->GetBuffer(0, IID_PPV_ARGS(&b)); ID3D11RenderTargetView* r; d->CreateRenderTargetView(b, 0, &r); float col[4] = { 0,0,0,1 }; c->ClearRenderTargetView(r, col); r->Release(); b->Release(); sc->Present(0, 0); k++; } remove(v[3]); printf("%d frames in %.0f s\n", k, sec); }
