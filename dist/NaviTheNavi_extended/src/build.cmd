@echo off
rem Builds ..\NaviTheNavi.SA.asi. Needs Visual Studio 2022 Build Tools (C++) and tools\plugin-sdk with Plugin.lib.
setlocal
for %%I in ("%~dp0..\..\..\tools\plugin-sdk") do set "PLUGIN_SDK_DIR=%%~fI"
for %%I in ("%~dp0..") do set "OUT=%%~fI"
set "OBJ=%TEMP%\NaviTheNavi_build"
if not exist "%PLUGIN_SDK_DIR%\output\lib\Plugin.lib" echo Plugin.lib not found in "%PLUGIN_SDK_DIR%\output\lib" & exit /b 1
if not exist "%OBJ%" mkdir "%OBJ%"

call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsamd64_x86.bat" >nul 2>&1
if errorlevel 1 echo Visual Studio 2022 Build Tools not found & exit /b 1

cl /nologo /MP /LD /MT /O2 /GL /Gy /EHsc /W3 /sdl- /std:c++latest ^
 /DGTASA /DPLUGIN_SGV_10US /DRW /D_CRT_NON_CONFORMING_SWPRINTFS /D_MBCS /DTARGET_NAME=\"NaviTheNavi\" ^
 /I"%PLUGIN_SDK_DIR%\plugin_sa" /I"%PLUGIN_SDK_DIR%\plugin_sa\game_sa" ^
 /I"%PLUGIN_SDK_DIR%\plugin_sa\game_sa\enums" /I"%PLUGIN_SDK_DIR%\plugin_sa\game_sa\rw" ^
 /I"%PLUGIN_SDK_DIR%\shared" /I"%PLUGIN_SDK_DIR%\shared\game" ^
 /Fo"%OBJ%\\" "%~dp0*.cpp" ^
 /link /LTCG /OPT:REF /OPT:ICF /SUBSYSTEM:WINDOWS /OUT:"%OUT%\NaviTheNavi.SA.asi" /IMPLIB:"%OBJ%\NaviTheNavi.lib" ^
 /LIBPATH:"%PLUGIN_SDK_DIR%\output\lib" Plugin.lib user32.lib gdi32.lib advapi32.lib shell32.lib ole32.lib
if errorlevel 1 exit /b 1
echo Built "%OUT%\NaviTheNavi.SA.asi"
