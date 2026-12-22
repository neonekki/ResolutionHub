// restart.exe sources, compiled unchanged inside a namespace.
#include "../../../restart/restart/common.h"
#include "tools.h"

namespace tool_restart {
#include "../../../restart/restart/registry.c"
#include "../../../restart/restart/process.c"
#include "../../../restart/restart/winpos.c"
#include "../../../restart/restart/restart.c"
}

int RunRestartSilent()
{
	using namespace tool_restart;
	WaitForDesktop();
	if (!StopDriver())
		return 1;
	// The driver is disabled now, so a failed start must be retried.
	for (int attempt = 0; attempt < 5; attempt++)
	{
		if (StartDriver())
			return FinishRestart();
		Sleep(1000);
	}
	return 1;
}

int RunRestart(HINSTANCE instance, wchar_t *cmdLine) { return tool_restart::wWinMain(instance, nullptr, cmdLine, SW_SHOW); }
