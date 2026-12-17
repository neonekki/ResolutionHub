// Port of TAddDIDDataForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class AddDIDDataEditor : public ItemEditor<AddDIDDataClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Add Data Block"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		AddDIDDataClass &a = item;
		struct Type
		{
			const char *caption;
			int type;
		};
		static const Type types[] = {
			{"Detailed resolutions", ADD_DID_DETAILED_RESOLUTIONS},
			{"Tiled display topology", ADD_DID_TILED_DISPLAY_TOPOLOGY},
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

void OpenAddDIDDataEditor(const AddDIDDataClass &item, OnOk<AddDIDDataClass> onOk)
{
	PushEditor(std::make_unique<AddDIDDataEditor>(item, std::move(onOk)));
}
