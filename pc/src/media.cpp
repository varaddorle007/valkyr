// What is playing (Spotify, YouTube in a browser, VLC...), from Windows' own media controls.
#include "dh.h"
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>
#include <wincodec.h>
#include <wrl/client.h>
#pragma comment(lib,"windowsapp.lib")
#pragma comment(lib,"windowscodecs.lib")
using namespace winrt; using namespace winrt::Windows::Media::Control; using Microsoft::WRL::ComPtr;
typedef GlobalSystemMediaTransportControlsSession Ses; typedef GlobalSystemMediaTransportControlsSessionManager Man;
static Man man{ nullptr }; static Ses ses{ nullptr }; static event_token t0, t1, t2, t3; static SRWLOCK lk = SRWLOCK_INIT; static S lastKey, lastArt;
namespace { struct Lock { Lock() { AcquireSRWLockExclusive(&lk); } ~Lock() { ReleaseSRWLockExclusive(&lk); } }; }

static ComPtr<IWICImagingFactory> wic() { ComPtr<IWICImagingFactory> f; CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)); return f; }
static bool encode(IWICImagingFactory* f, IWICBitmapSource* src, REFGUID kind, REFWICPixelFormatGUID pf, Bytes& out) {
    ComPtr<IStream> st; if (FAILED(CreateStreamOnHGlobal(0, TRUE, &st))) return false; ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> fr; ComPtr<IPropertyBag2> pb; UINT w, h; src->GetSize(&w, &h); WICPixelFormatGUID p = pf; ComPtr<IWICBitmapSource> cv;
    if (FAILED(f->CreateEncoder(kind, 0, &e)) || FAILED(e->Initialize(st.Get(), WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&fr, &pb)) || FAILED(fr->Initialize(pb.Get())) || FAILED(fr->SetSize(w, h)) || FAILED(fr->SetPixelFormat(&p)) || FAILED(WICConvertBitmapSource(p, src, &cv)) || FAILED(fr->WriteSource(cv.Get(), 0)) || FAILED(fr->Commit()) || FAILED(e->Commit())) return false;
    HGLOBAL g; GetHGlobalFromStream(st.Get(), &g); STATSTG s; st->Stat(&s, STATFLAG_NONAME); BYTE* d = (BYTE*)GlobalLock(g); out.assign(d, d + s.cbSize.QuadPart); GlobalUnlock(g); return true;
}
bool shrinkImage(const Bytes& in, int side, Bytes& jpg, bool png) {
    auto f = wic(); if (!f) return false; ComPtr<IWICStream> s; ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> fr; ComPtr<IWICBitmapScaler> sc; UINT w, h;
    if (FAILED(f->CreateStream(&s)) || FAILED(s->InitializeFromMemory((BYTE*)in.data(), (DWORD)in.size())) || FAILED(f->CreateDecoderFromStream(s.Get(), 0, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrame(0, &fr))) return false; fr->GetSize(&w, &h); if (!w || !h) return false;
    double k = fmin(1.0, (double)side / (w > h ? w : h)); if (FAILED(f->CreateBitmapScaler(&sc)) || FAILED(sc->Initialize(fr.Get(), (UINT)fmax(1, w * k), (UINT)fmax(1, h * k), WICBitmapInterpolationModeFant))) return false; return png ? encode(f.Get(), sc.Get(), GUID_ContainerFormatPng, GUID_WICPixelFormat32bppBGRA, jpg) : encode(f.Get(), sc.Get(), GUID_ContainerFormatJpeg, GUID_WICPixelFormat24bppBGR, jpg);
}
bool pngFromBitmap(HBITMAP b, Bytes& out) { auto f = wic(); ComPtr<IWICBitmap> w; return f && SUCCEEDED(f->CreateBitmapFromHBITMAP(b, 0, WICBitmapUsePremultipliedAlpha, &w)) && encode(f.Get(), w.Get(), GUID_ContainerFormatPng, GUID_WICPixelFormat32bppBGRA, out); }

static void push() {
    Lock l; try {
#ifdef DH_TEST
        if (getenv("DH_DEMO")) { if (lastKey != "demo") { lastKey = "demo"; sendJson("{\"t\":\"med\",\"on\":1,\"ti\":\"Your song or video\",\"ar\":\"Artist\",\"al\":\"\",\"app\":\"\",\"play\":1,\"pos\":104,\"dur\":214,\"seek\":1}"); Bytes in, j; if (readFile(dataFile(L"art.jpg"), in) && shrinkImage(in, 360, j)) sendBlob("art", j); } return; }
#endif
        if (!ses) { if (lastKey != "none") { lastKey = "none"; lastArt.clear(); sendJson("{\"t\":\"med\",\"on\":0}"); } return; }
        auto p = ses.TryGetMediaPropertiesAsync().get(); auto pi = ses.GetPlaybackInfo(); auto tl = ses.GetTimelineProperties(); bool play = pi.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
        double dur = std::chrono::duration<double>(tl.EndTime() - tl.StartTime()).count(), pos = std::chrono::duration<double>(tl.Position()).count(); if (play && dur > 0) { double age = std::chrono::duration<double>(winrt::clock::now() - tl.LastUpdatedTime()).count(); if (age > 0 && age < 36000) pos += age; } if (pos > dur) pos = dur; auto c = pi.Controls();
        S ti = to_string(p.Title()), ar = to_string(p.Artist()), al = to_string(p.AlbumTitle()), ap = to_string(ses.SourceAppUserModelId());
#ifdef DH_TEST
        if (getenv("DH_DEMO")) ti = "Your song or video", ar = "Artist", al = "";
#endif
        S key = ti + "\n" + ar + "\n" + ap + fmt("\n%d\n%.0f\n%.0f", play, dur, pos);
        if (key != lastKey) { lastKey = key; sendJson("{\"t\":\"med\",\"on\":1,\"ti\":" + jstr(ti) + ",\"ar\":" + jstr(ar) + ",\"al\":" + jstr(al) + ",\"app\":" + jstr(ap) + fmt(",\"play\":%d,\"pos\":%.1f,\"dur\":%.1f,\"seek\":%d}", play, pos, dur, c.IsPlaybackPositionEnabled() ? 1 : 0)); }
        S art = ti + "\n" + ar + "\n" + al; if (art != lastArt) { auto th = p.Thumbnail();
#ifdef DH_TEST
            if (getenv("DH_DEMO")) th = nullptr;
#endif
            if (th) { auto s = th.OpenReadAsync().get(); uint32_t n = (uint32_t)s.Size(); if (n && n < 12000000) { winrt::Windows::Storage::Streams::Buffer bf(n); auto r = s.ReadAsync(bf, n, winrt::Windows::Storage::Streams::InputStreamOptions::None).get(); Bytes in(r.data(), r.data() + r.Length()), j; if (shrinkImage(in, 360, j)) { lastArt = art; sendBlob("art", j); } } } else { lastArt = art; sendBlob("art", {}); } }
    } catch (...) {}
}
static void hook() {
    { Lock l; try { if (ses) { ses.MediaPropertiesChanged(t1); ses.PlaybackInfoChanged(t2); ses.TimelinePropertiesChanged(t3); } } catch (...) {} ses = nullptr;
        try { ses = man.GetCurrentSession(); if (ses) { t1 = ses.MediaPropertiesChanged([](auto&&, auto&&) { push(); }); t2 = ses.PlaybackInfoChanged([](auto&&, auto&&) { push(); }); t3 = ses.TimelinePropertiesChanged([](auto&&, auto&&) { push(); }); } } catch (...) { ses = nullptr; } }
    push();
}
void media::start() { try { man = Man::RequestAsync().get(); t0 = man.CurrentSessionChanged([](auto&&, auto&&) { hook(); }); hook(); } catch (...) {} }
void media::stop() { try { if (man) man.CurrentSessionChanged(t0); Lock l; if (ses) { ses.MediaPropertiesChanged(t1); ses.PlaybackInfoChanged(t2); ses.TimelinePropertiesChanged(t3); } ses = nullptr; man = nullptr; } catch (...) {} }
void media::resend() { { Lock l; lastKey.clear(); lastArt.clear(); } push(); }
void media::cmd(const S& a, double v) {
    Ses s{ nullptr }; { Lock l; s = ses; } bool ok = false; try { if (s) { auto op = a == "next" ? s.TrySkipNextAsync() : a == "prev" ? s.TrySkipPreviousAsync() : a == "seek" ? s.TryChangePlaybackPositionAsync((int64_t)(v * 10000000)) : s.TryTogglePlayPauseAsync(); ok = op.wait_for(std::chrono::milliseconds(800)) == winrt::Windows::Foundation::AsyncStatus::Completed && op.GetResults(); } } catch (...) {}
    if (!ok && a != "seek") { BYTE k = a == "next" ? VK_MEDIA_NEXT_TRACK : a == "prev" ? VK_MEDIA_PREV_TRACK : VK_MEDIA_PLAY_PAUSE; INPUT i[2] = {}; i[0].type = i[1].type = INPUT_KEYBOARD; i[0].ki.wVk = i[1].ki.wVk = k; i[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, i, sizeof(INPUT)); }
}
