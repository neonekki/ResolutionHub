// Port of TDisplayForm (the main CRU window) plus the ResolutionHub monitors workspace:
// sidebar with displays and pages, undo/redo, save, driver restart with
// auto-revert, and the merged restart / reset-all / EDID installer tools.
#include <windows.h>
#include <cstring>
#include "app.h"
#include "app_state.h"
#include "core/display_info.h"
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
	FlowRestarting,  // child "CRU --restart /q" running, then countdown
	FlowCountdown,   // "Keep these settings?"
	FlowReverting,   // restoring previous registry state and restarting again
	FlowToolRunning, // restart / reset-all / installer child with its own UI
};
Flow flow = FlowNone;
HANDLE child;
double countdownAt;
std::function<void()> revertFn; // set by the save that started the restart
std::vector<Snapshot> beforeSave;
std::vector<bool> beforeSaveOverride;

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

bool ChildDone()
{
	if (!child)
		return true;
	if (WaitForSingleObject(child, 0) != WAIT_OBJECT_0)
		return false;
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
	state.savedOverride.assign(count, false);
	for (int i = 0; i < count; i++)
	{
		state.list->Get(i)->GetSnapshot(state.saved[i]);
		state.savedOverride[i] = state.list->Get(i)->IsOverride();
	}
	if ((int)state.history.size() != count)
		state.history.assign(count, History());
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
	if (state.current >= state.list->GetCount())
		state.current = 0;
	detailedSel = standardSel = extensionSel = -1;
	TakeSaved();
	return true;
}

static void RevertMonitors();
static void StartRestart(Flow next);

void AskRestart(std::function<void()> revert, bool restartNow)
{
	revertFn = std::move(revert);
	flow = FlowAskRestart;
	if (restartNow)
		StartRestart(FlowRestarting);
}

bool SaveAll()
{
	bool changed = state.AnyDirty();
	beforeSave = state.saved;
	beforeSaveOverride = state.savedOverride;
	bool ok = state.list->Save();
	Reload();
	if (!ok)
	{
		Toast("An error occurred while saving. Not all changes were saved.", true);
		return false;
	}
	if (changed)
		AskRestart(RevertMonitors, false);
	else
		Toast("No changes to save.");
	return true;
}

static void StartRestart(Flow next)
{
	child = RunSelf(L"--restart /q");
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
	if (revertFn)
		revertFn();
	StartRestart(FlowReverting);
}

static void RevertMonitors()
{
	for (int i = 0; i < state.list->GetCount() && i < (int)beforeSave.size(); i++)
	{
		DisplayClass *d = state.list->Get(i);
		if (SameSnapshot(state.saved[i], beforeSave[i]))
			continue; // not touched by the save being reverted
		if (!beforeSaveOverride[i])
			d->DisplayDelete(); // there was no override before: remove the new one
		else
			d->SetSnapshot(beforeSave[i]);
	}
	if (!state.list->Save())
		Toast("Revert failed. Use Reset all, or load a profile.", true);
	Reload();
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
static bool TopTab(const char *icon, const char *label, const char *tag, bool selected, const char *tooltip, float height)
{
	const Palette &c = Colors();
	ImGui::PushID(label);
	const float padX = S(12), gap = S(7), tagPadX = S(6);
	const float textW = FontStrong->CalcTextSizeA(FontStrong->FontSize, FLT_MAX, 0.0f, label).x;
	const float iconW = ImGui::CalcTextSize(icon).x;
	const float tagW = tag ? FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, tag).x + tagPadX * 2.0f : 0.0f;
	const float w = padX + iconW + gap + textW + (tag ? gap + tagW : 0.0f) + padX;
	ImVec2 p = ImGui::GetCursorScreenPos();
	bool clicked = ImGui::InvisibleButton("##tab", ImVec2(w, height));
	bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
	ImDrawList *dl = ImGui::GetWindowDrawList();

	const float pillH = ImGui::GetFrameHeight();
	const float pillY = IM_ROUND(p.y + (height - pillH) * 0.5f);
	ImVec2 pillA(p.x, pillY), pillB(p.x + w, pillY + pillH);
	if (selected)
	{
		dl->AddRectFilled(pillA, pillB, ImGui::GetColorU32(c.sidebarSelected), S(6));
		dl->AddRect(pillA, pillB, ImGui::GetColorU32(c.cardBorder), S(6));
		dl->AddRectFilled(ImVec2(p.x + padX, p.y + height - S(2)), ImVec2(p.x + w - padX, p.y + height), ImGui::GetColorU32(c.accent), S(1));
	}
	else if (hovered || held)
		dl->AddRectFilled(pillA, pillB, ImGui::GetColorU32(held ? c.activeFill : c.hoverFill), S(6));

	ImVec4 labelCol = (selected || hovered) ? c.text : c.textSecondary;
	ImVec4 iconCol = selected ? c.accent : labelCol;
	float x = p.x + padX;
	dl->AddText(ImVec2(x, IM_ROUND(p.y + (height - ImGui::GetTextLineHeight()) * 0.5f)), ImGui::GetColorU32(iconCol), icon);
	x += iconW + gap;
	dl->AddText(FontStrong, FontStrong->FontSize, ImVec2(x, IM_ROUND(p.y + (height - FontStrong->FontSize) * 0.5f)), ImGui::GetColorU32(labelCol), label);
	x += textW + gap;
	if (tag)
	{
		float th = FontSmall->FontSize + S(4);
		ImVec2 ta(x, IM_ROUND(p.y + (height - th) * 0.5f)), tb(x + tagW, ta.y + th);
		ImVec4 tagBg = selected
			? ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.16f : 0.12f)
			: ImVec4(c.text.x, c.text.y, c.text.z, c.dark ? 0.06f : 0.05f);
		ImVec4 tagBorder = selected
			? ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.36f : 0.28f)
			: c.layerBorder;
		dl->AddRectFilled(ta, tb, ImGui::GetColorU32(tagBg), S(4));
		dl->AddRect(ta, tb, ImGui::GetColorU32(tagBorder), S(4));
		dl->AddText(FontSmall, FontSmall->FontSize, ImVec2(IM_ROUND(ta.x + tagPadX), IM_ROUND(ta.y + S(2))), ImGui::GetColorU32(selected ? c.accent : c.textSecondary), tag);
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

	ImGui::PushID(label);
	ImGui::PushID(secondary);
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

	ImVec4 fill = held ? c.activeFill : selected ? c.sidebarSelected : hovered ? c.hoverFill : c.card;
	ImVec4 border = selected ? c.controlBorderStrong : hovered ? c.controlBorder : c.cardBorder;
	dl->AddRectFilled(p, b, ImGui::GetColorU32(fill), S(6));
	dl->AddRect(p, b, ImGui::GetColorU32(border), S(6));
	if (selected)
	{
		float barH = S(20);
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
		if (_strnicmp(state.DisplayName(i, false).c_str(), edidId.c_str(), edidId.size()) == 0 && state.list->Get(i)->IsActive())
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
	ImGui::SetCursorPosX(S(24));
	if (TopTab(ICON_HOME, "Home", nullptr, state.ws == WsHome, nullptr, height))
		state.ws = WsHome;
	ImGui::SameLine(0, S(4));
	if (TopTab(ICON_MONITOR, "Monitors", "CRU", state.ws == WsMonitors, "Monitor overrides: resolutions, refresh rates, timings and EDID data (Custom Resolution Utility)", height))
		state.ws = WsMonitors;
	ImGui::SameLine(0, S(4));
	if (TopTab(ICON_CALC, "Scaled resolutions", "SRE", state.ws == WsScaled, "Resolutions the GPU scales to your panel (Scaled Resolution Editor)", height))
		state.ws = WsScaled;
	float tabsEndX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x;

	// Driver tools and settings on the right, aligned to the 24 px content rail.
	const char *labels[] = {"Restart driver", "Reset all", "Settings"};
	const char *icons[] = {ICON_RESTART, ICON_REPAIR, ICON_SETTINGS};
	const float sp = ImGui::GetStyle().ItemSpacing.x;
	const float w0 = ButtonWidth(labels[0], icons[0]);
	const float w1 = ButtonWidth(labels[1], icons[1]);
	const float w2 = ButtonWidth(labels[2], icons[2]);
	const float divGap = S(16);
	const float total = w0 + sp + w1 + divGap + w2 + S(24);
	const float frameH = ImGui::GetFrameHeight();
	const float y = IM_ROUND((height - frameH) * 0.5f);

	ImGui::SameLine(ImMax(tabsEndX + S(12), ImGui::GetWindowWidth() - total));
	ImGui::SetCursorPosY(y);
	if (Button(labels[0], true, icons[0], w0))
	{
		if (state.AnyDirty() || ScaledDirty())
			Toast("Unsaved changes are not applied by a restart. Save first.", true);
		RunTool(L"--restart");
	}
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Restarts the graphics driver so saved changes take effect (restart64.exe)");
	ImGui::SameLine();
	ImGui::SetCursorPosY(y);
	if (Button(labels[1], true, icons[1], w1))
		RunTool(L"--reset-all");
	ImVec2 resetMin = ImGui::GetItemRectMin(), resetMax = ImGui::GetItemRectMax();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Removes the monitor overrides of every display (reset-all.exe). Scaled resolutions are not touched.");

	float divX = IM_ROUND(resetMax.x + divGap * 0.5f);
	float divTop = IM_ROUND(resetMin.y + (frameH - S(16)) * 0.5f);
	ImGui::GetWindowDrawList()->AddLine(ImVec2(divX, divTop), ImVec2(divX, divTop + S(16)), ImGui::GetColorU32(c.layerBorder));

	ImGui::SameLine(0, divGap);
	ImGui::SetCursorPosY(y);
	bool settingsPressed = state.ws == WsSettings ? AccentButton(labels[2], true, icons[2], w2) : Button(labels[2], true, icons[2], w2);
	if (settingsPressed)
		OpenSettings();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Appearance, auto-revert and updates");
}

static void DrawMonitorBar()
{
	for (int i = 0; i < state.list->GetCount(); i++)
	{
		DisplayClass *d = state.list->Get(i);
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
		if (i > 0)
			ImGui::SameLine(0, S(8));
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
		float tableWidth = ImMin(ImGui::GetContentRegionAvail().x, labelWidth + S(88) * 4);
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(4), S(4)));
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

static void DrawDetailed(DisplayClass *d, bool enabled, float height)
{
	DetailedResolutionListClass *list = d->DetailedResolutions();
	char text[TEXTSIZE];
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
	std::string name = state.DisplayName(state.current, false);
	size_t dash = name.find(" - ");
	std::string title = dash != std::string::npos ? name.substr(dash + 3) : name;
	std::string status = Trimmed(state.DisplayName(state.current, true).substr(name.size()).c_str());

	ImGui::PushFont(FontTitle);
	ImGui::TextUnformatted(title.c_str());
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() - S(4));
	ImGui::TextColored(c.textSecondary, "%s  \xc2\xb7  %s%s", name.substr(0, dash).c_str(), d->IsActive() ? "Connected" : "Not connected",
	                   status.empty() ? "" : ("  \xc2\xb7  " + status).c_str());
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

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
	float minRightX = ImGui::GetItemRectMax().x - ImGui::GetWindowPos().x + S(8);
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Save this display's EDID to a file, or as a standalone installer .exe");

	float side = ImGui::GetFrameHeight();
	float rightX = ImGui::GetContentRegionMax().x - side * 2 - ImGui::GetStyle().ItemSpacing.x;
	ImGui::SameLine(ImMax(minRightX, rightX));
	History &h = CurrentHistory();
	if (IconButton("undo", ICON_UNDO, "Undo (Ctrl+Z)", !h.undo.empty()))
		Undo();
	ImGui::SameLine();
	if (IconButton("redo", ICON_REDO, "Redo (Ctrl+Y)", !h.redo.empty()))
		Redo();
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
	float height = S(36);
	ImVec2 badgeText = FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0, "Advanced");
	ImVec2 badgePad(S(7), S(2));
	float badgeW = badgeText.x + badgePad.x * 2;
	float badgeH = badgeText.y + badgePad.y * 2;

	for (auto &t : tabs)
	{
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
			dl->AddRectFilled(ImVec2(p.x, p.y + S(2)), ImVec2(p.x + w, p.y + height - S(4)), ImGui::GetColorU32(held ? c.activeFill : c.hoverFill), S(4));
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
		if (selected)
			dl->AddRectFilled(ImVec2(p.x + S(12), p.y + height - S(3)), ImVec2(p.x + w - S(12), p.y + height), ImGui::GetColorU32(c.accent), S(1.5f));
		ImGui::SameLine(0, S(4));
		ImGui::PopID();
	}
	ImGui::NewLine();
	float right = ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x;
	dl->AddLine(ImVec2(start.x, start.y + height), ImVec2(right, start.y + height), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorScreenPos(ImVec2(start.x, start.y + height + S(16)));
}

int SaveFooter(int dirty, const char *noun, const char *saveTip)
{
	const Palette &c = Colors();
	float frame = ImGui::GetFrameHeight();
	ImVec2 p = ImGui::GetCursorScreenPos();
	float right = ImGui::GetWindowPos().x + ImGui::GetContentRegionMax().x;
	ImGui::GetWindowDrawList()->AddLine(p, ImVec2(right, p.y), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(12));
	float rowY = ImGui::GetCursorPosY();
	ImGui::SetCursorPosY(rowY + (frame - ImGui::GetTextLineHeight()) * 0.5f);
	if (dirty)
		ImGui::TextColored(c.warning, ICON_WARNING "  %d %s%s with unsaved changes", dirty, noun, dirty == 1 ? "" : "s");
	else
		ImGui::TextColored(c.textSecondary, ICON_CHECK "  All changes saved");

	const char *labels[] = {"Discard", "Save", "Save and restart"};
	const char *icons[] = {ICON_UNDO, ICON_SAVE, ICON_FLASH};
	float widths[3], total = 0;
	for (int i = 0; i < 3; i++)
	{
		widths[i] = ImMax(S(96), ButtonWidth(labels[i], icons[i]) + S(8));
		total += widths[i];
	}
	total += ImGui::GetStyle().ItemSpacing.x * 2;
	int pressed = 0;
	ImGui::SameLine(ImGui::GetContentRegionMax().x - total);
	ImGui::SetCursorPosY(rowY);
	if (Button(labels[0], dirty > 0, icons[0], widths[0]))
		pressed = 1;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("Throw away unsaved changes and reload from the registry (the original Cancel)");
	ImGui::SameLine();
	ImGui::SetCursorPosY(rowY);
	if (Button(labels[1], true, icons[1], widths[1]))
		pressed = 2;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("%s", saveTip);
	ImGui::SameLine();
	ImGui::SetCursorPosY(rowY);
	if (AccentButton(labels[2], true, icons[2], widths[2]))
		pressed = 3;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Save, restart the graphics driver, and go back to the old settings after %d seconds unless you press Keep", state.settings.autoRevertSeconds);
	return pressed;
}

static void DrawFooter()
{
	int dirty = 0;
	for (int i = 0; i < state.list->GetCount(); i++)
		dirty += state.Dirty(i);
	switch (SaveFooter(dirty, "display", "Write all displays to the registry (the original OK). Ctrl+S"))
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

	ImGui::SetNextWindowPos(ImVec2(workPos.x + workSize.x * 0.5f, workPos.y + workSize.y * 0.5f), 0, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowSize(ImVec2(S(448), 0));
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
	ImGui::PopStyleVar(2);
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
		if (ChildDone())
		{
			if (flow == FlowRestarting)
			{
				flow = FlowCountdown;
				countdownAt = ImGui::GetTime();
			}
			else
			{
				flow = FlowNone;
				Toast("Previous settings restored.");
			}
			if (!state.AnyDirty())
				Reload();
			if (!ScaledDirty())
				ScaledReload();
			info::Refresh();
		}
		break;
	case FlowCountdown:
	{
		double left = state.settings.autoRevertSeconds - (ImGui::GetTime() - countdownAt);
		BeginFlowDialog("Keep these display settings?");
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
		else if (revert || left <= 0)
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
			if (!state.AnyDirty())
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
	float alpha = age > 4 ? (float)(4.5 - age) * 2 : 1;
	ImGuiViewport *vp = ImGui::GetMainViewport();
	ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + vp->WorkSize.y - S(72)), 0, ImVec2(0.5f, 1));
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
	return flow != FlowNone || EditorOpen() || ImGui::GetTime() - toastAt < 5;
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
		if (state.AnyDirty() && !state.list->Save())
		{
			MessageBoxW(AppWindow(), L"An error occurred while saving. Not all changes were saved.", L"Error", MB_ICONERROR);
			return false;
		}
		return !ScaledDirty() || ScaledSave();
	case IDNO:
		return true;
	}
	return false;
}

void AppShutdown() {}

void AppFrame()
{
	const Palette &c = Colors();
	ImGuiViewport *vp = ImGui::GetMainViewport();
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
		float barH = S(44) + S(20);
		Glass(dl, ImVec2(origin.x, origin.y + top), ImVec2(origin.x + width, origin.y + top + barH), c.layer);
		dl->AddLine(ImVec2(origin.x, origin.y + top + barH - 1.0f), ImVec2(origin.x + width, origin.y + top + barH - 1.0f), ImGui::GetColorU32(c.layerBorder));
		ImGui::SetCursorPos(ImVec2(0, top));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(8)));
		ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, S(4));
		ImGui::BeginChild("##devicebar", ImVec2(width, barH), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoBackground);
		ImGui::PopStyleVar(2);
		if (state.ws == WsMonitors)
			DrawMonitorBar();
		else
			DrawScaledDeviceBar();
		ImGui::EndChild();
		top += barH;
	}
	dl->AddRectFilled(ImVec2(origin.x, origin.y + top), ImVec2(origin.x + width, origin.y + vp->WorkSize.y), ImGui::GetColorU32(c.layer));

	ImGui::SetCursorPos(ImVec2(0, top));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(12)));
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
		ImGui::End();
		DrawEditors();
		DrawFlow();
		DrawToast();
		return;
	}

	DrawHeader(d);
	DrawLiveStrip(state.DeviceId());
	ImGui::Dummy(ImVec2(0, S(4)));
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
		// 2x2 grid: detailed | standard, extension blocks | established. Rows share one height.
		float avail = ImGui::GetContentRegionAvail().y - ImGui::GetStyle().ItemSpacing.y;
		float row2 = S(232);
		float gaps = S(6) * 4; // cell padding above and below each row
		float row1 = avail - row2 - gaps > S(240) ? avail - row2 - gaps : S(240);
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
	ImGui::End();

	DrawEditors();
	DrawFlow();
	DrawToast();
}
