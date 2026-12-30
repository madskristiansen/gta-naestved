// Denmark.exe in the game's folder: starts the game itself. Needs nothing that a fresh Windows lacks, unlike the engine's own launcher, which asks for runtimes that lie next to the game anyway.
#include <windows.h>
#include <string>
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR args, int)
{
	std::wstring me(32768, 0); me.resize(GetModuleFileNameW(nullptr, &me[0], DWORD(me.size()))); const std::wstring dir = me.substr(0, me.find_last_of(L'\\')), exe = dir + L"\\Denmark\\Binaries\\Win64\\Denmark.exe";
	if (GetFileAttributesW((dir + L"\\Update\\going.txt").c_str()) != INVALID_FILE_ATTRIBUTES)
	{ // an update was stopped while its files were being put in place: it is finished first, and starts the game itself. If it is still at work, the second one does nothing.
		wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); const std::wstring ps = std::wstring(sys) + L"\\WindowsPowerShell\\v1.0\\powershell.exe"; std::wstring c = L"\"" + ps + L"\" -NoProfile -ExecutionPolicy Bypass -File \"" + dir + L"\\Update.ps1\""; STARTUPINFOW s = { sizeof s }; PROCESS_INFORMATION p = {};
		if (CreateProcessW(ps.c_str(), &c[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, dir.c_str(), &s, &p)) { WaitForSingleObject(p.hProcess, INFINITE); CloseHandle(p.hThread); CloseHandle(p.hProcess); return 0; }
	}
	std::wstring cmd = L"\"" + exe + L"\" Denmark " + args; STARTUPINFOW s = { sizeof s }; PROCESS_INFORMATION p = {};
	if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dir.c_str(), &s, &p))
	{
		const DWORD e = GetLastError(); MessageBoxW(nullptr, e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND ? L"Spillets filer mangler.\n\nHar du startet det inde fra zip-filen? S\u00e5 h\u00f8jreklik p\u00e5 den, og v\u00e6lg Udpak alle. Ellers hent installeren igen." : (L"Spillet kunne ikke startes (fejl " + std::to_wstring(e) + L").").c_str(), L"Denmark", MB_ICONERROR); return 1;
	}
	AllowSetForegroundWindow(p.dwProcessId); WaitForSingleObject(p.hProcess, INFINITE); DWORD c = 0; GetExitCodeProcess(p.hProcess, &c); CloseHandle(p.hThread); CloseHandle(p.hProcess); return int(c);
}
