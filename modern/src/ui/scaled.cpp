// Scaled resolutions workspace: port of SRE 1.0's MainWindow (GPU list, add / delete /
// delete all / default, import / export, copy / paste, OK = Save) plus undo / redo,
// quick-add presets, an aspect ratio helper, per-GPU profiles and save with auto-revert.
#include <windows.h>
#include <cmath>
#include "SRE.h"
#include "app_state.h"
#include "aspect.h"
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
	std::wstring id = Valid() ? Gpu().GetId() : L"";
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
	current = 0;
	for (int i = 0; i < (int)loaded.size(); i++)
		if (loaded[i].GetId() == id)
			current = i;
	selected = -1;
}

// Lists by GPU ID: the order changes when a GPU turns inactive during a driver restart.
using GpuLists = std::vector<std::pair<std::wstring, SRE::ResolutionList>>;

GpuLists Edited()
{
	GpuLists lists;
	for (int i = 0; i < (int)loaded.size(); i++)
		lists.push_back({loaded[i].GetId(), edited[i]});
	return lists;
}

// Writes the given lists to their GPUs, like OkButtonClick. Returns false with a toast on failure.
bool Write(const GpuLists &lists)
{
	for (const auto &[id, list] : lists)
	{
		int i = 0;
		while (i < (int)loaded.size() && loaded[i].GetId() != id)
			i++;
		if (i == (int)loaded.size())
		{
			Toast("A GPU is no longer available. Failed to save changes.", true);
			return false;
		}
		SRE::Gpu gpu = loaded[i];
		if (gpu.SetResolutionList(list))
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
	GpuLists before;
	for (const SRE::Gpu &gpu : loaded)
		before.push_back({gpu.GetId(), gpu.GetResolutionList()});
	if (!Write(Edited()))
		return;
	Load();
	if (!changed)
	{
		Toast("No changes to save.");
		return;
	}
	AskRestart([before] {
		bool ok = Write(before);
		Load();
		return ok;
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
	// Called every frame: opening the clipboard each time would lock other programs out of it.
	static DWORD sequence;
	static std::string clip;
	if (sequence != GetClipboardSequenceNumber() || !sequence)
	{
		sequence = GetClipboardSequenceNumber();
		const char *now = ImGui::GetClipboardText();
		clip = now ? now : "";
	}
	if (clip.find_first_of("0123456789") == std::string::npos) // SRE reads blank text as "clear the list"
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
	const float sp = ImGui::GetStyle().ItemSpacing.x;
	const float addW = ButtonWidth("Add", ICON_ADD);
	const float xW = ImGui::CalcTextSize("x").x;
	float box = ImMax(S(64), (ImGui::GetContentRegionAvail().x - addW - xW - sp * 3) * 0.5f);
	bool enter = false;
	ImGui::PushStyleColor(ImGuiCol_Text, wOk || !*widthText ? c.text : c.textInvalid);
	ImGui::SetNextItemWidth(box);
	bool edited = ImGui::InputTextWithHint("##w", "Width", widthText, 6, ImGuiInputTextFlags_CharsDecimal);
	FocusLine(wOk || !*widthText);
	enter |= ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Enter, false);
	ImGui::PopStyleColor();
	ImGui::SameLine();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted("x");
	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, hOk || !*heightText ? c.text : c.textInvalid);
	ImGui::SetNextItemWidth(box);
	edited |= ImGui::InputTextWithHint("##h", "Height", heightText, 6, ImGuiInputTextFlags_CharsDecimal);
	FocusLine(hOk || !*heightText);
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

	if (DangerButton("Delete", selected >= 0 && selected < list.GetCount(), ICON_DELETE))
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
	if (DangerButton("Delete all", list.GetCount() > 0, ICON_CLEAR))
		list.Clear(), selected = -1;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
		Tooltip("Removes every resolution, the driver's defaults included");
	ImGui::SameLine();
	if (Button("Default", list != Gpu().GetDefaultResolutionList(), ICON_UNDO))
		list = Gpu().GetDefaultResolutionList(), selected = -1;
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort | ImGuiHoveredFlags_AllowWhenDisabled))
		Tooltip("Back to the driver's own list of scaled resolutions");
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
	if (BeginCard("##sre_aspect", "Aspect ratio helper"))
	{
		// Native panel: the active display on this GPU, else the primary one.
		const info::Display *pick = nullptr;
		std::string name = Narrow(Gpu().GetName());
		for (const info::Display &d : info::Displays())
			if (!pick || d.gpu == name || (d.primary && pick->gpu != name))
				pick = &d;
		int w, h;
		auto canAdd = [](int width, int height) { return List().IsValidWidth(width) && List().IsValidHeight(height) && !List().IsAdded(SRE::Resolution(width, height)); };
		if (AspectHelper("sre", pick ? pick->width : 1920, pick ? pick->height : 1080, "Add", canAdd, "Pick the scaling mode in the AMD or NVIDIA control panel.", &w, &h))
			Add(SRE::Resolution(w, h));
	}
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
	FocusLine();
	std::string name = store::SafeFileName(profileName);
	ImGui::SameLine();
	if ((Button("Save as profile", profileName[0] != 0, ICON_SAVE) || (enter && profileName[0])))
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
		if (IconButton("del", ICON_DELETE, "Delete this profile file", true, true))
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
	if (!Write(Edited()))
		return false; // keep the edits
	Load();
	return true;
}

static void DrawScaledDeviceBar()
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
		PageTitle("Scaled resolutions", "Resolutions the GPU scales to your panel");
		ImGui::PushTextWrapPos(0);
		ImGui::TextColored(c.textSecondary, "No AMD or NVIDIA GPU found. Scaled resolutions need an AMD or NVIDIA driver. Intel and other GPUs are not supported by SRE.");
		ImGui::PopTextWrapPos();
		return;
	}

	PageTitle("Scaled resolutions", "Resolutions the GPU scales to your panel. AMD and NVIDIA.");
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, S(4));
	ImGui::BeginChild("##devicebar", ImVec2(0, S(44) + S(8)), ImGuiChildFlags_NavFlattened, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoBackground);
	ImGui::PopStyleVar(2);
	DrawScaledDeviceBar();
	ImGui::EndChild();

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
	std::string gpuName = Narrow(gpu.GetName());
	int added = 0;
	SRE::Resolution r;
	for (int i = 0; List().Get(i, r); i++)
		added += r.added;
	std::string counts = Format("%d resolutions, %d added", List().GetCount(), added);

	std::string paste;
	bool canPaste = CanPaste(paste);
	ListHistory &h = history[current];
	const float side = ImGui::GetFrameHeight();
	const float importW = ButtonWidth("Import", ICON_OPEN);
	const float exportW = ButtonWidth("Export", ICON_EXPORT);
	const float divGap = S(16);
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
	float div2X = IM_ROUND(ImGui::GetItemRectMax().x + divGap * 0.5f);
	ImGui::GetWindowDrawList()->AddLine(ImVec2(div2X, divTop), ImVec2(div2X, divTop + S(16)), ImGui::GetColorU32(c.layerBorder));
	ImGui::SameLine(0, divGap);
	ImGui::TextColored(c.textSecondary, "%s", counts.c_str());
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(6));

	float footer = S(12) + ImGui::GetFrameHeight();
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::BeginChild("##sre_page", ImVec2(0.0f, -footer - S(10)));
	ImGui::PopStyleVar();
	// One column in a narrow window: the list's buttons and the aspect helper do not fit side by side.
	const bool narrow = ImGui::GetContentRegionAvail().x < S(800);
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(6), narrow ? S(6) : 0.0f));
	if (ImGui::BeginTable("##sre_cols", narrow ? 1 : 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
	{
		ImGui::TableSetupColumn("list", ImGuiTableColumnFlags_WidthStretch, 0.38f);
		if (!narrow)
			ImGui::TableSetupColumn("extras", ImGuiTableColumnFlags_WidthStretch, 0.62f);
		ImGui::TableNextColumn();
		{
			int rows = ImMax(List().GetCount(), 3);
			float rowH = ImGui::GetTextLineHeight() + S(12);
			float listH = rows * rowH + (rows - 1) * S(2) + S(8) + 2.0f;
			float captionH = FontStrong->FontSize + style.ItemSpacing.y + S(4);
			float wantH = S(32) + captionH + (ImGui::GetFrameHeight() + style.ItemSpacing.y) * 2 + listH + 2.0f;
			float maxH = ImMax(ImGui::GetContentRegionAvail().y - S(2), S(240));
			float cardH = Smooth(ImGui::GetID("##sre_list_h"), ImMin(wantH, maxH));
			DrawListCard(cardH);
		}
		ImGui::TableNextColumn();
		DrawQuickAdd();
		CardGap();
		DrawAspectHelper();
		CardGap();
		DrawProfiles();
		ImGui::EndTable();
	}
	ImGui::PopStyleVar();
	ImGui::EndChild();

	switch (SaveFooter(ScaledDirtyCount(), "GPU", "SRE"))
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
