// ResolutionHub look for ImGui: three themes (OLED, Windows gray, light), metrics, fonts.
#pragma once
#include "imgui.h"

namespace ui {

enum ThemeModeId
{
	ThemeOled,  // pure black, ResolutionHub blue, no Mica (default)
	ThemeGray,  // Windows dark gray with Mica
	ThemeLight, // Windows light with Mica
};

struct Palette
{
	bool dark, oled, mica;
	ImVec4 background; // window color where nothing is drawn (Mica themes clear to transparent instead)
	ImVec4 accent, accentHover, accentActive, onAccent;
	ImVec4 text, textSecondary, textDisabled, textInvalid, textInvalidComputed;
	ImVec4 layer, layerBorder;
	ImVec4 card, cardBorder;
	ImVec4 control, controlHover, controlActive, controlBorder, controlBorderStrong;
	ImVec4 inputBg, inputBgHover, inputBgActive;
	ImVec4 hoverFill, activeFill;
	ImVec4 sidebarSelected, listSelected, listSelectedHover;
	ImVec4 overlay, panel, success, warning, danger;
	ImVec4 diffAdded, diffRemoved;
};

const Palette &Colors();
float Dpi();                  // 1.0 at 96 DPI
inline float S(float v) { return v * Dpi(); }

extern ImFont *FontBody;         // Segoe UI 16
extern ImFont *FontStrong;       // Segoe UI Semibold 16
extern ImFont *FontSmall;        // Segoe UI Semibold 12 (badges, tags)
extern ImFont *FontTitle;        // Segoe UI Semibold 24
extern ImFont *FontSubtitle;     // Segoe UI Semibold 20
extern ImFont *FontMono;         // Cascadia Mono / Consolas 14
extern ImFont *FontCaptionIcons; // Segoe Fluent Icons 10 (title bar caption buttons)

// Reads system dark mode and accent color, applies the ImGui style for the given DPI scale.
void ApplyTheme(float dpiScale);
void SetThemeMode(int mode); // ThemeModeId; call ApplyTheme and AppApplyWindowTheme after
int ThemeMode();
void SetMica(bool on);       // Mica backdrop for the gray and light themes (OLED never uses it)
// (Re)builds the font atlas for the given DPI scale. The renderer must re-upload it after.
void BuildFonts(float dpiScale);
bool SystemPrefersDark();

} // namespace ui
