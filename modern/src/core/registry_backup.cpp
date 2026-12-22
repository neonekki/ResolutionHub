#include "registry_backup.h"

namespace regbackup {

static bool Missing(LSTATUS s) { return s == ERROR_FILE_NOT_FOUND || s == ERROR_PATH_NOT_FOUND; }

static bool SubKeys(HKEY root, const std::wstring &path, std::vector<std::wstring> &names)
{
	HKEY key;
	if (RegOpenKeyExW(root, path.c_str(), 0, KEY_ENUMERATE_SUB_KEYS, &key) != ERROR_SUCCESS)
		return false;
	wchar_t name[256];
	LSTATUS status;
	for (DWORD i = 0, size; size = 256, (status = RegEnumKeyExW(key, i, name, &size, nullptr, nullptr, nullptr, nullptr)) == ERROR_SUCCESS; i++)
		names.push_back(name);
	RegCloseKey(key);
	return status == ERROR_NO_MORE_ITEMS;
}

static bool Read(HKEY root, Entry &e)
{
	HKEY key;
	LSTATUS status = RegOpenKeyExW(root, (e.path + L"\\EDID_OVERRIDE").c_str(), 0, KEY_QUERY_VALUE, &key);
	if (status == ERROR_SUCCESS)
	{
		e.hasOverride = true;
		wchar_t name[256];
		BYTE data[4096];
		DWORD nameSize, dataSize, type;
		for (DWORD i = 0; nameSize = 256, dataSize = sizeof data, (status = RegEnumValueW(key, i, name, &nameSize, nullptr, &type, data, &dataSize)) == ERROR_SUCCESS; i++)
			e.override.push_back({name, type, std::vector<BYTE>(data, data + dataSize)});
		RegCloseKey(key);
		if (status != ERROR_NO_MORE_ITEMS)
			return false;
	}
	else if (!Missing(status))
		return false;

	std::vector<BYTE> edid(32768);
	DWORD size = (DWORD)edid.size();
	status = RegGetValueW(root, e.path.c_str(), L"EDID", RRF_RT_REG_BINARY, nullptr, edid.data(), &size);
	if (status == ERROR_SUCCESS)
	{
		e.hasEdid = true;
		edid.resize(size);
		e.edid = edid;
	}
	return status == ERROR_SUCCESS || Missing(status);
}

bool Capture(std::vector<Entry> &backup, HKEY root, const std::wstring &path)
{
	backup.clear();
	std::vector<std::wstring> displays;
	if (!SubKeys(root, path, displays))
		return false;
	for (const std::wstring &display : displays)
	{
		std::vector<std::wstring> instances;
		if (!SubKeys(root, path + L"\\" + display, instances))
			return false;
		for (const std::wstring &instance : instances)
		{
			Entry e;
			e.path = path + L"\\" + display + L"\\" + instance + L"\\Device Parameters";
			if (!Read(root, e))
				return false;
			backup.push_back(e);
		}
	}
	return true;
}

static bool Write(HKEY root, const Entry &e)
{
	HKEY key;
	LSTATUS status = RegOpenKeyExW(root, e.path.c_str(), 0, KEY_ALL_ACCESS, &key);
	if (status != ERROR_SUCCESS)
		return Missing(status) && !e.hasOverride; // the display entry is gone: nothing left to undo
	status = RegDeleteTreeW(key, L"EDID_OVERRIDE");
	bool ok = status == ERROR_SUCCESS || Missing(status);
	if (e.hasOverride)
	{
		HKEY override;
		if (RegCreateKeyExW(key, L"EDID_OVERRIDE", 0, nullptr, 0, KEY_SET_VALUE, nullptr, &override, nullptr) == ERROR_SUCCESS)
		{
			for (const Value &v : e.override)
				ok &= RegSetValueExW(override, v.name.c_str(), 0, v.type, v.data.data(), (DWORD)v.data.size()) == ERROR_SUCCESS;
			RegCloseKey(override);
		}
		else
			ok = false;
	}
	if (e.hasEdid)
		ok &= RegSetValueExW(key, L"EDID", 0, REG_BINARY, e.edid.data(), (DWORD)e.edid.size()) == ERROR_SUCCESS;
	RegCloseKey(key);
	return ok;
}

bool Restore(const std::vector<Entry> &backup, HKEY root)
{
	bool ok = true;
	for (const Entry &e : backup)
	{
		Entry now;
		now.path = e.path;
		// EDID alone is no reason to write: Windows updates it itself on a driver restart.
		if (Read(root, now) && now.hasOverride == e.hasOverride && now.override == e.override && (now.hasEdid || !e.hasEdid))
			continue;
		ok &= Write(root, e);
	}
	return ok;
}

bool SelfTest()
{
	const std::wstring root = L"Software\\ResolutionHub-SelfTest";
	RegDeleteTreeW(HKEY_CURRENT_USER, root.c_str());
	auto set = [&](const wchar_t *display, const wchar_t *sub, const wchar_t *name, BYTE value) {
		std::wstring path = root + L"\\" + display + L"\\1\\Device Parameters" + sub;
		return RegSetKeyValueW(HKEY_CURRENT_USER, path.c_str(), name, REG_BINARY, &value, 1) == ERROR_SUCCESS;
	};
	bool ok = set(L"A", L"\\EDID_OVERRIDE", L"0", 1) && set(L"A", L"", L"EDID", 2) && set(L"B", L"", L"EDID", 3);
	std::vector<Entry> before, after;
	ok = ok && Capture(before, HKEY_CURRENT_USER, root) && before.size() == 2;
	// A loses its override and EDID, B gains an override: both must return to the start.
	ok = ok && RegDeleteTreeW(HKEY_CURRENT_USER, (root + L"\\A\\1\\Device Parameters\\EDID_OVERRIDE").c_str()) == ERROR_SUCCESS;
	ok = ok && RegDeleteKeyValueW(HKEY_CURRENT_USER, (root + L"\\A\\1\\Device Parameters").c_str(), L"EDID") == ERROR_SUCCESS;
	ok = ok && set(L"B", L"\\EDID_OVERRIDE", L"0", 9);
	ok = ok && Restore(before, HKEY_CURRENT_USER) && Capture(after, HKEY_CURRENT_USER, root) && after.size() == 2;
	for (size_t i = 0; ok && i < 2; i++)
		ok = before[i].path == after[i].path && before[i].hasOverride == after[i].hasOverride && before[i].override == after[i].override && before[i].edid == after[i].edid;
	RegDeleteTreeW(HKEY_CURRENT_USER, root.c_str());
	return ok;
}

} // namespace regbackup
