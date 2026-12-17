#include "theme.h"
#include <windows.h>
#include <string>

namespace ui {

ImFont *FontBody, *FontStrong, *FontSmall, *FontTitle, *FontSubtitle, *FontMono, *FontCaptionIcons;
static Palette palette;
static float dpi = 1;
static int mode = ThemeOled;
static bool micaWanted = true;

void SetMica(bool on) { micaWanted = on; }

void SetThemeMode(int m) { mode = m >= ThemeOled && m <= ThemeLight ? m : ThemeOled; }
int ThemeMode() { return mode; }

const Palette &Colors() { return palette; }
float Dpi() { return dpi; }

static DWORD ReadDword(HKEY root, const wchar_t *path, const wchar_t *name, DWORD fallback)
{
	DWORD value, size = sizeof value;
	if (RegGetValueW(root, path, name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS)
		return value;
	return fallback;
}

bool SystemPrefersDark()
{
	return ReadDword(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", 1) == 0;
}

static ImVec4 Rgba(int r, int g, int b, float a = 1) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, a); }
static ImVec4 Mix(ImVec4 a, ImVec4 b, float t) { return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t); }
static ImVec4 Alpha(ImVec4 c, float a) { return ImVec4(c.x, c.y, c.z, a); }
static float Luma(ImVec4 c) { return 0.299f * c.x + 0.587f * c.y + 0.114f * c.z; }

static void BuildPalette()
{
	Palette &p = palette;
	p.dark = mode != ThemeLight;
	p.oled = mode == ThemeOled;
	p.mica = mode != ThemeOled && micaWanted;

	// ResolutionHub blue in every theme.
	ImVec4 accent = Rgba(56, 118, 255);
	ImVec4 white(1, 1, 1, 1), black(0, 0, 0, 1);

	if (p.dark)
	{
		p.accent = Mix(accent, white, 0.12f);
		p.accentHover = Alpha(p.accent, 0.90f);
		p.accentActive = Alpha(p.accent, 0.80f);
		p.onAccent = Luma(p.accent) > 0.55f ? Alpha(black, 0.90f) : white;
		p.text = white;
		p.textSecondary = Alpha(white, 0.70f);
		p.textDisabled = Alpha(white, 0.36f);
		p.textInvalid = Rgba(255, 153, 164);
		p.textInvalidComputed = Rgba(255, 153, 164, 0.60f);
		p.layer = Rgba(58, 58, 58, 0.30f);
		p.layerBorder = Alpha(white, 0.065f);
		p.card = Alpha(white, 0.051f);
		p.cardBorder = Alpha(white, 0.075f);
		p.control = Alpha(white, 0.060f);
		p.controlHover = Alpha(white, 0.095f);
		p.controlActive = Alpha(white, 0.040f);
		p.controlBorder = Alpha(white, 0.095f);
		p.controlBorderStrong = Alpha(white, 0.26f);
		p.inputBg = Alpha(black, 0.22f);
		p.inputBgHover = Alpha(white, 0.055f);
		p.inputBgActive = Alpha(black, 0.36f);
		p.hoverFill = Alpha(white, 0.055f);
		p.activeFill = Alpha(white, 0.035f);
		p.sidebarSelected = Alpha(white, 0.065f);
		p.listSelected = Alpha(white, 0.075f);
		p.listSelectedHover = Alpha(white, 0.105f);
		p.overlay = Alpha(black, 0.45f);
		p.panel = Rgba(36, 36, 36);
		p.success = Rgba(108, 203, 95);
		p.warning = Rgba(252, 225, 0);
		p.danger = Rgba(255, 153, 164);
		p.diffAdded = Rgba(108, 203, 95, 0.28f);
		p.diffRemoved = Rgba(255, 99, 99, 0.28f);
	}
	else
	{
		p.accent = Mix(accent, black, 0.18f);
		p.accentHover = Alpha(p.accent, 0.90f);
		p.accentActive = Alpha(p.accent, 0.80f);
		p.onAccent = Luma(p.accent) > 0.55f ? Alpha(black, 0.90f) : white;
		p.text = Alpha(black, 0.895f);
		p.textSecondary = Alpha(black, 0.70f);
		p.textDisabled = Alpha(black, 0.36f);
		p.textInvalid = Rgba(196, 43, 28);
		p.textInvalidComputed = Rgba(196, 43, 28, 0.55f);
		p.layer = Alpha(white, 0.50f);
		p.layerBorder = Alpha(black, 0.075f);
		p.card = Alpha(white, 0.78f);
		p.cardBorder = Alpha(black, 0.085f);
		p.control = Alpha(white, 0.92f);
		p.controlHover = Alpha(black, 0.045f);
		p.controlActive = Alpha(black, 0.085f);
		p.controlBorder = Alpha(black, 0.14f);
		p.controlBorderStrong = Alpha(black, 0.34f);
		p.inputBg = Alpha(white, 0.96f);
		p.inputBgHover = Rgba(250, 250, 250, 0.98f);
		p.inputBgActive = white;
		p.hoverFill = Alpha(black, 0.042f);
		p.activeFill = Alpha(black, 0.075f);
		p.sidebarSelected = Alpha(black, 0.055f);
		p.listSelected = Alpha(black, 0.055f);
		p.listSelectedHover = Alpha(black, 0.085f);
		p.overlay = Alpha(black, 0.28f);
		p.panel = Rgba(243, 243, 243);
		p.success = Rgba(15, 123, 15);
		p.warning = Rgba(157, 93, 0);
		p.danger = Rgba(196, 43, 28);
		p.diffAdded = Rgba(15, 123, 15, 0.20f);
		p.diffRemoved = Rgba(196, 43, 28, 0.20f);
	}

	if (p.oled)
	{
		// Black and white: pure black base, white accents, faint white glass so OLED pixels stay mostly off.
		ImVec4 tint = white;
		p.accent = Rgba(240, 240, 240);
		p.accentHover = Rgba(255, 255, 255);
		p.accentActive = Rgba(200, 200, 200);
		p.onAccent = black;
		p.layer = Rgba(0, 0, 0, 0);
		p.layerBorder = Alpha(tint, 0.10f);
		p.card = Rgba(10, 10, 10, 0.60f);
		p.cardBorder = Alpha(tint, 0.16f);
		p.control = Alpha(tint, 0.07f);
		p.controlHover = Alpha(tint, 0.13f);
		p.controlActive = Alpha(tint, 0.05f);
		p.controlBorder = Alpha(tint, 0.18f);
		p.controlBorderStrong = Alpha(tint, 0.40f);
		p.inputBg = Rgba(0, 0, 0, 0.75f);
		p.inputBgHover = Rgba(8, 12, 24, 0.85f);
		p.inputBgActive = black;
		p.hoverFill = Alpha(tint, 0.08f);
		p.activeFill = Alpha(tint, 0.05f);
		p.sidebarSelected = Alpha(tint, 0.12f);
		p.listSelected = Alpha(tint, 0.16f);
		p.listSelectedHover = Alpha(tint, 0.22f);
		p.overlay = Rgba(0, 0, 0, 0.65f);
		p.panel = Rgba(6, 6, 6);
	}
	p.background = p.oled ? black : p.dark ? Rgba(32, 32, 32) : Rgba(243, 243, 243);
}

void ApplyTheme(float dpiScale)
{
	dpi = dpiScale;
	BuildPalette();
	const Palette &p = palette;

	ImGuiStyle &s = ImGui::GetStyle();
	s = ImGuiStyle();
	s.WindowPadding = ImVec2(16, 16);
	s.FramePadding = ImVec2(12, 8);
	s.ItemSpacing = ImVec2(8, 8);
	s.ItemInnerSpacing = ImVec2(8, 4);
	s.CellPadding = ImVec2(8, 4);
	s.IndentSpacing = 16;
	s.ScrollbarSize = 12;
	s.GrabMinSize = 12;
	s.WindowBorderSize = 0;
	s.ChildBorderSize = 1;
	s.PopupBorderSize = 1;
	s.FrameBorderSize = 1;
	s.WindowRounding = 14;
	s.ChildRounding = 14;
	s.FrameRounding = 8;
	s.PopupRounding = 12;
	s.ScrollbarRounding = 8;
	s.GrabRounding = 8;
	s.TabRounding = 8;
	s.TabBarOverlineSize = 2;
	s.ButtonTextAlign = ImVec2(0.5f, 0.5f);
	s.SelectableTextAlign = ImVec2(0, 0.5f);
	s.DisabledAlpha = 0.42f;
	s.ScaleAllSizes(dpiScale);

	ImVec4 *c = s.Colors;
	ImVec4 clear(0, 0, 0, 0);
	ImVec4 popup = p.oled ? Rgba(10, 10, 10) : p.dark ? Rgba(44, 44, 44) : Rgba(252, 252, 252);
	c[ImGuiCol_Text] = p.text;
	c[ImGuiCol_TextDisabled] = p.textDisabled;
	c[ImGuiCol_WindowBg] = clear;
	c[ImGuiCol_ChildBg] = clear;
	c[ImGuiCol_PopupBg] = popup;
	c[ImGuiCol_Border] = p.controlBorder;
	c[ImGuiCol_BorderShadow] = clear;
	c[ImGuiCol_FrameBg] = p.inputBg;
	c[ImGuiCol_FrameBgHovered] = p.inputBgHover;
	c[ImGuiCol_FrameBgActive] = p.inputBgActive;
	c[ImGuiCol_TitleBg] = clear;
	c[ImGuiCol_TitleBgActive] = clear;
	c[ImGuiCol_TitleBgCollapsed] = clear;
	c[ImGuiCol_MenuBarBg] = clear;
	c[ImGuiCol_ScrollbarBg] = clear;
	c[ImGuiCol_ScrollbarGrab] = Alpha(p.text, 0.24f);
	c[ImGuiCol_ScrollbarGrabHovered] = Alpha(p.text, 0.40f);
	c[ImGuiCol_ScrollbarGrabActive] = Alpha(p.text, 0.52f);
	c[ImGuiCol_CheckMark] = p.accent;
	c[ImGuiCol_SliderGrab] = p.accent;
	c[ImGuiCol_SliderGrabActive] = p.accentActive;
	c[ImGuiCol_Button] = p.control;
	c[ImGuiCol_ButtonHovered] = p.controlHover;
	c[ImGuiCol_ButtonActive] = p.controlActive;
	c[ImGuiCol_Header] = p.listSelected;
	c[ImGuiCol_HeaderHovered] = p.hoverFill;
	c[ImGuiCol_HeaderActive] = p.activeFill;
	c[ImGuiCol_Separator] = p.layerBorder;
	c[ImGuiCol_SeparatorHovered] = p.accent;
	c[ImGuiCol_SeparatorActive] = p.accent;
	c[ImGuiCol_ResizeGrip] = clear;
	c[ImGuiCol_ResizeGripHovered] = clear;
	c[ImGuiCol_ResizeGripActive] = clear;
	c[ImGuiCol_Tab] = clear;
	c[ImGuiCol_TabHovered] = p.hoverFill;
	c[ImGuiCol_TabSelected] = p.card;
	c[ImGuiCol_TabSelectedOverline] = p.accent;
	c[ImGuiCol_TabDimmed] = clear;
	c[ImGuiCol_TabDimmedSelected] = p.card;
	c[ImGuiCol_TabDimmedSelectedOverline] = clear;
	c[ImGuiCol_PlotHistogram] = p.accent;
	c[ImGuiCol_PlotHistogramHovered] = p.accentHover;
	c[ImGuiCol_TableHeaderBg] = p.card;
	c[ImGuiCol_TableBorderStrong] = p.layerBorder;
	c[ImGuiCol_TableBorderLight] = p.layerBorder;
	c[ImGuiCol_TableRowBg] = clear;
	c[ImGuiCol_TableRowBgAlt] = Alpha(p.text, 0.025f);
	c[ImGuiCol_TextSelectedBg] = Alpha(p.accent, 0.35f);
	c[ImGuiCol_DragDropTarget] = p.accent;
	c[ImGuiCol_NavCursor] = p.accent;
	c[ImGuiCol_ModalWindowDimBg] = p.overlay;
}

static std::string FontPath(const char *file)
{
	char dir[MAX_PATH];
	GetWindowsDirectoryA(dir, MAX_PATH);
	return std::string(dir) + "\\Fonts\\" + file;
}

static std::string IconFontPath()
{
	std::string path = FontPath("SegoeIcons.ttf");
	if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		path = FontPath("segmdl2.ttf");
	return path;
}

static ImFont *AddFont(const char *file, const char *fallback, float size, bool icons, bool centerSegoe = true)
{
	ImGuiIO &io = ImGui::GetIO();
	ImFontConfig config;
	config.OversampleH = 2;
	config.OversampleV = 2;
	config.PixelSnapH = true;
	// Segoe UI caps sit slightly below the midpoint of its stb_truetype ascent+descent box;
	// nudge up 5% so text is geometrically centered in buttons, inputs and badges.
	if (centerSegoe)
		config.GlyphOffset = ImVec2(0, -size * 0.05f);
	std::string path = FontPath(file);
	if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		path = FontPath(fallback);
	static const ImWchar text[] = {0x0020, 0x00FF, 0x2010, 0x2027, 0x2030, 0x205E, 0x2190, 0x21FF, 0x2200, 0x22FF, 0};
	ImFont *font = io.Fonts->AddFontFromFileTTF(path.c_str(), size, &config, text);
	if (!font)
		return io.Fonts->AddFontDefault();

	if (icons)
	{
		// Merge Segoe Fluent Icons sized to balance with text caps and centered on the same axis.
		static const ImWchar range[] = {0xE700, 0xF8FF, 0};
		ImFontConfig merge;
		merge.MergeMode = true;
		merge.OversampleH = 2;
		merge.OversampleV = 2;
		merge.PixelSnapH = true;
		merge.GlyphOffset = ImVec2(0, size * 0.095f);
		std::string iconPath = IconFontPath();
		if (GetFileAttributesA(iconPath.c_str()) != INVALID_FILE_ATTRIBUTES)
			io.Fonts->AddFontFromFileTTF(iconPath.c_str(), size * 0.80f, &merge, range);
	}
	return font;
}

static ImFont *AddIconOnlyFont(float size, ImFont *fallback)
{
	std::string iconPath = IconFontPath();
	if (GetFileAttributesA(iconPath.c_str()) == INVALID_FILE_ATTRIBUTES)
		return fallback;
	ImGuiIO &io = ImGui::GetIO();
	static const ImWchar range[] = {0xE700, 0xF8FF, 0};
	ImFontConfig config;
	config.OversampleH = 2;
	config.OversampleV = 2;
	config.PixelSnapH = true;
	ImFont *font = io.Fonts->AddFontFromFileTTF(iconPath.c_str(), size, &config, range);
	return font ? font : fallback;
}

void BuildFonts(float dpiScale)
{
	ImGuiIO &io = ImGui::GetIO();
	io.Fonts->Clear();
	FontBody = AddFont("SegUIVar.ttf", "segoeui.ttf", 16 * dpiScale, true); // Segoe UI Variable (default instance: regular)
	FontStrong = AddFont("seguisb.ttf", "segoeui.ttf", 16 * dpiScale, true);
	FontSmall = AddFont("seguisb.ttf", "segoeui.ttf", 12 * dpiScale, false);
	FontSubtitle = AddFont("seguisb.ttf", "segoeui.ttf", 20 * dpiScale, true);
	FontTitle = AddFont("seguisb.ttf", "segoeui.ttf", 24 * dpiScale, true);
	FontMono = AddFont("CascadiaMono.ttf", "consola.ttf", 14 * dpiScale, false, false);
	FontCaptionIcons = AddIconOnlyFont(10 * dpiScale, FontBody);
	io.FontDefault = FontBody;
	io.Fonts->Build();
}

} // namespace ui
