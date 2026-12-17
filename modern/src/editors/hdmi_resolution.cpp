// Port of THDMIResolutionForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class HDMIResolutionEditor : public ItemEditor<HDMIResolutionClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "HDMI Resolution"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		HDMIResolutionClass &h = item;
		int value;

		if (BeginCard("resolution", "Resolution"))
		{
			if (ModelCombo("##mode", h.GetMode(), [&](int i, char *t, int n) { return h.GetModeText(i, t, n); }, &value, {}, -FLT_MIN))
				h.SetMode(value);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			if (ImGui::BeginTable("hres", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(80));
				ImGui::TableSetupColumn("field", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableNextRow();
				if (!h.IsOther())
				{
					ImGui::TableSetColumnIndex(0);
					Label("Format:");
					ImGui::TableSetColumnIndex(1);
					if (ModelCombo("##format", h.GetFormat(), [&](int i, char *t, int n) { return h.GetFormatText(i, t, n); }, &value, {}, -FLT_MIN))
						h.SetFormat(value);
				}
				else
				{
					ImGui::TableSetColumnIndex(0);
					Label("Code:");
					ImGui::TableSetColumnIndex(1);
					if (IntField("##code", h.GetCode(), 3, {true, h.IsValidCode(), true}, &value, S(72)))
						h.SetCode(value);
					ImGui::SameLine();
					UnitLabel("(0-255)");
				}
				ImGui::EndTable();
			}
		}
		EndCard();
	}
};

} // namespace

void OpenHDMIResolutionEditor(const HDMIResolutionClass &item, OnOk<HDMIResolutionClass> onOk)
{
	PushEditor(std::make_unique<HDMIResolutionEditor>(item, std::move(onOk)));
}
