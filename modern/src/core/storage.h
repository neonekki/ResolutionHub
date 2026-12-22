// Files under %APPDATA%\ResolutionHub: monitor profiles, GPU profiles, settings.ini.
// Paths are UTF-8 (the process code page is UTF-8 via the manifest, so the ANSI CRU
// model's fopen accepts them unchanged).
#pragma once
#include <string>
#include <vector>

namespace store {

std::string AppDir();                                 // %APPDATA%\ResolutionHub (created; takes over CRU Modern once)
std::string ProfileDir(const std::string &deviceId);  // ...\profiles\<id> (created)
std::string GpuProfileDir(const std::string &gpuName); // ...\gpu-profiles\<gpu> (created)

struct FileEntry
{
	std::string name; // file name without extension
	std::string path; // full path
	long long time;   // last write, seconds since 1970
};
std::vector<FileEntry> ListFiles(const std::string &dir, const char *extension); // newest first
bool DeleteFileUtf8(const std::string &path);
void OpenInExplorer(const std::string &path);
std::string SafeFileName(const std::string &name); // strips characters Windows rejects
std::string Timestamp();                            // 2026-12-17 16-45-03
std::string FormatTime(long long time);             // 2026-12-17 16:45

// Keeps the newest `keep` .bin files in dir, deletes the rest.

struct Settings
{
	int autoRevertSeconds = 15;
	int theme = 3;                 // 0 OLED, 1 dark, 2 light, 3 follow Windows (default)
	bool animatedBackground = true; // OLED theme only
	bool mica = true;              // Mica backdrop in the dark and light themes
	bool checkUpdates = false;
	std::string updateRepo; // "owner/name" on GitHub; empty disables the check
};
Settings LoadSettings();
void SaveSettings(const Settings &settings);

} // namespace store
