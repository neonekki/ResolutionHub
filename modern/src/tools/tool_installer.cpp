// edid-installer sources, compiled inside a namespace. Its display ID and EDID data
// are patched constants in the shipped stub; here they become writable so CRU.exe can
// install any EDID directly.
#include "../../../restart/restart/common.h"
#include <cstring>
#include "tools.h"

namespace tool_installer {
#include "../../../edid-installer/edid-installer/registry.c"
#define const
#include "../../../edid-installer/edid-installer/edid-installer.c"
#undef const
}

int RunEdidInstaller(HINSTANCE instance, wchar_t *cmdLine) { return tool_installer::wWinMain(instance, nullptr, cmdLine, SW_SHOW); }

static bool Load(const char *displayId, const unsigned char *data, int size)
{
	using namespace tool_installer;
	if (std::strlen(displayId) >= sizeof display || size < EDID_BLOCKSIZE || size > (int)sizeof tool_installer::data)
		return false;
	std::strcpy(display, displayId);
	std::memset((void *)tool_installer::data, 0, sizeof tool_installer::data);
	std::memcpy((void *)tool_installer::data, data, size);
	for (int i = 0; i < 4; i++)
		id[i] = data[8 + i];
	return true;
}

int InstallEdid(const char *displayId, const unsigned char *data, int size, bool prompt)
{
	if (!Load(displayId, data, size) || !tool_installer::DisplayExists())
		return 1;
	return tool_installer::InstallEDID(prompt);
}

int ResetEdid(const char *displayId, bool prompt)
{
	static const unsigned char blank[128] = {};
	if (!Load(displayId, blank, sizeof blank) || !tool_installer::DisplayExists())
		return 1;
	return tool_installer::ResetEDID(prompt);
}
