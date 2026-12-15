@echo off
rem SPDX-License-Identifier: GPL-2.0-or-later
rem Rebuilds Adaptive 4.17 (out\adaptive417\amd_fidelityfx_upscaler_dx12.dll) from AMD's FidelityFX SDK 2.4.0.
rem usage: build.cmd <path to the SDK 2.4.0 amd_fidelityfx_upscaler_dx12.dll>
rem Needs: Python 3.12 + numpy, Windows SDK 10.0.26100 (dxc, fxc, rc, dxcompiler.lib), MSVC (vcvars64 below),
rem        and DXC_RGA = full path of dxc.exe 1.8.2502.8 (the build in Radeon GPU Analyzer's utils\dx12\dxc).
setlocal
cd /d "%~dp0"
if "%~1"=="" (echo usage: build.cmd ^<FidelityFX SDK 2.4.0 amd_fidelityfx_upscaler_dx12.dll^> & exit /b 2)
if not defined PYTHON set PYTHON=python
if not defined DXC_RGA (echo Set DXC_RGA to the full path of dxc.exe 1.8.2502.8. & exit /b 2)
if not defined VCVARS set "VCVARS=C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat"
set "KITS=C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64"
call "%VCVARS%" >nul || exit /b 1
cd /d "%~dp0"

rem 1. AMD inputs, extracted from the SDK DLL (sha256 checked).
if exist out rmdir /s /q out
if exist sources rmdir /s /q sources
"%PYTHON%" tools\get_sources.py "%~1" sources || exit /b 1
set "NAVIDIRECT_SOURCES=%CD%\sources"

rem 2. Stage the scripts in the folder layout they were written for.
mkdir out\repo-check4\tools\model out\repo-check4\third_party\ffx out\study out\adaptive417 out\compat || exit /b 1
copy /y navidirect\tools\model\*.py out\repo-check4\tools\model\ >nul || exit /b 1
copy /y navidirect\tools\asm.cpp out\repo-check4\tools\ >nul || exit /b 1
xcopy /e /q /y third_party\ffx out\repo-check4\third_party\ffx\ >nul || exit /b 1
copy /y study\*.py out\study\ >nul || exit /b 1
copy /y study\moments.npz out\study\ >nul || exit /b 1
copy /y adaptive417\* out\adaptive417\ >nul || exit /b 1
copy /y compat\runtime.hpp out\compat\ >nul || exit /b 1

rem 3. DXIL assembler (asm.exe uses the Windows SDK dxcompiler.dll and dxil.dll next to it).
for %%i in (dxcompiler.dll dxil.dll) do copy /y "%KITS%\%%i" out\repo-check4\tools\ >nul || exit /b 1
pushd out\repo-check4
cl /nologo /EHsc /std:c++17 /O2 tools\asm.cpp dxcompiler.lib /Fe:tools\asm.exe >nul || exit /b 1
popd

rem 4. Original split shaders and weights (tools/model/build.py).
pushd out\repo-check4\tools\model
"%PYTHON%" build.py || exit /b 1
popd

rem 5. Refitted model z2, then the exact arithmetic rewrites (study).
pushd out\study
"%PYTHON%" variants.py "z2=p1:1500,p2:1000,p3:1000,post:1000" || exit /b 1
"%PYTHON%" fast.py z2 || exit /b 1
popd

rem 6. Shader assets.
pushd out\adaptive417
"%PYTHON%" port.py ..\study\fast-z2 . || exit /b 1
popd

rem 7. Provider DLL. MSVC names lambdas after a hash of the absolute source path, and the linker places
rem two lambda bodies in name order, so about half of all folder paths swap those two functions (same
rem code, different placement). pe_stamp.py pins the link time. Build in sibling folders until the
rem layout matches 4.17; the result is copied to out\amd_fidelityfx_upscaler_dx12.dll.
for %%d in (adaptive417 a417-1 a417-2 a417-3 a417-4 a417-5 a417-6 a417-7 b1 b22 b333 b4444 c c-55 dd d-777) do (
 if not exist out\%%d xcopy /e /i /q /y out\adaptive417 out\%%d >nul
 pushd out\%%d
 cmd /d /c .\build.cmd || exit /b 1
 popd
 "%PYTHON%" tools\pe_stamp.py out\%%d\amd_fidelityfx_upscaler_dx12.dll || exit /b 1
 "%PYTHON%" tools\verify.py out\%%d --dll && (copy /y out\%%d\amd_fidelityfx_upscaler_dx12.dll out\ >nul & echo built in out\%%d & exit /b 0)
 if errorlevel 2 exit /b 1
)
echo No folder gave the 4.17 layout.
exit /b 1
