// Port of TDisplayForm (the main CRU window) plus the ResolutionHub monitors workspace:
// sidebar with displays and pages, undo/redo, save, driver restart with
// auto-revert, and the merged restart / reset-all / EDID installer tools.
#include <windows.h>
#include <cmath>
#include <cstring>
#include "app.h"
#include "app_state.h"
#include "core/display_info.h"
#include "core/registry_backup.h"
#include "core/update.h"
#include "background.h"
#include "dialogs.h"
#include "editor.h"
#include "editors/editors.h"
#include "fields.h"
#include "icons.h"
#include "theme.h"

using namespace ui;

namespace {

AppState state;

// Selection per list, like DetailedListBox->ItemIndex etc.
int detailedSel = -1, standardSel = -1, extensionSel = -1;

std::string toastText;
bool toastError;
double toastAt = -100;

// Save / restart / auto-revert flow
enum Flow
{
	FlowNone,
	FlowAskRestart,  // "Saved. Restart now?"
	FlowRestarting,  // child "--restart-silent" running, then countdown
	FlowCountdown,   // "Keep these settings?"
	FlowReverting,   // restoring previous registry state and restarting again
	FlowToolRunning, // restart / reset-all / installer child with its own UI
};
Flow flow = FlowNone;
HANDLE child;
ULONGLONG countdownAt;
bool restartFailed, revertFailed;
std::function<bool()> revertFn; // set by the save that started the restart
std::vector<regbackup::Entry> beforeSave;
bool reloadPending;   // the list is older than the registry (a reload after a save failed)
bool displaysChanged; // set by the window, handled in the next frame that is free

HANDLE RunSelf(const std::wstring &args)
{
	wchar_t module[MAX_PATH];
	GetModuleFileNameW(nullptr, module, MAX_PATH);
	std::wstring command = L"\"" + std::wstring(module) + L"\" " + args;
	STARTUPINFOW si = {sizeof si};
	PROCESS_INFORMATION pi;
	if (!CreateProcessW(module, command.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi))
		return nullptr;
	CloseHandle(pi.hThread);
	return pi.hProcess;
}

bool ChildDone(DWORD *exitCode = nullptr)
{
	if (!child)
		return true;
	if (WaitForSingleObject(child, 0) != WAIT_OBJECT_0)
		return false;
	if (exitCode)
		GetExitCodeProcess(child, exitCode);
	CloseHandle(child);
	child = nullptr;
	return true;
}

std::wstring Wide(const std::string &s)
{
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
	std::wstring w(n ? n - 1 : 0, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
	return w;
}

std::string Trimmed(const char *text)
{
	std::string s = text;
	size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
	return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}

void TakeSaved()
{
	int count = state.list->GetCount();
	state.saved.assign(count, Snapshot());
	for (int i = 0; i < count; i++)
	{
		state.list->Get(i)->GetSnapshot(state.saved[i]);
	}
	std::vector<std::string> keys;
	std::vector<History> history(count);
	for (int i = 0; i < count; i++)
	{
		char device[TEXTSIZE] = "", instance[TEXTSIZE] = "";
		state.list->Get(i)->GetDeviceID(device, TEXTSIZE);
		state.list->Get(i)->GetInstanceID(instance, TEXTSIZE);
		keys.push_back(std::string(device) + "\\" + instance);
		for (size_t old = 0; old < state.keys.size(); old++)
			if (state.keys[old] == keys[i])
				history[i] = state.history[old];
	}
	state.keys = keys;
	state.history = history;
	for (History &h : state.history)
		h.init = false; // re-baseline; undo entries stay usable
}

} // namespace

//---------------------------------------------------------------------------
// AppState helpers
//---------------------------------------------------------------------------
AppState &App() { return state; }

bool SameSnapshot(const Snapshot &a, const Snapshot &b)
{
	return a.Deleted == b.Deleted && std::memcmp(a.Data, b.Data, sizeof a.Data) == 0 && const_cast<PropertiesClass &>(a.Properties) == b.Properties;
}

void Toast(const std::string &text, bool error)
{
	toastText = text;
	toastError = error;
	toastAt = ImGui::GetTime();
}

std::string AppState::DeviceId()
{
	char text[TEXTSIZE] = "";
	D()->GetDeviceID(text, TEXTSIZE);
	return text;
}

std::string AppState::DisplayName(int index, bool status)
{
	char text[TEXTSIZE] = "";
	list->Get(index)->GetText(text, TEXTSIZE, status);
	return text;
}

bool AppState::Dirty(int index)
{
	if (index < 0 || index >= (int)saved.size())
		return false;
	Snapshot now;
	list->Get(index)->GetSnapshot(now);
	return !SameSnapshot(now, saved[index]);
}

bool AppState::AnyDirty()
{
	for (int i = 0; i < list->GetCount(); i++)
		if (Dirty(i))
			return true;
	return false;
}

bool Reload()
{
	// shortcut: DisplayListClass has no destructor, so a reload leaks the old DisplayClass
	// objects (a few KB per display); fine for an interactive session.
	auto fresh = std::make_unique<DisplayListClass>();
	if (!fresh->Load())
	{
		Toast("Failed to load displays from the registry.", true);
		return false;
	}
	if (fresh->GetCount() == 0)
	{
		Toast("No displays found in the registry. Restart the driver or reboot.", true);
		return false;
	}
	(void)state.list.release();
	state.list = std::move(fresh);
	std::string selected = state.keys[state.current];
	detailedSel = standardSel = extensionSel = -1;
	TakeSaved();
	state.current = 0;
	for (int i = 0; i < (int)state.keys.size(); i++)
		if (state.keys[i] == selected)
			state.current = i;
	reloadPending = false;
	return true;
}

static bool RevertMonitors();
static void StartRestart(Flow next);

void AskRestart(std::function<bool()> revert, bool restartNow)
{
	revertFn = std::move(revert);
	flow = FlowAskRestart;
	if (restartNow)
		StartRestart(FlowRestarting);
}

// Writes every display, all or nothing. Returns an error text, empty on success.
static std::string WriteMonitors()
{
	if (!regbackup::Capture(beforeSave))
		return "Could not back up the current settings, so nothing was saved.";
	if (state.list->Save())
		return "";
	return regbackup::Restore(beforeSave) ? "Saving failed. Nothing was changed, and your edits are still here."
	                                      : "Saving failed, and some displays may be partly saved. Reset all removes every override.";
}

bool SaveAll()
{
	if (!state.AnyDirty())
	{
		Toast("No changes to save.");
		return true;
	}
	std::string error = WriteMonitors();
	if (!error.empty())
	{
		Toast(error, true);
		return false;
	}
	reloadPending = true;
	Reload();
	AskRestart(RevertMonitors, false);
	return true;
}

static void StartRestart(Flow next)
{
	child = RunSelf(L"--restart-silent");
	if (!child)
	{
		Toast("Failed to start the driver restart.", true);
		flow = FlowNone;
		return;
	}
	flow = next;
}

void SaveAndRestart()
{
	if (SaveAll() && flow == FlowAskRestart)
		StartRestart(FlowRestarting);
}

static void Revert()
{
	revertFailed = revertFn && !revertFn();
	StartRestart(FlowReverting);
}

static bool RevertMonitors()
{
	bool ok = regbackup::Restore(beforeSave);
	reloadPending = true; // the driver restart that follows reloads the list
	return ok;
}

//---------------------------------------------------------------------------
// Undo / redo of whole-display snapshots
//---------------------------------------------------------------------------
static History &CurrentHistory() { return state.history[state.current]; }

static void TrackHistory()
{
	History &h = CurrentHistory();
	Snapshot now;
	state.D()->GetSnapshot(now);
	if (!h.init)
	{
		h.last = now;
		h.init = true;
		return;
	}
	if (SameSnapshot(now, h.last))
		return;
	h.undo.push_back(h.last);
	if (h.undo.size() > 200)
		h.undo.erase(h.undo.begin());
	h.redo.clear();
	h.last = now;
}

static void Undo()
{
	History &h = CurrentHistory();
	if (h.undo.empty())
		return;
	h.redo.push_back(h.last);
	h.last = h.undo.back();
	h.undo.pop_back();
	state.D()->SetSnapshot(h.last);
}

static void Redo()
{
	History &h = CurrentHistory();
	if (h.redo.empty())
		return;
	h.undo.push_back(h.last);
	h.last = h.redo.back();
	h.redo.pop_back();
	state.D()->SetSnapshot(h.last);
}

//---------------------------------------------------------------------------
// Import / export (DisplayImportButtonClick / DisplayExportButtonClick)
//---------------------------------------------------------------------------
static void Import()
{
	std::string path;
	bool complete = false;
	if (!OpenFileDialog(L"Import", {{L"EDID Files (*.bin, *.dat, *.inf)", L"*.bin;*.dat;*.inf"}, {L"TXT Files (*.txt)", L"*.txt"}, {L"CSV Files (*.csv)", L"*.csv"}, {L"EXE Files (*.exe)", L"*.exe"}, {L"All Files (*.*)", L"*.*"}},
	                    path, L"Import complete EDID", &complete))
		return;
	if (!state.D()->Import(path.c_str(), complete))
		Toast("Failed to import file.", true);
	else
		Toast("Imported " + path.substr(path.find_last_of('\\') + 1));
}

static void Export()
{
	std::string path;
	int type = 1;
	if (!SaveFileDialog(L"Export", {{L"BIN File (*.bin)", L"*.bin"}, {L"DAT File (*.dat)", L"*.dat"}, {L"INF File (*.inf)", L"*.inf"}, {L"TXT File (*.txt)", L"*.txt"}, {L"CSV File (*.csv)", L"*.csv"}, {L"EXE File (*.exe)", L"*.exe"}},
	                    L"bin", path, type))
		return;
	// Name = file title without extension, as the original passed from lpstrFileTitle.
	std::string name = path.substr(path.find_last_of('\\') + 1);
	name = name.substr(0, name.find_last_of('.'));
	if (!state.D()->Export(path.c_str(), type, name.c_str()))
		Toast("Failed to write file.", true);
	else
		Toast("Exported " + path.substr(path.find_last_of('\\') + 1));
}

void RunTool(const std::wstring &args)
{
	child = RunSelf(args);
	flow = child ? FlowToolRunning : FlowNone;
	if (!child)
		Toast("Failed to start the tool.", true);
}

//---------------------------------------------------------------------------
// Title bar (drawn in the client area; window.cpp does the hit testing)
//---------------------------------------------------------------------------
static void DrawTitleBar()
{
	const Palette &c = Colors();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 origin = ImGui::GetWindowPos();
	float height = AppCaptionHeight(), buttonWidth = AppCaptionButtonWidth(), width = ImGui::GetWindowWidth();
	bool active = AppWindowActive();
	ImVec4 text = active ? c.text : c.textDisabled;
	float iconY = IM_ROUND(origin.y + (height - FontBody->FontSize) * 0.5f);
	float textY = IM_ROUND(origin.y + (height - FontStrong->FontSize) * 0.5f);

	float iconX = origin.x + S(24);
	float iconW = FontBody->CalcTextSizeA(FontBody->FontSize, FLT_MAX, 0.0f, ICON_MONITOR).x;
	dl->AddText(FontBody, FontBody->FontSize, ImVec2(iconX, iconY), ImGui::GetColorU32(active ? c.accent : c.textDisabled), ICON_MONITOR);
	dl->AddText(FontStrong, FontStrong->FontSize, ImVec2(iconX + iconW + S(10), textY), ImGui::GetColorU32(text), "ResolutionHub");

	const char *glyphs[] = {ICON_MINIMIZE, AppMaximized() ? ICON_RESTORE_W : ICON_MAXIMIZE, ICON_CLOSE};
	CaptionButton ids[] = {CaptionMin, CaptionMax, CaptionClose};
	ImFont *capFont = FontCaptionIcons ? FontCaptionIcons : FontBody;
	for (int i = 0; i < 3; i++)
	{
		ImVec2 a(origin.x + width - buttonWidth * (3 - i), origin.y), b(a.x + buttonWidth, origin.y + height);
		bool hot = AppCaptionHover() == ids[i], down = AppCaptionPressed() == ids[i];
		ImVec4 glyph = text;
		if (ids[i] == CaptionClose && (hot || down))
		{
			ImVec4 bg = c.oled
				? (down ? c.accentActive : c.accent)
				: ImVec4(c.danger.x, c.danger.y, c.danger.z, down ? 0.80f : 0.95f);
			dl->AddRectFilled(a, b, ImGui::GetColorU32(bg));
			glyph = c.oled ? c.onAccent : (c.dark ? c.background : c.onAccent);
		}
		else if (hot || down)
			dl->AddRectFilled(a, b, ImGui::GetColorU32(down ? c.activeFill : c.hoverFill));
		ImVec2 size = capFont->CalcTextSizeA(capFont->FontSize, FLT_MAX, 0.0f, glyphs[i]);
		dl->AddText(capFont, capFont->FontSize, ImVec2(IM_ROUND(a.x + (buttonWidth - size.x) * 0.5f), IM_ROUND(a.y + (height - size.y) * 0.5f)), ImGui::GetColorU32(glyph), glyphs[i]);
	}
}

//---------------------------------------------------------------------------
// Top bars: workspace tabs with the driver tools, and the device bar of a workspace
//---------------------------------------------------------------------------
static float TopTabWidth(const char *icon, const char *label, const char *tag)
{
	float tagW = tag ? FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, tag).x + S(12) : 0.0f;
	return S(12) + ImGui::CalcTextSize(icon).x + S(7) + FontStrong->CalcTextSizeA(FontStrong->FontSize, FLT_MAX, 0.0f, label).x + (tag ? S(7) + tagW : 0.0f) + S(12);
}

// One tab of the top bar. The selected tab's pill is drawn by DrawNavBar so it can slide between tabs.
static bool TopTab(const char *icon, const char *label, const char *tag, bool selected, const char *tooltip, float height, ImRect *rect)
{
	const Palette &c = Colors();
	ImGui::PushID(label);
	const float padX = S(12), gap = S(7), tagPadX = S(6);
	const float textW = FontStrong->CalcTextSizeA(FontStrong->FontSize, FLT_MAX, 0.0f, label).x;
	const float iconW = ImGui::CalcTextSize(icon).x;
	const float tagW = tag ? FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, tag).x + tagPadX * 2.0f : 0.0f;
	const float w = TopTabWidth(icon, label, tag);
	ImVec2 p = ImGui::GetCursorScreenPos();
	bool clicked = ImGui::InvisibleButton("##tab", ImVec2(w, height));
	bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
	ImDrawList *dl = ImGui::GetWindowDrawList();

	const float pillH = ImGui::GetFrameHeight();
	const float pillY = IM_ROUND(p.y + (height - pillH) * 0.5f);
	*rect = ImRect(ImVec2(p.x, pillY), ImVec2(p.x + w, pillY + pillH));
	float hot = Smooth(ImGui::GetItemID(), !selected && (hovered || held) ? 1.0f : 0.0f);
	if (hot > 0)
	{
		ImVec4 fill = held ? c.activeFill : c.hoverFill;
		fill.w *= hot;
		dl->AddRectFilled(rect->Min, rect->Max, ImGui::GetColorU32(fill), S(10));
	}

	float on = Smooth(ImGui::GetItemID() + 7, selected ? 1.0f : 0.0f);
	ImVec4 labelCol = Lerp(hovered ? c.text : c.textSecondary, c.text, on);
	ImVec4 iconCol = Lerp(labelCol, c.accent, on);
	float x = p.x + padX;
	dl->AddText(ImVec2(x, IM_ROUND(p.y + (height - ImGui::GetTextLineHeight()) * 0.5f)), ImGui::GetColorU32(iconCol), icon);
	x += iconW + gap;
	dl->AddText(FontStrong, FontStrong->FontSize, ImVec2(x, IM_ROUND(p.y + (height - FontStrong->FontSize) * 0.5f)), ImGui::GetColorU32(labelCol), label);
	x += textW + gap;
	if (tag)
	{
		float th = FontSmall->FontSize + S(4);
		ImVec2 ta(x, IM_ROUND(p.y + (height - th) * 0.5f)), tb(x + tagW, ta.y + th);
		ImVec4 tagBg = Lerp(ImVec4(c.text.x, c.text.y, c.text.z, c.dark ? 0.06f : 0.05f), ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.16f : 0.12f), on);
		ImVec4 tagBorder = Lerp(c.layerBorder, ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.36f : 0.28f), on);
		dl->AddRectFilled(ta, tb, ImGui::GetColorU32(tagBg), S(4));
		dl->AddRect(ta, tb, ImGui::GetColorU32(tagBorder), S(4));
		dl->AddText(FontSmall, FontSmall->FontSize, ImVec2(IM_ROUND(ta.x + tagPadX), IM_ROUND(ta.y + S(2))), ImGui::GetColorU32(Lerp(c.textSecondary, c.accent, on)), tag);
	}
	if (tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("%s", tooltip);
	ImGui::PopID();
	return clicked;
}

bool DeviceChip(const char *icon, const char *label, const char *secondary, bool selected, bool dim, const char *tooltip)
{
	const Palette &c = Colors();
	auto ellipsize = [](ImFont *font, const char *text, float maxW, bool *cut) -> std::string {
		*cut = false;
		if (!text || !*text)
			return {};
		if (font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text).x <= maxW)
			return text;
		*cut = true;
		const char *dots = "...";
		float dotsW = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, dots).x;
		const char *end = text;
		font->CalcTextSizeA(font->FontSize, ImMax(0.0f, maxW - dotsW), 0.0f, text, nullptr, &end);
		while (end > text && end[-1] == ' ')
			end--;
		return std::string(text, end) + dots;
	};

	ImGui::PushID(label); // callers push the index, so equal names stay distinct
	const float h = S(44), padL = S(14), padR = S(12), iconGap = S(10);
	const float rawTextW = ImMax(FontStrong->CalcTextSizeA(FontStrong->FontSize, FLT_MAX, 0.0f, label).x,
	                             FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, secondary).x);
	const float iconW = ImGui::CalcTextSize(icon).x;
	const float w = ImClamp(padL + iconW + iconGap + rawTextW + padR, S(148), S(280));
	ImVec2 p = ImGui::GetCursorScreenPos();
	bool clicked = ImGui::InvisibleButton("##chip", ImVec2(w, h));
	bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 b(p.x + w, p.y + h);

	// Hover and selection fade; the accent bar grows from the middle.
	ImGuiID chipId = ImGui::GetItemID();
	float hot = Smooth(chipId, hovered ? 1.0f : 0.0f), on = Smooth(chipId + 3, selected ? 1.0f : 0.0f);
	ImVec4 fill = held ? c.activeFill : Lerp(Lerp(c.card, c.hoverFill, hot), c.sidebarSelected, on);
	ImVec4 border = Lerp(Lerp(c.cardBorder, c.controlBorder, hot), c.controlBorderStrong, on);
	dl->AddRectFilled(p, b, ImGui::GetColorU32(fill), S(12));
	dl->AddRect(p, b, ImGui::GetColorU32(border), S(12));
	if (on > 0.01f)
	{
		float barH = S(20) * on;
		ImVec2 barA(p.x + S(3), IM_ROUND(p.y + (h - barH) * 0.5f));
		dl->AddRectFilled(barA, ImVec2(barA.x + S(3), barA.y + barH), ImGui::GetColorU32(c.accent), S(1.5f));
	}

	ImVec4 titleCol = dim ? c.textDisabled : c.text;
	ImVec4 secCol = dim ? c.textDisabled : c.textSecondary;
	ImVec4 iconCol = selected ? c.accent : secCol;
	const float lineH = FontStrong->FontSize, smallH = FontSmall->FontSize, lineGap = S(2);
	const float y = IM_ROUND(p.y + (h - lineH - lineGap - smallH) * 0.5f);
	dl->AddText(ImVec2(p.x + padL, IM_ROUND(p.y + (h - ImGui::GetTextLineHeight()) * 0.5f)), ImGui::GetColorU32(iconCol), icon);

	const float tx = p.x + padL + iconW + iconGap;
	const float maxTextW = ImMax(S(24), b.x - padR - tx);
	bool labelCut = false, secCut = false;
	std::string shownLabel = ellipsize(FontStrong, label, maxTextW, &labelCut);
	std::string shownSec = ellipsize(FontSmall, secondary, maxTextW, &secCut);
	dl->AddText(FontStrong, FontStrong->FontSize, ImVec2(tx, y), ImGui::GetColorU32(titleCol), shownLabel.c_str());
	dl->AddText(FontSmall, FontSmall->FontSize, ImVec2(tx, y + lineH + lineGap), ImGui::GetColorU32(secCol), shownSec.c_str());

	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
	{
		if ((labelCut || secCut) && tooltip)
			ImGui::SetTooltip("%s\n%s\n\n%s", label, secondary, tooltip);
		else if (tooltip)
			ImGui::SetTooltip("%s", tooltip);
		else if (labelCut || secCut)
			ImGui::SetTooltip("%s\n%s", label, secondary);
	}
	ImGui::PopID();
	return clicked;
}

void OpenSettings()
{
	if (state.ws != WsSettings)
		state.settingsReturn = state.ws;
	state.ws = WsSettings;
}

void OpenMonitor(const std::string &edidId)
{
	state.ws = WsMonitors;
	for (int i = 0; i < state.list->GetCount(); i++)
		if (_stricmp(state.keys[i].substr(0, state.keys[i].find('\\')).c_str(), edidId.c_str()) == 0 && state.list->Get(i)->IsActive())
		{
			if (state.current != i)
				detailedSel = standardSel = extensionSel = -1;
			state.current = i;
			return;
		}
}

static void DrawNavBar(float height)
{
	const Palette &c = Colors();
	struct Tab
	{
		const char *icon, *label, *tag, *tooltip;
		Workspace ws;
	} tabs[] = {
		{ICON_HOME, "Home", nullptr, nullptr, WsHome},
		{ICON_MONITOR, "Monitors", "CRU", "Monitor overrides: resolutions, refresh rates, timings and EDID data (Custom Resolution Utility)", WsMonitors},
		{ICON_CALC, "Scaled resolutions", "SRE", "Resolutions the GPU scales to your panel (Scaled Resolution Editor)", WsScaled},
	};
	const float gap = S(4);
	float total = gap * 2;
	for (const Tab &t : tabs)
		total += TopTabWidth(t.icon, t.label, t.tag);

	// Sliding pill: drawn first, under the tabs, at last frame's position of the selected tab.
	static ImRect last[3];
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImGuiID pillId = ImGui::GetID("##pill");
	int sel = -1;
	for (int i = 0; i < 3; i++)
		if (tabs[i].ws == state.ws)
			sel = i;
	float show = Smooth(pillId + 2, sel >= 0 ? 1.0f : 0.0f);
	if (sel >= 0 && last[sel].GetWidth() > 0)
	{
		float x0 = Smooth(pillId, last[sel].Min.x, 22.0f), x1 = Smooth(pillId + 1, last[sel].Max.x, 22.0f);
		ImVec4 fill = c.sidebarSelected, border = c.cardBorder, line = c.accent;
		fill.w *= show, border.w *= show, line.w *= show;
		ImVec2 a(x0, last[sel].Min.y), b(x1, last[sel].Max.y);
		dl->AddRectFilled(a, b, ImGui::GetColorU32(fill), S(10));
		dl->AddRect(a, b, ImGui::GetColorU32(border), S(10));
		dl->AddRectFilled(ImVec2(x0 + S(12), ImGui::GetWindowPos().y + height - S(2)), ImVec2(x1 - S(12), ImGui::GetWindowPos().y + height), ImGui::GetColorU32(line), S(1));
	}

	ImGui::SetCursorPosX(IM_ROUND((ImGui::GetWindowWidth() - total) * 0.5f));
	for (int i = 0; i < 3; i++)
	{
		if (i)
			ImGui::SameLine(0, gap);
		ImGui::SetCursorPosY(0);
		if (TopTab(tabs[i].icon, tabs[i].label, tabs[i].tag, state.ws == tabs[i].ws, tabs[i].tooltip, height, &last[i]))
			state.ws = tabs[i].ws;
	}

	// Settings on the right edge of the content rail.
	float w = ButtonWidth("Settings", ICON_SETTINGS);
	ImGui::SameLine(ImGui::GetWindowWidth() - w - S(24));
	ImGui::SetCursorPosY(IM_ROUND((height - ImGui::GetFrameHeight()) * 0.5f));
	bool pressed = state.ws == WsSettings ? AccentButton("Settings", true, ICON_SETTINGS, w) : Button("Settings", true, ICON_SETTINGS, w);
	if (pressed)
		OpenSettings();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Appearance, auto-revert and updates");
}

static void DrawMonitorBar()
{
	// Disconnected displays are hidden unless asked for; never leave one of them selected while hidden.
	if (!state.showDisconnected && !state.D()->IsActive())
		for (int i = 0; i < state.list->GetCount(); i++)
			if (state.list->Get(i)->IsActive())
			{
				state.current = i;
				detailedSel = standardSel = extensionSel = -1;
				break;
			}
	bool first = true;
	for (int i = 0; i < state.list->GetCount(); i++)
	{
		DisplayClass *d = state.list->Get(i);
		if (!state.showDisconnected && !d->IsActive() && i != state.current)
			continue;
		std::string name = state.DisplayName(i, false);
		size_t dash = name.find(" - ");
		std::string id = name.substr(0, dash);
		std::string title = dash != std::string::npos ? name.substr(dash + 3) : name;
		std::string status = Trimmed(state.DisplayName(i, true).substr(name.size()).c_str());
		std::string secondary = id;
		if (!status.empty())
			secondary += " \xc2\xb7 " + status;
		if (state.Dirty(i))
			secondary += " \xc2\xb7 unsaved";
		if (!first)
			ImGui::SameLine(0, S(8));
		first = false;
		ImGui::PushID(i);
		if (DeviceChip(ICON_MONITOR, title.c_str(), secondary.c_str(), i == state.current, !d->DisplayDeletePossible() || !d->IsActive(),
		               d->IsActive() ? nullptr : "Not connected now. Its override still applies when it is plugged in."))
		{
			if (state.current != i)
				detailedSel = standardSel = extensionSel = -1;
			state.current = i;
		}
		ImGui::PopID();
	}
}

//---------------------------------------------------------------------------
// Resolutions page (left and right halves of TDisplayForm)
//---------------------------------------------------------------------------
static void DrawEstablished(DisplayClass *d, bool enabled, float height)
{
	EstablishedResolutionListClass *e = d->EstablishedResolutions();
	if (BeginCard("established", "Established resolutions", height))
	{
		// One row per resolution, one checkbox per refresh rate (tags as in TDisplayForm).
		struct Row
		{
			const char *label;
			std::vector<std::pair<int, const char *>> rates;
		} rows[] = {
			{"640x480", {{2, "60 Hz"}, {4, "72 Hz"}, {5, "75 Hz"}}},
			{"800x600", {{6, "56 Hz"}, {7, "60 Hz"}, {8, "72 Hz"}, {9, "75 Hz"}}},
			{"1024x768", {{12, "60 Hz"}, {13, "70 Hz"}, {14, "75 Hz"}}},
			{"1280x1024", {{15, "75 Hz"}}},
		};
		float labelWidth = ImGui::CalcTextSize("1280x1024").x + S(16);
		float tableWidth = ImGui::GetContentRegionAvail().x;
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(4), S(3)));
		if (ImGui::BeginTable("est", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX, ImVec2(tableWidth, 0)))
		{
			ImGui::TableSetupColumn("res", ImGuiTableColumnFlags_WidthFixed, labelWidth);
			for (int col = 0; col < 4; col++)
				ImGui::TableSetupColumn(Format("r%d", col).c_str(), ImGuiTableColumnFlags_WidthStretch, 1.0f);
			for (auto &row : rows)
			{
				ImGui::TableNextRow();
				ImGui::PushID(row.label);
				ImGui::TableSetColumnIndex(0);
				CheckLabel(row.label, enabled);
				for (size_t i = 0; i < row.rates.size(); i++)
				{
					ImGui::TableSetColumnIndex((int)i + 1);
					bool checked;
					if (Check(row.rates[i].second, enabled && e->Get(row.rates[i].first), &checked, enabled))
						e->Set(row.rates[i].first, checked);
				}
				ImGui::PopID();
			}
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
		float buttons = ImGui::GetFrameHeight();
		float y = ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - buttons;
		if (ImGui::GetCursorPosY() < y)
			ImGui::SetCursorPosY(y);
		if (Button("All", enabled && e->AllPossible()))
			e->All();
		ImGui::SameLine();
		if (Button("None", enabled && e->NonePossible()))
			e->None();
		ImGui::SameLine();
		if (Button("Reset", enabled && e->UndoPossible()))
			e->Undo();
	}
	EndCard();
}

// Highest refresh rate among the display's detailed resolutions at its native size.
static double NativeMaxRate(DisplayClass *d)
{
	DetailedResolutionClass native, r;
	d->GetNative(native);
	double best = 0;
	auto *list = d->DetailedResolutions();
	for (int i = 0; list->Get(i, r); i++)
		if (r.GetHActive() == native.GetHActive() && r.GetVActive() == native.GetVActive() && r.GetActualVRate() != DECIMAL_BLANK)
			best = ImMax(best, r.GetActualVRate() / 1000.0); // ActualVRate is in thousandths of a Hz
	return best;
}

static void DrawDetailed(DisplayClass *d, bool enabled, float height)
{
	DetailedResolutionListClass *list = d->DetailedResolutions();
	char text[TEXTSIZE];
	SetDetailedRateHint(NativeMaxRate(d));
	{
		DetailedResolutionClass native;
		d->GetNative(native);
		SetDetailedNativeHint(native.GetHActive(), native.GetVActive());
	}
	std::string caption = "Detailed resolutions";
	if (enabled && list->GetSlotsLeftText(" Detailed resolutions ", text, TEXTSIZE))
		caption = Trimmed(text);
	if (BeginCard("detailed", caption.c_str(), height))
	{
		bool listEnabled = enabled && list->GetMaxCount() > 0;
		if (!listEnabled)
			detailedSel = -1;
		std::vector<ListItem> items;
		if (enabled)
		{
			DetailedResolutionClass r;
			int i;
			for (i = 0; list->Get(i, r); i++)
				if (r.GetText(text, TEXTSIZE, "-"))
					items.push_back({text, list->EditPossible(i)});
			if (i == 0 && list->GetMaxCount() > d->Properties()->GetCount())
				items.push_back({"No detailed resolutions", false});
			for (i = 0; d->DetailedGetStandardText(i, text, TEXTSIZE); i++)
				items.push_back({text, false});
			for (i = 0; i < 4 && items.size() < 4; i++)
				if (d->Properties()->GetText(i, text, TEXTSIZE))
					items.push_back({text, false});
		}
		if (detailedSel >= list->GetCount())
			detailedSel = -1;
		ListResult r = ListBox("##detailed", items, &detailedSel, 0, listEnabled);
		if (detailedSel >= list->GetCount())
			detailedSel = -1;

		int s = detailedSel;
		int action = ListToolbar("detailed_tb", {enabled && list->AddPossible(), enabled && list->EditPossible(s), enabled && list->DeletePossible(s), enabled && list->DeleteAllPossible(),
		                                         enabled && list->UndoPossible(), enabled && list->ExchangePossible(s, s - 1), enabled && list->ExchangePossible(s, s + 1)});
		if (r.activated && list->EditPossible(s))
			action = 2;
		switch (action)
		{
		case 1:
		{
			DetailedResolutionClass item;
			d->GetNative(item);
			ApplyMaxRate(item); // start at the monitor's top native refresh rate
			OpenDetailedResolutionEditor(item, [](DetailedResolutionClass &v) {
				auto *l = state.D()->DetailedResolutions();
				l->Add(v);
				detailedSel = l->GetCount() - 1;
			});
			break;
		}
		case 2:
		{
			DetailedResolutionClass item;
			list->Get(s, item);
			OpenDetailedResolutionEditor(item, [s](DetailedResolutionClass &v) { state.D()->DetailedResolutions()->Set(s, v); });
			break;
		}
		case 3: list->Delete(s); if (detailedSel >= list->GetCount()) detailedSel = -1; break;
		case 4: list->DeleteAll(); detailedSel = -1; break;
		case 5: list->Undo(); detailedSel = -1; break;
		case 6: list->Exchange(s, s - 1); detailedSel = s - 1; break;
		case 7: list->Exchange(s, s + 1); detailedSel = s + 1; break;
		}
	}
	EndCard();
}

static void DrawStandard(DisplayClass *d, bool enabled, float height)
{
	StandardResolutionListClass *list = d->StandardResolutions();
	char text[TEXTSIZE];
	std::string caption = "Standard resolutions";
	if (enabled && list->GetSlotsLeftText(" Standard resolutions ", text, TEXTSIZE))
		caption = Trimmed(text);
	if (BeginCard("standard", caption.c_str(), height))
	{
		std::vector<ListItem> items;
		if (enabled)
		{
			StandardResolutionClass r;
			int i;
			for (i = 0; list->Get(i, r); i++)
				if (r.GetText(text, TEXTSIZE))
					items.push_back({text, r.IsSupported()});
			if (i == 0)
				items.push_back({"No standard resolutions", false});
		}
		ListResult r = ListBox("##standard", items, &standardSel, 0, enabled);
		if (standardSel >= list->GetCount())
			standardSel = -1;
		int s = standardSel;
		int action = ListToolbar("standard_tb", {enabled && list->AddPossible(), enabled && list->EditPossible(s), enabled && list->DeletePossible(s), enabled && list->DeleteAllPossible(),
		                                         enabled && list->UndoPossible(), enabled && list->ExchangePossible(s, s - 1), enabled && list->ExchangePossible(s, s + 1)});
		if (r.activated && list->EditPossible(s))
			action = 2;
		switch (action)
		{
		case 1:
			OpenStandardResolutionEditor(StandardResolutionClass(), [](StandardResolutionClass &v) {
				auto *l = state.D()->StandardResolutions();
				l->Add(v);
				standardSel = l->GetCount() - 1;
			});
			break;
		case 2:
		{
			StandardResolutionClass item;
			list->Get(s, item);
			OpenStandardResolutionEditor(item, [s](StandardResolutionClass &v) { state.D()->StandardResolutions()->Set(s, v); });
			break;
		}
		case 3: list->Delete(s); if (standardSel >= list->GetCount()) standardSel = -1; break;
		case 4: list->DeleteAll(); standardSel = -1; break;
		case 5: list->Undo(); standardSel = -1; break;
		case 6: list->Exchange(s, s - 1); standardSel = s - 1; break;
		case 7: list->Exchange(s, s + 1); standardSel = s + 1; break;
		}
	}
	EndCard();
}

static void DrawExtensions(DisplayClass *d, bool enabled, float height)
{
	ExtensionBlockListClass *list = d->ExtensionBlocks();
	char text[TEXTSIZE];
	std::string caption = "Extension blocks";
	if (enabled && list->GetSlotsLeftText(" Extension blocks ", text, TEXTSIZE))
		caption = Trimmed(text);
	if (BeginCard("extensions", caption.c_str(), height))
	{
		std::vector<ListItem> items;
		if (enabled)
		{
			ExtensionBlockClass b;
			int i;
			for (i = 0; list->Get(i, b); i++)
				if (b.GetText(text, TEXTSIZE))
					items.push_back({text, b.IsSupported()});
			if (i == 0)
				items.push_back({"No extension blocks", false});
		}
		ListResult r = ListBox("##extensions", items, &extensionSel, 0, enabled);
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
			ImGui::SetTooltip("CTA-861 blocks hold HDMI, audio, HDR, FreeSync and TV resolutions. Edit a block to change them.");
		if (extensionSel >= list->GetCount())
			extensionSel = -1;
		int s = extensionSel;
		int action = ListToolbar("extension_tb", {enabled && list->AddPossible(), enabled && list->EditPossible(s), enabled && list->DeletePossible(s), enabled && list->DeleteAllPossible(),
		                                          enabled && list->UndoPossible(), enabled && list->ExchangePossible(s, s - 1), enabled && list->ExchangePossible(s, s + 1)});
		if (r.activated && list->EditPossible(s))
			action = 2;
		if (action == 1 || action == 2)
		{
			ExtensionBlockClass block;
			DetailedResolutionClass native;
			PropertiesClass properties;
			if (action == 2)
				list->Get(s, block);
			d->GetNative(native);
			d->GetProperties(properties);
			OpenExtensionBlockEditor(block, native, properties, [action, s](ExtensionBlockClass &v) {
				auto *l = state.D()->ExtensionBlocks();
				if (action == 1)
				{
					l->Add(v);
					extensionSel = l->GetCount() - 1;
				}
				else
					l->Set(s, v);
			});
		}
		switch (action)
		{
		case 3: list->Delete(s); if (extensionSel >= list->GetCount()) extensionSel = -1; break;
		case 4: list->DeleteAll(); extensionSel = -1; break;
		case 5: list->Undo(); extensionSel = -1; break;
		case 6: list->Exchange(s, s - 1); extensionSel = s - 1; break;
		case 7: list->Exchange(s, s + 1); extensionSel = s + 1; break;
		}
	}
	EndCard();
}

//---------------------------------------------------------------------------
// Header, tabs and footer around the page
//---------------------------------------------------------------------------
static void DrawHeader(DisplayClass *d)
{
	const Palette &c = Colors();
	bool enabled = d->DisplayDeletePossible();
	CenterBegin("##hdr_actions");

	// The original buttons above the lists: Edit... Copy Paste Delete Import... Export...
	if (Button("Edit", enabled, ICON_EDIT))
	{
		PropertiesClass properties;
		d->GetProperties(properties);
		OpenPropertiesEditor(properties, [](PropertiesClass &v) { state.D()->SetProperties(v); detailedSel = -1; });
	}
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Display properties: product ID, name, serial number, range limits, color formats");
	ImGui::SameLine();
	if (Button("Copy", enabled && d->DisplayCopyPossible(), ICON_COPY))
		d->DisplayCopy();
	ImGui::SameLine();
	if (Button("Paste", enabled && d->DisplayPastePossible(), ICON_PASTE))
		d->DisplayPaste();
	ImGui::SameLine();
	if (Button(enabled ? "Delete" : "Keep", true, enabled ? ICON_DELETE : ICON_UNDO))
	{
		if (enabled)
			d->DisplayDelete();
		else
			d->DisplayRestore();
	}
	ImVec2 delMin = ImGui::GetItemRectMin(), delMax = ImGui::GetItemRectMax();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip(enabled ? "Remove this display's override when you save" : "Keep this display's override");

	// Subtle vertical divider between clipboard/display actions and file I/O.
	float frameH = ImGui::GetFrameHeight();
	float divX = delMax.x + S(8);
	float divTop = delMin.y + (frameH - S(16)) * 0.5f;
	ImGui::GetWindowDrawList()->AddLine(ImVec2(divX, divTop), ImVec2(divX, divTop + S(16)), ImGui::GetColorU32(c.layerBorder));

	ImGui::SameLine(0, S(16));
	if (Button("Import", enabled, ICON_OPEN))
		Import();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Load an EDID from a .bin, .dat, .inf, .txt, .csv or exported .exe file");
	ImGui::SameLine();
	if (Button("Export", enabled, ICON_EXPORT))
		Export();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Save this display's EDID to a file, or as a standalone installer .exe");
	ImVec2 expMax = ImGui::GetItemRectMax();
	float div2X = expMax.x + S(8);
	ImGui::GetWindowDrawList()->AddLine(ImVec2(div2X, divTop), ImVec2(div2X, divTop + S(16)), ImGui::GetColorU32(c.layerBorder));

	ImGui::SameLine(0, S(16));
	History &h = CurrentHistory();
	if (IconButton("undo", ICON_UNDO, "Undo (Ctrl+Z)", !h.undo.empty()))
		Undo();
	ImGui::SameLine();
	if (IconButton("redo", ICON_REDO, "Redo (Ctrl+Y)", !h.redo.empty()))
		Redo();
	if (info::Find(state.DeviceId()))
	{
		float div3X = ImGui::GetItemRectMax().x + S(8);
		ImGui::GetWindowDrawList()->AddLine(ImVec2(div3X, divTop), ImVec2(div3X, divTop + S(16)), ImGui::GetColorU32(c.layerBorder));
		ImGui::SameLine(0, S(16));
		DrawLiveStrip(state.DeviceId());
	}
	CenterEnd("##hdr_actions");
}

// Fluent "pivot" tabs: text with an accent underline under the selected one.
static void DrawTabs()
{
	const Palette &c = Colors();
	struct
	{
		Page page;
		const char *label;
		bool advanced;
	} tabs[] = {
		{PageResolutions, "Resolutions", false},
		{PageProfiles, "Profiles", false},
		{PageRaw, "Raw EDID", true},
		{PageInstaller, "EDID installer", true},
	};
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 start = ImGui::GetCursorScreenPos();
	float height = S(32);
	ImVec2 badgeText = FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0, "Advanced");
	ImVec2 badgePad(S(7), S(2));
	float badgeW = badgeText.x + badgePad.x * 2;
	float badgeH = badgeText.y + badgePad.y * 2;

	static ImRect rects[8];
	int index = 0, sel = 0;
	CenterBegin("##page_tabs");
	for (auto &t : tabs)
	{
		if (state.page == t.page)
			sel = index;
		ImGui::PushID(t.label);
		bool selected = state.page == t.page;
		ImFont *tabFont = selected ? FontStrong : FontBody;
		ImVec2 labelSize = tabFont->CalcTextSizeA(tabFont->FontSize, FLT_MAX, 0, t.label);
		float extra = t.advanced ? badgeW + S(8) : 0;
		float w = labelSize.x + extra + S(24);
		ImVec2 p = ImGui::GetCursorScreenPos();
		if (ImGui::InvisibleButton("##tab", ImVec2(w, height)))
			state.page = t.page;
		bool hovered = ImGui::IsItemHovered();
		bool held = ImGui::IsItemActive();
		if (hovered && !selected)
			dl->AddRectFilled(ImVec2(p.x, p.y + S(2)), ImVec2(p.x + w, p.y + height - S(4)), ImGui::GetColorU32(held ? c.activeFill : c.hoverFill), S(8));
		float ty = IM_ROUND(p.y + (height - S(2) - labelSize.y) * 0.5f);
		dl->AddText(tabFont, tabFont->FontSize, ImVec2(p.x + S(12), ty), ImGui::GetColorU32(selected || hovered ? c.text : c.textSecondary), t.label);
		if (t.advanced)
		{
			ImVec2 a(p.x + S(12) + labelSize.x + S(8), IM_ROUND(p.y + (height - S(2) - badgeH) * 0.5f));
			ImVec2 b(a.x + badgeW, a.y + badgeH);
			float r = badgeH * 0.5f;
			dl->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.16f : 0.12f)), r);
			dl->AddRect(a, b, ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.36f : 0.28f)), r);
			dl->AddText(FontSmall, FontSmall->FontSize, ImVec2(IM_ROUND(a.x + badgePad.x), IM_ROUND(a.y + badgePad.y)), ImGui::GetColorU32(c.accent), "Advanced");
		}
		rects[index++] = ImRect(p, ImVec2(p.x + w, p.y + height));
		if (index < IM_ARRAYSIZE(tabs))
			ImGui::SameLine(0, S(4));
		ImGui::PopID();
	}
	CenterEnd("##page_tabs");
	// Underline slides to the selected tab.
	ImGuiID lineId = ImGui::GetID("##tabline");
	float x0 = Smooth(lineId, rects[sel].Min.x + S(12), 22.0f), x1 = Smooth(lineId + 1, rects[sel].Max.x - S(12), 22.0f);
	dl->AddRectFilled(ImVec2(x0, start.y + height - S(3)), ImVec2(x1, start.y + height), ImGui::GetColorU32(c.accent), S(1.5f));
	float right = ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x;
	dl->AddLine(ImVec2(start.x, start.y + height), ImVec2(right, start.y + height), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + height + S(8)));
}

int SaveFooter(int dirty, const char *noun, const char *tool)
{
	const Palette &c = Colors();
	float frame = ImGui::GetFrameHeight();
	ImVec2 p = ImGui::GetCursorScreenPos();
	float winX = ImGui::GetWindowPos().x;
	float right = winX + ImGui::GetContentRegionMax().x;
	ImGui::GetWindowDrawList()->AddLine(p, ImVec2(right, p.y), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(12));
	float rowY = ImGui::GetCursorPosY();

	// Left: driver tools, as the separate restart64.exe and reset-all.exe were.
	if (Button("Restart driver", true, ICON_RESTART))
	{
		if (state.AnyDirty() || ScaledDirty())
			Toast("Unsaved changes are not applied by a restart. Save first.", true);
		RunTool(L"--restart");
	}
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("restart64.exe\nRestarts the graphics driver so saved changes take effect.");
	ImGui::SameLine();
	ImGui::SetCursorPosY(rowY);
	if (Button("Reset all", true, ICON_REPAIR))
		RunTool(L"--reset-all");
	float leftEndX = ImGui::GetItemRectMax().x - winX;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("reset-all.exe\nRemoves the monitor overrides of every display. Scaled resolutions are not touched.");

	// Right: Cancel, Apply, OK, like the original dialog buttons.
	const char *labels[] = {"Cancel", "Apply", "OK"};
	std::string tips[] = {
		Format("%s: Cancel\nThrows away unsaved changes and reloads from the registry.", tool),
		Format("%s: OK, without closing\nWrites the changes to the registry. Ctrl+S", tool),
		Format("%s: OK, then restart64.exe\nWrites the changes, restarts the driver, and goes back to the old settings after %d seconds unless you press Keep.", tool, state.settings.autoRevertSeconds),
	};
	float bw = S(104);
	float total = bw * 3 + ImGui::GetStyle().ItemSpacing.x * 2;
	float rightStartX = ImGui::GetContentRegionMax().x - total;

	// Middle: unsaved status, centered horizontally and vertically aligned with the buttons.
	std::string status = dirty ? Format(ICON_WARNING "  %d %s%s with unsaved changes", dirty, noun, dirty == 1 ? "" : "s")
	                           : std::string(ICON_CHECK "  All changes saved");
	float statusW = ImGui::CalcTextSize(status.c_str()).x;
	float centerX = (ImGui::GetContentRegionMax().x - statusW) * 0.5f;
	float minX = leftEndX + S(16);
	float maxX = rightStartX - S(16) - statusW;
	if (maxX >= minX)
	{
		float statusX = IM_ROUND(ImClamp(centerX, minX, maxX));
		float statusY = IM_ROUND(rowY + (frame - ImGui::GetTextLineHeight()) * 0.5f);
		ImGui::SetCursorPos(ImVec2(statusX, statusY));
		ImGui::TextColored(dirty ? c.warning : c.textSecondary, "%s", status.c_str());
	}

	int pressed = 0;
	for (int i = 0; i < 3; i++)
	{
		ImGui::SetCursorPos(ImVec2(rightStartX + i * (bw + ImGui::GetStyle().ItemSpacing.x), rowY));
		bool hit = i == 2 ? AccentButton(labels[i], true, nullptr, bw) : Button(labels[i], i != 0 || dirty > 0, nullptr, bw);
		if (hit)
			pressed = i + 1;
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("%s", tips[i].c_str());
	}
	return pressed;
}

static void DrawFooter()
{
	int dirty = 0;
	for (int i = 0; i < state.list->GetCount(); i++)
		dirty += state.Dirty(i);
	switch (SaveFooter(dirty, "display", "CRU"))
	{
	case 1:
		Reload(), Toast("Changes discarded.");
		break;
	case 2:
		SaveAll();
		break;
	case 3:
		SaveAndRestart();
		break;
	}
}

//---------------------------------------------------------------------------
// Modal flows drawn above everything
//---------------------------------------------------------------------------
static bool BeginFlowDialog(const char *title)
{
	ImGuiViewport *vp = ImGui::GetMainViewport();
	ImVec2 workPos(vp->WorkPos.x, vp->WorkPos.y + AppCaptionHeight()), workSize(vp->WorkSize.x, vp->WorkSize.y - AppCaptionHeight());
	ImGui::SetNextWindowPos(workPos);
	ImGui::SetNextWindowSize(workSize);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, Colors().overlay);
	ImGui::Begin("##flow_overlay", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
	// Child windows created later (new pages, cards) are appended above everything; keep the overlay over them so nothing behind it is hovered or clicked.
	ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
	ImGui::End();
	ImGui::PopStyleColor();

	static const char *lastTitle;
	static double shownAt;
	if (title != lastTitle)
		lastTitle = title, shownAt = ImGui::GetTime(), KeepAnimating(0.2);
	float t = ImMin(1.0f, (float)(ImGui::GetTime() - shownAt) / 0.16f);
	float ease = 1 - (1 - t) * (1 - t) * (1 - t);
	ImGui::SetNextWindowPos(ImVec2(workPos.x + workSize.x * 0.5f, workPos.y + workSize.y * 0.5f + (1 - ease) * S(14)), 0, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(S(448), 0));
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.2f + 0.8f * ease);
	ImGui::SetNextWindowFocus();
	ImGui::PushStyleColor(ImGuiCol_WindowBg, Colors().panel);
	ImGui::PushStyleColor(ImGuiCol_Border, Colors().controlBorder);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(24)));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
	ImGui::Begin("##flow", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
	ImGui::PushFont(FontSubtitle);
	ImGui::TextUnformatted(title);
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
	return true;
}

static void EndFlowDialog()
{
	ImGui::End();
	ImGui::PopStyleVar(3);
	ImGui::PopStyleColor(2);
}

static void DrawFlow()
{
	const Palette &c = Colors();
	switch (flow)
	{
	case FlowNone:
		return;
	case FlowAskRestart:
		BeginFlowDialog("Changes saved");
		ImGui::TextWrapped("Restart the graphics driver to apply them now. If the screen stays black, the previous settings come back after %d seconds.", state.settings.autoRevertSeconds);
		ImGui::Spacing();
		if (AccentButton("Restart now", true, ICON_RESTART))
			StartRestart(FlowRestarting);
		ImGui::SameLine();
		if (Button("Later"))
			flow = FlowNone;
		EndFlowDialog();
		break;
	case FlowRestarting:
	case FlowReverting:
		BeginFlowDialog(flow == FlowReverting ? "Reverting..." : "Restarting graphics driver...");
		ImGui::TextColored(c.textSecondary, "The screen may flicker or go black for a few seconds.");
		EndFlowDialog();
		break; // AppTick waits for the restart
	case FlowCountdown:
	{
		double left = ImMax(0.0, state.settings.autoRevertSeconds - (GetTickCount64() - countdownAt) / 1000.0);
		BeginFlowDialog("Keep these display settings?");
		if (restartFailed)
			ImGui::TextWrapped("The graphics driver did not restart. The changes are saved, but they need a reboot to apply.");
		ImGui::TextWrapped("Reverting to the previous settings in %d seconds.", (int)left + 1);
		ImGui::ProgressBar((float)(left / state.settings.autoRevertSeconds), ImVec2(-FLT_MIN, S(4)), "");
		ImGui::Spacing();
		bool keep = AccentButton("Keep changes", true, ICON_CHECK);
		ImGui::SameLine();
		bool revert = Button("Revert", true, ICON_UNDO);
		EndFlowDialog();
		if (keep)
		{
			flow = FlowNone;
			Toast("Settings kept.");
		}
		else if (revert) // AppTick reverts when the time is up
			Revert();
		break;
	}
	case FlowToolRunning:
		BeginFlowDialog("Running tool...");
		ImGui::TextColored(c.textSecondary, "Finish in the tool's window.");
		EndFlowDialog();
		if (ChildDone())
		{
			flow = FlowNone;
			info::Refresh();
			if (!ScaledDirty())
				ScaledReload();
			if (reloadPending || !state.AnyDirty())
				Reload();
			else
				Toast("The registry changed. Discard to reload, or Save to overwrite it.", true);
		}
		break;
	}
}

static void DrawToast()
{
	double age = ImGui::GetTime() - toastAt;
	if (age > 4.5 || toastText.empty())
		return;
	const Palette &c = Colors();
	float alpha = age > 4 ? (float)(4.5 - age) * 2 : ImMin(1.0f, (float)age / 0.15f);
	float rise = age < 0.25 ? 1 - (float)(age / 0.25) : 0; // slides up as it appears
	rise = rise * rise;
	ImGuiViewport *vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y - S(72) + rise * S(24)), 0, ImVec2(0.5f, 1));
	ImGui::SetNextWindowBgAlpha(alpha);
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, c.panel);
	ImGui::PushStyleColor(ImGuiCol_Border, toastError ? c.danger : c.controlBorder);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16), S(12)));
	ImGui::Begin("##toast", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoSavedSettings);
	ImGui::TextColored(toastError ? c.danger : c.text, "%s  %s", toastError ? ICON_WARNING : ICON_INFO, toastText.c_str());
	ImGui::End();
	ImGui::PopStyleVar(3);
	ImGui::PopStyleColor(2);
}

//---------------------------------------------------------------------------
// App contract
//---------------------------------------------------------------------------
bool AppInit()
{
	state.settings = store::LoadSettings();
	SetThemeMode(state.settings.theme);
	SetMica(state.settings.mica);
	ApplyTheme(Dpi());
	AppApplyWindowTheme();
	AppSetBackgroundEnabled(state.settings.animatedBackground);
	info::Refresh();
	ScaledInit();
	state.list = std::make_unique<DisplayListClass>();
	if (!state.list->Load())
	{
		MessageBoxW(AppWindow(), L"Failed to load displays from the registry.\nTry running as administrator.", L"Error", MB_ICONERROR);
		return false;
	}
	if (state.list->GetCount() == 0)
	{
		MessageBoxW(AppWindow(), L"No displays found in the registry.\nUse Restart driver or reboot to redetect displays.", L"Error", MB_ICONERROR);
		// Still open so the tools (restart, reset all) stay reachable.
		if (MessageBoxW(AppWindow(), L"Restart the graphics driver now?", L"ResolutionHub", MB_YESNO | MB_ICONQUESTION) == IDYES)
			RunSelf(L"--restart");
		return false;
	}
	TakeSaved();
	if (state.settings.checkUpdates)
		update::Start(state.settings.updateRepo);
	return true;
}

bool AppAnimating()
{
	return Animating() || flow != FlowNone || EditorOpen() || ImGui::GetTime() - toastAt < 5;
}

bool AppRequestClose()
{
	if (flow == FlowRestarting || flow == FlowReverting || flow == FlowCountdown)
		return false;
	if (!state.AnyDirty() && !ScaledDirty())
		return true;
	switch (MessageBoxW(AppWindow(), L"Save changes before closing?", L"ResolutionHub", MB_YESNOCANCEL | MB_ICONQUESTION))
	{
	case IDYES:
		if (state.AnyDirty())
		{
			std::string error = WriteMonitors();
			if (!error.empty())
			{
				MessageBoxW(AppWindow(), Wide(error).c_str(), L"Error", MB_ICONERROR);
				return false;
			}
			if (ScaledDirty()) // the window stays open if that save fails
				reloadPending = true, Reload();
		}
		return !ScaledDirty() || ScaledSave();
	case IDNO:
		return true;
	}
	return false;
}

void AppShutdown() {}

void AppTick()
{
	if (flow == FlowRestarting || flow == FlowReverting)
	{
		DWORD exitCode = 0;
		if (!ChildDone(&exitCode))
			return;
		if (flow == FlowRestarting)
		{
			flow = FlowCountdown; // also after a failed restart: going back is the safe default
			restartFailed = exitCode != 0;
			countdownAt = GetTickCount64();
		}
		else
		{
			flow = FlowNone;
			if (revertFailed)
				Toast("Revert failed. Use Reset all for monitors, or Default for scaled resolutions.", true);
			else if (exitCode != 0)
				Toast("Previous settings restored, but the driver did not restart. Reboot to apply them.", true);
			else
				Toast("Previous settings restored.");
		}
		if (reloadPending || !state.AnyDirty())
			Reload();
		if (!ScaledDirty())
			ScaledReload();
		info::Refresh();
	}
	else if (flow == FlowCountdown && GetTickCount64() - countdownAt >= state.settings.autoRevertSeconds * 1000ULL)
		Revert();
}

void AppDisplaysChanged() { displaysChanged = true; }

void AppSessionEnding()
{
	if ((flow == FlowRestarting || flow == FlowCountdown) && revertFn)
	{
		revertFn();
		flow = FlowNone;
	}
}

void AppFrame()
{
	const Palette &c = Colors();
	ImGuiViewport *vp = ImGui::GetMainViewport();
	if (displaysChanged && flow == FlowNone && !EditorOpen())
	{
		displaysChanged = false;
		info::Refresh();
		if (!state.AnyDirty())
			Reload();
	}
	std::string message = update::TakeMessage();
	if (!message.empty())
		Toast(message);
	DisplayClass *d = state.D();
	bool enabled = d->DisplayDeletePossible();

	if (ImTextureID web = AppBackground(false))
		ImGui::GetBackgroundDrawList()->AddImage(web, vp->Pos, ImVec2(vp->Pos.x + vp->Size.x, vp->Pos.y + vp->Size.y));

	bool blocked = EditorOpen() || flow != FlowNone;
	if (!blocked && state.ws == WsMonitors)
	{
		TrackHistory();
		ImGuiIO &io = ImGui::GetIO();
		if (!io.WantTextInput && io.KeyCtrl)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift)
				Undo();
			if (ImGui::IsKeyPressed(ImGuiKey_Y) || (ImGui::IsKeyPressed(ImGuiKey_Z) && io.KeyShift))
				Redo();
			if (ImGui::IsKeyPressed(ImGuiKey_S))
				SaveAll();
		}
	}

	ImGui::SetNextWindowPos(vp->WorkPos);
	ImGui::SetNextWindowSize(vp->WorkSize);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::Begin("##root", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
	ImGui::PopStyleVar();

	DrawTitleBar();
	float top = AppCaptionHeight();
	ImVec2 origin = ImGui::GetWindowPos();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	float width = vp->WorkSize.x;

	// Row 1: workspace tabs and driver tools.
	float navH = S(46);
	Glass(dl, ImVec2(origin.x, origin.y + top), ImVec2(origin.x + width, origin.y + top + navH), c.layer);
	dl->AddLine(ImVec2(origin.x, origin.y + top + navH - 1.0f), ImVec2(origin.x + width, origin.y + top + navH - 1.0f), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorPos(ImVec2(0, top));
	ImGui::BeginChild("##navbar", ImVec2(width, navH), 0, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
	DrawNavBar(navH);
	ImGui::EndChild();
	top += navH;

	// Row 2 in a workspace: its devices (monitors or GPUs), scrolling sideways when they do not fit.
	if (state.ws == WsMonitors || state.ws == WsScaled)
	{
		float barH = S(44) + S(12);
		Glass(dl, ImVec2(origin.x, origin.y + top), ImVec2(origin.x + width, origin.y + top + barH), c.layer);
		dl->AddLine(ImVec2(origin.x, origin.y + top + barH - 1.0f), ImVec2(origin.x + width, origin.y + top + barH - 1.0f), ImGui::GetColorU32(c.layerBorder));

		int hidden = 0;
		if (state.ws == WsMonitors)
			for (int i = 0; i < state.list->GetCount(); i++)
				hidden += !state.list->Get(i)->IsActive();
		std::string checkLabel;
		float checkW = 0, rightW = 0;
		if (hidden)
		{
			checkLabel = Format("Show disconnected (%d)", hidden);
			float checkBoxSz = ImGui::GetTextLineHeight() + S(6);
			checkW = checkBoxSz + ImGui::GetStyle().ItemInnerSpacing.x + ImGui::CalcTextSize(checkLabel.c_str()).x;
			rightW = checkW + S(24) + S(12);
		}

		ImGui::SetCursorPos(ImVec2(0, top));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(6)));
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, S(4));
		ImGui::BeginChild("##devicebar", ImVec2(ImMax(S(120), width - rightW), barH), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoBackground);
		ImGui::PopStyleVar(2);
		// Center the chips on the window, using last frame's width, without running under the checkbox.
		static float chipsW[2];
		int k = state.ws == WsMonitors ? 0 : 1;
		float maxX = width - rightW - S(24) - chipsW[k];
		if (chipsW[k] > 0 && maxX > S(24))
			ImGui::SetCursorPosX(IM_ROUND(ImMin((width - chipsW[k]) * 0.5f, maxX)));
		float chipsX = ImGui::GetCursorScreenPos().x;
		if (state.ws == WsMonitors)
			DrawMonitorBar();
		else
			DrawScaledDeviceBar();
		chipsW[k] = ImGui::GetItemRectMax().x - chipsX;
		ImGui::EndChild();

		if (hidden)
		{
			ImGui::SetCursorPos(ImVec2(width - S(24) - checkW, top + S(6) + (S(44) - ImGui::GetFrameHeight()) * 0.5f));
			bool show = state.showDisconnected;
			if (FrameCheck(checkLabel.c_str(), show, &show))
				state.showDisconnected = show;
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
				ImGui::SetTooltip("Displays that are not plugged in now. Their overrides still apply when they are.");
		}
		top += barH;
	}
	dl->AddRectFilled(ImVec2(origin.x, origin.y + top), ImVec2(origin.x + width, origin.y + vp->WorkSize.y), ImGui::GetColorU32(c.layer));

	// Page transition: the content fades and rises a few pixels when the workspace, display or tab changes.
	static int lastKey = -1;
	static double changedAt;
	int key = state.ws * 10000 + state.page * 1000 + (state.ws == WsMonitors ? state.current : 0);
	if (key != lastKey)
	{
		lastKey = key;
		changedAt = ImGui::GetTime();
		KeepAnimating(0.25);
	}
	float tIn = ImMin(1.0f, (float)(ImGui::GetTime() - changedAt) / 0.22f);
	float easeIn = 1 - (1 - tIn) * (1 - tIn) * (1 - tIn);
	ImGui::SetCursorPos(ImVec2(0, top + (1 - easeIn) * S(10)));
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.15f + 0.85f * easeIn);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(8)));
	ImGui::BeginChild("##content", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse); // the page child scrolls
	ImGui::PopStyleVar();

	std::string newer = update::NewerTag();
	if (!newer.empty())
	{
		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(c.accent, ICON_GLOBE "  ResolutionHub %s is available.", newer.c_str());
		ImGui::SameLine();
		if (Button("Open release page", true))
			store::OpenInExplorer(update::ReleaseUrl());
	}

	if (state.ws != WsMonitors)
	{
		if (state.ws == WsHome)
			DrawHomePage();
		else if (state.ws == WsScaled)
			DrawScaledWorkspace();
		else
			DrawSettingsPage();
		ImGui::EndChild();
		ImGui::PopStyleVar(); // page transition alpha
		ImGui::End();
		DrawEditors();
		DrawFlow();
		DrawToast();
		return;
	}

	DrawHeader(d);
	DrawTabs();

	float footer = S(12) + ImGui::GetFrameHeight(); // matches DrawFooter
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::BeginChild("##page", ImVec2(0, -footer - S(8)));
	ImGui::PopStyleVar();
	switch (state.page)
	{
	case PageResolutions:
	{
		if (!enabled)
		{
			ImGui::TextColored(c.warning, ICON_WARNING "  This display's override will be deleted when you save. Press Keep to undo.");
			ImGui::Dummy(ImVec2(0, S(4)));
		}
		// 2x2 grid: detailed | standard, extension blocks | established. Rows size to content, capped to window height.
		auto listCardHeight = [](int count) {
			int rows = ImMax(count, 3);
			const ImGuiStyle &st = ImGui::GetStyle();
			float rowH = ImGui::GetTextLineHeight() + S(12);
			float listH = rows * rowH + (rows - 1) * S(2) + S(8) + 2.0f;
			float captionH = FontStrong->FontSize + st.ItemSpacing.y + S(4);
			return S(24) + captionH + listH + st.ItemSpacing.y + ImGui::GetFrameHeight() + 2.0f;
		};
		int detailedCount = 0;
		if (enabled)
		{
			char tmp[TEXTSIZE];
			auto *dlst = d->DetailedResolutions();
			detailedCount = dlst->GetCount();
			if (detailedCount == 0 && dlst->GetMaxCount() > d->Properties()->GetCount())
				detailedCount = 1;
			for (int i = 0; d->DetailedGetStandardText(i, tmp, TEXTSIZE); i++)
				detailedCount++;
			for (int i = 0; i < 4 && detailedCount < 4; i++)
				if (d->Properties()->GetText(i, tmp, TEXTSIZE))
					detailedCount++;
		}
		int standardCount = enabled ? ImMax(1, d->StandardResolutions()->GetCount()) : 0;
		int extCount = enabled ? ImMax(1, d->ExtensionBlocks()->GetCount()) : 0;

		float avail = ImGui::GetContentRegionAvail().y - S(4);
		float gaps = S(6) * 4; // cell padding above and below each row
		float estH = S(200);
		float minRow = listCardHeight(2);
		float wantRow1 = ImMax(listCardHeight(detailedCount), listCardHeight(standardCount));
		float wantRow2 = ImMax(listCardHeight(extCount), estH);
		float maxRow2 = ImMax(estH, avail - gaps - minRow);
		wantRow2 = ImMin(wantRow2, maxRow2);
		float maxRow1 = ImMax(minRow, avail - gaps - wantRow2);
		wantRow1 = ImMin(wantRow1, maxRow1);
		float row1 = Smooth(ImGui::GetID("##row1"), wantRow1);
		float row2 = Smooth(ImGui::GetID("##row2"), wantRow2);
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(6), S(6)));
		if (ImGui::BeginTable("##res", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
		{
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			DrawDetailed(d, enabled, row1);
			ImGui::TableSetColumnIndex(1);
			DrawStandard(d, enabled, row1);
			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			DrawExtensions(d, enabled, row2);
			ImGui::TableSetColumnIndex(1);
			DrawEstablished(d, enabled, row2);
			ImGui::EndTable();
		}
		ImGui::PopStyleVar();
		break;
	}
	case PageProfiles:
		DrawProfilesPage();
		break;
	case PageRaw:
		DrawRawPage();
		break;
	case PageInstaller:
		DrawInstallerPage();
		break;
	}
	ImGui::EndChild();
	DrawFooter();
	ImGui::EndChild();
	ImGui::PopStyleVar(); // page transition alpha
	ImGui::End();

	DrawEditors();
	DrawFlow();
	DrawToast();
}
