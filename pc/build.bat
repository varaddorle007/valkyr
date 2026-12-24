@echo off
rem Builds Valkyr.exe with Microsoft's C++ tools. The two small helpers (dhlight.exe for HP keyboards, dhscreen.exe for the second screen) go inside it.
rem env.bat says where the tools are on this PC. "build.bat test" makes the test build in build\pct.
setlocal
call "%~dp0env.bat"
cd /d "%~dp0src"
set OUT=..\..\build\pc
set DEF=/DNDEBUG
set EXE=..\..\Valkyr.exe
if "%1"=="test" set OUT=..\..\build\pct&& set DEF=/DDH_TEST&& set EXE=..\..\build\pct\Valkyr.exe
if not exist %OUT% mkdir %OUT%
cl.exe /nologo /std:c++17 /EHsc /O1 /MT /W3 /utf-8 /Fo%OUT%\ dhlight.cpp /link /SUBSYSTEM:WINDOWS /OUT:%OUT%\dhlight.exe || exit /b 1
cl.exe /nologo /std:c++17 /EHsc /O1 /MT /W3 /utf-8 /Fo%OUT%\ dhscreen.cpp /link /SUBSYSTEM:WINDOWS /OUT:%OUT%\dhscreen.exe || exit /b 1
rc.exe /nologo /i %OUT% /fo %OUT%\app.res app.rc || exit /b 1
set LAZY=/DELAYLOAD:d3d11.dll /DELAYLOAD:dxgi.dll /DELAYLOAD:mfplat.dll /DELAYLOAD:gdiplus.dll /DELAYLOAD:dwmapi.dll /DELAYLOAD:newdev.dll /DELAYLOAD:d2d1.dll /DELAYLOAD:dwrite.dll /DELAYLOAD:comdlg32.dll /DELAYLOAD:pdh.dll /DELAYLOAD:version.dll delayimp.lib
cl.exe /nologo /MP4 /std:c++17 /EHsc /O1 /GL /Gy /MT /W3 /utf-8 %DEF% /Fo%OUT%\ main.cpp worker.cpp screen.cpp window.cpp base.cpp stats.cpp fps.cpp audio.cpp media.cpp lights.cpp actions.cpp appkeys.cpp agents.cpp voice.cpp top.cpp term.cpp hooks.cpp second.cpp mover.cpp ui.cpp desk.cpp game\core.cpp game\view.cpp game\overlay.cpp game\etw.cpp game\sensors.cpp game\nv.cpp game\boost.cpp game\test.cpp game\oc.cpp game\link.cpp %OUT%\app.res /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS %LAZY% /OUT:%EXE% || exit /b 1
echo Built.
