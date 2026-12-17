// Home screen: live display cards on one grid, the two tool workspaces side by side, and a single tip line.
#include <windows.h>
#include "app_state.h"
#include "core/display_info.h"
#include "fields.h"
#include "icons.h"
#include "theme.h"

using namespace ui;

namespace {

std::string Mode(const info::Display &d)
{
	return Format("%d \xc3\x97 %d at %.2f Hz", d.width, d.height, d.refresh);
}

std::string Color(const info::Display &d)
{
	std::string s = d.bitsPerColor ? Format("%d-bit", d.bitsPerColor) : "Bit depth unknown";
	if (!d.colorFormat.empty())
		s += " " + d.colorFormat;
	return s;
}

std::string Hdr(const info::Display &d)
{
	if (!d.hdrSupported)
		return "Not supported";
	return d.hdrOn ? "On" : "Supported, off";
}

std::string Vrr(const info::Display &d)
{
	if (!d.vrrMax)
		return "Not advertised by the monitor";
	return Format("Supported, %d-%d Hz (%s)", d.vrrMin, d.vrrMax, d.vrrSource.c_str());
}

// Visual baseline delta between two Segoe UI fonts loaded with -0.05 * size vertical centering.
float BaselineOffset(ImFont *ref, ImFont *other)
{
	return (ref->Ascent - ref->FontSize * 0.05f) - (other->Ascent - other->FontSize * 0.05f);
}

std::string Ellipsize(ImFont *font, const char *text, float maxW, bool *truncated = nullptr)
{
	if (truncated)
		*truncated = false;
	if (!text || !*text)
		return {};
	if (font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text).x <= maxW)
		return text;
	if (truncated)
		*truncated = true;
	const char *dots = "...";
	float dotsW = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, dots).x;
	float keepW = ImMax(0.0f, maxW - dotsW);
	const char *end = text;
	font->CalcTextSizeA(font->FontSize, keepW, 0.0f, text, nullptr, &end);
	while (end > text && end[-1] == ' ')
		end--;
	return std::string(text, end) + dots;
}

float PillHeight()
{
	return FontSmall->FontSize + S(6);
}

float PillWidth(const char *text)
{
	return FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, text).x + S(14);
}

// Small outlined tag drawn inline, e.g. "DisplayPort" or "HDR on".
void Pill(const char *text, bool strong = false)
{
	const Palette &c = Colors();
	ImVec2 size = FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, text);
	ImVec2 pad(S(7), S(3));
	ImVec2 p = ImGui::GetCursorScreenPos();
	float w = size.x + pad.x * 2.0f;
	float h = size.y + pad.y * 2.0f;
	ImVec2 b(p.x + w, p.y + h);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec4 fill = strong
		? ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.14f : 0.10f)
		: ImVec4(c.text.x, c.text.y, c.text.z, c.dark ? 0.05f : 0.04f);
	ImVec4 border = strong
		? ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.34f : 0.26f)
		: c.cardBorder;
	ImVec4 fg = strong ? c.accent : c.textSecondary;
	float r = h * 0.5f;
	dl->AddRectFilled(p, b, ImGui::GetColorU32(fill), r);
	dl->AddRect(p, b, ImGui::GetColorU32(border), r);
	dl->AddText(FontSmall, FontSmall->FontSize, ImVec2(IM_ROUND(p.x + pad.x), IM_ROUND(p.y + pad.y)), ImGui::GetColorU32(fg), text);
	ImGui::Dummy(ImVec2(w, h));
}

int CountPillRows(const info::Display &d, float innerW)
{
	std::string conn = d.connection.empty() ? "Unknown" : d.connection;
	std::string col = Color(d);
	const char *hdr = d.hdrOn ? "HDR on" : d.hdrSupported ? "HDR off" : "No HDR";
	std::string vrr = d.vrrMax ? Format("VRR %d-%d Hz", d.vrrMin, d.vrrMax) : std::string("No VRR");
	const char *labels[] = {conn.c_str(), col.c_str(), hdr, vrr.c_str()};
	const float gapX = S(6);
	int rows = 1;
	float x = 0.0f;
	for (int i = 0; i < 4; i++)
	{
		float pw = PillWidth(labels[i]);
		if (i > 0 && x + pw > innerW + 0.5f)
		{
			rows++;
			x = 0.0f;
		}
		x += pw + gapX;
	}
	return rows;
}

float DisplayCardHeight(int pillRows)
{
	const float padY = S(12);
	const float headerH = ImMax(FontStrong->FontSize, FontSmall->FontSize + S(4));
	const float pillH = PillHeight();
	const float pillsH = pillRows * pillH + (pillRows > 1 ? (pillRows - 1) * S(6) : 0.0f);
	const float frameH = ImGui::GetFrameHeight();
	return ImCeil(padY + headerH + S(10) + FontTitle->FontSize + S(12) + pillsH + S(12) + S(10) + frameH + padY);
}

void DisplayCard(const info::Display &d, int index, float height)
{
	const Palette &c = Colors();
	ImGui::PushID(index);
	if (BeginCard("##display", nullptr, height))
	{
		const ImGuiStyle &style = ImGui::GetStyle();
		const float padX = style.WindowPadding.x;
		const float padY = style.WindowPadding.y;
		const float innerW = ImGui::GetContentRegionAvail().x;
		const float rightX = ImGui::GetContentRegionMax().x;
		const float headerH = ImMax(FontStrong->FontSize, FontSmall->FontSize + S(4));
		float y = padY;

		// Row 1: monitor name (+ Primary badge) on the left, hardware ID muted on the right.
		float idW = d.id.empty() ? 0.0f : FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, d.id.c_str()).x;
		float primaryW = d.primary ? (S(8) + FontSmall->CalcTextSizeA(FontSmall->FontSize, FLT_MAX, 0.0f, "Primary").x + S(16)) : 0.0f;
		float nameAvail = ImMax(S(40), innerW - primaryW - (idW > 0.0f ? idW + S(10) : 0.0f));
		const char *rawName = d.name.empty() ? "Unnamed display" : d.name.c_str();
		bool nameCut = false;
		std::string shownName = Ellipsize(FontStrong, rawName, nameAvail, &nameCut);

		ImGui::SetCursorPos(ImVec2(padX, y));
		ImGui::PushFont(FontStrong);
		ImGui::TextUnformatted(shownName.c_str());
		if (nameCut && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("%s", rawName);
		if (d.primary)
			Badge("Primary");
		ImGui::PopFont();

		if (idW > 0.0f)
		{
			ImGui::SetCursorPos(ImVec2(rightX - idW, IM_ROUND(y + BaselineOffset(FontStrong, FontSmall))));
			ImGui::PushFont(FontSmall);
			ImGui::TextColored(c.textDisabled, "%s", d.id.c_str());
			ImGui::PopFont();
		}

		// Row 2: active mode large, refresh rate baseline-aligned beside it.
		y += headerH + S(10);
		std::string resText = Format("%d \xc3\x97 %d", d.width, d.height);
		std::string hzText = Format("%.2f Hz", d.refresh);
		float resW = FontTitle->CalcTextSizeA(FontTitle->FontSize, FLT_MAX, 0.0f, resText.c_str()).x;

		ImGui::SetCursorPos(ImVec2(padX, y));
		ImGui::PushFont(FontTitle);
		ImGui::TextUnformatted(resText.c_str());
		ImGui::PopFont();

		ImGui::SetCursorPos(ImVec2(padX + resW + S(10), IM_ROUND(y + BaselineOffset(FontTitle, FontSubtitle))));
		ImGui::PushFont(FontSubtitle);
		ImGui::TextColored(c.accent, "%s", hzText.c_str());
		ImGui::PopFont();

		// Row 3: connection, color format, HDR and VRR pills, wrapping cleanly when narrow.
		y += FontTitle->FontSize + S(12);
		std::string conn = d.connection.empty() ? "Unknown" : d.connection;
		std::string col = Color(d);
		const char *hdrLabel = d.hdrOn ? "HDR on" : d.hdrSupported ? "HDR off" : "No HDR";
		std::string hdrTip = "HDR: " + Hdr(d);
		std::string vrrLabel = d.vrrMax ? Format("VRR %d-%d Hz", d.vrrMin, d.vrrMax) : std::string("No VRR");
		std::string vrrTip = Vrr(d);
		struct PillSpec
		{
			const char *text;
			bool strong;
			const char *tip;
		} pills[] = {
			{conn.c_str(), false, nullptr},
			{col.c_str(), false, nullptr},
			{hdrLabel, d.hdrOn, hdrTip.c_str()},
			{vrrLabel.c_str(), d.vrrMax > 0, vrrTip.c_str()},
		};
		const float pillH = PillHeight();
		const float pillGapX = S(6), pillGapY = S(6);
		float px = padX, py = y;
		for (int i = 0; i < 4; i++)
		{
			float pw = PillWidth(pills[i].text);
			if (i > 0 && px + pw > rightX + 0.5f)
			{
				px = padX;
				py += pillH + pillGapY;
			}
			ImGui::SetCursorPos(ImVec2(px, py));
			Pill(pills[i].text, pills[i].strong);
			if (pills[i].tip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
				ImGui::SetTooltip("%s", pills[i].tip);
			px += pw + pillGapX;
		}

		// Footer: subtle divider, ellipsized GPU name on the left, Edit on the right.
		const float frameH = ImGui::GetFrameHeight();
		const float buttonY = IM_TRUNC(height - padY - frameH);
		ImVec2 winPos = ImGui::GetWindowPos();
		float divY = IM_ROUND(winPos.y + buttonY - S(10));
		ImGui::GetWindowDrawList()->AddLine(ImVec2(winPos.x + padX, divY), ImVec2(winPos.x + rightX, divY), ImGui::GetColorU32(c.layerBorder));

		float editW = ButtonWidth("Edit", ICON_EDIT);
		float gpuMaxW = ImMax(S(40), innerW - editW - S(12));
		bool gpuCut = false;
		std::string shownGpu = Ellipsize(FontBody, d.gpu.c_str(), gpuMaxW, &gpuCut);
		ImGui::SetCursorPos(ImVec2(padX, IM_ROUND(buttonY + (frameH - FontBody->FontSize) * 0.5f)));
		ImGui::TextColored(c.textSecondary, "%s", shownGpu.c_str());
		if (gpuCut && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("%s", d.gpu.c_str());

		ImGui::SetCursorPos(ImVec2(rightX - editW, buttonY));
		if (Button("Edit", true, ICON_EDIT, editW))
			OpenMonitor(d.id);
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("Open this display in Monitors");
	}
	EndCard();
	ImGui::PopID();
}

float TileHeight(const char *what1, const char *what2, float innerW)
{
	const float padY = S(12);
	float wrapW = ImMax(S(80), innerW - S(2));
	float h1 = FontBody->CalcTextSizeA(FontBody->FontSize, FLT_MAX, wrapW, what1).y;
	float h2 = FontBody->CalcTextSizeA(FontBody->FontSize, FLT_MAX, wrapW, what2).y;
	float descH = ImMax(h1, h2);
	const float frameH = ImGui::GetFrameHeight();
	return ImCeil(padY + FontSubtitle->FontSize + S(8) + descH + S(12) + S(10) + frameH + padY);
}

// One tool tile: icon, name, original-tool tag, description, divider, status and Open.
bool Tile(const char *id, const char *icon, const char *name, const char *tag, const char *what, const std::string &status, bool warn, float height,
          const char *action = "Open", const char *actionIcon = ICON_CHEVRON_R, const char *tip = nullptr)
{
	const Palette &c = Colors();
	bool open = false;
	if (BeginCard(id, nullptr, height))
	{
		const ImGuiStyle &style = ImGui::GetStyle();
		const float padX = style.WindowPadding.x;
		const float padY = style.WindowPadding.y;
		const float innerW = ImGui::GetContentRegionAvail().x;
		const float rightX = ImGui::GetContentRegionMax().x;

		ImGui::SetCursorPos(ImVec2(padX, padY));
		ImGui::PushFont(FontSubtitle);
		ImGui::TextColored(c.accent, "%s", icon);
		ImGui::SameLine(0, S(10));
		ImGui::TextUnformatted(name);
		if (tag)
			Badge(tag);
		ImGui::PopFont();

		ImGui::SetCursorPos(ImVec2(padX, padY + FontSubtitle->FontSize + S(8)));
		ImGui::PushTextWrapPos(rightX);
		ImGui::TextColored(c.textSecondary, "%s", what);
		ImGui::PopTextWrapPos();

		const float frameH = ImGui::GetFrameHeight();
		const float buttonY = IM_TRUNC(height - padY - frameH);
		ImVec2 winPos = ImGui::GetWindowPos();
		float divY = IM_ROUND(winPos.y + buttonY - S(10));
		ImGui::GetWindowDrawList()->AddLine(ImVec2(winPos.x + padX, divY), ImVec2(winPos.x + rightX, divY), ImGui::GetColorU32(c.layerBorder));

		float openW = ButtonWidth(action, actionIcon) + S(16);
		std::string fullStatus = std::string(warn ? ICON_WARNING : ICON_CHECK) + "  " + status;
		float statusMaxW = ImMax(S(40), innerW - openW - S(12));
		bool statusCut = false;
		std::string shownStatus = Ellipsize(FontBody, fullStatus.c_str(), statusMaxW, &statusCut);
		ImGui::SetCursorPos(ImVec2(padX, IM_ROUND(buttonY + (frameH - FontBody->FontSize) * 0.5f)));
		ImGui::TextColored(warn ? c.warning : c.textSecondary, "%s", shownStatus.c_str());
		if (statusCut && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("%s", status.c_str());

		ImGui::SetCursorPos(ImVec2(rightX - openW, buttonY));
		open = AccentButton(action, true, actionIcon, openW);
		if (tip && ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("%s", tip);
	}
	EndCard();
	return open;
}

} // namespace

void DrawLiveStrip(const std::string &edidId)
{
	// shortcut: two identical monitors share an EDID ID, so both show the first one's live info.
	const info::Display *d = info::Find(edidId);
	if (!d)
		return;
	const Palette &c = Colors();
	std::string line = Mode(*d) + " \xc2\xb7 " + Color(*d) + " \xc2\xb7 HDR " + Hdr(*d) + " \xc2\xb7 " + d->connection;
	if (d->vrrMax)
		line += Format(" \xc2\xb7 VRR %d-%d Hz", d->vrrMin, d->vrrMax);

	ImGui::BeginGroup();
	ImGui::TextColored(c.accent, "%s", ICON_FLASH);
	ImGui::SameLine(0, S(6));
	ImGui::PushFont(FontStrong);
	ImGui::TextUnformatted("Live");
	ImGui::PopFont();
	ImGui::SameLine(0, S(8));
	float avail = ImMax(S(60), ImGui::GetContentRegionAvail().x);
	bool cut = false;
	std::string shown = Ellipsize(FontBody, line.c_str(), avail, &cut);
	ImGui::TextColored(c.textSecondary, "%s", shown.c_str());
	ImGui::EndGroup();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
	{
		if (cut)
			ImGui::SetTooltip("%s\nWhat Windows is running right now, not what is in the editor. GPU: %s", line.c_str(), d->gpu.c_str());
		else
			ImGui::SetTooltip("What Windows is running right now, not what is in the editor. GPU: %s", d->gpu.c_str());
	}
}

void DrawHomePage()
{
	AppState &app = App();
	const Palette &c = Colors();
	const ImGuiStyle &style = ImGui::GetStyle();

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, S(4)));
	ImGui::BeginChild("##home", ImVec2(0.0f, 0.0f), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoBackground);
	ImGui::PopStyleVar();

	const float width = ImGui::GetContentRegionAvail().x;
	const float gap = S(16);

	// Section 1: Displays header row, vertically aligned with Refresh and Windows VRR status.
	const float rowH = ImGui::GetFrameHeight();
	const float headerY = ImGui::GetCursorPosY();
	const float titleY = IM_ROUND(headerY + (rowH - FontSubtitle->FontSize) * 0.5f);
	ImGui::SetCursorPos(ImVec2(0.0f, titleY));
	ImGui::PushFont(FontSubtitle);
	ImGui::TextUnformatted("Displays");
	ImGui::PopFont();

	const float titleW = FontSubtitle->CalcTextSizeA(FontSubtitle->FontSize, FLT_MAX, 0.0f, "Displays").x;
	const char *subText = "Live from Windows";
	const float subW = FontBody->CalcTextSizeA(FontBody->FontSize, FLT_MAX, 0.0f, subText).x;
	ImGui::SetCursorPos(ImVec2(titleW + S(10), IM_ROUND(titleY + BaselineOffset(FontSubtitle, FontBody))));
	ImGui::TextColored(c.textSecondary, "%s", subText);

	const float refreshW = ButtonWidth("Refresh", ICON_RESTART);
	const bool vrrOn = info::WindowsVrrSettingOn();
	const char *vrrText = vrrOn ? "Windows VRR: on" : "Windows VRR: off";
	const float vrrW = PillWidth(vrrText);
	const float vrrX = width - refreshW - S(10) - vrrW;
	if (vrrX > titleW + S(10) + subW + S(12))
	{
		ImGui::SetCursorPos(ImVec2(vrrX, IM_ROUND(headerY + (rowH - PillHeight()) * 0.5f)));
		Pill(vrrText, vrrOn);
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("Windows variable refresh rate setting: %s\nSettings > Display > Graphics", vrrOn ? "on" : "off");
	}

	ImGui::SetCursorPos(ImVec2(width - refreshW, headerY));
	if (Button("Refresh", true, ICON_RESTART, refreshW))
		info::Refresh();
	if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
		ImGui::SetTooltip("Re-read active displays from Windows");

	ImGui::SetCursorPos(ImVec2(0.0f, headerY + rowH + S(12)));

	// Display cards: up to 3 per row, equal widths, equal heights per row, aligned to one grid.
	const auto &live = info::Displays();
	if (live.empty())
	{
		if (BeginCard("##no_displays", nullptr, S(56)))
		{
			ImGui::SetCursorPosY(IM_ROUND((S(56) - FontBody->FontSize) * 0.5f));
			ImGui::TextColored(c.textSecondary, ICON_INFO "  Windows reports no active displays.");
		}
		EndCard();
	}
	else
	{
		const int perRow = live.size() < 3 ? (int)live.size() : 3;
		const float cardW = (width - gap * (float)(perRow - 1)) / (float)perRow;
		const float cardInnerW = ImMax(S(80), cardW - S(32));
		for (size_t rowStart = 0; rowStart < live.size(); rowStart += (size_t)perRow)
		{
			if (rowStart > 0)
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (gap - style.ItemSpacing.y));
			int maxPillRows = 1;
			for (int col = 0; col < perRow && rowStart + (size_t)col < live.size(); col++)
				maxPillRows = ImMax(maxPillRows, CountPillRows(live[rowStart + (size_t)col], cardInnerW));
			const float rowCardH = DisplayCardHeight(maxPillRows);

			ImGui::PushID((int)rowStart);
			ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(gap * 0.5f, 0.0f));
			if (ImGui::BeginTable("##displays_row", perRow, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableNextRow();
				for (int col = 0; col < perRow; col++)
				{
					ImGui::TableSetColumnIndex(col);
					size_t idx = rowStart + (size_t)col;
					if (idx < live.size())
						DisplayCard(live[idx], (int)idx, rowCardH);
				}
				ImGui::EndTable();
			}
			ImGui::PopStyleVar();
			ImGui::PopID();
		}
	}

	// Section 2: Tools, two equal tiles aligned to the same outer edges and column gap.
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(24) - style.ItemSpacing.y));
	ImGui::PushFont(FontSubtitle);
	ImGui::TextUnformatted("Tools");
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(12) - style.ItemSpacing.y));

	const int displays = app.list->GetCount();
	int dirtyDisplays = 0;
	for (int i = 0; i < displays; i++)
		dirtyDisplays += app.Dirty(i);
	const int gpus = ScaledGpuCount(), dirtyGpus = ScaledDirtyCount();
	std::string monitorStatus = dirtyDisplays ? Format("%d of %d displays have unsaved changes", dirtyDisplays, displays) : Format("%d display%s, all saved", displays, displays == 1 ? "" : "s");
	std::string scaledStatus = !gpus ? std::string("No AMD or NVIDIA GPU found") : dirtyGpus ? Format("%d GPU%s with unsaved changes", dirtyGpus, dirtyGpus == 1 ? "" : "s") : Format("%d GPU%s, all saved", gpus, gpus == 1 ? "" : "s");

	const char *monitorsWhat = "Resolutions, refresh rates, timings, HDR, FreeSync and HDMI data in each monitor's EDID.";
	const char *scaledWhat = "Resolutions the GPU scales to your panel, like 1440 x 1080 stretched. AMD and NVIDIA.";
	const float toolInnerW = ImMax(S(120), (width - gap) * 0.5f - S(32));
	const float tileH = TileHeight(monitorsWhat, scaledWhat, toolInnerW);

	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(gap * 0.5f, 0.0f));
	if (ImGui::BeginTable("##tools_row", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
	{
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		if (Tile("##tile_monitors", ICON_MONITOR, "Monitors", "CRU", monitorsWhat, monitorStatus, dirtyDisplays > 0, tileH))
			app.ws = WsMonitors;
		ImGui::TableSetColumnIndex(1);
		if (Tile("##tile_scaled", ICON_CALC, "Scaled resolutions", "SRE", scaledWhat, scaledStatus, dirtyGpus > 0, tileH))
			app.ws = WsScaled;
		ImGui::EndTable();
	}
	ImGui::PopStyleVar();

	// Section 3: the driver tools and Settings, so Home reaches them without the footer.
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(24) - style.ItemSpacing.y));
	ImGui::PushFont(FontSubtitle);
	ImGui::TextUnformatted("Quick actions");
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(12) - style.ItemSpacing.y));

	const char *restartWhat = "Restarts the graphics driver so saved changes apply. Screens go black for a few seconds.";
	const char *resetWhat = "Removes every monitor override. Use it when a display stays black or looks wrong.";
	const char *settingsWhat = "Theme, Mica backdrop, animated background, auto-revert time and update check.";
	const float quickInnerW = ImMax(S(100), (width - gap * 2) / 3.0f - S(32));
	const float quickH = ImMax(TileHeight(restartWhat, resetWhat, quickInnerW), TileHeight(settingsWhat, settingsWhat, quickInnerW));
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(gap * 0.5f, 0.0f));
	if (ImGui::BeginTable("##quick_row", 3, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
	{
		ImGui::TableNextRow();
		ImGui::TableSetColumnIndex(0);
		if (Tile("##tile_restart", ICON_RESTART, "Restart driver", "restart64", restartWhat, dirtyDisplays || dirtyGpus ? "Save changes first" : "Nothing unsaved", dirtyDisplays || dirtyGpus,
		         quickH, "Restart", ICON_RESTART, "restart64.exe"))
		{
			if (dirtyDisplays || dirtyGpus)
				Toast("Unsaved changes are not applied by a restart. Save first.", true);
			RunTool(L"--restart");
		}
		ImGui::TableSetColumnIndex(1);
		if (Tile("##tile_reset", ICON_REPAIR, "Reset all", "reset-all", resetWhat, "Scaled resolutions stay", false, quickH, "Reset", ICON_REPAIR,
		         "reset-all.exe\nRemoves the monitor overrides of every display. Scaled resolutions are not touched."))
			RunTool(L"--reset-all");
		ImGui::TableSetColumnIndex(2);
		if (Tile("##tile_settings", ICON_SETTINGS, "Settings", nullptr, settingsWhat, Format("Auto-revert after %d s", app.settings.autoRevertSeconds), false, quickH))
			OpenSettings();
		ImGui::EndTable();
	}
	ImGui::PopStyleVar();

	// Single tip line separated by a quiet hairline.
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (S(16) - style.ItemSpacing.y));
	ImVec2 lineP = ImGui::GetCursorScreenPos();
	ImGui::GetWindowDrawList()->AddLine(lineP, ImVec2(lineP.x + width, lineP.y), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(12));
	ImGui::PushTextWrapPos(width);
	ImGui::TextColored(c.textSecondary, ICON_INFO "  Changes apply after Apply and a driver restart. OK does both, then reverts after %d seconds unless you press Keep. Black screen? Wait, or run Reset all from safe mode.", app.settings.autoRevertSeconds);
	ImGui::PopTextWrapPos();

	ImGui::EndChild();
}
