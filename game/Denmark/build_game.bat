@echo off
rem Code-only update of the standalone game: compiles the program and copies it into build\Windows
set UE_SDKS_ROOT=%~dp0..\..\tools\sdks
call "%USERPROFILE%\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" Denmark Win64 Development -Project="%~dp0Denmark.uproject" -WaitMutex -MaxParallelActions=4 || exit /b 1
copy /y "%~dp0Binaries\Win64\Denmark.exe" "%~dp0..\..\build\Windows\Denmark\Binaries\Win64\Denmark.exe"
