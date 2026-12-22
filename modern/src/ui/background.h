// Animated wireframe web drawn behind the OLED theme: faint drifting points linked by thin
// lines that lean toward the cursor. Cards sit opaque on top.
#pragma once
#include "imgui.h"

namespace ui {

// Advances the simulation to `time` and draws it into `dl` for a surface of `size` pixels.
// `mouse` is in the same pixel space; pass a negative position when the cursor is outside.
void DrawWebBackground(ImDrawList *dl, ImVec2 size, ImVec2 mouse, double time);

} // namespace ui
