#include "display_info.h"
#include <windows.h>
#include <dxgi1_6.h>
#include <cstdio>
#include <cwchar>

#pragma comment(lib, "dxgi.lib")

namespace info {

namespace {

std::vector<Display> displays;

std::string Narrow(const wchar_t *w)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
	std::string s(n ? n - 1 : 0, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
	return s;
}

const char *Connection(DISPLAYCONFIG_VIDEO_OUTPUT_TECHNOLOGY t)
{
	switch (t)
	{
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HDMI: return "HDMI";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EXTERNAL: return "DisplayPort";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DISPLAYPORT_EMBEDDED: return "DisplayPort (internal)";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INTERNAL: return "Internal";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_DVI: return "DVI";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_HD15: return "VGA";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_UDI_EXTERNAL: return "UDI";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_MIRACAST: return "Miracast";
	case DISPLAYCONFIG_OUTPUT_TECHNOLOGY_INDIRECT_WIRED: return "Indirect";

	default: return "Other";
	}
}

const char *Scaling(DISPLAYCONFIG_SCALING s)
{
	switch (s)
	{
	case DISPLAYCONFIG_SCALING_IDENTITY: return "Native";
	case DISPLAYCONFIG_SCALING_CENTERED: return "Centered";
	case DISPLAYCONFIG_SCALING_STRETCHED: return "Stretched";
	case DISPLAYCONFIG_SCALING_ASPECTRATIOCENTEREDMAX: return "Aspect ratio";
	case DISPLAYCONFIG_SCALING_CUSTOM: return "Custom";
	case DISPLAYCONFIG_SCALING_PREFERRED: return "Preferred";
	default: return "";
	}
}

// "\\?\DISPLAY#BNQ8016#5&...": the second segment is the EDID ID CRU uses.
std::string IdFromPath(const wchar_t *path)
{
	const wchar_t *a = wcschr(path, L'#');
	if (!a)
		return "";
	const wchar_t *b = wcschr(a + 1, L'#');
	std::wstring id(a + 1, b ? b : a + 1 + wcslen(a + 1));
	return Narrow(id.c_str());
}

// Reads the EDID Windows has for the monitor (the active one, with overrides applied).
std::vector<unsigned char> ReadEdid(const wchar_t *monitorDevicePath)
{
	// \\?\DISPLAY#ID#INSTANCE#{guid} -> HKLM\SYSTEM\CurrentControlSet\Enum\DISPLAY\ID\INSTANCE\Device Parameters\EDID
	std::wstring path = monitorDevicePath;
	if (path.rfind(L"\\\\?\\", 0) == 0)
		path = path.substr(4);
	size_t guid = path.rfind(L"#{");
	if (guid != std::wstring::npos)
		path = path.substr(0, guid);
	for (wchar_t &ch : path)
		if (ch == L'#')
			ch = L'\\';
	std::wstring key = L"SYSTEM\\CurrentControlSet\\Enum\\" + path + L"\\Device Parameters";
	std::vector<unsigned char> edid(4096);
	DWORD size = (DWORD)edid.size();
	if (RegGetValueW(HKEY_LOCAL_MACHINE, key.c_str(), L"EDID", RRF_RT_REG_BINARY, nullptr, edid.data(), &size) != ERROR_SUCCESS)
		return {};
	edid.resize(size);
	return edid;
}

// VRR range from CTA-861 vendor blocks: AMD FreeSync (OUI 00-00-1A) and HDMI Forum (OUI C4-5D-D8).
void FindVrr(const std::vector<unsigned char> &edid, Display &d)
{
	for (size_t block = 128; block + 128 <= edid.size(); block += 128)
	{
		const unsigned char *b = &edid[block];
		if (b[0] != 0x02 || b[2] < 4)
			continue;
		for (int i = 4; i < b[2] && i < 127;)
		{
			int tag = b[i] >> 5, length = b[i] & 31;
			const unsigned char *p = b + i + 1;
			if (i + 1 + length > 127)
				break;
			if (tag == 3 && length >= 3)
			{
				if (p[0] == 0x1A && p[1] == 0x00 && p[2] == 0x00 && length >= 7)
				{
					d.vrrMin = p[5];
					d.vrrMax = p[6];
					d.vrrSource = "FreeSync";
				}
				else if (p[0] == 0xD8 && p[1] == 0x5D && p[2] == 0xC4 && length >= 10 && !d.vrrMax)
				{
					// HF-VSDB byte 8: VRRmin (6 bits) and VRRmax high bits; byte 9: VRRmax low bits.
					int vmin = p[8] & 0x3F, vmax = ((p[8] & 0xC0) << 2) | p[9];
					if (vmin && vmax)
					{
						d.vrrMin = vmin;
						d.vrrMax = vmax;
						d.vrrSource = "HDMI VRR";
					}
				}
			}
			i += 1 + length;
		}
	}
}

} // namespace

const std::vector<Display> &Displays() { return displays; }

const Display *Find(const std::string &edidId)
{
	for (const Display &d : displays)
		if (_stricmp(d.id.c_str(), edidId.c_str()) == 0)
			return &d;
	return nullptr;
}

bool WindowsVrrSettingOn()
{
	wchar_t value[512] = L"";
	DWORD size = sizeof value;
	if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\DirectX\\UserGpuPreferences", L"DirectXUserGlobalSettings", RRF_RT_REG_SZ, nullptr, value, &size) != ERROR_SUCCESS)
		return false;
	return wcsstr(value, L"VRROptimizeEnable=1") != nullptr;
}

void Refresh()
{
	displays.clear();
	UINT32 pathCount = 0, modeCount = 0;
	if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &pathCount, &modeCount) != ERROR_SUCCESS)
		return;
	std::vector<DISPLAYCONFIG_PATH_INFO> paths(pathCount);
	std::vector<DISPLAYCONFIG_MODE_INFO> modes(modeCount);
	if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &pathCount, paths.data(), &modeCount, modes.data(), nullptr) != ERROR_SUCCESS)
		return;
	paths.resize(pathCount);

	// GPU names and HDR peak luminance by adapter LUID / GDI device name, from DXGI.
	struct Output
	{
		LUID luid;
		std::wstring device;
		float maxLuminance;
	};
	std::vector<std::pair<LUID, std::string>> gpus;
	std::vector<Output> outputs;
	IDXGIFactory1 *factory = nullptr;
	if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory))))
	{
		IDXGIAdapter1 *adapter;
		for (UINT a = 0; factory->EnumAdapters1(a, &adapter) != DXGI_ERROR_NOT_FOUND; a++)
		{
			DXGI_ADAPTER_DESC1 desc;
			adapter->GetDesc1(&desc);
			gpus.push_back({desc.AdapterLuid, Narrow(desc.Description)});
			IDXGIOutput *output;
			for (UINT o = 0; adapter->EnumOutputs(o, &output) != DXGI_ERROR_NOT_FOUND; o++)
			{
				IDXGIOutput6 *output6;
				if (SUCCEEDED(output->QueryInterface(IID_PPV_ARGS(&output6))))
				{
					DXGI_OUTPUT_DESC1 d1;
					if (SUCCEEDED(output6->GetDesc1(&d1)))
						outputs.push_back({desc.AdapterLuid, d1.DeviceName, d1.MaxLuminance});
					output6->Release();
				}
				output->Release();
			}
			adapter->Release();
		}
		factory->Release();
	}

	for (const DISPLAYCONFIG_PATH_INFO &path : paths)
	{
		Display d;
		DISPLAYCONFIG_TARGET_DEVICE_NAME target = {};
		target.header = {DISPLAYCONFIG_DEVICE_INFO_GET_TARGET_NAME, sizeof target, path.targetInfo.adapterId, path.targetInfo.id};
		if (DisplayConfigGetDeviceInfo(&target.header) == ERROR_SUCCESS)
		{
			d.name = Narrow(target.monitorFriendlyDeviceName);
			d.id = IdFromPath(target.monitorDevicePath);
			d.connection = Connection(target.outputTechnology);
			FindVrr(ReadEdid(target.monitorDevicePath), d);
		}
		if (path.targetInfo.refreshRate.Denominator)
			d.refresh = (double)path.targetInfo.refreshRate.Numerator / path.targetInfo.refreshRate.Denominator;
		d.scaling = Scaling(path.targetInfo.scaling);

		UINT32 sourceMode = path.sourceInfo.modeInfoIdx;
		if (sourceMode < modes.size() && modes[sourceMode].infoType == DISPLAYCONFIG_MODE_INFO_TYPE_SOURCE)
		{
			d.width = modes[sourceMode].sourceMode.width;
			d.height = modes[sourceMode].sourceMode.height;
			d.primary = modes[sourceMode].sourceMode.position.x == 0 && modes[sourceMode].sourceMode.position.y == 0;
		}

		DISPLAYCONFIG_GET_ADVANCED_COLOR_INFO color = {};
		color.header = {DISPLAYCONFIG_DEVICE_INFO_GET_ADVANCED_COLOR_INFO, sizeof color, path.targetInfo.adapterId, path.targetInfo.id};
		if (DisplayConfigGetDeviceInfo(&color.header) == ERROR_SUCCESS)
		{
			d.hdrSupported = color.advancedColorSupported;
			d.hdrOn = color.advancedColorEnabled;
			d.bitsPerColor = color.bitsPerColorChannel;
			const char *formats[] = {"RGB", "YCbCr 4:4:4", "YCbCr 4:2:2", "YCbCr 4:2:0", "Intensity"};
			d.colorFormat = color.colorEncoding <= 4 ? formats[color.colorEncoding] : "";
		}

		DISPLAYCONFIG_SOURCE_DEVICE_NAME source = {};
		source.header = {DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME, sizeof source, path.sourceInfo.adapterId, path.sourceInfo.id};
		if (DisplayConfigGetDeviceInfo(&source.header) == ERROR_SUCCESS)
			for (const Output &o : outputs)
				if (o.device == source.viewGdiDeviceName)
					d.peakNits = o.maxLuminance;
		for (auto &g : gpus)
			if (g.first.LowPart == path.targetInfo.adapterId.LowPart && g.first.HighPart == path.targetInfo.adapterId.HighPart)
				d.gpu = g.second;
		displays.push_back(d);
	}
}

} // namespace info
