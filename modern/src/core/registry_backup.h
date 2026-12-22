// Exact copy of every display's EDID registry values, taken before a save so auto-revert can
// put them back. Keyed by registry path: list positions change when a display drops out.
#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace regbackup {

struct Value
{
	std::wstring name;
	DWORD type;
	std::vector<BYTE> data;
	bool operator==(const Value &) const = default;
};

struct Entry
{
	std::wstring path; // ...\<display>\<instance>\Device Parameters
	bool hasOverride = false, hasEdid = false;
	std::vector<Value> override; // values of the EDID_OVERRIDE key
	std::vector<BYTE> edid;
};

const wchar_t DisplayPath[] = L"SYSTEM\\CurrentControlSet\\Enum\\DISPLAY";

bool Capture(std::vector<Entry> &backup, HKEY root = HKEY_LOCAL_MACHINE, const std::wstring &path = DisplayPath);
// Rewrites only the displays whose override differs from the backup.
bool Restore(const std::vector<Entry> &backup, HKEY root = HKEY_LOCAL_MACHINE);
bool SelfTest(); // uses a scratch key under HKEY_CURRENT_USER

} // namespace regbackup
