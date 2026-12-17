// reset-all.exe sources, compiled unchanged inside a namespace.
#include "../../../restart/restart/common.h"
#include "tools.h"

namespace tool_resetall {
#include "../../../reset-all/reset-all/registry.c"
#include "../../../reset-all/reset-all/reset-all.c"
}

int RunResetAll(HINSTANCE instance, wchar_t *cmdLine) { return tool_resetall::wWinMain(instance, nullptr, cmdLine, SW_SHOW); }
