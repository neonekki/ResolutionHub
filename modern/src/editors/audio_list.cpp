// Port of TAudioFormatListForm. Add/Edit open the audio format editor on a copy.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class AudioFormatListEditor : public ItemEditor<AudioFormatListClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Audio Formats"; }
	float Width() override { return 600; }

	void Draw() override
	{
		AudioFormatListClass &list = item;

		// RefreshAudioCaption
		char caption[TEXTSIZE];
		list.GetSlotsLeftText("Audio formats ", caption, TEXTSIZE);
		size_t length = strlen(caption);
		if (length > 0 && caption[length - 1] == ' ')
			caption[length - 1] = 0;

		if (BeginCard("audio", caption))
		{
			// RefreshAudioListBox: no space at all disables the list and drops the selection
			const bool enabled = list.GetMaxCount() > 0;
			if (!enabled)
				selected = -1;

			std::vector<ListItem> rows;
			for (int i = 0; i < list.GetCount(); i++)
			{
				AudioFormatClass format;
				ListItem row;
				if (list.Get(i, format))
				{
					char text[TEXTSIZE];
					char channels[TEXTSIZE] = "";
					char info[TEXTSIZE] = "";

					format.GetFormatText(text, TEXTSIZE);
					row.text = text;

					switch (format.GetMaxChannels())
					{
						case 8:
							if (format.GetType() == AUDIO_MPEG4_H && format.GetSystemH())
								std::snprintf(channels, TEXTSIZE, "22.2 channels");
							else
								std::snprintf(channels, TEXTSIZE, "%d channel%s", format.GetChannels(), format.GetChannels() != 1 ? "s" : "");
							break;

						case 32:
							std::snprintf(channels, TEXTSIZE, "%d channel%s", format.GetChannels3D(), format.GetChannels3D() != 1 ? "s" : "");
							break;
					}

					format.GetInfoText(info, TEXTSIZE);
					if (channels[0])
						row.text += "    " + std::string(channels);
					if (info[0])
						row.text += "    " + std::string(info);
					row.enabled = format.IsSupported();
				}
				else
					row.enabled = false;
				rows.push_back(row);
			}

			if (list.GetCount() == 0)
			{
				ListItem row;
				row.text = "No audio formats";
				row.enabled = false;
				rows.push_back(row);
			}

			ListResult result = ListBox("##list", rows, &selected, 10, enabled);
			if (selected >= list.GetCount())
				selected = -1;
			if (result.activated && list.EditPossible(selected))
				Edit();

			// RefreshAudioButtons
			ListActions actions;
			actions.add = list.AddPossible();
			actions.edit = list.EditPossible(selected);
			actions.del = list.DeletePossible(selected);
			actions.delAll = list.DeleteAllPossible();
			actions.reset = list.UndoPossible();
			actions.up = list.ExchangePossible(selected, selected - 1);
			actions.down = list.ExchangePossible(selected, selected + 1);

			switch (ListToolbar("audio", actions))
			{
				case 1:
					Add();
					break;

				case 2:
					Edit();
					break;

				case 3:
					list.Delete(selected);
					break;

				case 4:
					list.DeleteAll();
					selected = -1;
					break;

				case 5:
					list.Undo();
					selected = -1;
					break;

				case 6:
					list.Exchange(selected, selected - 1);
					selected--;
					break;

				case 7:
					list.Exchange(selected, selected + 1);
					selected++;
					break;
			}
		}
		EndCard();
	}

private:
	int selected = -1;

	void Add()
	{
		AudioFormatClass format;
		OpenAudioFormatEditor(format, [this](AudioFormatClass &result) {
			item.Add(result);
			selected = item.GetCount() - 1;
		});
	}

	void Edit()
	{
		AudioFormatClass format;
		item.Get(selected, format);
		OpenAudioFormatEditor(format, [this](AudioFormatClass &result) {
			item.Set(selected, result);
		});
	}
};

} // namespace

void OpenAudioFormatListEditor(const AudioFormatListClass &item, OnOk<AudioFormatListClass> onOk)
{
	PushEditor(std::make_unique<AudioFormatListEditor>(item, std::move(onOk)));
}
