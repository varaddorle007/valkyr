// Shows this PC's screen on the phone and lets the phone's fingers touch it. Runs as a program of its own and only while the phone looks,
// so afterwards nothing of it is left in memory. The graphics chip does the video work; when nothing moves on the screen, nothing is sent.
#include "dh.h"
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mferror.h>
#include <mftransform.h>
#include <codecapi.h>
#include <strmif.h>
#include <wrl/client.h>
#include <atomic>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"mfplat.lib")
#pragma comment(lib,"mfuuid.lib")
#pragma comment(lib,"wmcodecdspuuid.lib")
using Microsoft::WRL::ComPtr; static const int POOL = 8, AHEAD = 4;
static ComPtr<ID3D11Device> dev; static ComPtr<ID3D11DeviceContext> ctx; static ComPtr<IDXGIOutputDuplication> dup; static ComPtr<ID3D11VideoDevice> vdev; static ComPtr<ID3D11VideoContext1> vctx; static ComPtr<ID3D11VideoProcessorEnumerator> ven; static ComPtr<ID3D11VideoProcessor> vp;
static ComPtr<ID3D11Texture2D> last, pool[POOL], stage; static ComPtr<ID3D11VideoProcessorInputView> inV; static ComPtr<ID3D11VideoProcessorOutputView> outV[POOL]; static ComPtr<IMFTransform> mft; static ComPtr<ICodecAPI> api; static ComPtr<IMFActivate> act_; static ComPtr<IMFDXGIDeviceManager> mgr; static HANDLE evTh;
static bool hw; static int vw, vh, sw, sh, turn, maxW, maxH, fps, kbps, topKbps, slot; static RECT area; static SRWLOCK aL = SRWLOCK_INIT; static HANDLE evAck, semIn; static std::atomic<int> outN{ 0 }, got{ 0 }, shown{ 0 }, wantMon{ 0 }; static std::atomic<bool> key{ true };

#if defined(DH_TEST) || defined(DH_STAT)
static ULONGLONG sentAt[256]; static std::atomic<long long> stN{ 0 }, stB{ 0 }, stMs{ 0 }, stA{ 0 }; static double qms() { LARGE_INTEGER a, b; QueryPerformanceCounter(&a); QueryPerformanceFrequency(&b); return a.QuadPart * 1000.0 / b.QuadPart; }
#endif

// ---- the screens of this PC ----
struct Mon { ComPtr<IDXGIAdapter1> a; ComPtr<IDXGIOutput1> o; DXGI_OUTPUT_DESC d; LUID luid; };
static W niceName(const wchar_t* gdi) {
    UINT32 np = 0, nm = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm)) return L""; std::vector<DISPLAYCONFIG_PATH_INFO> p(np); std::vector<DISPLAYCONFIG_MODE_INFO> m(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, m.data(), 0)) return L"";
    for (UINT32 i = 0; i < np; i++) { DISPLAYCONFIG_SOURCE_DEVICE_NAME s = {}; s.header = { DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof s, p[i].sourceInfo.adapterId, p[i].sourceInfo.id }; if (DisplayConfigGetDeviceInfo(&s.header) || wcscmp(s.viewGdiDeviceName, gdi)) continue; DISPLAYCONFIG_TARGET_DEVICE_NAME t = {}; t.header = { DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof t, p[i].targetInfo.adapterId, p[i].targetInfo.id }; if (DisplayConfigGetDeviceInfo(&t.header)) return L""; if (t.outputTechnology == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL || t.outputTechnology == DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED) return L"Laptop screen"; return t.monitorFriendlyDeviceName; } return L"";
}
static std::vector<Mon> monitors() { std::vector<Mon> v; ComPtr<IDXGIFactory1> f; if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&f)))) return v; ComPtr<IDXGIAdapter1> a; for (UINT i = 0; f->EnumAdapters1(i, a.ReleaseAndGetAddressOf()) == S_OK; i++) { DXGI_ADAPTER_DESC1 ad; a->GetDesc1(&ad); ComPtr<IDXGIOutput> o; for (UINT k = 0; a->EnumOutputs(k, o.ReleaseAndGetAddressOf()) == S_OK; k++) { Mon m; m.a = a; m.luid = ad.AdapterLuid; if (FAILED(o.As(&m.o)) || FAILED(o->GetDesc(&m.d)) || !m.d.AttachedToDesktop) continue; bool first = m.d.DesktopCoordinates.left == 0 && m.d.DesktopCoordinates.top == 0; v.insert(first ? v.begin() : v.end(), m); } } return v; }      // the main screen comes first

// ---- video encoder ----
static void emit(IMFSample* s, IMFTransform* t) {
    ComPtr<IMFMediaBuffer> b; if (FAILED(s->ConvertToContiguousBuffer(&b))) return; BYTE* p; DWORD n; if (FAILED(b->Lock(&p, 0, &n))) return; UINT32 k = 0; s->GetUINT32(MFSampleExtension_CleanPoint, &k); Bytes o(6); o[0] = 'V'; o[1] = (BYTE)(k ? 1 : 0); int id = outN + 1; for (int i = 0; i < 4; i++) o[2 + i] = (BYTE)(id >> (24 - 8 * i));
    if (k) { int z = n > 4 && !p[2] ? 4 : 3; bool sps = false; for (DWORD i = 0; i + 4 < n && i < 256; i++) if (!p[i] && !p[i + 1] && p[i + 2] == 1 && (p[i + 3] & 31) == 7) sps = true; (void)z; ComPtr<IMFMediaType> mt; UINT32 c = 0; if (!sps && SUCCEEDED(t->GetOutputCurrentType(0, &mt)) && SUCCEEDED(mt->GetBlobSize(MF_MT_MPEG_SEQUENCE_HEADER, &c)) && c) { Bytes h(c); mt->GetBlob(MF_MT_MPEG_SEQUENCE_HEADER, h.data(), c, 0); o.insert(o.end(), h.begin(), h.end()); } }   // the phone needs the picture's description with every full picture
    o.insert(o.end(), p, p + n); b->Unlock(); outN = id; frame(o);
#if defined(DH_TEST) || defined(DH_STAT)
    stN++; stB += o.size();
#endif

}
static bool pull(IMFTransform* t) {
    MFT_OUTPUT_STREAM_INFO si = {}; t->GetOutputStreamInfo(0, &si); MFT_OUTPUT_DATA_BUFFER d = {}; ComPtr<IMFSample> own; if (!(si.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES))) { ComPtr<IMFMediaBuffer> b; MFCreateSample(&own); MFCreateMemoryBuffer(si.cbSize ? si.cbSize : 4 << 20, &b); own->AddBuffer(b.Get()); d.pSample = own.Get(); }
    DWORD st = 0; HRESULT h = t->ProcessOutput(0, 1, &d, &st); if (h == MF_E_TRANSFORM_STREAM_CHANGE) { ComPtr<IMFMediaType> mt; if (SUCCEEDED(t->GetOutputAvailableType(0, 0, &mt))) t->SetOutputType(0, mt.Get(), 0); } if (SUCCEEDED(h) && d.pSample) emit(d.pSample, t); if (d.pEvents) d.pEvents->Release(); if (d.pSample && d.pSample != own.Get()) d.pSample->Release(); return SUCCEEDED(h);
}
static DWORD WINAPI events(void* a) { ComPtr<IMFTransform> t; t.Attach((IMFTransform*)a); CoInitializeEx(0, COINIT_MULTITHREADED); ComPtr<IMFMediaEventGenerator> g; if (FAILED(t.As(&g))) return 0; for (;;) { ComPtr<IMFMediaEvent> e; if (FAILED(g->GetEvent(0, &e))) return 0; MediaEventType y; e->GetType(&y); if (y == METransformNeedInput) ReleaseSemaphore(semIn, 1, 0); else if (y == METransformHaveOutput) pull(t.Get()); else if (y == MEError) return 0; } }
static void put(const GUID& g, UINT v) { VARIANT x; VariantInit(&x); x.vt = VT_UI4; x.ulVal = v; if (api) api->SetValue(&g, &x); }
static void tune() { put(CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_CBR); put(CODECAPI_AVEncCommonMeanBitRate, kbps * 1000); put(CODECAPI_AVEncMPVGOPSize, 3600); put(CODECAPI_AVEncMPVDefaultBPictureCount, 0); VARIANT x; VariantInit(&x); x.vt = VT_BOOL; x.boolVal = VARIANT_TRUE; if (api) api->SetValue(&CODECAPI_AVLowLatencyMode, &x); }
static bool ready(IMFTransform* t) {
    ComPtr<IMFMediaType> o, i; MFCreateMediaType(&o); MFCreateMediaType(&i); for (auto m : { o.Get(), i.Get() }) { m->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); MFSetAttributeSize(m, MF_MT_FRAME_SIZE, vw, vh); MFSetAttributeRatio(m, MF_MT_FRAME_RATE, fps, 1); MFSetAttributeRatio(m, MF_MT_PIXEL_ASPECT_RATIO, 1, 1); m->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive); m->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, MFNominalRange_16_235); m->SetUINT32(MF_MT_YUV_MATRIX, MFVideoTransferMatrix_BT709); m->SetUINT32(MF_MT_VIDEO_PRIMARIES, MFVideoPrimaries_BT709); m->SetUINT32(MF_MT_TRANSFER_FUNCTION, MFVideoTransFunc_709); }
    o->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_H264); o->SetUINT32(MF_MT_AVG_BITRATE, kbps * 1000); o->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_High); i->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12); i->SetUINT32(MF_MT_ALL_SAMPLES_INDEPENDENT, TRUE);
    tune(); HRESULT h = t->SetOutputType(0, o.Get(), 0); if (FAILED(h)) { o->SetUINT32(MF_MT_MPEG2_PROFILE, eAVEncH264VProfile_Main); h = t->SetOutputType(0, o.Get(), 0); } if (FAILED(h) || FAILED(t->SetInputType(0, i.Get(), 0))) return false; tune(); t->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0); t->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0); return SUCCEEDED(t->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0));
}
static bool encoder(LUID luid, bool soft) {
    MFT_REGISTER_TYPE_INFO in = { MFMediaType_Video, MFVideoFormat_NV12 }, out = { MFMediaType_Video, MFVideoFormat_H264 }; ComPtr<IMFAttributes> at; MFCreateAttributes(&at, 1); at->SetBlob(MFT_ENUM_ADAPTER_LUID, (UINT8*)&luid, sizeof luid); IMFActivate** l = 0; UINT32 n = 0; hw = false; UINT tok; if (FAILED(MFCreateDXGIDeviceManager(&tok, mgr.ReleaseAndGetAddressOf())) || FAILED(mgr->ResetDevice(dev.Get(), tok))) return false;
#ifdef DH_TEST
    if (!soft && GetEnvironmentVariableW(L"DH_SOFT", 0, 0)) return false;
#endif
    if (!soft) MFTEnum2(MFT_CATEGORY_VIDEO_ENCODER, MFT_ENUM_FLAG_HARDWARE | MFT_ENUM_FLAG_SORTANDFILTER, &in, &out, at.Get(), &l, &n);
    for (UINT32 i = 0; i < n; i++) { if (!hw) { ComPtr<IMFTransform> t; ComPtr<IMFAttributes> a; if (SUCCEEDED(l[i]->ActivateObject(IID_PPV_ARGS(&t))) && SUCCEEDED(t->GetAttributes(&a))) { a->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, TRUE); a->SetUINT32(MF_LOW_LATENCY, TRUE); while (WaitForSingleObject(semIn, 0) == WAIT_OBJECT_0); api.Reset(); t.As(&api); if (SUCCEEDED(t->ProcessMessage(MFT_MESSAGE_SET_D3D_MANAGER, (ULONG_PTR)mgr.Get())) && ready(t.Get())) { hw = true; mft = t; act_ = l[i]; } else l[i]->ShutdownObject(); } } l[i]->Release(); } CoTaskMemFree(l);
    if (!soft && !hw) return false; if (hw) { mft->AddRef(); evTh = CreateThread(0, 262144, events, mft.Get(), STACK_SIZE_PARAM_IS_A_RESERVATION, 0); return true; }
    ComPtr<IMFTransform> t; if (FAILED(CoCreateInstance(CLSID_MSH264EncoderMFT, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&t)))) return false; api.Reset(); t.As(&api); if (!ready(t.Get())) return false; mft = t;       // no video chip: Windows' own encoder, with a smaller picture so the processor has little to do
    D3D11_TEXTURE2D_DESC d = { (UINT)vw, (UINT)vh, 1, 1, DXGI_FORMAT_NV12, { 1, 0 }, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0 }; return SUCCEEDED(dev->CreateTexture2D(&d, 0, stage.ReleaseAndGetAddressOf()));
}
static void shut() {
    dup.Reset(); if (mft) { mft->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0); mft->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0); } if (act_) act_->ShutdownObject(); ComPtr<IMFShutdown> s; if (mft && SUCCEEDED(mft.As(&s))) s->Shutdown(); if (evTh) { WaitForSingleObject(evTh, 1500); CloseHandle(evTh); evTh = 0; }
    api.Reset(); mft.Reset(); act_.Reset(); mgr.Reset(); inV.Reset(); for (int i = 0; i < POOL; i++) { outV[i].Reset(); pool[i].Reset(); } stage.Reset(); last.Reset(); vp.Reset(); ven.Reset(); vctx.Reset(); vdev.Reset(); ctx.Reset(); dev.Reset();
}
/** Starts looking at one screen. The error says what the phone should tell its owner. */
static std::atomic<int> ext{ 0 };                          // 1: the phone is a monitor of its own, and looks at that one. 2: it is one, but looks at another
static bool need;                                          // the monitor could be faster, but the helper that switches it on is an old one
static bool start(int& mon, S& err) {
    auto v = monitors(); if (v.empty()) { err = "No screen is switched on at the PC"; return false; } int own = -1; if (ext) { W n = second::name(0); for (size_t i = 0; i < v.size(); i++) if (!n.empty() && n == v[i].d.DeviceName) own = (int)i; if (ext == 1) { if (own < 0) { err = "Waiting for the second screen"; return false; } mon = own; } } if (mon < 0 || mon >= (int)v.size()) mon = 0; if (ext) ext = mon == own ? 1 : 2; Mon& m = v[mon]; AcquireSRWLockExclusive(&aL); area = m.d.DesktopCoordinates; ReleaseSRWLockExclusive(&aL); sw = area.right - area.left; sh = area.bottom - area.top;
    if (FAILED(D3D11CreateDevice(m.a.Get(), D3D_DRIVER_TYPE_UNKNOWN, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT, 0, 0, D3D11_SDK_VERSION, &dev, 0, &ctx))) { err = "The PC's graphics driver has no video support"; return false; } ComPtr<ID3D11Multithread> mt; if (SUCCEEDED(ctx.As(&mt))) mt->SetMultithreadProtected(TRUE);
    HRESULT h = m.o->DuplicateOutput(dev.Get(), &dup); if (FAILED(h)) { err = h == E_ACCESSDENIED ? "The PC shows a protected page (lock screen or administrator question). It goes on by itself." : h == DXGI_ERROR_NOT_CURRENTLY_AVAILABLE ? "Too many programs are recording this screen" : "Windows does not let this screen be shown"; return false; }
    DXGI_OUTDUPL_DESC dd; dup->GetDesc(&dd); int tw = dd.ModeDesc.Width, th = dd.ModeDesc.Height; turn = dd.Rotation == DXGI_MODE_ROTATION_ROTATE90 ? 1 : dd.Rotation == DXGI_MODE_ROTATION_ROTATE180 ? 2 : dd.Rotation == DXGI_MODE_ROTATION_ROTATE270 ? 3 : 0;
    for (int go = 0; go < 2; go++) {                       // second try: without a video chip
        double k = fmin(1.0, fmin((double)maxW / sw, (double)maxH / sh)); if (go) { k = fmin(k, 1280.0 / sw); fps = 20; } vw = (int)(sw * k + .5) & ~1; vh = (int)(sh * k + .5) & ~1; topKbps = kbps = (int)fmin(24000, fmax(4000, vw * (double)vh * fps * .00011));
        if (encoder(m.luid, go == 1)) break; if (go) { err = "This PC cannot make a video of its screen"; return false; } mft.Reset(); }
    D3D11_TEXTURE2D_DESC d = { (UINT)tw, (UINT)th, 1, 1, dd.ModeDesc.Format == DXGI_FORMAT_UNKNOWN ? DXGI_FORMAT_B8G8R8A8_UNORM : dd.ModeDesc.Format, { 1, 0 }, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE }; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; dev->CreateTexture2D(&d, 0, &last); if (FAILED(dev.As(&vdev)) || FAILED(ctx.As(&vctx)) || !last) { err = "The PC's graphics driver has no video support"; return false; }
    D3D11_VIDEO_PROCESSOR_CONTENT_DESC c = { D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE, { (UINT)fps, 1 }, (UINT)tw, (UINT)th, { (UINT)fps, 1 }, (UINT)vw, (UINT)vh, D3D11_VIDEO_USAGE_OPTIMAL_SPEED }; if (FAILED(vdev->CreateVideoProcessorEnumerator(&c, &ven)) || FAILED(vdev->CreateVideoProcessor(ven.Get(), 0, &vp))) { err = "The PC's graphics driver has no video support"; return false; }
    D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC iv = {}; iv.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D; vdev->CreateVideoProcessorInputView(last.Get(), ven.Get(), &iv, &inV); d.Width = vw; d.Height = vh; d.Format = DXGI_FORMAT_NV12; d.BindFlags = D3D11_BIND_RENDER_TARGET; for (int i = 0; i < POOL; i++) { dev->CreateTexture2D(&d, 0, &pool[i]); D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC ov = {}; ov.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D; if (!pool[i] || FAILED(vdev->CreateVideoProcessorOutputView(pool[i].Get(), ven.Get(), &ov, &outV[i]))) { err = "The PC's graphics driver has no video support"; return false; } }
    RECT s = { 0, 0, tw, th }, o = { 0, 0, vw, vh }; vctx->VideoProcessorSetStreamFrameFormat(vp.Get(), 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE); vctx->VideoProcessorSetStreamAutoProcessingMode(vp.Get(), 0, FALSE); vctx->VideoProcessorSetStreamSourceRect(vp.Get(), 0, TRUE, &s); vctx->VideoProcessorSetStreamDestRect(vp.Get(), 0, TRUE, &o); vctx->VideoProcessorSetOutputTargetRect(vp.Get(), TRUE, &o); if (turn) vctx->VideoProcessorSetStreamRotation(vp.Get(), 0, TRUE, turn == 1 ? D3D11_VIDEO_PROCESSOR_ROTATION_90 : turn == 2 ? D3D11_VIDEO_PROCESSOR_ROTATION_180 : D3D11_VIDEO_PROCESSOR_ROTATION_270);
    vctx->VideoProcessorSetStreamColorSpace1(vp.Get(), 0, DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709); vctx->VideoProcessorSetOutputColorSpace1(vp.Get(), DXGI_COLOR_SPACE_YCBCR_STUDIO_G22_LEFT_P709);
    S j = fmt("{\"t\":\"vid\",\"w\":%d,\"h\":%d,\"m\":%d,\"fps\":%d,\"hw\":%d,\"ext\":%d,\"need\":%d,\"l\":[", vw, vh, mon, fps, hw ? 1 : 0, ext ? 1 : 0, need ? 1 : 0); for (size_t i = 0; i < v.size(); i++) { W n = (int)i == own ? W(L"This phone") : niceName(v[i].d.DeviceName); if (n.empty()) n = L"Screen " + std::to_wstring(i + 1); RECT q = v[i].d.DesktopCoordinates; j += (i ? ",{\"n\":" : "{\"n\":") + jstr(n) + fmt(",\"w\":%ld,\"h\":%ld}", q.right - q.left, q.bottom - q.top); } sendJson(j + "]}"); key = true; return inV != nullptr;
}
static bool send1(LONGLONG t) {
    int i = slot = (slot + 1) % POOL; D3D11_VIDEO_PROCESSOR_STREAM s = {}; s.Enable = TRUE; s.pInputSurface = inV.Get(); if (FAILED(vctx->VideoProcessorBlt(vp.Get(), outV[i].Get(), 0, 1, &s))) return false; ComPtr<IMFMediaBuffer> b; ComPtr<IMFSample> m; MFCreateSample(&m);
    if (hw) { if (FAILED(MFCreateDXGISurfaceBuffer(__uuidof(ID3D11Texture2D), pool[i].Get(), 0, FALSE, &b))) return false; ComPtr<IMF2DBuffer> q; DWORD n = 0; if (SUCCEEDED(b.As(&q)) && SUCCEEDED(q->GetContiguousLength(&n))) b->SetCurrentLength(n); }
    else { ctx->CopyResource(stage.Get(), pool[i].Get()); D3D11_MAPPED_SUBRESOURCE r; if (FAILED(ctx->Map(stage.Get(), 0, D3D11_MAP_READ, 0, &r))) return false; DWORD n = vw * vh * 3 / 2; BYTE* p; MFCreateMemoryBuffer(n, &b); b->Lock(&p, 0, 0); for (int y = 0; y < vh * 3 / 2; y++) memcpy(p + (size_t)y * vw, (BYTE*)r.pData + (size_t)y * r.RowPitch, vw); b->Unlock(); b->SetCurrentLength(n); ctx->Unmap(stage.Get(), 0); }
    m->AddBuffer(b.Get()); m->SetSampleTime(t); m->SetSampleDuration(10000000 / fps); if (key.exchange(false)) put(CODECAPI_AVEncVideoForceKeyFrame, 1);
#if defined(DH_TEST) || defined(DH_STAT)
    sentAt[(outN + 1) & 255] = (ULONGLONG)qms();
#endif
    HRESULT h = mft->ProcessInput(0, m.Get(), 0); if (!hw) while (pull(mft.Get())); return SUCCEEDED(h);
}
// ---- the mouse pointer travels on its own, so moving it costs no video ----
static void pointer(const DXGI_OUTDUPL_FRAME_INFO& f) {
    if (f.PointerShapeBufferSize) { Bytes b(f.PointerShapeBufferSize); UINT n; DXGI_OUTDUPL_POINTER_SHAPE_INFO i; if (SUCCEEDED(dup->GetFramePointerShape((UINT)b.size(), b.data(), &n, &i))) { int w = i.Width, h = i.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME ? i.Height / 2 : i.Height; if (w > 0 && h > 0 && w <= 256 && h <= 256) { std::vector<DWORD> o(w * h); for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { DWORD c;
                if (i.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MONOCHROME) { int a = b[y * i.Pitch + x / 8] >> (7 - x % 8) & 1, q = b[(y + h) * i.Pitch + x / 8] >> (7 - x % 8) & 1; c = a ? q ? 0xFF000000 : 0 : q ? 0xFFFFFFFF : 0xFF000000; } else { c = *(DWORD*)&b[y * i.Pitch + x * 4]; if (i.Type == DXGI_OUTDUPL_POINTER_SHAPE_TYPE_MASKED_COLOR) c = c >> 24 ? (c & 0xFFFFFF ? 0xFF000000 : 0) : c | 0xFF000000; } o[y * w + x] = c; }
            if (i.Type != DXGI_OUTDUPL_POINTER_SHAPE_TYPE_COLOR) { auto q = o; for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (!q[y * w + x]) for (int k = 0; k < 4; k++) { int X = x + (k == 0) - (k == 1), Y = y + (k == 2) - (k == 3); if (X >= 0 && Y >= 0 && X < w && Y < h && q[Y * w + X] == 0xFF000000) o[y * w + x] = 0xFFFFFFFF; } }      // a black text pointer gets a white edge, so it is seen on black too
            Bytes m(5 + o.size() * 4); m[0] = 'C'; m[1] = (BYTE)(w >> 8); m[2] = (BYTE)w; m[3] = (BYTE)(h >> 8); m[4] = (BYTE)h; for (size_t k = 0; k < o.size(); k++) for (int z = 0; z < 4; z++) m[5 + k * 4 + z] = (BYTE)(o[k] >> (24 - 8 * z)); frame(m); } } }
    if (f.LastMouseUpdateTime.QuadPart) { int x = f.PointerPosition.Position.x, y = f.PointerPosition.Position.y; Bytes m = { 'P', (BYTE)(f.PointerPosition.Visible ? 1 : 0), (BYTE)(x >> 8), (BYTE)x, (BYTE)(y >> 8), (BYTE)y, (BYTE)(sw >> 8), (BYTE)sw, (BYTE)(sh >> 8), (BYTE)sh }; static Bytes was; if (m != was) { was = m; frame(m); } }
}
// ---- fingers: Windows gets real touches, so scrolling, zooming and "hold for right click" work as on a tablet ----
struct Ct { int id = -1, x = 0, y = 0, st = 0; }; static Ct ct[10]; static SRWLOCK tL = SRWLOCK_INIT; static HSYNTHETICPOINTERDEVICE syn; static HANDLE evTouch; static ULONGLONG pushed;
static void push() {                                       // lock held. st: 1 just down, 2 held, 3 up
    POINTER_TYPE_INFO p[10] = {}; int n = 0; for (int i = 0; i < 10; i++) if (ct[i].st) { auto& t = p[n++]; t.type = PT_TOUCH; auto& q = t.touchInfo; q.pointerInfo.pointerType = PT_TOUCH; q.pointerInfo.pointerId = i; q.pointerInfo.ptPixelLocation = { ct[i].x, ct[i].y }; q.pointerInfo.pointerFlags = ct[i].st == 1 ? POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT : ct[i].st == 2 ? POINTER_FLAG_UPDATE | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT : POINTER_FLAG_UP; q.touchMask = TOUCH_MASK_CONTACTAREA | TOUCH_MASK_PRESSURE; q.rcContact = { ct[i].x - 3, ct[i].y - 3, ct[i].x + 3, ct[i].y + 3 }; q.pressure = 32000; }
    if (!n) return; if (!syn) syn = CreateSyntheticPointerDevice(PT_TOUCH, 10, POINTER_FEEDBACK_DEFAULT); pushed = GetTickCount64(); bool ok = syn && InjectSyntheticPointerInput(syn, p, n); for (auto& c : ct) if (c.st == 1) c.st = 2; else if (c.st == 3) c.st = 0; if (!ok) { for (auto& c : ct) c.st = 0; if (syn) { DestroySyntheticPointerDevice(syn); syn = 0; } }
}
static DWORD WINAPI holder(void*) { while (!linkDown) { WaitForSingleObject(evTouch, INFINITE); for (bool any = true; any && !linkDown;) { Sleep(40); AcquireSRWLockExclusive(&tL); any = false; for (auto& c : ct) if (c.st) any = true; if (any && GetTickCount64() - pushed > 45) push(); ReleaseSRWLockExclusive(&tL); } } return 0; }       // Windows lets go of a finger it hears nothing about, so a resting one is repeated
static void touch(const J& m) {
    AcquireSRWLockShared(&aL); RECT r = area; ReleaseSRWLockShared(&aL); AcquireSRWLockExclusive(&tL); for (auto& q : m["p"].a) { if (q.a.size() < 4) continue; int id = q.a[0].i(), ph = q.a[1].i(), x = r.left + (int)((long long)q.a[2].i() * (r.right - r.left - 1) / 65535), y = r.top + (int)((long long)q.a[3].i() * (r.bottom - r.top - 1) / 65535); x = x < r.left ? r.left : x >= r.right ? r.right - 1 : x; y = y < r.top ? r.top : y >= r.bottom ? r.bottom - 1 : y; Ct* c = 0; for (auto& z : ct) if (z.st && z.id == id) c = &z;
        if (ext == 1 && ph != 1) mover::finger(x, y, ph == 0); if (ph == 0 && !c) { for (auto& z : ct) if (!z.st) { z = Ct{ id, x, y, 1 }; break; } } else if (c && ph == 1) { c->x = x; c->y = y; } else if (c && ph >= 2) c->st = 3; } push(); ReleaseSRWLockExclusive(&tL); SetEvent(evTouch);
}
static std::atomic<bool> bye{ false };
static DWORD WINAPI reader(void*) {
    Bytes b; while (!linkDown && recvFrame(b)) { J m; if (b.size() < 2 || b[0] != 'J' || !J::parse(S((char*)b.data() + 1, b.size() - 1), m)) continue; const S& t = m["t"].s; if (t == "a") { int was = shown; got = m["r"].i(); shown = m["s"].i(); SetEvent(evAck);
#if defined(DH_TEST) || defined(DH_STAT)
            if (shown != was) { stMs += (long long)(qms() - sentAt[shown & 255]); stA++; }
#endif
        }
#ifdef DH_TEST
        else if (t == "tc" && dry("touch")) {}
#endif
        else if (t == "tc") touch(m); else if (t == "open") mover::open(m["a"]); else if (t == "key") key = true; else if (t == "ping") sendJson("{\"t\":\"pong\"}"); else if (t == "mon") { if (ext) ext = 2; wantMon = m["i"].i(); } else if (t == "bye") { bye = true; break; } } linkDown = true; SetEvent(evAck); SetEvent(evTouch);
    AcquireSRWLockExclusive(&tL); bool any = false; for (auto& c : ct) if (c.st) { c.st = 3; any = true; } if (any) push(); ReleaseSRWLockExclusive(&tL); return 0;
}
static void tray(int on) { HWND w = FindWindowW(L"ValkyrTray" TAG, 0); if (w) PostMessageW(w, WM_APP + 2, on, 0); }
// args: ip port phoneId width height fps screen (1: be a monitor of your own, in this size)
int screen(const W& args) {
    wchar_t ip[64] = L"", id[40] = L""; int port = 0, mon = 0, own = 0; if (swscanf_s(args.c_str(), L"%63s %d %39s %d %d %d %d %d", ip, 64, &port, id, 40, &maxW, &maxH, &fps, &mon, &own) < 7) return 2; maxW = maxW < 640 ? 640 : maxW > 3840 ? 3840 : maxW; maxH = maxH < 360 ? 360 : maxH > 2160 ? 2160 : maxH; fps = fps < 10 ? 10 : fps > 120 ? 120 : fps; int fps0 = fps;
    CoInitializeEx(0, COINIT_MULTITHREADED); if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE))) return 3; Store st; st.load(); if (int r = linkTo(ip, port, utf8(id), 2, st)) return r; evAck = CreateEventW(0, 0, 0, 0); evTouch = CreateEventW(0, 0, 0, 0); semIn = CreateSemaphoreW(0, 0, 1000, 0); wantMon = mon; HANDLE rd = CreateThread(0, 262144, reader, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0); CreateThread(0, 131072, holder, 0, STACK_SIZE_PARAM_IS_A_RESERVATION, 0);
    if (own) { S e; maxW &= ~7; maxH &= ~7; sendJson("{\"t\":\"st\",\"s\":\"Switching on the second screen\\u2026\"}"); if (second::on(maxW, maxH, fps, [] { return linkDown.load(); }, e)) { ext = 1; int hz = second::hz(); need = hz < fps - 1 && second::old(); if (fps > hz) fps0 = fps = hz; wantMon = mon = 0; mover::start([](RECT& r) { AcquireSRWLockShared(&aL); r = area; ReleaseSRWLockShared(&aL); return ext == 1 && r.right > r.left; }); } else { sendJson("{\"t\":\"st\",\"s\":" + jstr(e) + "}"); while (!linkDown) WaitForSingleObject(evAck, 1000); } }
    tray(own ? 2 : 1); SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED); HANDLE tm = CreateWaitableTimerExW(0, 0, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS); LARGE_INTEGER f, q; QueryPerformanceFrequency(&f); auto now = [&] { QueryPerformanceCounter(&q); return (LONGLONG)((double)q.QuadPart * 1e7 / f.QuadPart); };      // in 100 ns
    bool ok = false, have = false, dirty = false; int rep = 0, stuck = 0, busy = 0, turns = 0; LONGLONG due = 0, mark = now(); S said;
    while (!linkDown) {
#if defined(DH_TEST) || defined(DH_STAT)
        { static ULONGLONG l; ULONGLONG n = GetTickCount64(); if (n - l > 1000) { l = n; S x = fmt("sent %lld/s  %lld kbit  to the eye and back %lld ms  limit %d kbit  %dx%d hw=%d\n", stN.exchange(0), stB.exchange(0) / 125, stA ? stMs.exchange(0) / stA.exchange(0) : 0LL, kbps, vw, vh, hw); HANDLE f = CreateFileW(dataFile(L"screen-log.txt").c_str(), FILE_APPEND_DATA, 3, 0, OPEN_ALWAYS, 0, 0); DWORD d; WriteFile(f, x.data(), (DWORD)x.size(), &d, 0); CloseHandle(f); } }
#endif
        if (ok && wantMon != mon) { ok = false; shut(); }
        if (!ok) { S err; mon = wantMon; fps = fps0; have = dirty = false; got = outN.load(); shown = outN.load(); if (start(mon, err)) { ok = true; wantMon = mon; said.clear(); rep = stuck = 0; } else { shut(); if (err != said) { said = err; sendJson("{\"t\":\"st\",\"s\":" + jstr(err) + "}"); } WaitForSingleObject(evAck, 600); continue; } }
        LONGLONG t = now(); if (due > t + 5000) { LARGE_INTEGER d; d.QuadPart = t - due; if (tm && SetWaitableTimer(tm, &d, 0, 0, 0, 0)) WaitForSingleObject(tm, 100); else Sleep((DWORD)((due - t) / 10000)); }
        turns++; if (now() - mark > 10000000) { int k = busy * 100 / turns, n = k > 25 ? kbps * 3 / 4 : k < 3 ? kbps * 11 / 10 : kbps; n = n < 1500 ? 1500 : n > topKbps ? topKbps : n; if (n != kbps) { kbps = n; put(CODECAPI_AVEncCommonMeanBitRate, kbps * 1000); } busy = turns = 0; mark = now(); }      // slow Wi-Fi: a smaller stream instead of a late one
        if (outN - got >= AHEAD) { busy++; WaitForSingleObject(evAck, 100); continue; }
        bool behind = have && shown < outN && rep < 12, again = false; DXGI_OUTDUPL_FRAME_INFO fi; ComPtr<IDXGIResource> r; HRESULT h = dup->AcquireNextFrame(dirty || (key && have) ? 0 : behind ? 1000 / fps + 1 : 100, &fi, &r);
        if (h == S_OK) { pointer(fi); if (fi.LastPresentTime.QuadPart || !have) { ComPtr<ID3D11Texture2D> x; if (SUCCEEDED(r.As(&x))) { ctx->CopyResource(last.Get(), x.Get()); have = dirty = true; rep = 0; } } dup->ReleaseFrame(); } else if (h == DXGI_ERROR_WAIT_TIMEOUT) again = behind; else { ok = false; shut(); continue; }
        if (!have || !(dirty || key || again)) continue; if (hw && WaitForSingleObject(semIn, 200) != WAIT_OBJECT_0) { if (++stuck > 10) { ok = false; shut(); } continue; } stuck = 0; if (!dirty) rep++; t = now(); if (!send1(t)) { ok = false; shut(); WaitForSingleObject(evAck, 200); continue; } dirty = false; { LONGLONG step = 10000000 / fps; due = due + step > t + step / 2 ? due + step : t + step; }      // a fixed beat: small delays do not add up
    }
    SetThreadExecutionState(ES_CONTINUOUS); tray(0); shut(); if (own) second::off(bye); linkEnd(); WaitForSingleObject(rd, 1000); MFShutdown(); return 0;
}
