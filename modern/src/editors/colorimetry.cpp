// Port of TColorimetryForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

struct BitCheck
{
	int bit;
	const char *label;
};

// Second byte bits 15..12 are colorimetry extensions (displayed in reverse bit order); bits 8..11 are metadata.
static const BitCheck ColorimetryBits[12] = {
	{0, "xvYCC601"},
	{1, "xvYCC709"},
	{2, "sYCC601"},
	{3, "Adobe/opYCC601"},
	{4, "Adobe/opRGB"},
	{5, "BT.2020 cYCC"},
	{6, "BT.2020 YCC"},
	{7, "BT.2020 RGB"},
	{15, "DCI-P3"},
	{14, "ICtCp"},
	{13, "sRGB"},
	{12, "Default RGB"},
};

static const BitCheck MetadataBits[4] = {
	{8, "MD0"},
	{9, "MD1"},
	{10, "MD2"},
	{11, "MD3"},
};

class ColorimetryEditor : public ItemEditor<ColorimetryClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Colorimetry"; }
	float Width() override { return 520; }

	void Draw() override
	{
		ColorimetryClass &c = item;
		bool checked;

		if (BeginCard("colorimetry", "Colorimetry"))
		{
			if (ImGui::BeginTable("cbits", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				for (int i = 0; i < 6; i++)
				{
					if (Check(ColorimetryBits[i].label, c.Get(ColorimetryBits[i].bit), &checked))
						c.Set(ColorimetryBits[i].bit, checked);
				}
				ImGui::TableSetColumnIndex(1);
				for (int i = 6; i < 12; i++)
				{
					if (Check(ColorimetryBits[i].label, c.Get(ColorimetryBits[i].bit), &checked))
						c.Set(ColorimetryBits[i].bit, checked);
				}
				ImGui::EndTable();
			}
		}
		EndCard();
		ImGui::Spacing();

		if (BeginCard("metadata", "Metadata"))
		{
			if (ImGui::BeginTable("mbits", 4, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableNextRow();
				for (int i = 0; i < 4; i++)
				{
					ImGui::TableSetColumnIndex(i);
					if (Check(MetadataBits[i].label, c.Get(MetadataBits[i].bit), &checked))
						c.Set(MetadataBits[i].bit, checked);
				}
				ImGui::EndTable();
			}
		}
		EndCard();
	}
};

} // namespace

void OpenColorimetryEditor(const ColorimetryClass &item, OnOk<ColorimetryClass> onOk)
{
	PushEditor(std::make_unique<ColorimetryEditor>(item, std::move(onOk)));
}
