// Port of TAddCEADataForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class AddCEADataEditor : public ItemEditor<AddCEADataClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Add Data Block"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		AddCEADataClass &a = item;
		struct Type
		{
			const char *caption;
			int type;
		};
		static const Type types[] = {
			{"TV resolutions", ADD_CEA_VIDEO},
			{"Audio formats", ADD_CEA_AUDIO},
			{"Speaker setup", ADD_CEA_SPEAKER_ALLOCATION},
			{"HDMI support", ADD_CEA_HDMI},
			{"HDMI 2.x support", ADD_CEA_HDMI2},
			{"FreeSync range", ADD_CEA_FREESYNC},
			{"Colorimetry", ADD_CEA_COLORIMETRY},
			{"Video capability", ADD_CEA_VIDEO_CAPABILITY},
			{"HDR static metadata", ADD_CEA_HDR_STATIC},
		};

		if (BeginCard("type", "Type"))
		{
			for (const Type &t : types)
				if (Radio(t.caption, a.IsType(t.type), a.TypePossible(t.type)))
					a.SetType(t.type);
		}
		EndCard();
	}
};

} // namespace

void OpenAddCEADataEditor(const AddCEADataClass &item, OnOk<AddCEADataClass> onOk)
{
	PushEditor(std::make_unique<AddCEADataEditor>(item, std::move(onOk)));
}
