// Scaled resolutions workspace: port of SRE 1.0's MainWindow (GPU list, add / delete /
// delete all / default, import / export, copy / paste, OK = Save) plus undo / redo,
// quick-add presets, an aspect ratio helper, per-GPU profiles and save with auto-revert.
#include <windows.h>
#include <cmath>
#include "SRE.h"
#include "app_state.h"
#include "core/display_info.h"
#include "dialogs.h"
#include "fields.h"
#include "icons.h"
#include "theme.h"

using namespace ui;

namespace {

SRE::GpuList gpus;
std::vector<SRE::Gpu> loaded;            // as read from the registry
std::vector<SRE::ResolutionList> edited; // working copy per GPU
struct ListHistory
{
	std::vector<SRE::ResolutionList> undo, redo;
	SRE::ResolutionList last;
	bool init = false;
};
std::vector<ListHistory> history;
int current = 0;
int selected = -1;
char widthText[8], heightText[8];
char profileName[64];

std::string Narrow(const std::wstring &w)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
	std::string s(n ? n - 1 : 0, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
	return s;
}

std::wstring Wide(const std::string &s)
{
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
	std::wstring w(n ? n - 1 : 0, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
	return w;
}

bool Valid() { return current >= 0 && current < (int)edited.size(); }
SRE::ResolutionList &List() { return edited[current]; }
const SRE::Gpu &Gpu() { return loaded[current]; }
bool Dirty(int i) { return edited[i] != loaded[i].GetResolutionList(); }

const char *TypeName(const SRE::Gpu &gpu) { return gpu.GetType() == SRE::GpuType::Amd ? "AMD" : gpu.GetType() == SRE::GpuType::Nvidia ? "NVIDIA" : "Unknown"; }

int ParseInt(const char *text)
{
	if (!*text)
		return -1;
	for (const char *p = text; *p; p++)
		if (*p < '0' || *p > '9')
			return -1;
	return atoi(text);
}

void FillBoxes(const SRE::Resolution &r)
{
	snprintf(widthText, sizeof widthText, "%d", r.width);
	snprintf(heightText, sizeof heightText, "%d", r.height);
}

void Track()
{
	ListHistory &h = history[current];
	if (!h.init)
	{
		h.last = List();
		h.init = true;
		return;
	}
	if (List() == h.last)
		return;
	h.undo.push_back(h.last);
	if (h.undo.size() > 200)
		h.undo.erase(h.undo.begin());
	h.redo.clear();
	h.last = List();
}

void Undo()
{
	ListHistory &h = history[current];
	if (h.undo.empty())
		return;
	h.redo.push_back(h.last);
	h.last = h.undo.back();
	h.undo.pop_back();
	List() = h.last;
	selected = -1;
}

void Redo()
{
	ListHistory &h = history[current];
	if (h.redo.empty())
		return;
	h.undo.push_back(h.last);
	h.last = h.redo.back();
	h.redo.pop_back();
	List() = h.last;
	selected = -1;
}

void Load()
{
	gpus = SRE::GpuList();
	loaded.clear();
	edited.clear();
	history.clear();
	gpus.Load();
	SRE::Gpu gpu;
	for (int i = 0; gpus.Get(i, gpu); i++)
	{
		loaded.push_back(gpu);
		edited.push_back(gpu.GetResolutionList());
	}
	history.resize(loaded.size());
	if (current >= (int)loaded.size())
		current = 0;
	selected = -1;
}

// Writes the given lists to every GPU, like OkButtonClick. Returns false with a toast on failure.
bool Write(const std::vector<SRE::ResolutionList> &lists)
{
	for (int i = 0; i < (int)loaded.size(); i++)
	{
		SRE::Gpu gpu = loaded[i];
		if (gpu.SetResolutionList(lists[i]))
			gpus.Set(i, gpu);
	}
	int count = gpus.Save();
	if (count <= 0)
	{
		Toast("Failed to save changes.", true);
		return false;
	}
	if (count != gpus.GetCount())
	{
		Toast("Failed to save some changes.", true);
		return false;
	}
	return true;
}

void Save(bool restartNow)
{
	bool changed = ScaledDirty();
	std::vector<SRE::ResolutionList> before;
	for (const SRE::Gpu &gpu : loaded)
		before.push_back(gpu.GetResolutionList());
	if (!Write(edited))
		return;
	Load();
	if (!changed)
	{
		Toast("No changes to save.");
		return;
	}
	AskRestart([before] {
		if (!Write(before))
			Toast("Revert failed. Restore the GPU's defaults with Default, then save.", true);
		Load();
	}, restartNow);
}

void Add(const SRE::Resolution &r)
{
	if (!List().Add(r))
		return;
	selected = List().GetIndex(r);
}

// Copy / paste keep SRE's text format (one "width x height" per line).
void Copy() { ImGui::SetClipboardText(Narrow(List().GetText()).c_str()); }

bool CanPaste(std::string &text)
{
	const char *clip = ImGui::GetClipboardText();
	if (!clip || !*clip)
		return false;
	text = clip;
	SRE::ResolutionList test = List();
	return test.SetText(Wide(text)) && test != List();
}

void Import()
{
	std::string path;
	if (!OpenFileDialog(L"Import", {{L"Text Files (*.txt)", L"*.txt"}, {L"All Files (*.*)", L"*.*"}}, path))
		return;
	if (!List().Import(Wide(path)))
		Toast("Failed to import file.", true);
	selected = -1;
}

void Export()
{
	std::string path;
	int type = 1;
	if (!SaveFileDialog(L"Export", {{L"Text File (*.txt)", L"*.txt"}}, L"txt", path, type))
		return;
	if (!List().Export(Wide(path)))
		Toast("Failed to export file.", true);
	else
		Toast("Exported " + path.substr(path.find_last_of('\\') + 1));
}

//---------------------------------------------------------------------------
// Cards
//---------------------------------------------------------------------------
void DrawListCard(float height)
{
	const Palette &c = Colors();
	SRE::ResolutionList &list = List();
	if (!BeginCard("##sre_list", "Resolutions", height))
	{
		EndCard();
		return;
	}
	// Width x Height + Add (Enter in either box adds, like the original).
	int w = ParseInt(widthText), h = ParseInt(heightText);
	bool wOk = list.IsValidWidth(w), hOk = list.IsValidHeight(h);
	float box = S(84);
	bool enter = false;
	ImGui::PushStyleColor(ImGuiCol_Text, wOk || !*widthText ? c.text : c.textInvalid);
	ImGui::SetNextItemWidth(box);
	bool edited = ImGui::InputTextWithHint("##w", "Width", widthText, 6, ImGuiInputTextFlags_CharsDecimal);
	enter |= ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
	ImGui::PopStyleColor();
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("x");
	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, hOk || !*heightText ? c.text : c.textInvalid);
	ImGui::SetNextItemWidth(box);
	edited |= ImGui::InputTextWithHint("##h", "Height", heightText, 6, ImGuiInputTextFlags_CharsDecimal);
	enter |= ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
	ImGui::PopStyleColor();
	w = ParseInt(widthText), h = ParseInt(heightText);
	wOk = list.IsValidWidth(w), hOk = list.IsValidHeight(h);
	SRE::Resolution typed(w, h);
	// Typing a resolution that is in the list selects it (RefreshResolutionsListBoxIndex).
	if (edited)
		selected = wOk && hOk ? list.GetIndex(typed) : -1;
	bool canAdd = wOk && hOk && !list.IsAdded(typed);
	ImGui::SameLine();
	if (AccentButton("Add", canAdd, ICON_ADD) || (enter && canAdd))
		Add(typed);

	// The list: added resolutions in normal text, the driver's defaults in gray.
	std::vector<ListItem> items;
	SRE::Resolution r;
	for (int i = 0; list.Get(i, r); i++)
		items.push_back({Narrow(r.GetText()), r.added});
	if (items.empty())
		items.push_back({"No resolutions", false});
	ImGui::PushID("list");
	ListResult res = ListBox("##sre_res", items, &selected, 0, list.GetCount() > 0, ImGui::GetContentRegionAvail().x);
	ImGui::PopID();
	if (res.selectionChanged && list.Get(selected, r))
		FillBoxes(r);

	if (Button("Delete", selected >= 0 && selected < list.GetCount(), ICON_DELETE))
	{
		int keep = selected;
		if (list.Delete(selected))
		{
			selected = keep < list.GetCount() ? keep : list.GetCount() - 1;
			if (list.Get(selected, r))
				FillBoxes(r);
		}
	}
	ImGui::SameLine();
	if (Button("Delete all", list.GetCount() > 0, ICON_CLEAR))
		list.Clear(), selected = -1;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("Removes every resolution, the driver's defaults included");
	ImGui::SameLine();
	if (Button("Default", list != Gpu().GetDefaultResolutionList(), ICON_UNDO))
		list = Gpu().GetDefaultResolutionList(), selected = -1;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
		ImGui::SetTooltip("Back to the driver's own list of scaled resolutions");
	EndCard();
}

void DrawQuickAdd()
{
	const Palette &c = Colors();
	if (!BeginCard("##sre_quick", "Quick add"))
	{
		EndCard();
		return;
	}
	ImGui::TextColored(c.textSecondary, "Common scaled resolutions. Grayed out when already added or not allowed.");
	static const int presets[][2] = {
		{1024, 768}, {1280, 960}, {1280, 1024}, {1440, 1080}, {1600, 1200}, {1680, 1050}, {1728, 1080},
		{1280, 720}, {1600, 900}, {1920, 1080}, {1920, 1200}, {2560, 1080}, {2560, 1440}, {3200, 1800}, {3840, 1600}, {3840, 2160},
	};
	float right = ImGui::GetContentRegionMax().x;
	for (int i = 0; i < (int)(sizeof presets / sizeof presets[0]); i++)
	{
		SRE::Resolution r(presets[i][0], presets[i][1]);
		std::string label = Format("%d x %d", r.width, r.height);
		float w = ButtonWidth(label.c_str());
		if (i > 0)
		{
			ImGui::SameLine();
			if (ImGui::GetCursorPosX() + w > right)
				ImGui::NewLine();
		}
		bool ok = List().IsValidWidth(r.width) && List().IsValidHeight(r.height) && !List().IsAdded(r);
		ImGui::PushID(i);
		if (Button(label.c_str(), ok))
			Add(r);
		ImGui::PopID();
	}
	EndCard();
}

void DrawAspectHelper()
{
	const Palette &c = Colors();
	if (!BeginCard("##sre_aspect", "Aspect ratio helper"))
	{
		EndCard();
		return;
	}
	// Native panel: the active display on this GPU, else the primary one.
	static int nativeW, nativeH;
	static int ratio = 0, height = 0, lastGpu = -1;
	if (lastGpu != current || !nativeW)
	{
		const info::Display *pick = nullptr;
		std::string name = Narrow(Gpu().GetName());
		for (const info::Display &d : info::Displays())
			if (!pick || d.gpu == name || (d.primary && pick->gpu != name))
				pick = &d;
		nativeW = pick ? pick->width : 1920;
		nativeH = pick ? pick->height : 1080;
		height = nativeH;
		lastGpu = current;
	}
	static const char *names[] = {"4:3", "5:4", "16:10", "16:9", "21:9", "32:9"};
	static const float ratios[] = {4.f / 3, 5.f / 4, 16.f / 10, 16.f / 9, 64.f / 27, 32.f / 9};
	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(c.textSecondary, "Panel %d x %d.  Ratio", nativeW, nativeH);
	ImGui::SameLine();
	Combo("##ratio", ratio, std::vector<const char *>(names, names + 6), &ratio, {}, S(90));
	ImGui::SameLine();
	ImGui::TextColored(c.textSecondary, "Height");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(S(90));
	ImGui::InputInt("##aspect_h", &height, 0, 0);
	height = height < 1 ? 1 : height > 8192 ? 8192 : height;
	int width = (int)lroundf(height * ratios[ratio] / 2) * 2; // even widths scale cleanly
	SRE::Resolution r(width, height);
	bool ok = List().IsValidWidth(width) && List().IsValidHeight(height) && !List().IsAdded(r);
	ImGui::SameLine();
	if (AccentButton(Format("Add %d x %d", width, height).c_str(), ok, ICON_ADD))
		Add(r);

	// Picture of the panel: the image stretched to it, and outlined where it sits letterboxed.
	float panelAspect = (float)nativeW / nativeH, imageAspect = (float)width / height;
	float boxW = S(150), boxH = boxW / panelAspect;
	ImVec2 p = ImGui::GetCursorScreenPos();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 a(p.x, p.y + S(4)), b(a.x + boxW, a.y + boxH);
	dl->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, 0.10f)), S(3));
	ImVec2 ia = a, ib = b;
	if (imageAspect < panelAspect)
	{
		float iw = boxH * imageAspect;
		ia.x += (boxW - iw) * 0.5f, ib.x = ia.x + iw;
	}
	else
	{
		float ih = boxW / imageAspect;
		ia.y += (boxH - ih) * 0.5f, ib.y = ia.y + ih;
	}
	dl->AddRect(ia, ib, ImGui::GetColorU32(c.accent), S(2), 0, S(1.5f));
	dl->AddRect(a, b, ImGui::GetColorU32(c.controlBorderStrong), S(3));
	ImGui::Dummy(ImVec2(boxW, boxH + S(8)));
	ImGui::SameLine(0, S(16));
	ImGui::BeginGroup();
	ImGui::PushTextWrapPos(0);
	float stretch = panelAspect / imageAspect;
	if (fabsf(stretch - 1) < 0.01f)
		ImGui::TextColored(c.textSecondary, "Same shape as the panel: fills the screen with no stretching.");
	else
	{
		ImGui::TextColored(c.textSecondary, "Stretched (full panel scaling): fills the screen. The image is %s %.0f%%.", stretch > 1 ? "widened" : "made taller", fabsf(stretch - 1) * 100);
		if (imageAspect < panelAspect)
			ImGui::TextColored(c.textSecondary, "Letterboxed (aspect ratio scaling): the outline. Black bars of about %d px left and right.", (int)lroundf((nativeW - nativeH * imageAspect) / 2));
		else
			ImGui::TextColored(c.textSecondary, "Letterboxed (aspect ratio scaling): the outline. Black bars of about %d px top and bottom.", (int)lroundf((nativeH - nativeW / imageAspect) / 2));
		ImGui::TextColored(c.textDisabled, "Pick the scaling mode in the AMD or NVIDIA control panel.");
	}
	ImGui::PopTextWrapPos();
	ImGui::EndGroup();
	EndCard();
}

void DrawProfiles()
{
	const Palette &c = Colors();
	if (!BeginCard("##sre_profiles", "Profiles for this GPU"))
	{
		EndCard();
		return;
	}
	std::string dir = store::GpuProfileDir(Narrow(Gpu().GetName()));
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - ButtonWidth("Save as profile", ICON_SAVE) - ImGui::GetStyle().ItemSpacing.x);
	bool enter = ImGui::InputTextWithHint("##sre_profile_name", "Profile name, e.g. Competitive 4:3", profileName, sizeof profileName, ImGuiInputTextFlags_EnterReturnsTrue);
	std::string name = store::SafeFileName(profileName);
	ImGui::SameLine();
	if ((Button("Save as profile", !name.empty(), ICON_SAVE) || (enter && !name.empty())))
	{
		if (List().Export(Wide(dir + "\\" + name + ".txt")))
			Toast("Profile saved: " + name), profileName[0] = 0;
		else
			Toast("Failed to export file.", true);
	}
	auto files = store::ListFiles(dir, ".txt");
	if (files.empty())
		ImGui::TextColored(c.textSecondary, "No profiles yet. A profile is this GPU's list saved as a file.");
	for (size_t i = 0; i < files.size(); i++)
	{
		ImGui::PushID((int)i);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(files[i].name.c_str());
		ImGui::SameLine();
		ImGui::TextColored(c.textSecondary, "%s", store::FormatTime(files[i].time).c_str());
		float w = ButtonWidth("Load", ICON_OPEN) + ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;
		ImGui::SameLine(ImGui::GetContentRegionMax().x - w);
		if (Button("Load", true, ICON_OPEN))
		{
			if (List().Import(Wide(files[i].path)))
				Toast("Loaded " + files[i].name + ". Save to apply it."), selected = -1;
			else
				Toast("Failed to import file.", true);
		}
		ImGui::SameLine();
		if (IconButton("del", ICON_DELETE, "Delete this profile file"))
			store::DeleteFileUtf8(files[i].path);
		ImGui::PopID();
	}
	EndCard();
}

} // namespace

//---------------------------------------------------------------------------
// Workspace contract
//---------------------------------------------------------------------------
void ScaledInit() { Load(); }

void ScaledReload() { Load(); }

bool ScaledDirty()
{
	for (int i = 0; i < (int)edited.size(); i++)
		if (Dirty(i))
			return true;
	return false;
}

int ScaledGpuCount() { return (int)loaded.size(); }

int ScaledDirtyCount()
{
	int n = 0;
	for (int i = 0; i < (int)edited.size(); i++)
		n += Dirty(i);
	return n;
}

bool ScaledSave()
{
	bool ok = Write(edited);
	Load();
	return ok;
}

void DrawScaledDeviceBar()
{
	for (int i = 0; i < (int)loaded.size(); i++)
	{
		const SRE::Gpu &gpu = loaded[i];
		std::string secondary = TypeName(gpu);
		secondary += gpu.IsActive() ? " \xc2\xb7 active" : " \xc2\xb7 not active";
		if (gpu.IsModified())
			secondary += " \xc2\xb7 changed";
		if (Dirty(i))
			secondary += " \xc2\xb7 unsaved";
		if (i > 0)
			ImGui::SameLine(0, S(8));
		ImGui::PushID(i);
		if (DeviceChip(ICON_CALC, Narrow(gpu.GetName()).c_str(), secondary.c_str(), i == current, !gpu.IsActive(),
		            gpu.IsModified() ? "Changed by SRE or ResolutionHub before. Default restores the driver's list." : nullptr))
		{
			if (current != i)
				selected = -1, widthText[0] = heightText[0] = 0;
			current = i;
		}
		ImGui::PopID();
	}
}

void DrawScaledWorkspace()
{
	const Palette &c = Colors();
	if (!Valid())
	{
		ImGui::PushFont(FontTitle);
		ImGui::TextUnformatted("Scaled resolutions");
		ImGui::PopFont();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
		ImGui::PushTextWrapPos(0);
		ImGui::TextColored(c.textSecondary, "No AMD or NVIDIA GPU found. Scaled resolutions need an AMD or NVIDIA driver. Intel and other GPUs are not supported by SRE.");
		ImGui::PopTextWrapPos();
		return;
	}

	bool blocked = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId);
	if (!blocked)
	{
		Track();
		ImGuiIO &io = ImGui::GetIO();
		if (!io.WantTextInput && io.KeyCtrl)
		{
			if (ImGui::IsKeyPressed(ImGuiKey_Z) && !io.KeyShift)
				Undo();
			if (ImGui::IsKeyPressed(ImGuiKey_Y) || (ImGui::IsKeyPressed(ImGuiKey_Z) && io.KeyShift))
				Redo();
			if (ImGui::IsKeyPressed(ImGuiKey_S))
				Save(false);
		}
	}

	// Header: GPU name and state on the left, file and edit actions aligned flush right (wrapping cleanly when narrow).
	const SRE::Gpu &gpu = Gpu();
	const ImGuiStyle &style = ImGui::GetStyle();
	const float startX = ImGui::GetCursorPosX();
	const float headerY = ImGui::GetCursorPosY();
	const float availW = ImGui::GetContentRegionAvail().x;
	std::string gpuName = Narrow(gpu.GetName());
	int added = 0;
	SRE::Resolution r;
	for (int i = 0; List().Get(i, r); i++)
		added += r.added;
	std::string subtitle = Format("%s  \xc2\xb7  %s  \xc2\xb7  %d resolutions, %d added", TypeName(gpu), gpu.IsActive() ? "Active" : "Not active", List().GetCount(), added);

	ImGui::PushFont(FontTitle);
	ImGui::TextUnformatted(gpuName.c_str());
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() - S(4));
	ImGui::TextColored(c.textSecondary, "%s", subtitle.c_str());
	const float headerBottom = ImGui::GetCursorPosY() - style.ItemSpacing.y;

	std::string paste;
	bool canPaste = CanPaste(paste);
	ListHistory &h = history[current];
	const float sp = style.ItemSpacing.x;
	const float side = ImGui::GetFrameHeight();
	const float importW = ButtonWidth("Import", ICON_OPEN);
	const float exportW = ButtonWidth("Export", ICON_EXPORT);
	const float divGap = S(16);
	const float actionsW = importW + sp + exportW + divGap + side * 4.0f + sp * 3.0f;
	const float titleW = FontTitle->CalcTextSizeA(FontTitle->FontSize, FLT_MAX, 0.0f, gpuName.c_str()).x;
	const float subW = FontBody->CalcTextSizeA(FontBody->FontSize, FLT_MAX, 0.0f, subtitle.c_str()).x;
	const bool inlineActions = ImMax(titleW, subW) + S(20) + actionsW <= availW;

	const float actionsX = inlineActions ? (ImGui::GetContentRegionMax().x - actionsW) : startX;
	const float actionsY = inlineActions ? IM_ROUND(headerY + ImMax(0.0f, (headerBottom - headerY - side) * 0.5f)) : (headerBottom + S(8));
	ImGui::SetCursorPos(ImVec2(actionsX, actionsY));
	if (Button("Import", true, ICON_OPEN, importW))
		Import();
	ImGui::SameLine();
	if (Button("Export", true, ICON_EXPORT, exportW))
		Export();
	ImVec2 expMin = ImGui::GetItemRectMin(), expMax = ImGui::GetItemRectMax();
	float divX = IM_ROUND(expMax.x + divGap * 0.5f);
	float divTop = IM_ROUND(expMin.y + (side - S(16)) * 0.5f);
	ImGui::GetWindowDrawList()->AddLine(ImVec2(divX, divTop), ImVec2(divX, divTop + S(16)), ImGui::GetColorU32(c.layerBorder));
	ImGui::SameLine(0, divGap);
	if (IconButton("copy", ICON_COPY, "Copy the list as text", List().GetCount() > 0))
		Copy();
	ImGui::SameLine();
	if (IconButton("paste", ICON_PASTE, "Paste a list copied from SRE or ResolutionHub", canPaste))
		List().SetText(Wide(paste)), selected = -1;
	ImGui::SameLine();
	if (IconButton("undo", ICON_UNDO, "Undo (Ctrl+Z)", !h.undo.empty()))
		Undo();
	ImGui::SameLine();
	if (IconButton("redo", ICON_REDO, "Redo (Ctrl+Y)", !h.redo.empty()))
		Redo();

	ImGui::SetCursorPos(ImVec2(startX, ImMax(headerBottom, actionsY + side) + S(14)));

	float footer = S(12) + ImGui::GetFrameHeight();
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::BeginChild("##sre_page", ImVec2(0.0f, -footer - S(10)));
	ImGui::PopStyleVar();
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(8), 0.0f));
	if (ImGui::BeginTable("##sre_cols", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
	{
		ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthStretch, 0.38f);
		ImGui::TableSetupColumn("extras", ImGuiTableColumnFlags_WidthStretch, 0.62f);
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		DrawListCard(ImMax(ImGui::GetContentRegionAvail().y - S(2), S(340)));
		ImGui::TableSetColumnIndex(1);
		DrawQuickAdd();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(16) - style.ItemSpacing.y));
		DrawAspectHelper();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(16) - style.ItemSpacing.y));
		DrawProfiles();
		ImGui::EndTable();
	}
	ImGui::PopStyleVar();
	ImGui::EndChild();

	switch (SaveFooter(ScaledDirtyCount(), "GPU", "Write every GPU's list to the registry (the original OK). Ctrl+S"))
	{
	case 1:
		Load();
		Toast("Changes discarded.");
		break;
	case 2:
		Save(false);
		break;
	case 3:
		Save(true);
		break;
	}
}
