// Port of TStandardResolutionForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class StandardResolutionEditor : public ItemEditor<StandardResolutionClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Standard Resolution"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		StandardResolutionClass &s = item;
		int value;
		if (BeginCard("standard", nullptr))
		{
			if (ImGui::BeginTable("std", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(120));
				ImGui::TableSetupColumn("field", ImGuiTableColumnFlags_WidthStretch);

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("Resolution");
				ImGui::TableSetColumnIndex(1);
				if (ModelCombo("##mode", s.GetMode(), [&](int i, char *t, int n) { return s.GetModeText(i, t, n); }, &value, {}, -FLT_MIN))
					s.SetMode(value);

				// "Other" mode exposes width x height; preset modes only take a refresh rate.
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				if (!s.IsOther())
					Label("Refresh rate");
				ImGui::TableSetColumnIndex(1);
				const float sp = ImGui::GetStyle().ItemSpacing.x;
				const float hzW = ImGui::CalcTextSize("Hz").x;
				if (s.IsOther())
				{
					const float xW = ImGui::CalcTextSize("x").x;
					const float atW = ImGui::CalcTextSize("@").x;
					const float fieldW = ImMax(S(56), (ImGui::GetContentRegionAvail().x - xW - atW - hzW - sp * 5) / 3.0f);
					if (IntField("##width", s.GetWidth(), 4, {true, s.IsValidWidth(), true}, &value, fieldW))
						s.SetWidth(value);
					ImGui::SameLine();
					UnitLabel("x");
					ImGui::SameLine();
					if (IntField("##height", s.GetHeight(), 4, {true, s.IsValidHeight(), true}, &value, fieldW))
						s.SetHeight(value);
					ImGui::SameLine();
					UnitLabel("@");
					ImGui::SameLine();
					if (IntField("##rate", s.GetRate(), 3, {true, s.IsValidRate(), true}, &value, fieldW))
						s.SetRate(value);
				}
				else
				{
					const float rateW = ImMax(S(72), ImGui::GetContentRegionAvail().x - hzW - sp);
					if (IntField("##rate", s.GetRate(), 3, {true, s.IsValidRate(), true}, &value, rateW))
						s.SetRate(value);
				}
				ImGui::SameLine();
				UnitLabel("Hz");
				ImGui::EndTable();
			}
		}
		EndCard();
	}
};

} // namespace

void OpenStandardResolutionEditor(const StandardResolutionClass &item, OnOk<StandardResolutionClass> onOk)
{
	PushEditor(std::make_unique<StandardResolutionEditor>(item, std::move(onOk)));
}
