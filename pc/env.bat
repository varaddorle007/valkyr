@echo off
set "VS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Tools\MSVC\14.44.35207"
set "KIT=C:\Program Files (x86)\Windows Kits\10"
set "V=10.0.26100.0"
set "INCLUDE=%VS%\include;%KIT%\Include\%V%\ucrt;%KIT%\Include\%V%\um;%KIT%\Include\%V%\shared;%KIT%\Include\%V%\winrt;%KIT%\Include\%V%\cppwinrt"
set "LIB=%VS%\lib\x64;%KIT%\Lib\%V%\ucrt\x64;%KIT%\Lib\%V%\um\x64"
set "PATH=%VS%\bin\Hostx64\x64;%KIT%\bin\%V%\x64;%PATH%"
