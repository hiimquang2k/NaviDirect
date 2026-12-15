@echo off
rem Builds NaviDirect.exe, the Control Center, with NaviFrame and Adaptive embedded. Build naviframe and adaptive first.
rem The Control Center only installs files whose SHA-256 it knows (Engine.cs, Hashes). The official NaviFrame 1.0
rem is entry 18 and the official Adaptive 4.17 entry 19. A DLL you build yourself with a different hash needs its hash in that entry.
cd /d "%~dp0"
if not exist ..\naviframe\amd_fidelityfx_framegeneration_dx12.dll (echo Build naviframe first. & exit /b 1)
if not exist ..\adaptive\out\amd_fidelityfx_upscaler_dx12.dll (echo Build adaptive first. & exit /b 1)
set "NET=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319"
"%NET%\csc.exe" /nologo /target:winexe /platform:x64 /win32icon:Brand.ico /optimize+ /out:NaviDirect.exe /resource:Main.xaml,layout /r:"%NET%\WPF\PresentationFramework.dll" /r:"%NET%\WPF\PresentationCore.dll" /r:"%NET%\WPF\WindowsBase.dll" /r:System.Xaml.dll /resource:..\naviframe\amd_fidelityfx_framegeneration_dx12.dll,v18 /resource:..\adaptive\out\amd_fidelityfx_upscaler_dx12.dll,v19 Compat.cs Engine.cs Center.cs || exit /b 1
