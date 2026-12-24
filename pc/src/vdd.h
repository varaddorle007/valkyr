// The settings the screen driver reads when it is switched on: one screen in exactly the size of the phone's display. Used by the helper and by the setup.
#pragma once
#include <windows.h>
#include <string>
#include <stdio.h>
#define VDD_ALIVE L"Local\\ValkyrScreenAlive"     // held by the part of Valkyr that shows the screen, for as long as it does
#define VDD_BYE   L"Local\\ValkyrScreenBye"       // the phone said goodbye, so there is nothing to wait for
#define VDD_KEY   L"SOFTWARE\\Valkyr"
#define VDD_VAL   L"Screen"                       // which device is Valkyr's own
#define VDD_VER   L"Helper"                       // 2: the helper knows more than 60 Hz
inline std::string vddXml(int w, int h) {
    char b[2400]; sprintf_s(b, "<?xml version='1.0' encoding='utf-8'?>\n<vdd_settings><monitors><count>1</count></monitors><gpu><friendlyname>default</friendlyname></gpu><global><g_refresh_rate>30</g_refresh_rate><g_refresh_rate>90</g_refresh_rate><g_refresh_rate>120</g_refresh_rate></global><resolutions><resolution><width>%d</width><height>%d</height><refresh_rate>60</refresh_rate></resolution></resolutions>"
        "<logging><SendLogsThroughPipe>false</SendLogsThroughPipe><logging>false</logging><debuglogging>false</debuglogging></logging><colour><SDR10bit>false</SDR10bit><HDRPlus>false</HDRPlus><ColourFormat>RGB</ColourFormat></colour><cursor><HardwareCursor>true</HardwareCursor><CursorMaxX>128</CursorMaxX><CursorMaxY>128</CursorMaxY><AlphaCursorSupport>true</AlphaCursorSupport><XorCursorSupportLevel>2</XorCursorSupportLevel></cursor>"
        "<edid><CustomEdid>false</CustomEdid><CustomDisplayId>false</CustomDisplayId><PreventSpoof>false</PreventSpoof><EdidCeaOverride>false</EdidCeaOverride></edid><iddcx><D3D12SwapChain>true</D3D12SwapChain><VirtualI2c>false</VirtualI2c><StaticDesktopReencodeFrameCount>0</StaticDesktopReencodeFrameCount></iddcx><edid_integration><enabled>false</enabled><auto_configure_from_edid>false</auto_configure_from_edid></edid_integration></vdd_settings>\n", w, h); return b;
}
