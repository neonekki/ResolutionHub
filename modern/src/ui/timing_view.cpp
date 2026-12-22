#include "timing_view.h"
#include <cmath>
#include "fields.h"
#include "icons.h"
#include "theme.h"

namespace ui {

// Effective payload: TMDS 8b/10b, FRL 16b/18b, DP 8b/10b (HBR) or 128b/132b (UHBR).
const LinkLimit Links[] = {
	{"HDMI 1.4 (TMDS 10.2 Gbps)", 340, 8.16},
	{"HDMI 2.0 (TMDS 18 Gbps)", 600, 14.4},
	{"HDMI 2.1 (FRL 48 Gbps)", 0, 42.67},
	{"DP 1.2 (HBR2 x4)", 0, 17.28},
	{"DP 1.4 (HBR3 x4)", 0, 25.92},
	{"DP 2.1 (UHBR13.5 x4)", 0, 52.37},
	{"DP 2.1 (UHBR20 x4)", 0, 77.58},
};
const int LinkCount = sizeof Links / sizeof Links[0];

double RequiredGbps(double pixelClockMHz, int bitsPerComponent)
{
	return pixelClockMHz * 3 * bitsPerComponent / 1000.0;
}

bool LinkFits(const LinkLimit &link, double pixelClockMHz, int bitsPerComponent)
{
	if (link.maxPixelClockMHz > 0)
		// TMDS deep color raises the character rate by bpc/8.
		return pixelClockMHz * bitsPerComponent / 8.0 <= link.maxPixelClockMHz + 1e-6;
	return RequiredGbps(pixelClockMHz, bitsPerComponent) <= link.payloadGbps + 1e-6;
}

static bool Usable(int v) { return v != BLANK && v != INVALID && v >= 0; }

static void Bar(const char *label, int active, int front, int sync, int back, bool polarity)
{
	const Palette &c = Colors();
	ImGui::TextColored(c.textSecondary, "%s", label);
	if (!Usable(active) || !Usable(front) || !Usable(sync) || !Usable(back) || active + front + sync + back <= 0)
	{
		ImGui::TextColored(c.textDisabled, "Incomplete timing");
		return;
	}
	float total = (float)(active + front + sync + back);
	ImVec2 p = ImGui::GetCursorScreenPos();
	float w = ImGui::GetContentRegionAvail().x, h = S(22);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	struct Part { int v; ImVec4 col; const char *name; } parts[] = {
		{active, c.accent, "Active"},
		{front, ImVec4(c.text.x, c.text.y, c.text.z, 0.18f), "Front"},
		{sync, ImVec4(c.text.x, c.text.y, c.text.z, 0.55f), polarity ? "Sync +" : "Sync -"},
		{back, ImVec4(c.text.x, c.text.y, c.text.z, 0.28f), "Back"},
	};
	float x = p.x;
	for (auto &part : parts)
	{
		float pw = w * part.v / total;
		if (pw <= 0)
			continue;
		dl->AddRectFilled(ImVec2(x, p.y), ImVec2(x + pw, p.y + h), ImGui::GetColorU32(part.col), 0);
		ImGui::SetCursorScreenPos(ImVec2(x, p.y));
		ImGui::PushID(label); // both bars have parts named "Front porch", "Sync", ...
		ImGui::InvisibleButton(part.name, ImVec2(pw > 1 ? pw : 1, h));
		ImGui::PopID();
		if (ImGui::IsItemHovered())
			Tooltip("%s: %d (%.1f%%)", part.name, part.v, 100.0f * part.v / total);
		x += pw;
	}
	dl->AddRect(p, ImVec2(p.x + w, p.y + h), ImGui::GetColorU32(c.controlBorder), S(3));
	ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + h + S(4)));
	ImGui::TextColored(c.textSecondary, "Total %d  |  blanking %d (%.1f%%)", (int)total, (int)total - active, 100.0f * (total - active) / total);
}

void TimingInsights(DetailedResolutionClass &t)
{
	const Palette &c = Colors();
	Bar("Horizontal (pixels)", t.GetHActive(), t.GetHFront(), t.GetHSync(), t.GetHBack(), t.GetHPolarity());
	ImGui::Spacing();
	Bar("Vertical (lines)", t.GetVActive(), t.GetVFront(), t.GetVSync(), t.GetVBack(), t.GetVPolarity());
	ImGui::Spacing();

	if (!t.IsSupportedActualPClock())
	{
		ImGui::TextColored(c.textDisabled, "Enter a valid timing to check link bandwidth.");
		return;
	}
	double divisor = std::pow(10.0, t.GetPClockDigits());
	double mhz = t.GetActualPClock() / divisor;

	ImGui::PushFont(FontStrong);
	ImGui::Text("Link bandwidth at %.2f MHz", mhz);
	ImGui::PopFont();
	if (ImGui::BeginTable("links", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp))
	{
		ImGui::TableSetupColumn("Link", ImGuiTableColumnFlags_WidthStretch, 3);
		ImGui::TableSetupColumn("8 bpc", ImGuiTableColumnFlags_WidthStretch, 1);
		ImGui::TableSetupColumn("10 bpc", ImGuiTableColumnFlags_WidthStretch, 1);
		ImGui::TableSetupColumn("12 bpc", ImGuiTableColumnFlags_WidthStretch, 1);
		ImGui::TableHeadersRow();
		for (int i = 0; i < LinkCount; i++)
		{
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::TextUnformatted(Links[i].name);
			for (int bpc : {8, 10, 12})
			{
				ImGui::TableNextColumn();
				bool fits = LinkFits(Links[i], mhz, bpc);
				ImGui::TextColored(fits ? c.success : c.danger, "%s %.1f", fits ? ICON_CHECK : ICON_CANCEL, RequiredGbps(mhz, bpc));
			}
		}
		ImGui::EndTable();
	}
	ImGui::TextColored(c.textSecondary, "Gbps needed for RGB/4:4:4 without DSC. Chroma subsampling or DSC lowers it.");
}

} // namespace ui
