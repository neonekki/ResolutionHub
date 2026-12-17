// Port of TFreeSyncRangeForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class FreeSyncRangeEditor : public ItemEditor<FreeSyncRangeClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "FreeSync Range"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		FreeSyncRangeClass &f = item;
		int value;

		if (BeginCard("range", "Refresh rate"))
		{
			if (ImGui::BeginTable("fs", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(120));
				ImGui::TableSetupColumn("field", ImGuiTableColumnFlags_WidthStretch);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("Range:");
				ImGui::TableSetColumnIndex(1);
				if (IntField("##min", f.GetMinVRate(), 3, {true, f.IsValidMinVRate(), true}, &value, S(72)))
					f.SetMinVRate(value);
				ImGui::SameLine();
				UnitLabel("-");
				ImGui::SameLine();
				if (IntField("##max", f.GetMaxVRate(), 4, {true, f.IsValidMaxVRate(), true}, &value, S(72)))
					f.SetMaxVRate(value);
				ImGui::SameLine();
				UnitLabel("Hz");
				ImGui::EndTable();
			}
		}
		EndCard();
	}
};

} // namespace

void OpenFreeSyncRangeEditor(const FreeSyncRangeClass &item, OnOk<FreeSyncRangeClass> onOk)
{
	PushEditor(std::make_unique<FreeSyncRangeEditor>(item, std::move(onOk)));
}
