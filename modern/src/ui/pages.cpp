// ResolutionHub pages: raw EDID hex view with diff, profiles, EDID installer, settings and about.
#include <windows.h>
#include <cstring>
#include "app.h"
#include "app_state.h"
#include "core/update.h"
#include "dialogs.h"
#include "fields.h"
#include "icons.h"
#include "theme.h"

using namespace ui;

//---------------------------------------------------------------------------
// Raw EDID
//---------------------------------------------------------------------------
static const char *BaseByteLabel(int i)
{
	if (i < 8) return "Header (00 FF FF FF FF FF FF 00)";
	if (i < 10) return "Manufacturer ID";
	if (i < 12) return "Product code";
	if (i < 16) return "Serial number";
	if (i == 16) return "Week of manufacture";
	if (i == 17) return "Year of manufacture (+1990)";
	if (i < 20) return "EDID version / revision";
	if (i == 20) return "Video input definition";
	if (i < 23) return "Screen size (cm) or aspect ratio";
	if (i == 23) return "Gamma";
	if (i == 24) return "Feature support";
	if (i < 35) return "Color characteristics (chromaticity)";
	if (i < 38) return "Established timings";
	if (i < 54) return "Standard timings";
	if (i < 72) return "Descriptor 1 (preferred detailed timing)";
	if (i < 90) return "Descriptor 2";
	if (i < 108) return "Descriptor 3";
	if (i < 126) return "Descriptor 4";
	if (i == 126) return "Extension block count";
	return "Checksum";
}

static const char *BlockName(const unsigned char *block, int index)
{
	if (index == 0)
		return "Base EDID";
	switch (block[0])
	{
	case 0x02: return "CTA-861 extension";
	case 0x10: return "Video timing block";
	case 0x40: return "Display information";
	case 0x50: return "Localized string";
	case 0x60: return "Digital packet video link";
	case 0x70: return "DisplayID extension";
	case 0xF0: return "Block map";
	case 0xFF: return "Manufacturer defined";
	}
	return "Unknown extension";
}

static void CopyHex(const unsigned char *data, int size)
{
	std::string text;
	for (int i = 0; i < size; i++)
		text += Format("%02X%s", data[i], (i % 16 == 15) ? "\r\n" : " ");
	ImGui::SetClipboardText(text.c_str());
	Toast("EDID copied as hex.");
}

static std::vector<unsigned char> CurrentBytes(bool saved);

void DrawRawPage()
{
	AppState &app = App();
	const Palette &c = Colors();
	unsigned char data[MAX_EDID_BLOCKS * 128];
	int size = app.D()->GetEDID(data);

	if (BeginCard("raw_tools", nullptr))
	{
		Label("Compare with");
		ImGui::SameLine();
		static int source = 0;
		int value;
		if (Combo("##cmp", source, {"Nothing", "Monitor EDID (active, no override)", "Saved state (registry)", "A file..."}, &value, {}, S(300)))
		{
			source = value;
			app.compare.clear();
			app.compareName.clear();
			if (source == 3)
			{
				std::string path;
				if (OpenFileDialog(L"Compare with", {{L"EDID (*.bin, *.dat)", L"*.bin;*.dat"}, {L"All Files (*.*)", L"*.*"}}, path))
				{
					FILE *f = fopen(path.c_str(), "rb");
					if (f)
					{
						app.compare.resize(MAX_EDID_BLOCKS * 128);
						app.compare.resize(fread(app.compare.data(), 1, app.compare.size(), f));
						fclose(f);
						app.compareName = path.substr(path.find_last_of('\\') + 1);
					}
				}
				if (app.compare.empty())
					source = 0;
			}
		}
		// Read every frame, so it follows the selected display and the last save.
		if (source == 1)
		{
			app.compare.resize(MAX_EDID_BLOCKS * 128);
			app.compare.resize(app.D()->GetActiveEDID(app.compare.data()));
			app.compareName = "monitor EDID";
		}
		else if (source == 2)
		{
			app.compare = CurrentBytes(true);
			app.compareName = "saved state";
		}
		ImGui::SameLine(0, S(16));
		if (Button("Copy hex", true, ICON_COPY))
			CopyHex(data, size);
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
		if (!app.compare.empty())
		{
			int changed = 0, total = size > (int)app.compare.size() ? size : (int)app.compare.size();
			for (int i = 0; i < total; i++)
				changed += (i >= size || i >= (int)app.compare.size() || data[i] != app.compare[i]);
			ImGui::TextColored(changed ? c.warning : c.success, "%d byte%s differ from %s", changed, changed == 1 ? "" : "s", app.compareName.c_str());
			ImGui::SameLine();
			ImGui::TextColored(c.textSecondary, "(changed bytes are highlighted; hover for the old value)");
		}
		else
			ImGui::TextColored(c.textSecondary, "Bytes as they will be written, with checksums. Hover a byte for its meaning.");
	}
	EndCard();
	ImGui::Spacing();

	ImGui::PushFont(FontMono);
	float byteW = ImGui::CalcTextSize("00").x;
	float cell = byteW + S(10);
	float offsetW = ImGui::CalcTextSize("000").x + S(16);
	float midGap = S(8);
	ImGui::PopFont();

	for (int block = 0; block * 128 < size; block++)
	{
		const unsigned char *b = &data[block * 128];
		unsigned char sum = 0;
		for (int i = 0; i < 128; i++)
			sum += b[i];
		if (BeginCard(Format("raw_block_%d", block).c_str(), nullptr))
		{
			ImGui::PushFont(FontStrong);
			ImGui::Text("Block %d  \xe2\x80\xa2  %s", block, BlockName(b, block));
			ImGui::PopFont();
			ImGui::SameLine(0, S(12));
			ImGui::TextColored(sum == 0 ? c.success : c.danger, sum == 0 ? ICON_CHECK "  checksum OK" : ICON_WARNING "  checksum invalid");
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			ImGui::PushFont(FontMono);
			ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(8), S(4)));
			float startX = ImGui::GetCursorPosX();
			auto colX = [&](int col) { return startX + offsetW + col * cell + (col >= 8 ? midGap : 0.0f); };

			ImGui::TextColored(c.textSecondary, "   ");
			for (int col = 0; col < 16; col++)
			{
				ImGui::SameLine(colX(col));
				ImGui::TextColored(c.textSecondary, "%02X", col);
			}
			ImVec2 lineP = ImGui::GetCursorScreenPos();
			float lineW = offsetW + 15 * cell + midGap + byteW;
			ImGui::GetWindowDrawList()->AddLine(ImVec2(lineP.x, lineP.y - S(2)), ImVec2(lineP.x + lineW, lineP.y - S(2)), ImGui::GetColorU32(c.layerBorder));
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(2));

			for (int row = 0; row < 8; row++)
			{
				ImGui::TextColored(c.textSecondary, "%03X", block * 128 + row * 16);
				for (int col = 0; col < 16; col++)
				{
					int at = block * 128 + row * 16 + col;
					ImGui::SameLine(colX(col));
					ImVec2 p = ImGui::GetCursorScreenPos();
					bool differs = !app.compare.empty() && (at >= (int)app.compare.size() || app.compare[at] != data[at]);
					if (differs)
						ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(p.x - S(3), p.y - S(1)), ImVec2(p.x + byteW + S(3), p.y + ImGui::GetTextLineHeight() + S(1)), ImGui::GetColorU32(c.diffAdded), S(3));
					ImGui::TextColored(data[at] ? c.text : c.textDisabled, "%02X", data[at]);
					if (ImGui::IsItemHovered())
					{
						ImGui::PopFont();
						ImGui::BeginTooltip();
						ImGui::Text("Offset %d (0x%02X) = 0x%02X (%d)", at, at, data[at], data[at]);
						ImGui::TextColored(c.textSecondary, "%s", block == 0 ? BaseByteLabel(row * 16 + col) : (row * 16 + col == 127 ? "Checksum" : (row * 16 + col == 0 ? "Extension tag" : "Extension data")));
						if (differs)
							ImGui::TextColored(c.warning, at < (int)app.compare.size() ? "Was 0x%02X in %s" : "Not present in %s", at < (int)app.compare.size() ? app.compare[at] : 0, app.compareName.c_str());
						ImGui::EndTooltip();
						ImGui::PushFont(FontMono);
					}
				}
			}
			ImGui::PopStyleVar();
			ImGui::PopFont();
		}
		EndCard();
		ImGui::Spacing();
	}
}

//---------------------------------------------------------------------------
// Profiles
//---------------------------------------------------------------------------
// EDID bytes of the current display in the editor, or as saved in the registry.
static std::vector<unsigned char> CurrentBytes(bool saved)
{
	AppState &app = App();
	std::vector<unsigned char> bytes(MAX_EDID_BLOCKS * 128);
	Snapshot now;
	if (saved)
	{
		app.D()->GetSnapshot(now);
		app.D()->SetSnapshot(app.saved[app.current]);
	}
	bytes.resize(app.D()->GetEDID(bytes.data()));
	if (saved)
		app.D()->SetSnapshot(now);
	return bytes;
}

static std::vector<unsigned char> ReadBytes(const std::string &path)
{
	std::vector<unsigned char> bytes(MAX_EDID_BLOCKS * 128);
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return {};
	bytes.resize(fread(bytes.data(), 1, bytes.size(), f));
	fclose(f);
	return bytes;
}

struct ProfileEntry
{
	store::FileEntry file;
	bool active, loaded; // equals the registry state / the editor state
};

// Rescanned at most twice a second; reading a few 512-byte files is cheap.
static std::vector<ProfileEntry> ScanProfiles(const std::string &dir, bool force)
{
	static std::vector<ProfileEntry> cache;
	static std::string cacheDir;
	static double at = -10;
	if (!force && dir == cacheDir && ImGui::GetTime() - at < 0.5)
		return cache;
	cache.clear();
	cacheDir = dir;
	at = ImGui::GetTime();
	std::vector<unsigned char> saved = CurrentBytes(true), editing = CurrentBytes(false);
	for (const store::FileEntry &f : store::ListFiles(dir, ".bin"))
	{
		std::vector<unsigned char> bytes = ReadBytes(f.path);
		cache.push_back({f, bytes == saved, bytes == editing && editing != saved});
	}
	return cache;
}

static bool LoadProfile(const std::string &path, const std::string &name)
{
	if (App().D()->Import(path.c_str(), true))
	{
		App().D()->DisplayRestore(); // a display marked for deletion would drop the profile on save
		return true;
	}
	Toast("Failed to read \"" + name + "\".", true);
	return false;
}

static void SectionTitle(const char *title, const char *description)
{
	ImGui::PushFont(FontSubtitle);
	ImGui::TextUnformatted(title);
	ImGui::PopFont();
	if (description)
	{
		ImGui::PushTextWrapPos(0);
		ImGui::TextColored(Colors().textSecondary, "%s", description);
		ImGui::PopTextWrapPos();
	}
	ImGui::Dummy(ImVec2(0, S(4)));
}

// One row card per file, with right-aligned actions.
static bool BeginRow(const char *id)
{
	return BeginCard(id, nullptr, ImGui::GetFrameHeight() + S(24));
}

static float RightAlign(float width)
{
	float x = ImGui::GetContentRegionMax().x - width;
	ImGui::SameLine(x);
	return x;
}

void DrawProfilesPage()
{
	AppState &app = App();
	const Palette &c = Colors();
	std::string dir = store::ProfileDir(app.DeviceId());
	static char name[64] = "";
	static std::string renaming, pendingDelete;
	static char newName[64];
	bool rescan = false;

	SectionTitle("Profiles", "A profile is a saved copy of everything on the Resolutions tab for this display. "
	                         "Apply switches to a profile right away: it saves, restarts the driver, and goes back if you don't confirm.");

	float saveW = ButtonWidth("Save current settings as profile", ICON_ADD);
	ImGui::SetNextItemWidth(ImMax(S(180), ImGui::GetContentRegionAvail().x - saveW - ImGui::GetStyle().ItemSpacing.x));
	bool enter = ImGui::InputTextWithHint("##name", "Name, e.g. 165 Hz gaming", name, sizeof name, ImGuiInputTextFlags_EnterReturnsTrue);
	ImGui::SameLine();
	if ((Button("Save current settings as profile", name[0] != 0, ICON_ADD) || (enter && name[0])))
	{
		std::string path = dir + "\\" + store::SafeFileName(name) + ".bin";
		if (app.D()->Export(path.c_str(), 1, name))
		{
			Toast(std::string("Profile \"") + name + "\" saved.");
			name[0] = 0;
			rescan = true;
		}
		else
			Toast("Failed to write the profile file.", true);
	}
	ImGui::Dummy(ImVec2(0, S(8)));

	std::vector<ProfileEntry> profiles = ScanProfiles(dir, rescan);
	if (profiles.empty())
	{
		if (BeginRow("empty"))
		{
			ImGui::AlignTextToFramePadding();
			ImGui::TextColored(c.textSecondary, ICON_INFO "  No profiles for this display yet. Set it up on the Resolutions tab, then save it here.");
		}
		EndCard();
	}
	for (const ProfileEntry &p : profiles)
	{
		const store::FileEntry &f = p.file;
		ImGui::PushID(f.path.c_str());
		if (BeginRow("row"))
		{
			ImGui::AlignTextToFramePadding();
			ImGui::PushFont(FontStrong);
			ImGui::TextUnformatted(f.name.c_str());
			ImGui::PopFont();
			if (p.active)
				Badge("Active");
			else if (p.loaded)
				Badge("In editor, not saved");
			ImGui::SameLine(0, S(12));
			ImGui::TextColored(c.textSecondary, "%s", store::FormatTime(f.time).c_str());

			const ImGuiStyle &style = ImGui::GetStyle();
			float applyW = ButtonWidth("Apply", ICON_FLASH);
			float loadW = ButtonWidth("Load", ICON_OPEN);
			RightAlign(applyW + loadW + ImGui::GetFrameHeight() + style.ItemSpacing.x * 2);
			if (AccentButton("Apply", !p.active, ICON_FLASH, applyW))
			{
				if (LoadProfile(f.path, f.name))
					SaveAndRestart();
				rescan = true;
			}
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
				ImGui::SetTooltip("Switch to this profile now (save + restart driver, with auto-revert)");
			ImGui::SameLine();
			if (Button("Load", true, ICON_OPEN, loadW))
			{
				if (LoadProfile(f.path, f.name))
					Toast("Loaded \"" + f.name + "\" into the editor. Review it, then Save.");
				rescan = true;
			}
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
				ImGui::SetTooltip("Put this profile in the editor without saving, to look at or change it");
			ImGui::SameLine();
			if (IconButton("more", ICON_MORE, "More"))
				ImGui::OpenPopup("menu");
			ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(8), S(8)));
			if (ImGui::BeginPopup("menu"))
			{
				if (ImGui::MenuItem(ICON_EDIT "  Rename"))
				{
					renaming = f.path;
					strncpy_s(newName, f.name.c_str(), _TRUNCATE);
				}
				if (ImGui::MenuItem(ICON_FOLDER "  Show in folder"))
					store::OpenInExplorer(dir);
				ImGui::Separator();
				if (ImGui::MenuItem(ICON_DELETE "  Delete"))
					pendingDelete = f.path;
				ImGui::EndPopup();
			}
			ImGui::PopStyleVar();
		}
		EndCard();

		if (renaming == f.path)
		{
			ImGui::OpenPopup("rename");
			renaming.clear();
		}
		if (ImGui::BeginPopup("rename"))
		{
			ImGui::PushFont(FontStrong);
			ImGui::TextUnformatted("Rename profile");
			ImGui::PopFont();
			ImGui::SetNextItemWidth(S(264));
			if (ImGui::IsWindowAppearing())
				ImGui::SetKeyboardFocusHere();
			bool done = ImGui::InputText("##new", newName, sizeof newName, ImGuiInputTextFlags_EnterReturnsTrue);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			if ((AccentButton("Rename", newName[0] != 0) || done) && newName[0])
			{
				std::string to = dir + "\\" + store::SafeFileName(newName) + ".bin";
				if (!MoveFileA(f.path.c_str(), to.c_str()))
					Toast("A profile with that name already exists.", true);
				rescan = true;
				ImGui::CloseCurrentPopup();
			}
			ImGui::EndPopup();
		}
		if (pendingDelete == f.path)
		{
			ImGui::OpenPopup("delete");
			pendingDelete.clear();
		}
		if (ImGui::BeginPopup("delete"))
		{
			ImGui::Text("Delete \"%s\"? This can't be undone.", f.name.c_str());
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			if (Button("Delete", true, ICON_DELETE))
			{
				store::DeleteFileUtf8(f.path);
				rescan = true;
				ImGui::CloseCurrentPopup();
			}
			ImGui::SameLine();
			if (Button("Cancel"))
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}
		ImGui::PopID();
	}
	if (rescan)
		ScanProfiles(dir, true);

	ImGui::Dummy(ImVec2(0, S(4)));
	if (Button("Open profiles folder", true, ICON_FOLDER))
		store::OpenInExplorer(dir);
}

//---------------------------------------------------------------------------
// EDID installer (the edid-installer program, built in)
//---------------------------------------------------------------------------
static std::wstring WidePath(const std::string &s)
{
	int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
	std::wstring w(n ? n - 1 : 0, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
	return w;
}

void DrawInstallerPage()
{
	const Palette &c = Colors();
	SectionTitle("EDID installer", "Writes an EDID file straight to the monitor it was made for, like the installer .exe that Export creates. "
	                               "Use it to move settings to another PC, or to remove them again. "
	                               "It is not needed to edit this display: use the Resolutions tab and Save for that.");
	struct
	{
		const char *id, *title, *text, *button, *icon, *flag;
	} cards[] = {
		{"install", "Install an EDID file", "Pick a .bin, .dat or exported .exe. It is installed for the monitor whose ID is in the file, which may be a different display than the one selected here.",
		 "Choose file to install", ICON_INSTALL, "--install-edid"},
		{"remove", "Remove an installed EDID", "Pick the same file again to remove the override it installed and go back to the monitor's own EDID.", "Choose file to remove",
		 ICON_CLEAR, "--reset-edid"},
	};
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(8), 0));
	if (ImGui::BeginTable("##installer", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
	{
		ImGui::TableNextRow();
		for (auto &card : cards)
		{
			ImGui::TableNextColumn();
			if (BeginCard(card.id, card.title, S(176)))
			{
				ImGui::PushTextWrapPos(0);
				ImGui::TextColored(c.textSecondary, "%s", card.text);
				ImGui::PopTextWrapPos();
				float y = ImGui::GetWindowHeight() - ImGui::GetStyle().WindowPadding.y - ImGui::GetFrameHeight();
				if (ImGui::GetCursorPosY() < y)
					ImGui::SetCursorPosY(y);
				std::string path;
				if (Button(card.button, true, card.icon) &&
				    OpenFileDialog(L"Choose EDID file", {{L"EDID or CRU installer (*.bin, *.dat, *.exe)", L"*.bin;*.dat;*.exe"}}, path))
					RunTool(WidePath(card.flag) + L" \"" + WidePath(path) + L"\"");
			}
			EndCard();
		}
		ImGui::EndTable();
	}
	ImGui::PopStyleVar();
	ImGui::Dummy(ImVec2(0, S(8)));
	ImGui::TextColored(c.textSecondary, ICON_INFO "  To make an installer for this display: Export, then choose \"EXE File\" as the type.");
}

//---------------------------------------------------------------------------
// Settings and about
//---------------------------------------------------------------------------
void DrawSettingsPage()
{
	AppState &app = App();
	const Palette &c = Colors();
	store::Settings &s = app.settings;
	bool changed = false;

	const float availW = ImGui::GetContentRegionAvail().x;
	const float colW = ImMin(availW, S(860));
	const float offsetX = IM_ROUND(ImMax(0.0f, (availW - colW) * 0.5f));
	const float hdrY = ImGui::GetCursorPosY();
	const float hdrH = ImMax(ImGui::GetFrameHeight(), FontTitle->FontSize);
	const float backW = ButtonWidth("Back", ICON_BACK);
	ImGui::SetCursorPos(ImVec2(offsetX, IM_ROUND(hdrY + (hdrH - ImGui::GetFrameHeight()) * 0.5f)));
	if (Button("Back", true, ICON_BACK, backW))
		app.ws = app.settingsReturn;
	ImGui::SetCursorPos(ImVec2(offsetX + backW + S(12), IM_ROUND(hdrY + (hdrH - FontTitle->FontSize) * 0.5f)));
	ImGui::PushFont(FontTitle);
	ImGui::TextUnformatted("Settings");
	ImGui::PopFont();
	ImGui::SetCursorPos(ImVec2(offsetX, hdrY + hdrH + S(12)));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
	ImGui::BeginChild("##settings_scroll", ImVec2(colW, 0));
	ImGui::PopStyleVar();

	if (BeginCard("appearance", "Appearance"))
	{
		static const char *names[] = {"OLED black", "Windows gray", "Light"};
		static const char *notes[] = {"Pure black #000000, black and white only. Best on OLED panels.", "Dark gray with blue accents.", "Light with blue accents."};
		for (int i = 0; i < 3; i++)
		{
			if (FrameRadio(names[i], s.theme == i) && s.theme != i)
			{
				s.theme = i;
				SetThemeMode(i);
				ApplyTheme(Dpi());
				AppApplyWindowTheme();
				changed = true;
			}
			ImGui::SameLine(S(180));
			ImGui::AlignTextToFramePadding();
			ImGui::TextColored(c.textSecondary, "%s", notes[i]);
		}
		ImGui::Spacing();
		bool web = s.animatedBackground;
		if (FrameCheck("Animated background", web, &web))
		{
			s.animatedBackground = web;
			AppSetBackgroundEnabled(web);
			changed = true;
		}
		ImGui::SameLine(S(180));
		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(c.textSecondary, "A moving wireframe web behind frosted panels. It reacts to the mouse and pauses when the window is not in focus.");
		bool mica = s.mica;
		if (FrameCheck("Mica backdrop", mica, &mica, s.theme != ThemeOled))
		{
			s.mica = mica;
			SetMica(mica);
			ApplyTheme(Dpi());
			AppApplyWindowTheme();
			changed = true;
		}
		ImGui::SameLine(S(180));
		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(c.textSecondary, s.theme == ThemeOled ? "Not used by OLED black, which stays pure black." : "Lets the desktop color show through the window, like Windows Settings.");
	}
	EndCard();
	ImGui::Spacing();

	if (BeginCard("safety", "OK (save and restart)"))
	{
		if (ImGui::BeginTable("safety_tbl", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
		{
			ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(200));
			ImGui::TableSetupColumn("ctrl", ImGuiTableColumnFlags_WidthStretch, 1.0f);

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			Label("Auto-revert after (seconds)");
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::SliderInt("##autorevert", &s.autoRevertSeconds, 5, 120, "%d", ImGuiSliderFlags_AlwaysClamp);
			changed |= ImGui::IsItemDeactivatedAfterEdit();

			ImGui::EndTable();
		}
	}
	EndCard();
	ImGui::Spacing();

	if (BeginCard("updates", "Updates"))
	{
		static char repo[128];
		static bool loaded;
		if (!loaded)
		{
			strncpy_s(repo, s.updateRepo.c_str(), _TRUNCATE);
			loaded = true;
		}
		ImGui::PushTextWrapPos(0);
		ImGui::TextColored(c.textSecondary, "Checks GitHub releases of the repository below. Nothing is sent except the request itself.");
		ImGui::PopTextWrapPos();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

		if (ImGui::BeginTable("updates_tbl", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
		{
			ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(200));
			ImGui::TableSetupColumn("ctrl", ImGuiTableColumnFlags_WidthStretch, 1.0f);

			ImGui::TableNextRow();
			ImGui::TableSetColumnIndex(0);
			Label("GitHub repository");
			ImGui::TableSetColumnIndex(1);
			ImGui::SetNextItemWidth(-FLT_MIN);
			if (ImGui::InputTextWithHint("##repo", "owner/name", repo, sizeof repo))
			{
				s.updateRepo = repo;
				changed = true;
			}
			ImGui::EndTable();
		}

		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
		bool checkOnStart;
		if (FrameCheck("Check on start", s.checkUpdates, &checkOnStart))
		{
			s.checkUpdates = checkOnStart;
			changed = true;
		}
		ImGui::SameLine(0, S(16));
		if (Button("Check now", !s.updateRepo.empty(), ICON_GLOBE))
		{
			update::Start(s.updateRepo, true);
			Toast("Checking for updates...");
		}
	}
	EndCard();
	if (changed)
		store::SaveSettings(s);
	ImGui::Spacing();

	if (BeginCard("folders", "Data"))
	{
		ImGui::TextColored(c.textSecondary, "%s", store::AppDir().c_str());
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
		if (Button("Open data folder", true, ICON_OPEN))
			store::OpenInExplorer(store::AppDir());
	}
	EndCard();
	ImGui::Spacing();

	if (BeginCard("about", "About"))
	{
		ImGui::PushFont(FontStrong);
		ImGui::Text("ResolutionHub %s", CRU_MODERN_VERSION);
		ImGui::PopFont();
		ImGui::PushTextWrapPos(0);
		ImGui::TextUnformatted("An unofficial merge of Custom Resolution Utility 1.5.3 and Scaled Resolution Editor 1.0 by ToastyX, with a new interface, the restart, reset-all and EDID installer tools built in, profiles, undo, auto-revert, live display info and a timing bandwidth check.");
		ImGui::TextColored(c.textSecondary, "Custom Resolution Utility Copyright (C) 2012-2025 ToastyX. Scaled Resolution Editor Copyright (C) 2022-2024 ToastyX. Both licensed under the GNU General Public License v3 or later. This program comes with ABSOLUTELY NO WARRANTY.");
		ImGui::PopTextWrapPos();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
		if (Button("Original CRU", true, ICON_GLOBE))
			store::OpenInExplorer("https://www.monitortests.com/forum/Thread-Custom-Resolution-Utility-CRU");
		ImGui::SameLine();
		if (Button("Original SRE", true, ICON_GLOBE))
			store::OpenInExplorer("https://monitortests.com/scaled-resolution-editor");
		ImGui::SameLine();
		if (Button("GPL v3", true, ICON_INFO))
			store::OpenInExplorer("https://www.gnu.org/licenses/gpl-3.0.html");
		ImGui::Spacing();
		ImGui::PushTextWrapPos(0);
		ImGui::TextColored(c.textSecondary, "Command line: ResolutionHub.exe --restart [/q|/r], --reset-all [/q], --install-edid <file> [/q], --reset-edid <file> [/q]");
		ImGui::TextColored(c.textSecondary, "Shortcuts: Ctrl+Z undo, Ctrl+Y redo, Ctrl+S save, Enter OK, Esc cancel in editors.");
		ImGui::PopTextWrapPos();
	}
	EndCard();
	ImGui::EndChild();
}
