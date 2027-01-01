@echo off
rem Builds full_auto_prepare.exe with version details and a manifest. Usage: build.cmd <output folder>
"%WINDIR%\Microsoft.NET\Framework64\v4.0.30319\csc.exe" /nologo /optimize+ /platform:x64 /target:exe /win32manifest:"%~dp0full_auto_prepare.manifest" /r:System.Core.dll /out:"%~1\full_auto_prepare.exe" "%~dp0*.cs"
