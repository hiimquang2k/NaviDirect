rem SPDX-License-Identifier: GPL-2.0-or-later
@call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
@set "FFX=..\repo-check4\third_party\ffx"
fxc /nologo /O3 /T cs_5_0 /E convert /Fh convert.h /Vn g_convert prep.hlsl || exit /b 1
fxc /nologo /O3 /T cs_5_0 /E blit /Fh blit.h /Vn g_blit prep.hlsl || exit /b 1
rc /nologo assets.rc || exit /b 1
cl /nologo /EHsc /std:c++17 /O2 /MT /LD "/I%FFX%" provider.cpp assets.res d3d12.lib dxguid.lib ole32.lib /Fe:amd_fidelityfx_upscaler_dx12.dll || exit /b 1
