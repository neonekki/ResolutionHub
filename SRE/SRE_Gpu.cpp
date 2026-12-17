// Includes ////////////////////////////////////////////////////////////////

#include "SRE.h"

// Constants ///////////////////////////////////////////////////////////////

namespace SRE
{
	const GUID GUID_DEVINTERFACE_DISPLAY_ADAPTER = {0x5B45201D, 0xF2F2, 0x4F3B, {0x85, 0xBB, 0x30, 0xFF, 0x1F, 0x95, 0x35, 0x99}};
}

// Functions ///////////////////////////////////////////////////////////////

SRE::Gpu::Gpu() :
	type(GpuType::Invalid),
	active(false),
	backupExists(false)
{
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::operator<(const Gpu &other) const
{
	if (active && !other.active)
		return true;

	if (!active && other.active)
		return false;

	if (name.compare(other.name) < 0)
		return true;

	if (name.compare(other.name) > 0)
		return false;

	if (id.compare(other.id) < 0)
		return true;

	if (id.compare(other.id) > 0)
		return false;

	return false;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::operator>(const Gpu &other) const
{
	return other < *this;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::operator<=(const Gpu &other) const
{
	return !(other < *this);
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::operator>=(const Gpu &other) const
{
	return !(*this < other);
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::Load(const std::wstring &id)
{
	if (id.empty())
		return false;

	HDEVINFO devices = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_DISPLAY_ADAPTER, id.c_str(), nullptr, DIGCF_DEVICEINTERFACE | DIGCF_PRESENT);

	if (devices == INVALID_HANDLE_VALUE)
		return false;

	SP_DEVINFO_DATA device = {sizeof device};
	active = SetupDiEnumDeviceInfo(devices, 0, &device);

	if (!active)
	{
		SetupDiDestroyDeviceInfoList(devices);
		devices = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_DISPLAY_ADAPTER, id.c_str(), nullptr, DIGCF_DEVICEINTERFACE);

		if (devices == INVALID_HANDLE_VALUE)
			return false;

		if (!SetupDiEnumDeviceInfo(devices, 0, &device))
		{
			SetupDiDestroyDeviceInfoList(devices);
			return false;
		}
	}

	HKEY hkey = SetupDiOpenDevRegKey(devices, &device, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_QUERY_VALUE);
	SetupDiDestroyDeviceInfoList(devices);

	if (!hkey)
		return false;

	Registry registry(hkey);

	if (!registry.GetString(L"DriverDesc", name))
		return false;

	std::wstring provider;

	if (!registry.GetString(L"ProviderName", provider))
		return false;

	this->id = id;

	if (provider.compare(L"Advanced Micro Devices, Inc.") == 0 || provider.compare(L"ATI Technologies Inc.") == 0)
		return LoadAmd(registry);

	if (provider.compare(L"NVIDIA") == 0)
		return LoadNvidia(registry);

	return false;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::IsSaved() const
{
	return resolutionList == savedResolutionList;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::Save()
{
	if (type == GpuType::Invalid)
		return false;

	if (id.empty())
		return false;

	if (IsSaved())
		return true;

	HDEVINFO devices = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_DISPLAY_ADAPTER, id.c_str(), nullptr, DIGCF_DEVICEINTERFACE);

	if (devices == INVALID_HANDLE_VALUE)
		return false;

	SP_DEVINFO_DATA device = {sizeof device};

	if (!SetupDiEnumDeviceInfo(devices, 0, &device))
	{
		SetupDiDestroyDeviceInfoList(devices);
		return false;
	}

	HKEY hkey = SetupDiOpenDevRegKey(devices, &device, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_SET_VALUE);
	SetupDiDestroyDeviceInfoList(devices);

	if (!hkey)
		return false;

	Registry registry(hkey);

	switch (type)
	{
		case GpuType::Amd:
			return SaveAmd(registry);

		case GpuType::Nvidia:
			return SaveNvidia(registry);

		default:
			return false;
	}
}

////////////////////////////////////////////////////////////////////////////

SRE::GpuType SRE::Gpu::GetType() const
{
	return type;
}

////////////////////////////////////////////////////////////////////////////

std::wstring SRE::Gpu::GetId() const
{
	return id;
}

////////////////////////////////////////////////////////////////////////////

std::wstring SRE::Gpu::GetName() const
{
	return name;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::IsActive() const
{
	return active;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::IsModified() const
{
	return backupExists;
}

////////////////////////////////////////////////////////////////////////////

SRE::ResolutionList SRE::Gpu::GetResolutionList() const
{
	return resolutionList;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::SetResolutionList(const ResolutionList &resolutionList)
{
	this->resolutionList = resolutionList;
	return true;
}

////////////////////////////////////////////////////////////////////////////

SRE::ResolutionList SRE::Gpu::GetSavedResolutionList() const
{
	return savedResolutionList;
}

////////////////////////////////////////////////////////////////////////////

SRE::ResolutionList SRE::Gpu::GetDefaultResolutionList() const
{
	return defaultResolutionList;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::LoadAmdModes(const Registry &registry, const std::wstring &name, std::basic_string<unsigned char> &modes) const
{
	std::basic_string<unsigned char> value;

	if (registry.GetBinary(name, value))
		modes = value.substr(0, value.size() / 8 * 8);
	else
		modes.clear();

	int index = 1;

	while (index <= 20)
	{
		if (registry.GetBinary(name + std::to_wstring(index), value))
			modes += value.substr(0, value.size() / 8 * 8);

		++index;
	}

	while (registry.GetBinary(name + std::to_wstring(index), value))
	{
		modes += value.substr(0, value.size() / 8 * 8);
		++index;
	}

	return true;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::LoadAmd(const Registry &registry)
{
	std::basic_string<unsigned char> modes;
	std::basic_string<unsigned char> restrictedModes;
	LoadAmdModes(registry, L"DALNonStandardModesBCD", modes);
	LoadAmdModes(registry, L"DALRestrictedModesBCD", restrictedModes);
	resolutionList.SetAmdModes(modes);
	resolutionList.DeleteAmdModes(restrictedModes);
	savedResolutionList = resolutionList;

	if (registry.GetBinary(L"DALNonStandardModesBCD.bak", amdBackup))
	{
		defaultResolutionList.SetAmdModes(amdBackup);

		if (registry.GetBinary(L"DALRestrictedModesBCD.bak", amdRestrictedBackup))
			defaultResolutionList.DeleteAmdModes(amdRestrictedBackup);
		else
			amdRestrictedBackup.clear();

		backupExists = true;
	}
	else
	{
		defaultResolutionList = resolutionList;
		amdBackup = modes;
		amdRestrictedBackup = restrictedModes;
		backupExists = false;
	}

	type = GpuType::Amd;
	return true;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::LoadNvidia(const Registry &registry)
{
	std::wstring modes;
	registry.GetString(L"NV_Modes", modes);
	resolutionList.SetNvidiaModes(modes);
	savedResolutionList = resolutionList;

	if (registry.GetString(L"NV_Modes.bak", nvidiaBackup))
	{
		defaultResolutionList.SetNvidiaModes(nvidiaBackup);
		backupExists = true;
	}
	else
	{
		defaultResolutionList = resolutionList;
		nvidiaBackup = modes;
		backupExists = false;
	}

	type = GpuType::Nvidia;
	return true;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::SaveAmdModes(const Registry &registry, const std::wstring &name, const std::basic_string<unsigned char> &modes) const
{
	int size;
	int start;

	if (modes.size() <= 1280)
	{
		size = 64;
		start = 0;

		registry.DeleteValue(name);
	}
	else
	{
		size = 128;
		start = size;

		if (!registry.SetBinary(name, modes.substr(0, size)))
			return false;
	}

	int index = 1;

	for (unsigned offset = start; offset < modes.size(); offset += size)
	{
		if (!registry.SetBinary(name + std::to_wstring(index), modes.substr(offset, size)))
			return false;

		++index;
	}

	while (index <= 20)
	{
		registry.DeleteValue(name + std::to_wstring(index));
		++index;
	}

	while (registry.DeleteValue(name + std::to_wstring(index)))
		++index;

	return true;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::SaveAmd(const Registry &registry)
{
	if (resolutionList == defaultResolutionList)
	{
		if (backupExists)
		{
			if (!SaveAmdModes(registry, L"DALNonStandardModesBCD", amdBackup))
				return false;

			if (!SaveAmdModes(registry, L"DALRestrictedModesBCD", amdRestrictedBackup))
				return false;

			if (!registry.DeleteValue(L"DALNonStandardModesBCD.bak"))
				return false;

			if (!registry.DeleteValue(L"DALRestrictedModesBCD.bak"))
				return false;

			backupExists = false;
		}
	}
	else
	{
		if (!backupExists)
		{
			if (!registry.SetBinary(L"DALNonStandardModesBCD.bak", amdBackup))
				return false;

			if (!registry.SetBinary(L"DALRestrictedModesBCD.bak", amdRestrictedBackup))
				return false;

			backupExists = true;
		}

		if (!SaveAmdModes(registry, L"DALNonStandardModesBCD", resolutionList.GetAmdModes()))
			return false;

		if (!SaveAmdModes(registry, L"DALRestrictedModesBCD", resolutionList.GetAmdRestrictedModes()))
			return false;
	}

	savedResolutionList = resolutionList;
	return true;
}

////////////////////////////////////////////////////////////////////////////

bool SRE::Gpu::SaveNvidia(const Registry &registry)
{
	if (resolutionList == defaultResolutionList)
	{
		if (backupExists)
		{
			if (!nvidiaBackup.empty())
			{
				if (!registry.SetString(L"NV_Modes", nvidiaBackup, REG_MULTI_SZ))
					return false;
			}
			else
			{
				if (!registry.DeleteValue(L"NV_Modes"))
					return false;
			}

			if (!registry.DeleteValue(L"NV_Modes.bak"))
				return false;

			backupExists = false;
		}
	}
	else
	{
		if (!backupExists)
		{
			if (!registry.SetString(L"NV_Modes.bak", nvidiaBackup, REG_MULTI_SZ))
				return false;

			backupExists = true;
		}

		if (!registry.SetString(L"NV_Modes", resolutionList.GetNvidiaModes(), REG_MULTI_SZ))
			return false;
	}

	savedResolutionList = resolutionList;
	return true;
}

////////////////////////////////////////////////////////////////////////////
