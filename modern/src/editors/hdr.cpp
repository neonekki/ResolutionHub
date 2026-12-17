// Port of THDRStaticMetadataForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

static const char *const EOTFLabels[4] = {
	"Traditional gamma - SDR",
	"Traditional gamma - HDR",
	"SMPTE ST 2084",
	"Hybrid Log-Gamma",
};

static const char *const LuminanceLabels[3] = {
	"Max luminance:",
	"Max frame-avg:",
	"Min luminance:",
};

class HDRStaticMetadataEditor : public ItemEditor<HDRStaticMetadataClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "HDR Static Metadata"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		HDRStaticMetadataClass &h = item;
		bool checked;

		if (BeginCard("eotf", "Transfer functions"))
		{
			for (int i = 0; i < 4; i++)
			{
				if (Check(EOTFLabels[i], h.GetEOTF(i), &checked))
					h.SetEOTF(i, checked);
			}
		}
		EndCard();
		ImGui::Spacing();

		if (BeginCard("type", "Static metadata"))
		{
			if (Check("Type 1", h.GetType(0), &checked))
				h.SetType(0, checked);
		}
		EndCard();
		ImGui::Spacing();

		const char *luminanceCaption;
		if (h.LuminancePossible(2))
			luminanceCaption = "Luminance";
		else if (h.LuminancePossible(1))
			luminanceCaption = "Luminance (2 bytes left)";
		else if (h.LuminancePossible(0))
			luminanceCaption = "Luminance (1 byte left)";
		else
			luminanceCaption = "Luminance (no space left)";

		if (BeginCard("luminance", luminanceCaption))
		{
			if (ImGui::BeginTable("lum", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(136));
				ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthFixed, S(88));

				for (int i = 0; i < 3; i++)
				{
					bool possible = h.LuminancePossible(i);
					ImGui::TableNextRow();
					ImGui::PushID(i);
					ImGui::TableSetColumnIndex(0);
					Label(LuminanceLabels[i], possible);
					ImGui::TableSetColumnIndex(1);
					int value;
					if (IntField("##lum", h.GetLuminance(i), 3, {possible, !possible || h.IsValidLuminance(i), true}, &value, -FLT_MIN))
						h.SetLuminance(i, value);
					ImGui::PopID();
				}
				ImGui::EndTable();
			}
		}
		EndCard();
	}
};

} // namespace

void OpenHDRStaticMetadataEditor(const HDRStaticMetadataClass &item, OnOk<HDRStaticMetadataClass> onOk)
{
	PushEditor(std::make_unique<HDRStaticMetadataEditor>(item, std::move(onOk)));
}
