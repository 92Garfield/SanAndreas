@echo off
rem Builds and runs the flight test, the test of the tip texts and the route test. The last one reads the game's files but does not start the game.
setlocal
set "OBJ=%TEMP%\NaviTheNavi_test"
if not exist "%OBJ%" mkdir "%OBJ%"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsamd64_x86.bat" >nul 2>&1
if errorlevel 1 echo Visual Studio 2022 Build Tools not found & exit /b 1
cl /nologo /O2 /EHsc /W4 /std:c++latest /Fo"%OBJ%\\" /Fe"%OBJ%\RouteTest.exe" "%~dp0RouteTest.cpp" "%~dp0..\StreetGraph.cpp" "%~dp0..\RouteFinder.cpp"
if errorlevel 1 exit /b 1
cl /nologo /O2 /EHsc /W4 /std:c++latest /Fo"%OBJ%\\" /Fe"%OBJ%\FlightTest.exe" "%~dp0FlightTest.cpp" "%~dp0..\StreetGraph.cpp"
if errorlevel 1 exit /b 1
"%OBJ%\FlightTest.exe" || exit /b 1
cl /nologo /O2 /EHsc /W4 /std:c++latest /Fo"%OBJ%\\" /Fe"%OBJ%\TipTextTest.exe" "%~dp0TipTextTest.cpp" "%~dp0..\TipTexts.cpp"
if errorlevel 1 exit /b 1
"%OBJ%\TipTextTest.exe" "%OBJ%\TipTextTest.ini" || exit /b 1
"%OBJ%\RouteTest.exe" "%~dp0..\..\..\..\_game"
