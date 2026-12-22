// ResolutionHub entry point: GUI by default, or one of the merged helper programs.
//
//   CRU.exe                         editor (CRU.exe)
//   CRU.exe --restart [/q | /r]     restart.exe / restart64.exe  (/q quiet, /r recovery mode)
//   CRU.exe --reset-all [/q]        reset-all.exe
//   CRU.exe --install-edid <file>   edid-installer "Install EDID" for a .bin/.dat/.exe
//   CRU.exe --reset-edid <file>     edid-installer "Reset EDID" for that file's display ID
//   CRU.exe --self-test             runs built-in checks, exit code 0 on success
//
// Renaming the exe to restart*.exe or reset-all*.exe selects that tool, like the originals
// (restart-only.exe keeps its "restart without dialog" behavior).
#include <windows.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include "core/edid_file.h"
#include "core/registry_backup.h"
#include "core/storage.h"
#include "core/update.h"
#include "tools/tools.h"
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/timing_view.h"

static std::string Utf8(const wchar_t *w)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
	std::string s(n ? n - 1 : 0, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
	return s;
}

static int EdidCommand(bool install, const wchar_t *file, bool quiet)
{
	std::vector<unsigned char> edid;
	std::string error;
	if (!edidfile::Read(Utf8(file), edid, error))
	{
		if (!quiet)
			MessageBoxA(nullptr, error.c_str(), "ResolutionHub", MB_ICONERROR);
		return 1;
	}
	if (edid.size() > 4 * 128)
	{
		if (!quiet)
			MessageBoxA(nullptr, "The EDID installer supports at most 3 extension blocks.", "ResolutionHub", MB_ICONERROR);
		return 1;
	}
	std::string id = edidfile::DisplayId(edid.data());
	return install ? InstallEdid(id.c_str(), edid.data(), (int)edid.size(), !quiet) : ResetEdid(id.c_str(), !quiet);
}

static int SelfTest()
{
	bool ok = edidfile::SelfTest();
	// 1080p60 CTA (148.5 MHz) fits HDMI 1.4 at 8 bpc but not at 12 bpc; 4K120 needs HDMI 2.1.
	ok &= ui::LinkFits(ui::Links[0], 148.5, 8) && !ui::LinkFits(ui::Links[0], 297.0, 12);
	ok &= !ui::LinkFits(ui::Links[1], 1188.0, 8) && ui::LinkFits(ui::Links[2], 1188.0, 8);
	ok &= regbackup::SelfTest();
	ok &= update::IsNewer("v2.10.0", "2.9.1") && !update::IsNewer("2.0.1", "2.1.0") && !update::IsNewer("v2.1.0", "2.1.0");
	// System theme: light apps, a black taskbar (AccentPalette entries 4 and 5), anything else dark.
	unsigned char black[32] = {}, colored[32] = {};
	colored[22] = 1;
	ok &= ui::ResolveSystemTheme(1, 0, 1, black, 32) == ui::ThemeLight && ui::ResolveSystemTheme(0, 0, 1, black, 32) == ui::ThemeOled;
	ok &= ui::ResolveSystemTheme(0, 1, 1, black, 32) == ui::ThemeDark && ui::ResolveSystemTheme(0, 0, 0, black, 32) == ui::ThemeDark;
	ok &= ui::ResolveSystemTheme(0, 0, 1, colored, 32) == ui::ThemeDark && ui::ResolveSystemTheme(0, 0, 1, black, 16) == ui::ThemeDark;
	ok &= store::SafeFileName("nul") == "_nul" && store::SafeFileName("a/b.") == "ab";
	return ok ? 0 : 1;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, wchar_t *, int show)
{
	int argc = 0;
	wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
	std::wstring arg = argc > 1 ? argv[1] : L"";
	// Original tools see only the flag that follows, e.g. L"/q".
	wchar_t empty[] = L"";
	wchar_t *rest = argc > 2 ? argv[2] : empty;
	bool quiet = false;
	for (int i = 2; i < argc; i++)
		quiet |= _wcsicmp(argv[i], L"/q") == 0 || _wcsicmp(argv[i], L"-q") == 0;

	wchar_t module[MAX_PATH];
	GetModuleFileNameW(nullptr, module, MAX_PATH);
	std::wstring exe = wcsrchr(module, L'\\') ? wcsrchr(module, L'\\') + 1 : module;
	CharLowerW(exe.data());

	if (arg == L"--restart")
		return RunRestart(instance, rest);
	if (arg == L"--restart-silent") // used by the app for save and auto-revert
		return RunRestartSilent();
	if (arg == L"--reset-all")
		return RunResetAll(instance, rest);
	if ((arg == L"--install-edid" || arg == L"--reset-edid") && argc > 2)
		return EdidCommand(arg == L"--install-edid", argv[2], quiet);
	if (arg == L"--self-test")
		return SelfTest();
	if (exe.rfind(L"restart", 0) == 0)
		return RunRestart(instance, argc > 1 ? argv[1] : empty);
	if (exe.rfind(L"reset-all", 0) == 0)
		return RunResetAll(instance, argc > 1 ? argv[1] : empty);

	return RunGui(instance, show);
}
