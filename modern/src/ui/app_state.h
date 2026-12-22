// Application state shared by the main view and the extra pages.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include "DisplayListClass.h"
#include "DisplayClass.h"
#include "core/storage.h"

using Snapshot = DisplayClass::Snapshot;

enum Page
{
	PageResolutions, // detailed, standard, extension blocks, established (the original main window)
	PageProfiles,    // saved profiles
	PageRaw,         // advanced: hex view with diff
	PageInstaller,   // advanced: install / reset an EDID file without the editor
};

// Top level: the home screen, the two tool workspaces kept apart, and settings.
enum Workspace
{
	WsHome,
	WsMonitors, // CRU: per-monitor EDID overrides
	WsScaled,   // SRE: per-GPU scaled resolutions
	WsSettings,
};

struct History
{
	std::vector<Snapshot> undo, redo;
	Snapshot last;
	bool init = false;
};

struct AppState
{
	std::unique_ptr<DisplayListClass> list;
	int current = 0;
	Workspace ws = WsHome, settingsReturn = WsHome;
	bool showDisconnected = false; // Monitors device bar lists inactive displays too
	Page page = PageResolutions;
	std::vector<Snapshot> saved;     // registry state of each display (at load / after save)
	std::vector<std::string> keys;   // registry ID and instance per display; positions change between loads
	std::vector<History> history;
	store::Settings settings;

	// Raw EDID page comparison source
	std::vector<unsigned char> compare;
	std::string compareName;

	DisplayClass *D() { return list->Get(current); }
	std::string DeviceId();   // registry device ID of the current display, e.g. GSM5B7F
	std::string DisplayName(int index, bool status);
	bool Dirty(int index);
	bool AnyDirty();
};

AppState &App();
bool SameSnapshot(const Snapshot &a, const Snapshot &b);
void Toast(const std::string &text, bool error = false);

// Discards in-memory edits and reloads every display from the registry.
bool Reload();
// Writes all displays, then offers a driver restart with auto-revert.
bool SaveAll();
// SaveAll, then restart immediately with the auto-revert countdown.
void SaveAndRestart();

// After any successful save: ask to restart the driver (or restart now) with auto-revert.
// `revert` writes the previous state back; the flow restarts the driver again after it.
// It returns false when that failed.
void AskRestart(std::function<bool()> revert, bool restartNow);

// Shared top bar parts (main_view.cpp).
// A selectable card in a workspace's device bar (a monitor or a GPU).
bool DeviceChip(const char *icon, const char *label, const char *secondary, bool selected, bool dim, const char *tooltip = nullptr);
void OpenMonitor(const std::string &edidId); // Monitors workspace with that display selected
void OpenSettings();
// Restart driver and Reset all, the unsaved status, then Cancel / Apply / OK. Returns 0, or 1 cancel, 2 apply, 3 OK.
// tool names the original program for the tooltips ("CRU" or "SRE").
int SaveFooter(int dirtyCount, const char *noun, const char *tool);

// Home screen and live display info (home.cpp).
void DrawHomePage();
void DrawLiveStrip(const std::string &edidId); // one line of live info for a monitor page

// Scaled resolutions workspace (scaled.cpp), a port of SRE's main window.
void ScaledInit();
void ScaledReload();       // reloads from the registry, dropping unsaved edits
bool ScaledDirty();
int ScaledGpuCount();
int ScaledDirtyCount();
bool ScaledSave();         // writes all GPUs; false and a toast on failure
void DrawScaledDeviceBar();
void DrawScaledWorkspace();

// Runs ResolutionHub.exe with the given arguments (e.g. --restart) and waits for it with an overlay.
void RunTool(const std::wstring &args);

void DrawRawPage();
void DrawProfilesPage();
void DrawInstallerPage();
void DrawSettingsPage();
