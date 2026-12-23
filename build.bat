@echo off
rem Builds build\PCBS2.ModelLoader.dll.
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
rem ufbx is built for size, without the features this loader never calls.
set "UFBX=/DNDEBUG /DUFBX_NO_SUBDIVISION /DUFBX_NO_TESSELLATION /DUFBX_NO_GEOMETRY_CACHE /DUFBX_NO_SCENE_EVALUATION /DUFBX_NO_SKINNING_EVALUATION /DUFBX_NO_ANIMATION_BAKING /DUFBX_NO_FORMAT_OBJ"
cl /nologo /W3 /O1 /GL /Gy /MT %UFBX% /c /Fo:build\ src\ufbx\ufbx.c || exit /b 1
rc /nologo /fo build\version.res src\version.rc || exit /b 1
cl /std:c++17 /utf-8 /nologo /W3 /EHsc /O1 /GL /Gy /MT /LD /D_CRT_SECURE_NO_WARNINGS /D_USE_STD_VECTOR_ALGORITHMS=0 /Fo:build\ /Fe:build\PCBS2.ModelLoader.dll /Isrc src\main.cpp build\ufbx.obj build\version.res /link /OPT:REF /OPT:ICF /NODEFAULTLIB:libucrt.lib ucrt.lib || exit /b 1
copy /Y PCBS2.ModelLoader.ini build\PCBS2.ModelLoader.ini >nul || exit /b 1
echo Build complete.
