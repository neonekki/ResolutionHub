// Port of TTVResolutionForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class TVResolutionEditor : public ItemEditor<TVResolutionClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "TV Resolution"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		TVResolutionClass &t = item;
		int value;
		bool checked;

		if (BeginCard("resolution", "Resolution"))
		{
			if (ModelCombo("##mode", t.GetMode(), [&](int i, char *text, int size) { return t.GetModeText(i, text, size); }, &value, {}, -FLT_MIN))
				t.SetMode(value);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			if (ImGui::BeginTable("tvres", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(80));
				ImGui::TableSetupColumn("field", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableNextRow();
				if (!t.IsOther())
				{
					ImGui::TableSetColumnIndex(0);
					Label("Format:");
					ImGui::TableSetColumnIndex(1);
					if (ModelCombo("##format", t.GetFormat(), [&](int i, char *text, int size) { return t.GetFormatText(i, text, size); }, &value, {}, -FLT_MIN))
						t.SetFormat(value);
				}
				else
				{
					ImGui::TableSetColumnIndex(0);
					Label("Code:");
					ImGui::TableSetColumnIndex(1);
					if (IntField("##code", t.GetCode(), 3, {true, t.IsValidCode(), true}, &value, S(72)))
						t.SetCode(value);
					ImGui::SameLine();
					UnitLabel("(0-255)");
				}
				ImGui::EndTable();
			}
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			if (Check("Native format", t.GetNative(), &checked, t.NativePossible()))
				t.SetNative(checked);
		}
		EndCard();
	}
};

} // namespace

void OpenTVResolutionEditor(const TVResolutionClass &item, OnOk<TVResolutionClass> onOk)
{
	PushEditor(std::make_unique<TVResolutionEditor>(item, std::move(onOk)));
}
