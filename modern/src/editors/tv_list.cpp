// Port of TTVResolutionListForm.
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

class TVResolutionListEditor : public ItemEditor<TVResolutionListClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "TV Resolutions"; }
	float Width() override { return 640; }

	void Draw() override
	{
		TVResolutionListClass &list = item;
		char text[TEXTSIZE];
		bool checked;

		// Refresh(TVGroupBox, ...) logic: the index must stay inside the list, and a list
		// without slots is disabled and has no selection.
		if (list.GetMaxCount() <= 0 || selected >= list.GetCount())
			selected = -1;

		list.GetSlotsLeftText(" TV resolutions ", text, TEXTSIZE);
		Trim(text);
		if (BeginCard("tv", text))
		{
			if (Check("4:2:0 resolutions", list.GetYCbCr420(), &checked, list.YCbCr420Possible()))
				list.SetYCbCr420(checked);
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

			std::vector<ListItem> items;
			TVResolutionClass tv;
			int index;
			for (index = 0; list.Get(index, tv); index++)
				if (tv.GetText(text, TEXTSIZE))
					items.push_back({text, tv.IsSupported(), tv.GetNative()});

			if (index == 0)
				items.push_back({"No TV resolutions", false, false});

			// The original list is two columns wide; ui::ListBox has one.
			ListResult result = ListBox("##tvlist", items, &selected, 16, list.GetMaxCount() > 0);
			if (result.activated && list.EditPossible(selected))
				Edit();

			ListActions enabled = {list.AddPossible(), list.EditPossible(selected), list.DeletePossible(selected), list.DeleteAllPossible(),
			                       list.UndoPossible(), list.ExchangePossible(selected, selected - 1), list.ExchangePossible(selected, selected + 1)};
			switch (ListToolbar("tvtoolbar", enabled))
			{
				case 1:
					OpenTVResolutionEditor(TVResolutionClass(), [this](TVResolutionClass &added) {
						item.Add(added);
						Select(item.GetCount() - 1);
					});
					break;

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
	int selected = -1;

	// Refresh(..., ItemIndex): the selection is only restored when it is inside the list.
	void Select(int index) { selected = index < item.GetCount() ? index : -1; }

	void Edit()
	{
		TVResolutionClass tv;
		item.Get(selected, tv);
		OpenTVResolutionEditor(tv, [this](TVResolutionClass &tv) {
			item.Set(selected, tv);
			Select(selected);
		});
	}
};

} // namespace

void OpenTVResolutionListEditor(const TVResolutionListClass &item, OnOk<TVResolutionListClass> onOk)
{
	PushEditor(std::make_unique<TVResolutionListEditor>(item, std::move(onOk)));
}
