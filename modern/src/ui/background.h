// Animated wireframe web drawn behind the UI: drifting points linked by thin lines,
// brighter and pulled toward the cursor. window.cpp renders it into its own texture
// so panels can show a blurred copy of it (frosted glass).
#pragma once
#include "imgui.h"

namespace ui {

// Advances the simulation to `time` and draws it into `dl` for a surface of `size` pixels.
// `mouse` is in the same pixel space; pass a negative position when the cursor is outside.
void DrawWebBackground(ImDrawList *dl, ImVec2 size, ImVec2 mouse, double time);

// Draws the frosted-glass fill for a panel: blurred background plus `tint`, rounded.
// Falls back to the tint alone when the animated background is off.
void Glass(ImDrawList *dl, ImVec2 a, ImVec2 b, ImVec4 tint, float rounding = 0, ImDrawFlags flags = 0);

} // namespace ui
