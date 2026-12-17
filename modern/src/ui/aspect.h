// Shared aspect ratio helper (Scaled resolutions workspace and Detailed Resolution editor).
#pragma once
#include <functional>

// Pick a ratio and edit width or height (the other recomputes to match, rounded to even).
// Shows how the resolution sits stretched or letterboxed on the native panel.
// Returns true with *outW / *outH when the action button (`action`, e.g. "Add" or "Use") is pressed.
bool AspectHelper(const char *id, int nativeW, int nativeH, const char *action,
                  const std::function<bool(int, int)> &canAct, const char *note,
                  int *outW, int *outH);
