// Pretends to be a Bluetooth strip on this PC and writes down what it is told.  fakestrip.exe [seconds] [characteristic, like fff3]
// Build: cl /std:c++17 /EHsc /MT fakestrip.cpp /link windowsapp.lib
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Devices.Bluetooth.h>
#include <winrt/Windows.Devices.Bluetooth.GenericAttributeProfile.h>
#include <winrt/Windows.Storage.Streams.h>
#include <windows.h>
#include <cstdio>
#include <cstdlib>
using namespace winrt; using namespace Windows::Devices::Bluetooth; using namespace GenericAttributeProfile; using namespace Windows::Storage::Streams;
static guid id(unsigned v) { return guid{ v, 0, 0x1000, { 0x80, 0, 0, 0x80, 0x5f, 0x9b, 0x34, 0xfb } }; }
int main(int n, char** a) {
    init_apartment(); int sec = n > 1 ? atoi(a[1]) : 60; unsigned ch = n > 2 ? strtoul(a[2], 0, 16) : 0xfff3; ULONGLONG t0 = GetTickCount64(); setvbuf(stdout, 0, _IONBF, 0);
    auto r = GattServiceProvider::CreateAsync(id(ch & 0xfff0)).get(); if (r.Error() != BluetoothError::Success) { printf("no service, error %d\n", (int)r.Error()); return 1; } auto p = r.ServiceProvider();
    GattLocalCharacteristicParameters c; c.CharacteristicProperties(GattCharacteristicProperties::Write | GattCharacteristicProperties::WriteWithoutResponse); c.WriteProtectionLevel(GattProtectionLevel::Plain);
    auto k = p.Service().CreateCharacteristicAsync(id(ch), c).get(); if (k.Error() != BluetoothError::Success) { printf("no characteristic, error %d\n", (int)k.Error()); return 1; }
    k.Characteristic().WriteRequested([t0](auto&, GattWriteRequestedEventArgs const& e) -> fire_and_forget { auto d = e.GetDeferral(); auto q = co_await e.GetRequestAsync(); if (q) { auto rd = DataReader::FromBuffer(q.Value()); char s[200] = ""; int o = 0; while (rd.UnconsumedBufferLength() && o < 190) o += sprintf_s(s + o, 200 - o, "%02X ", rd.ReadByte()); printf("%6.2f  %s\n", (GetTickCount64() - t0) / 1000.0, s); if (q.Option() == GattWriteOption::WriteWithResponse) q.Respond(); } d.Complete(); });
    GattServiceProviderAdvertisingParameters v; v.IsConnectable(true); v.IsDiscoverable(true); p.StartAdvertising(v); Sleep(1500); printf("strip %04X, state %d (2 = on the air)\n", ch, (int)p.AdvertisementStatus()); Sleep(sec * 1000); p.StopAdvertising();
}
