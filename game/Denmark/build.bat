@echo off
rem Builds the C++ module with the project-local MSVC 14.44 toolchain (see docs/DECISIONS.md)
set UE_SDKS_ROOT=%~dp0..\..\tools\sdks
call "%USERPROFILE%\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" DenmarkEditor Win64 Development -Project="%~dp0Denmark.uproject" -WaitMutex -MaxParallelActions=4 %*
