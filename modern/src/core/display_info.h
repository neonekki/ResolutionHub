// Live state of every active display, read from Windows (QueryDisplayConfig, DXGI) on demand.
// Nothing polls: call Refresh() on open and after a driver restart.
#pragma once
#include <string>
#include <vector>

namespace info {

struct Display
{
	std::string id;          // EDID ID as CRU shows it, e.g. BNQ8016 (from the monitor device path)
	std::string name;        // friendly name, e.g. BenQ BL2405
	std::string gpu;         // adapter description, e.g. NVIDIA GeForce RTX 4070
	std::string connection;  // HDMI, DisplayPort, Internal, DVI, VGA, ...
	int width = 0, height = 0;
	double refresh = 0;      // exact, e.g. 239.757
	std::string scaling;     // Identity, Centered, Stretched, Aspect ratio, ...
	int bitsPerColor = 0;    // 0 = unknown
	std::string colorFormat; // RGB, YCbCr 4:4:4, YCbCr 4:2:2, YCbCr 4:2:0
	bool hdrSupported = false, hdrOn = false;
	float peakNits = 0;      // from DXGI (EDID HDR metadata), 0 = unknown
	bool primary = false;
	// VRR as advertised by the EDID: AMD FreeSync or HDMI 2.1 VRR range. 0 = none found.
	int vrrMin = 0, vrrMax = 0;
	std::string vrrSource;   // "FreeSync", "HDMI VRR"
};

const std::vector<Display> &Displays();
void Refresh();
const Display *Find(const std::string &edidId);

// Windows Settings > Display > Graphics > "Variable refresh rate" (DirectX user setting).
bool WindowsVrrSettingOn();

} // namespace info
