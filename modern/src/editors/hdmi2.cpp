// Port of THDMI2SupportForm. Two columns like the original: TMDS/features/color formats/VRR on the left,
// FRL rate/2.1 features/DSC on the right.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class HDMI2SupportEditor : public ItemEditor<HDMI2SupportClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "HDMI 2.x Support"; }
	float Width() override { return 760; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		HDMI2SupportClass &h = item;
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(S(8), 0));
		if (!ImGui::BeginTable("cols", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
		{
			ImGui::PopStyleVar();
			return;
		}
		ImGui::TableNextRow();

		// Left column
		ImGui::TableSetColumnIndex(0);
		DrawTMDSRate(h);
		ImGui::Spacing();
		DrawFeatures(h);
		ImGui::Spacing();
		DrawColorFormats(h);
		ImGui::Spacing();
		DrawRefreshRate(h);

		// Right column
		ImGui::TableSetColumnIndex(1);
		DrawFRLRate(h);
		ImGui::Spacing();
		DrawFeatures21(h);
		ImGui::Spacing();
		DrawDSC(h);

		ImGui::EndTable();
		ImGui::PopStyleVar();
	}

private:
	void DrawTMDSRate(HDMI2SupportClass &h)
	{
		if (BeginCard("tmds", "TMDS character rate"))
		{
			const bool overridden = h.GetOverrideTMDSRate();
			bool checked;
			int value;
			if (FrameCheck("Maximum:", overridden, &checked))
				h.SetOverrideTMDSRate(checked);
			ImGui::SameLine();
			if (IntField("##tmds", h.GetTMDSRate(), 4, {overridden, h.IsValidTMDSRate(), overridden}, &value, S(80)))
				h.SetTMDSRate(value);
			ImGui::SameLine();
			UnitLabel("Mcsc", overridden);
		}
		EndCard();
	}

	void DrawFeatures(HDMI2SupportClass &h)
	{
		if (BeginCard("features", "Features"))
		{
			static const struct { int bit; const char *caption; } boxes[] = {
				{7, "SCDC present"}, {6, "Read request capable"}, {4, "Content bpc indication"},
				{3, "<= 340 Mcsc scramble"}, {2, "Independent view"}, {1, "Dual view"}, {0, "3D OSD disparity"}};
			for (const auto &box : boxes)
			{
				bool checked;
				ImGui::PushID(box.bit);
				if (Check(box.caption, h.GetFeature(box.bit), &checked))
					h.SetFeature(box.bit, checked);
				ImGui::PopID();
			}
		}
		EndCard();
	}

	void DrawColorFormats(HDMI2SupportClass &h)
	{
		if (BeginCard("colors", "YCbCr 4:2:0 deep color"))
		{
			static const char *captions[] = {"30-bit (10 bpc)", "36-bit (12 bpc)", "48-bit (16 bpc)"};
			for (int bit = 0; bit < 3; bit++)
			{
				bool checked;
				ImGui::PushID(bit);
				if (Check(captions[bit], h.GetColorFormat(bit), &checked))
					h.SetColorFormat(bit, checked);
				ImGui::PopID();
			}
		}
		EndCard();
	}

	void DrawRefreshRate(HDMI2SupportClass &h)
	{
		const bool possible = h.RefreshRatePossible();
		const char *caption = possible ? "Variable refresh rate" : h.Features21Possible() ? "VRR (no space for range)" : "VRR (no space left)";
		if (BeginCard("vrr", caption))
		{
			int value;
			Label("Range:", possible);
			ImGui::SameLine();
			if (IntField("##min", h.GetMinRefreshRate(), 2, {possible, h.IsValidMinRefreshRate(), true}, &value, S(56)))
				h.SetMinRefreshRate(value);
			ImGui::SameLine();
			UnitLabel("-", possible);
			ImGui::SameLine();
			if (IntField("##max", h.GetMaxRefreshRate(), 4, {possible, h.IsValidMaxRefreshRate(), true}, &value, S(72)))
				h.SetMaxRefreshRate(value);
			ImGui::SameLine();
			UnitLabel("Hz", possible);

			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			DrawFeature21(h, 5, "M delta");
			DrawFeature21(h, 4, "Cinema VRR");
			DrawFeature21(h, 3, "Negative M VRR");
		}
		EndCard();
	}

	void DrawFRLRate(HDMI2SupportClass &h)
	{
		if (BeginCard("frl", "Maximum FRL rate"))
		{
			int value;
			if (ModelCombo("##frl", h.GetFRLRate(), [&](int i, char *t, int n) { return h.GetFRLRateText(i, t, n); }, &value, {}, -FLT_MIN))
				h.SetFRLRate(value);
		}
		EndCard();
	}

	void DrawFeatures21(HDMI2SupportClass &h)
	{
		if (BeginCard("features21", h.Features21Possible() ? "2.1 features" : "2.1 features (no space left)"))
		{
			DrawFeature21(h, 2, "Fast Vactive");
			DrawFeature21(h, 1, "Auto low-latency mode");
			DrawFeature21(h, 0, "FAPA start location");
		}
		EndCard();
	}

	void DrawFeature21(HDMI2SupportClass &h, int bit, const char *caption)
	{
		bool checked;
		ImGui::PushID(bit);
		if (Check(caption, h.GetFeature21(bit), &checked, h.Features21Possible()))
			h.SetFeature21(bit, checked);
		ImGui::PopID();
	}

	void DrawDSC(HDMI2SupportClass &h)
	{
		const bool possible = h.DSCPossible();
		if (BeginCard("dsc", possible ? "Display stream compression" : "DSC (no space left)"))
		{
			static const struct { int bit; const char *caption; } boxes[] = {
				{7, "DSC 1.2a"}, {6, "YCbCr 4:2:0"}, {0, "30-bit (10 bpc)"}, {1, "36-bit (12 bpc)"}, {2, "48-bit (16 bpc)"}, {3, "All bpp"}};
			if (ImGui::BeginTable("dsc_chk", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				for (int i = 0; i < 6; i += 2)
				{
					ImGui::TableNextRow();
					for (int col = 0; col < 2; col++)
					{
						const auto &box = boxes[i + col];
						bool checked;
						ImGui::TableSetColumnIndex(col);
						ImGui::PushID(box.bit);
						if (Check(box.caption, h.GetDSCFeature(box.bit), &checked, possible))
							h.SetDSCFeature(box.bit, checked);
						ImGui::PopID();
					}
				}
				ImGui::EndTable();
			}
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			int value;
			const Palette &c = Colors();
			ImGui::TextColored(possible ? c.text : c.textDisabled, "Maximum FRL rate:");
			if (ModelCombo("##dscfrl", h.GetDSCFRLRate(), [&](int i, char *t, int n) { return h.GetFRLRateText(i, t, n); }, &value, {possible, true, true}, -FLT_MIN))
				h.SetDSCFRLRate(value);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			ImGui::TextColored(possible ? c.text : c.textDisabled, "Maximum slices:");
			if (ModelCombo("##dscslices", h.GetDSCSlices(), [&](int i, char *t, int n) { return h.GetDSCSlicesText(i, t, n); }, &value, {possible, true, true}, -FLT_MIN))
				h.SetDSCSlices(value);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			Label("Max chunk total:", possible);
			ImGui::SameLine();
			if (IntField("##chunk", h.GetDSCChunkSize(), 2, {possible, h.IsValidDSCChunkSize(), true}, &value, S(56)))
				h.SetDSCChunkSize(value);
			ImGui::SameLine();
			UnitLabel("kB", possible);
		}
		EndCard();
	}
};

} // namespace

void OpenHDMI2SupportEditor(const HDMI2SupportClass &item, OnOk<HDMI2SupportClass> onOk)
{
	PushEditor(std::make_unique<HDMI2SupportEditor>(item, std::move(onOk)));
}
