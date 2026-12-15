@echo off
rem Builds amd_fidelityfx_framegeneration_dx12.dll (NaviFrame). Run from a Visual Studio x64 Native Tools prompt.
rem Needs: weights\ (python tools\get_weights.py <AMD DLL>) and DXC for the shaders.
cd /d "%~dp0"
if not exist weights\bflow.local (echo Run: python tools\get_weights.py ^<AMD amd_fidelityfx_framegeneration_dx12.dll^> & exit /b 1)
call shaders\build.cmd || exit /b 1
cd /d "%~dp0"
fxc /nologo /O3 /T cs_5_0 /E main /Fh prep.h /Vn prep prep.hlsl >nul || exit /b 1
fxc /nologo /O3 /T cs_5_0 /E convert /Fh convert.h /Vn convert layer.hlsl >nul || exit /b 1
fxc /nologo /O3 /T cs_5_0 /E merge /Fh merge.h /Vn merge layer.hlsl >nul || exit /b 1
fxc /nologo /O3 /T cs_5_0 /E main /D EXACT720=1 /Fh exact.h /Vn exact720 prep.hlsl >nul || exit /b 1
rc /nologo assets.rc || exit /b 1
cl /nologo /O2 /EHsc /std:c++17 /arch:AVX2 /MT /LD /I..\third_party\ffx bridge.cpp direct.cpp assets.res d3d12.lib dxgi.lib dxguid.lib user32.lib /Fe:amd_fidelityfx_framegeneration_dx12.dll || exit /b 1
