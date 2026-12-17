// Port of TSpeakerSetupForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/icons.h"
#include "ui/theme.h"

using namespace ui;

namespace {

static const char *const SpeakerLabels[20] = {
	"Front left/right",
	"Low frequency effects",
	"Front center",
	"Rear left/right",
	"Rear center",
	"Front left/right center",
	"Rear left/right center",
	"Front left/right wide",
	"Top front left/right",
	"Top center",
	"Top front center",
	"Left/right surround",
	"Low frequency effects 2",
	"Top back center",
	"Side left/right",
	"Top side left/right",
	"Top back left/right",
	"Bottom front center",
	"Bottom front left/right",
	"Top left/right surround",
};

class SpeakerSetupEditor : public ItemEditor<SpeakerSetupClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Speaker Setup"; }
	float Width() override { return 520; }

	void Draw() override
	{
		SpeakerSetupClass &s = item;

		if (BeginCard("speaker", "Speaker setup"))
		{
			if (ImGui::BeginTable("channels", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableNextRow();
				bool checked;
				ImGui::TableSetColumnIndex(0);
				for (int i = 0; i < 10; i++)
				{
					if (Check(SpeakerLabels[i], s.Get(i), &checked))
						s.Set(i, checked);
				}
				ImGui::TableSetColumnIndex(1);
				for (int i = 10; i < 20; i++)
				{
					if (Check(SpeakerLabels[i], s.Get(i), &checked))
						s.Set(i, checked);
				}
				ImGui::EndTable();
			}

			ImGui::Spacing();
			if (Button("Stereo", s.Set20Possible()))
				s.Set20();
			ImGui::SameLine();
			if (Button("5.1", s.Set51Possible()))
				s.Set51();
			ImGui::SameLine();
			if (Button("7.1", s.Set71Possible()))
				s.Set71();
			ImGui::SameLine();
			if (Button("Reset", s.UndoPossible(), ICON_UNDO))
				s.Undo();
		}
		EndCard();
	}
};

} // namespace

void OpenSpeakerSetupEditor(const SpeakerSetupClass &item, OnOk<SpeakerSetupClass> onOk)
{
	PushEditor(std::make_unique<SpeakerSetupEditor>(item, std::move(onOk)));
}
