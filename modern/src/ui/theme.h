// ResolutionHub look for ImGui: the neonekki palette (light, dark, OLED), metrics, fonts.
#pragma once
#include "imgui.h"

namespace ui {

enum ThemeModeId
{
	ThemeOled,   // pure black, no Mica
	ThemeDark,   // Windows dark with Mica
	ThemeLight,  // Windows light with Mica
	ThemeSystem, // follows Windows: light, dark, or OLED when the taskbar is black (default)
};

struct Palette
{
	bool dark, oled, mica;
	ImVec4 background; // title bar and sidebar (Mica themes clear to transparent instead)
	ImVec4 accent, accentHover, accentActive, onAccent;
	ImVec4 text, textSecondary, textDisabled /* tertiary text */, textInvalid, textInvalidComputed;
	ImVec4 layer, layerBorder;
	ImVec4 card, cardHover, cardBorder;
	ImVec4 control, controlHover, controlActive, controlBorder, controlBorderStrong;
	ImVec4 inputBg, inputBgHover, inputBgActive;
	ImVec4 hoverFill, activeFill;
	ImVec4 sidebarSelected, listSelected, listSelectedHover;
	ImVec4 overlay, panel, success, warning, danger;
	ImVec4 diffAdded;
};

const Palette &Colors();
float Dpi();                  // 1.0 at 96 DPI
inline float S(float v) { return v * Dpi(); }

extern ImFont *FontBody;         // Segoe UI 13, with 16 px icons
extern ImFont *FontStrong;       // Segoe UI Semibold 13, with 16 px icons
extern ImFont *FontNav;          // Segoe UI 13.5 (sidebar)
extern ImFont *FontSmall;        // Segoe UI 12 (captions, badges, tags)
extern ImFont *FontTitle;        // Segoe UI Semibold 24
extern ImFont *FontSubtitle;     // Segoe UI Semibold 20
extern ImFont *FontMono;         // Cascadia Mono / Consolas 13
extern ImFont *FontCaptionIcons; // Segoe Fluent Icons 10 (title bar caption buttons)

// Builds the palette for the current mode and applies the ImGui style for the given DPI scale. Needs BuildFonts first.
void ApplyTheme(float dpiScale);
void SetThemeMode(int mode); // ThemeModeId; call ApplyTheme and AppApplyWindowTheme after
void SetMica(bool on);       // Mica backdrop for the dark and light themes (OLED never uses it)
// (Re)builds the font atlas for the given DPI scale. The renderer must re-upload it after.
void BuildFonts(float dpiScale);
// What "System" means for these Windows settings. palette is the AccentPalette value, empty when missing.
int ResolveSystemTheme(unsigned long appsLight, unsigned long systemLight, unsigned long colorPrevalence, const unsigned char *palette, unsigned long paletteSize);

// Offset that puts text in `other` on the same baseline as text in `ref` drawn at the same top.
float BaselineOffset(ImFont *ref, ImFont *other);

void DrawAppIcon(ImDrawList *dl, ImVec2 pos);                // 20 px
void DrawGitHubMark(ImDrawList *dl, ImVec2 pos, ImU32 color); // 16 px

} // namespace ui
