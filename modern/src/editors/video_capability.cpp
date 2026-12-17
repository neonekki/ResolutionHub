// Port of TVideoCapabilityForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class VideoCapabilityEditor : public ItemEditor<VideoCapabilityClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Video Capability"; }
	float Width() override { return 520; }

	void Draw() override
	{
		VideoCapabilityClass &v = item;

		auto scanGroup = [&](const char *id, const char *caption, int bit0, int bit1, const char *firstLabel) {
			if (BeginCard(id, caption))
			{
				int current = (v.Get(bit0) ? 1 : 0) | (v.Get(bit1) ? 2 : 0);
				const char *labels[4] = {firstLabel, "Overscanned", "Not overscanned", "Selectable overscan"};
				if (ImGui::BeginTable("opts", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
				{
					for (int row = 0; row < 2; row++)
					{
						ImGui::TableNextRow();
						for (int col = 0; col < 2; col++)
						{
							int i = row * 2 + col;
							ImGui::TableSetColumnIndex(col);
							if (Radio(labels[i], current == i))
							{
								v.Set(bit0, (i & 1) != 0);
								v.Set(bit1, (i & 2) != 0);
							}
						}
					}
					ImGui::EndTable();
				}
			}
			EndCard();
		};

		scanGroup("tv", "TV resolutions (CE)", S_CE0, S_CE1, "Not supported");
		ImGui::Spacing();
		scanGroup("pc", "PC resolutions (IT)", S_IT0, S_IT1, "Not supported");
		ImGui::Spacing();
		scanGroup("native", "Native resolution (PT)", S_PT0, S_PT1, "Use TV/PC information");
		ImGui::Spacing();

		if (BeginCard("quant", "Quantization"))
		{
			if (ImGui::BeginTable("q", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				bool checked;
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				if (Check("Selectable RGB range", v.Get(QS), &checked))
					v.Set(QS, checked);
				ImGui::TableSetColumnIndex(1);
				if (Check("Selectable YCC range", v.Get(QY), &checked))
					v.Set(QY, checked);
				ImGui::EndTable();
			}
		}
		EndCard();
	}
};

} // namespace

void OpenVideoCapabilityEditor(const VideoCapabilityClass &item, OnOk<VideoCapabilityClass> onOk)
{
	PushEditor(std::make_unique<VideoCapabilityEditor>(item, std::move(onOk)));
}
