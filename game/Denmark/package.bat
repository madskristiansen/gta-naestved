@echo off
rem Builds the standalone game into build\Windows. "package.bat -skipbuild" reuses the compiled program and only redoes the content.
set UE_SDKS_ROOT=%~dp0..\..\tools\sdks
set B=-build
if "%1"=="-skipbuild" set B=-skipbuild
call "%USERPROFILE%\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%~dp0Denmark.uproject" -platform=Win64 -clientconfig=Development %B% -skipbuildeditor -cook -stage -pak -iostore -nodebuginfo -archive -archivedirectory="%~dp0..\..\build" -unattended -nop4 -utf8output -AdditionalCookerOptions="-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=10,[DevOptions.Shaders]:PercentageUnusedShaderCompilingThreads=84"
