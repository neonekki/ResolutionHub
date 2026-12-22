#include "storage.h"
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <algorithm>
#include <ctime>

namespace store {

static std::wstring Wide(const std::string &s)
{
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
	std::wstring w(n ? n - 1 : 0, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
	return w;
}

static std::string Narrow(const std::wstring &w)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
	std::string s(n ? n - 1 : 0, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
	return s;
}

static std::string Ensure(const std::string &dir)
{
	SHCreateDirectoryExW(nullptr, Wide(dir).c_str(), nullptr);
	return dir;
}

static std::string FindAppDir()
{
	PWSTR path = nullptr;
	std::string dir = ".";
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &path)))
		dir = Narrow(path) + "\\ResolutionHub";
	std::string old = path ? Narrow(path) + "\\CRU Modern" : "";
	CoTaskMemFree(path);
	// First start after the rename: take over the CRU Modern folder (profiles, settings).
	if (!old.empty() && GetFileAttributesW(Wide(dir).c_str()) == INVALID_FILE_ATTRIBUTES && GetFileAttributesW(Wide(old).c_str()) != INVALID_FILE_ATTRIBUTES)
		MoveFileW(Wide(old).c_str(), Wide(dir).c_str());
	return Ensure(dir);
}

std::string AppDir()
{
	static const std::string dir = FindAppDir(); // pages ask for this every frame
	return dir;
}

std::string SafeFileName(const std::string &name)
{
	std::string out;
	for (char c : name)
		if (!strchr("<>:\"/\\|?*", c) && (unsigned char)c >= 32)
			out += c;
	while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
		out.pop_back();
	// Windows sends these names to a device, with or without an extension.
	std::string base = out.substr(0, out.find('.'));
	for (const char *device : {"CON", "PRN", "AUX", "NUL"})
		if (_stricmp(base.c_str(), device) == 0)
			return "_" + out;
	if (base.size() == 4 && (_strnicmp(base.c_str(), "COM", 3) == 0 || _strnicmp(base.c_str(), "LPT", 3) == 0) && isdigit((unsigned char)base[3]))
		return "_" + out;
	return out.empty() ? "Unnamed" : out;
}

std::string ProfileDir(const std::string &deviceId) { return Ensure(AppDir() + "\\profiles\\" + SafeFileName(deviceId)); }
std::string GpuProfileDir(const std::string &gpuName) { return Ensure(AppDir() + "\\gpu-profiles\\" + SafeFileName(gpuName)); }

std::vector<FileEntry> ListFiles(const std::string &dir, const char *extension)
{
	std::vector<FileEntry> files;
	WIN32_FIND_DATAW data;
	HANDLE find = FindFirstFileW(Wide(dir + "\\*" + extension).c_str(), &data);
	if (find == INVALID_HANDLE_VALUE)
		return files;
	do
	{
		if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
			continue;
		std::string file = Narrow(data.cFileName);
		ULARGE_INTEGER t;
		t.LowPart = data.ftLastWriteTime.dwLowDateTime;
		t.HighPart = data.ftLastWriteTime.dwHighDateTime;
		long long seconds = (long long)(t.QuadPart / 10000000ULL) - 11644473600LL;
		files.push_back({file.substr(0, file.size() - strlen(extension)), dir + "\\" + file, seconds});
	} while (FindNextFileW(find, &data));
	FindClose(find);
	std::sort(files.begin(), files.end(), [](const FileEntry &a, const FileEntry &b) { return a.time > b.time; });
	return files;
}

bool DeleteFileUtf8(const std::string &path) { return DeleteFileW(Wide(path).c_str()) != 0; }

void OpenInExplorer(const std::string &path) { ShellExecuteW(nullptr, L"open", Wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL); }

std::string Timestamp()
{
	time_t now = time(nullptr);
	tm local;
	localtime_s(&local, &now);
	char text[32];
	strftime(text, sizeof text, "%Y-%m-%d %H-%M-%S", &local);
	return text;
}

std::string FormatTime(long long t)
{
	time_t value = (time_t)t;
	tm local;
	localtime_s(&local, &value);
	char text[32];
	strftime(text, sizeof text, "%Y-%m-%d %H:%M", &local);
	return text;
}

static std::wstring IniPath() { return Wide(AppDir() + "\\settings.ini"); }

Settings LoadSettings()
{
	Settings s;
	std::wstring ini = IniPath();
	s.autoRevertSeconds = GetPrivateProfileIntW(L"General", L"AutoRevertSeconds", s.autoRevertSeconds, ini.c_str());
	s.theme = GetPrivateProfileIntW(L"General", L"Theme", s.theme, ini.c_str());
	s.animatedBackground = GetPrivateProfileIntW(L"General", L"AnimatedBackground", 1, ini.c_str()) != 0;
	s.mica = GetPrivateProfileIntW(L"General", L"Mica", 1, ini.c_str()) != 0;
	if (s.theme < 0 || s.theme > 2)
		s.theme = 0;
	s.checkUpdates = GetPrivateProfileIntW(L"Updates", L"CheckOnStart", 0, ini.c_str()) != 0;
	wchar_t repo[256];
	GetPrivateProfileStringW(L"Updates", L"Repository", L"", repo, 256, ini.c_str());
	s.updateRepo = Narrow(repo);
	if (s.autoRevertSeconds < 5 || s.autoRevertSeconds > 120)
		s.autoRevertSeconds = 15;
	return s;
}

void SaveSettings(const Settings &s)
{
	std::wstring ini = IniPath();
	WritePrivateProfileStringW(L"General", L"AutoRevertSeconds", std::to_wstring(s.autoRevertSeconds).c_str(), ini.c_str());
	WritePrivateProfileStringW(L"General", L"Theme", std::to_wstring(s.theme).c_str(), ini.c_str());
	WritePrivateProfileStringW(L"General", L"Mica", s.mica ? L"1" : L"0", ini.c_str());
	WritePrivateProfileStringW(L"General", L"AnimatedBackground", s.animatedBackground ? L"1" : L"0", ini.c_str());
	WritePrivateProfileStringW(L"Updates", L"CheckOnStart", s.checkUpdates ? L"1" : L"0", ini.c_str());
	WritePrivateProfileStringW(L"Updates", L"Repository", Wide(s.updateRepo).c_str(), ini.c_str());
}

} // namespace store
