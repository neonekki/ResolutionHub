// Entry points of the original helper programs, now merged into CRU.exe.
#pragma once
#include <windows.h>

// Each takes the original program's command line ("/q", "/r", "/i", ...).
int RunRestart(HINSTANCE instance, wchar_t *cmdLine);       // restart.exe / restart64.exe
int RunResetAll(HINSTANCE instance, wchar_t *cmdLine);      // reset-all.exe
int RunEdidInstaller(HINSTANCE instance, wchar_t *cmdLine); // edid-installer (built-in data)

// Restart for the app itself: no message boxes (nobody can click one on a black screen).
// Returns 0, or 1 when the driver did not restart.
int RunRestartSilent();

// Installs EDID bytes for the given registry display ID (e.g. "GSM5B7F") like an
// exported installer would, without writing a stub exe. Returns 0 on success.
int InstallEdid(const char *displayId, const unsigned char *data, int size, bool prompt);
int ResetEdid(const char *displayId, bool prompt);
