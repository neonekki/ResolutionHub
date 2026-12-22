#include "theme.h"
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include "imgui_internal.h"

#pragma comment(lib, "comctl32.lib")

namespace ui {

ImFont *FontBody, *FontStrong, *FontNav, *FontSmall, *FontTitle, *FontSubtitle, *FontMono, *FontCaptionIcons;
static Palette palette;
static float dpi = 1;
static int mode = ThemeSystem;
static bool micaWanted = true;
static ImVec2 appIconUv0, appIconUv1;

void SetMica(bool on) { micaWanted = on; }

void SetThemeMode(int m) { mode = m; }

const Palette &Colors() { return palette; }
float Dpi() { return dpi; }

int ResolveSystemTheme(unsigned long appsLight, unsigned long systemLight, unsigned long colorPrevalence, const unsigned char *accent, unsigned long accentSize)
{
	if (appsLight)
		return ThemeLight;
	// Windows paints the taskbar from palette entries 4 and 5 (RGBA) when the accent color is shown on it.
	bool black = systemLight == 0 && colorPrevalence == 1 && accentSize >= 32 &&
	             !accent[16] && !accent[17] && !accent[18] && !accent[20] && !accent[21] && !accent[22];
	return black ? ThemeOled : ThemeDark;
}

static int SystemTheme()
{
	const wchar_t *personalize = L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize";
	auto dword = [&](const wchar_t *name, DWORD fallback) {
		DWORD value, size = sizeof value;
		return RegGetValueW(HKEY_CURRENT_USER, personalize, name, RRF_RT_REG_DWORD, nullptr, &value, &size) == ERROR_SUCCESS ? value : fallback;
	};
	BYTE accent[32] = {};
	DWORD size = sizeof accent;
	if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette", RRF_RT_REG_BINARY, nullptr, accent, &size) != ERROR_SUCCESS)
		size = 0;
	return ResolveSystemTheme(dword(L"AppsUseLightTheme", 1), dword(L"SystemUsesLightTheme", 1), dword(L"ColorPrevalence", 0), accent, size);
}

// The theme to draw: NEONEKKI_THEME (testing, never saved), else the chosen mode.
static int ResolvedTheme()
{
	wchar_t name[8] = L"";
	GetEnvironmentVariableW(L"NEONEKKI_THEME", name, 8);
	const wchar_t *names[] = {L"oled", L"dark", L"light"};
	for (int i = 0; i < 3; i++)
		if (_wcsicmp(name, names[i]) == 0)
			return i;
	return mode == ThemeSystem ? SystemTheme() : mode;
}

static ImVec4 Hex(unsigned rgb, float a = 1) { return ImVec4((rgb >> 16) / 255.f, (rgb >> 8 & 255) / 255.f, (rgb & 255) / 255.f, a); }
static ImVec4 Alpha(ImVec4 c, float a) { return ImVec4(c.x, c.y, c.z, a); }

static void BuildPalette()
{
	Palette &p = palette;
	int theme = ResolvedTheme();
	p.dark = theme != ThemeLight;
	p.oled = theme == ThemeOled;
	p.mica = !p.oled && micaWanted;

	if (p.dark)
	{
		p.background = Hex(p.oled ? 0x000000 : 0x202020);
		p.layer = p.oled ? Hex(0, 0) : Hex(0x272727);
		p.panel = Hex(p.oled ? 0x000000 : 0x272727);
		p.card = Hex(p.oled ? 0x0B0B0B : 0x2D2D2D);
		p.cardHover = Hex(p.oled ? 0x151515 : 0x323232);
		p.control = Hex(p.oled ? 0x141414 : 0x353535);
		p.controlHover = Hex(p.oled ? 0x1E1E1E : 0x3C3C3C);
		p.cardBorder = Hex(p.oled ? 0x1F1F1F : 0x3A3A3A);
		p.controlBorder = Hex(p.oled ? 0x2C2C2C : 0x454545);
		p.text = Hex(0xFFFFFF);
		p.textSecondary = Hex(p.oled ? 0xBEBEBE : 0xC8C8C8);
		p.textDisabled = Hex(p.oled ? 0x8C8C8C : 0x9E9E9E);
		p.accent = Hex(0xFFFFFF);
		p.accentHover = Hex(0xE6E6E6);
		p.accentActive = Hex(0xCCCCCC);
		p.onAccent = Hex(0x000000);
		p.hoverFill = Hex(0xFFFFFF, 15 / 255.f);
		p.sidebarSelected = Hex(0xFFFFFF, 23 / 255.f);
		p.success = Hex(0x6CCB8F);
		p.warning = Hex(0xF2C661);
		p.danger = Hex(0xFF8A80);
		p.overlay = Hex(0x000000, p.oled ? 0.65f : 0.45f);
	}
	else
	{
		p.background = Hex(0xF3F3F3);
		p.layer = p.panel = Hex(0xF9F9F9);
		p.card = Hex(0xFFFFFF);
		p.cardHover = Hex(0xF6F6F6);
		p.control = Hex(0xFBFBFB);
		p.controlHover = Hex(0xF0F0F0);
		p.cardBorder = Hex(0xE5E5E5);
		p.controlBorder = Hex(0xD0D0D0);
		p.text = Hex(0x1A1A1A);
		p.textSecondary = Hex(0x5C5C5C);
		p.textDisabled = Hex(0x6E6E6E);
		p.accent = Hex(0x000000);
		p.accentHover = Hex(0x2B2B2B);
		p.accentActive = Hex(0x444444);
		p.onAccent = Hex(0xFFFFFF);
		p.hoverFill = Hex(0x000000, 10 / 255.f);
		p.sidebarSelected = Hex(0x000000, 18 / 255.f);
		p.success = Hex(0x0F7B45);
		p.warning = Hex(0x8A6100);
		p.danger = Hex(0xC42B1C);
		p.overlay = Hex(0x000000, 0.30f);
	}
	p.layerBorder = p.cardBorder;
	p.controlActive = p.cardHover;
	p.controlBorderStrong = p.textDisabled;
	p.inputBg = p.control;
	p.inputBgHover = p.controlHover;
	p.inputBgActive = p.card;
	p.activeFill = p.hoverFill;
	p.listSelected = p.sidebarSelected;
	p.listSelectedHover = Alpha(p.sidebarSelected, p.sidebarSelected.w + 0.03f);
	p.textInvalid = p.danger;
	p.textInvalidComputed = Alpha(p.danger, 0.80f);
	p.diffAdded = Alpha(p.success, 0.28f);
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
	s.WindowRounding = 8;
	s.ChildRounding = 8;
	s.FrameRounding = 6;
	s.PopupRounding = 8;
	s.ScrollbarRounding = 6;
	s.GrabRounding = 6;
	s.TabRounding = 6;
	s.TabBarOverlineSize = 2;
	s.ButtonTextAlign = ImVec2(0.5f, 0.5f);
	s.SelectableTextAlign = ImVec2(0, 0.5f);
	s.DisabledAlpha = 0.42f;
	s.ScaleAllSizes(dpiScale);
	s.FramePadding.y = (IM_ROUND(S(32)) - FontBody->FontSize) * 0.5f; // controls are 32 high

	ImVec4 *c = s.Colors;
	ImVec4 clear(0, 0, 0, 0);
	c[ImGuiCol_Text] = p.text;
	c[ImGuiCol_TextDisabled] = p.textDisabled;
	c[ImGuiCol_WindowBg] = clear;
	c[ImGuiCol_ChildBg] = clear;
	c[ImGuiCol_PopupBg] = p.card;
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

// CSS-style size to stb_truetype's ascent+descent height; whole pixels keep the text sharp.
static float Em(float px) { return IM_ROUND(S(px) * 1.33f); }
static float SegoeShift(float size) { return IM_ROUND(size * 0.05f); }

float BaselineOffset(ImFont *ref, ImFont *other)
{
	return (ref->Ascent - SegoeShift(ref->FontSize)) - (other->Ascent - SegoeShift(other->FontSize));
}

static ImFont *AddFont(const char *file, const char *fallback, float size, bool icons, bool centerSegoe = true)
{
	ImGuiIO &io = ImGui::GetIO();
	ImFontConfig config;
	config.OversampleH = 2;
	config.OversampleV = 1;
	config.PixelSnapH = true;
	// Segoe UI caps sit slightly below the midpoint of its stb_truetype ascent+descent box;
	// nudge up 5% (whole pixels, or the text blurs) so text is centered in buttons, inputs and badges.
	if (centerSegoe)
		config.GlyphOffset = ImVec2(0, -SegoeShift(size));
	std::string path = FontPath(file);
	if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES)
		path = FontPath(fallback);
	static const ImWchar text[] = {0x0020, 0x00FF, 0x2010, 0x2027, 0x2030, 0x205E, 0x2190, 0x21FF, 0x2200, 0x22FF, 0};
	ImFont *font = io.Fonts->AddFontFromFileTTF(path.c_str(), size, &config, text);
	if (!font)
		return io.Fonts->AddFontDefault();

	std::string iconPath = IconFontPath();
	if (icons && GetFileAttributesA(iconPath.c_str()) != INVALID_FILE_ATTRIBUTES)
	{
		// Merge Segoe Fluent Icons (full-em glyphs standing on the text baseline), centered on the line.
		static const ImWchar range[] = {0xE700, 0xF8FF, 0};
		float iconSize = IM_ROUND(size * 16 / Em(13)), ascent = ImCeil(size * 0.811f);
		ImFontConfig merge;
		merge.MergeMode = true;
		merge.OversampleH = 2;
		merge.OversampleV = 1;
		merge.PixelSnapH = true;
		merge.GlyphOffset = ImVec2(0, ImFloor((size + iconSize) * 0.5f - ascent));
		io.Fonts->AddFontFromFileTTF(iconPath.c_str(), iconSize, &merge, range);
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
	config.OversampleV = 1;
	config.PixelSnapH = true;
	ImFont *font = io.Fonts->AddFontFromFileTTF(iconPath.c_str(), size, &config, range);
	return font ? font : fallback;
}

// Copies the exe's icon into the atlas slot reserved for it, so it is redrawn sharp at every DPI.
static void PaintAppIcon(int slot, int size)
{
	ImFontAtlas *atlas = ImGui::GetIO().Fonts;
	unsigned char *pixels;
	int width, height;
	atlas->GetTexDataAsRGBA32(&pixels, &width, &height);
	const ImFontAtlasCustomRect *r = atlas->GetCustomRectByIndex(slot);
	atlas->CalcCustomRectUV(r, &appIconUv0, &appIconUv1);

	HICON icon = nullptr;
	ICONINFO info = {};
	std::vector<unsigned char> bgra(size * size * 4);
	if (FAILED(LoadIconWithScaleDown(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1), size, size, &icon)))
		return;
	if (GetIconInfo(icon, &info))
	{
		BITMAPINFO bmi = {};
		bmi.bmiHeader = {sizeof bmi.bmiHeader, size, -size, 1, 32, BI_RGB};
		HDC dc = GetDC(nullptr);
		GetDIBits(dc, info.hbmColor, 0, size, bgra.data(), &bmi, DIB_RGB_COLORS);
		ReleaseDC(nullptr, dc);
		DeleteObject(info.hbmColor);
		DeleteObject(info.hbmMask);
	}
	DestroyIcon(icon);
	for (int y = 0; y < size; y++)
		for (int x = 0; x < size; x++)
		{
			const unsigned char *from = &bgra[(y * size + x) * 4];
			unsigned char *to = &pixels[((r->Y + y) * width + r->X + x) * 4];
			to[0] = from[2], to[1] = from[1], to[2] = from[0], to[3] = from[3];
		}
}

void BuildFonts(float dpiScale)
{
	ImGuiIO &io = ImGui::GetIO();
	dpi = dpiScale;
	io.Fonts->Clear();
	FontBody = AddFont("segoeui.ttf", "segoeui.ttf", Em(13), true);
	FontStrong = AddFont("seguisb.ttf", "segoeui.ttf", Em(13), true);
	FontNav = AddFont("segoeui.ttf", "segoeui.ttf", Em(13.5f), false);
	FontSmall = AddFont("segoeui.ttf", "segoeui.ttf", Em(12), false);
	FontSubtitle = AddFont("seguisb.ttf", "segoeui.ttf", Em(20), false);
	FontTitle = AddFont("seguisb.ttf", "segoeui.ttf", Em(24), false);
	FontMono = AddFont("CascadiaMono.ttf", "consola.ttf", IM_ROUND(S(15)), false, false); // 13 px em
	FontCaptionIcons = AddIconOnlyFont(IM_ROUND(S(10)), FontBody);
	io.FontDefault = FontBody;
	int iconSize = (int)IM_ROUND(S(20));
	int slot = io.Fonts->AddCustomRectRegular(iconSize, iconSize);
	io.Fonts->Build();
	PaintAppIcon(slot, iconSize);
}

void DrawAppIcon(ImDrawList *dl, ImVec2 pos)
{
	float size = IM_ROUND(S(20));
	dl->AddImage(ImGui::GetIO().Fonts->TexID, pos, ImVec2(pos.x + size, pos.y + size), appIconUv0, appIconUv1);
}

void DrawGitHubMark(ImDrawList *dl, ImVec2 pos, ImU32 color)
{
	// GitHub's 16x16 mark as cubic curves from (8, 0).
	static const float curves[][6] = {
		{12.42f, 0, 16, 3.58f, 16, 8}, {15.999f, 11.437f, 13.806f, 14.491f, 10.55f, 15.59f}, {10.15f, 15.67f, 10, 15.42f, 10, 15.21f},
		{10, 14.94f, 10.01f, 14.08f, 10.01f, 13.01f}, {10.01f, 12.26f, 9.76f, 11.78f, 9.47f, 11.53f}, {11.25f, 11.33f, 13.12f, 10.65f, 13.12f, 7.58f},
		{13.12f, 6.7f, 12.81f, 5.99f, 12.3f, 5.43f}, {12.38f, 5.23f, 12.66f, 4.41f, 12.22f, 3.31f}, {12.22f, 3.31f, 11.55f, 3.09f, 10.02f, 4.13f},
		{9.38f, 3.95f, 8.7f, 3.86f, 8.02f, 3.86f}, {7.34f, 3.86f, 6.66f, 3.95f, 6.02f, 4.13f}, {4.49f, 3.1f, 3.82f, 3.31f, 3.82f, 3.31f},
		{3.38f, 4.41f, 3.66f, 5.23f, 3.74f, 5.43f}, {3.23f, 5.99f, 2.92f, 6.71f, 2.92f, 7.58f}, {2.92f, 10.64f, 4.78f, 11.33f, 6.56f, 11.53f},
		{6.33f, 11.73f, 6.12f, 12.08f, 6.05f, 12.6f}, {5.59f, 12.81f, 4.44f, 13.15f, 3.72f, 11.94f}, {3.57f, 11.7f, 3.12f, 11.11f, 2.49f, 11.12f},
		{1.82f, 11.13f, 2.22f, 11.5f, 2.5f, 11.65f}, {2.84f, 11.84f, 3.23f, 12.55f, 3.32f, 12.78f}, {3.48f, 13.23f, 4, 14.09f, 6.01f, 13.72f},
		{6.01f, 14.39f, 6.02f, 15.02f, 6.02f, 15.21f}, {6.02f, 15.42f, 5.87f, 15.66f, 5.47f, 15.59f}, {2.202f, 14.502f, -0.002f, 11.444f, 0, 8},
		{0, 3.58f, 3.58f, 0, 8, 0},
	};
	float k = S(1);
	auto at = [&](float x, float y) { return ImVec2(pos.x + x * k, pos.y + y * k); };
	dl->PathLineTo(at(8, 0));
	for (auto &c : curves)
		dl->PathBezierCubicCurveTo(at(c[0], c[1]), at(c[2], c[3]), at(c[4], c[5]), 8);
	dl->_Path.pop_back(); // same as the first point
	dl->PathFillConcave(color);
}

} // namespace ui
