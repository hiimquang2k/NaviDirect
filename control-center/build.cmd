@echo off
rem Builds NaviDirect.exe, the Control Center, with NaviFrame embedded. Build naviframe first.
rem The Control Center only installs files whose SHA-256 it knows (Engine.cs, Hashes). The official NaviFrame 1.0
rem is entry 18. A DLL you build yourself has a different hash: put its hash in entry 18 before building.
cd /d "%~dp0"
if not exist ..\naviframe\amd_fidelityfx_framegeneration_dx12.dll (echo Build naviframe first. & exit /b 1)
set "NET=%WINDIR%\Microsoft.NET\Framework64\v4.0.30319"
"%NET%\csc.exe" /nologo /target:winexe /platform:x64 /win32icon:Brand.ico /optimize+ /out:NaviDirect.exe /resource:Main.xaml,layout /r:"%NET%\WPF\PresentationFramework.dll" /r:"%NET%\WPF\PresentationCore.dll" /r:"%NET%\WPF\WindowsBase.dll" /r:System.Xaml.dll /resource:..\naviframe\amd_fidelityfx_framegeneration_dx12.dll,v18 Compat.cs Engine.cs Center.cs || exit /b 1
