// Port of TDIDDetailedResolutionListForm.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

std::string TrimSpaces(const char *text)
{
	std::string s = text;
	size_t first = s.find_first_not_of(' ');
	if (first == std::string::npos)
		return "";
	return s.substr(first, s.find_last_not_of(' ') - first + 1);
}

class DIDDetailedResolutionListEditor : public ItemEditor<DIDDetailedResolutionListClass>
{
public:
	DIDDetailedResolutionListEditor(const DIDDetailedResolutionListClass &value, const DetailedResolutionClass &newNative, OnOk<DIDDetailedResolutionListClass> onOk)
		: ItemEditor(value, std::move(onOk)), native(newNative)
	{
		// Connect()
		type = item.GetType();
		native.SetType(type);
	}
	std::string Title() override { return "Detailed Resolutions"; }
	float Width() override { return 640; }

	void Draw() override
	{
		DIDDetailedResolutionListClass &list = item;
		char text[TEXTSIZE];

		// Refresh(DetailedGroupBox, ...) logic: the index must stay inside the list, and a list
		// without slots is disabled and has no selection.
		if (list.GetMaxCount() <= 0 || selected >= list.GetCount())
			selected = -1;

		list.GetSlotsLeftText(" Detailed resolutions ", text, TEXTSIZE);
		Trim(text);
		if (BeginCard("detailed", text))
		{
			std::vector<ListItem> items;
			DetailedResolutionClass detailed(type);
			int index;
			for (index = 0; list.Get(index, detailed); index++)
				if (detailed.GetText(text, TEXTSIZE, "-"))
					items.push_back({text, list.EditPossible(index), false});

			if (index == 0)
				items.push_back({"No detailed resolutions", false, false});

			ListResult result = ListBox("##detailedlist", items, &selected, 5, list.GetMaxCount() > 0);
			if (result.activated && list.EditPossible(selected))
				Edit();

			ListActions enabled = {list.AddPossible(), list.EditPossible(selected), list.DeletePossible(selected), list.DeleteAllPossible(),
			                       list.UndoPossible(), list.ExchangePossible(selected, selected - 1), list.ExchangePossible(selected, selected + 1)};
			switch (ListToolbar("detailedtoolbar", enabled))
			{
				case 1:
				{
					DetailedResolutionClass added(type);
					added = native;
					OpenDetailedResolutionEditor(added, [this](DetailedResolutionClass &detailed) {
						item.Add(detailed);
						Select(item.GetCount() - 1);
					});
					break;
				}

				case 2:
					Edit();
					break;

				case 3:
					list.Delete(selected);
					Select(selected);
					break;

				case 4:
					list.DeleteAll();
					Select(-1);
					break;

				case 5:
					list.Undo();
					Select(-1);
					break;

				case 6:
					list.Exchange(selected, selected - 1);
					Select(selected - 1);
					break;

				case 7:
					list.Exchange(selected, selected + 1);
					Select(selected + 1);
					break;
			}
		}
		EndCard();
	}

private:
	DetailedResolutionClass native;
	int type;
	int selected = -1;

	// Refresh(..., ItemIndex): the selection is only restored when it is inside the list.
	void Select(int index) { selected = index < item.GetCount() ? index : -1; }

	void Edit()
	{
		DetailedResolutionClass detailed(type);
		item.Get(selected, detailed);
		OpenDetailedResolutionEditor(detailed, [this](DetailedResolutionClass &detailed) {
			item.Set(selected, detailed);
			Select(selected);
		});
	}
};

} // namespace

void OpenDIDDetailedResolutionListEditor(const DIDDetailedResolutionListClass &item, const DetailedResolutionClass &native, OnOk<DIDDetailedResolutionListClass> onOk)
{
	PushEditor(std::make_unique<DIDDetailedResolutionListEditor>(item, native, std::move(onOk)));
}
