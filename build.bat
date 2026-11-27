@echo off
setlocal
rem Builds build\HotlineDirectory.exe with MSVC (x64, static CRT).
set "ROOT=%~dp0"

if defined VSCMD_VER goto :env_ok
set "VCVARS=C:\BuildTools2022\VC\Auxiliary\Build\vcvars64.bat"
if exist "%VCVARS%" goto :have_vcvars
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set "VCVARS=%%i\VC\Auxiliary\Build\vcvars64.bat"
:have_vcvars
if exist "%VCVARS%" goto :call_vcvars
echo Could not find vcvars64.bat - install MSVC Build Tools or edit build.bat.
exit /b 1
:call_vcvars
call "%VCVARS%" >nul || exit /b 1
:env_ok

if not exist "%ROOT%build" mkdir "%ROOT%build"

rc /nologo /fo "%ROOT%build\app.res" "%ROOT%res\app.rc" || exit /b 1

cl /nologo /std:c++17 /O1 /Os /GL /MT /EHsc /W3 /GS- /DUNICODE /D_UNICODE /DNDEBUG ^
   /I"%ROOT%res" /I"%ROOT%src" ^
   "%ROOT%src\*.cpp" "%ROOT%build\app.res" ^
   /Fo"%ROOT%build\\" /Fe"%ROOT%build\HotlineDirectory.exe" ^
   /link /SUBSYSTEM:WINDOWS /OPT:REF /OPT:ICF /LTCG /MANIFEST:NO /INCREMENTAL:NO || exit /b 1

echo.
echo Built %ROOT%build\HotlineDirectory.exe
endlocal
