// restart.exe sources, compiled unchanged inside a namespace.
#include "../../../restart/restart/common.h"
#include "tools.h"

namespace tool_restart {
#include "../../../restart/restart/registry.c"
#include "../../../restart/restart/process.c"
#include "../../../restart/restart/winpos.c"
#include "../../../restart/restart/restart.c"
}

int RunRestart(HINSTANCE instance, wchar_t *cmdLine) { return tool_restart::wWinMain(instance, nullptr, cmdLine, SW_SHOW); }
