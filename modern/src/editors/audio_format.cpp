// Port of TAudioFormatForm. Which controls show depends on the format's channel count,
// sample rate mask and type, exactly like the original Refresh().
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class AudioFormatEditor : public ItemEditor<AudioFormatClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Audio Format"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		AudioFormatClass &a = item;
		int value;
		bool checked;

		// Format
		if (BeginCard("format", "Format"))
		{
			if (ModelCombo("##format", a.GetFormat() - 1, [&](int i, char *t, int n) { return a.GetFormatText(i + 1, t, n); }, &value, {}, -FLT_MIN))
				a.SetFormat(value + 1);

			const int maxCh = a.GetMaxChannels();
			if (maxCh == 5 || maxCh == 8 || maxCh == 32)
			{
				if (ImGui::BeginTable("fmt_tbl", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(120));
					ImGui::TableSetupColumn("field", ImGuiTableColumnFlags_WidthStretch);
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					switch (maxCh)
					{
						case 5:
							Label("Level:");
							ImGui::TableSetColumnIndex(1);
							if (ModelCombo("##level", a.GetLevel(), [&](int i, char *t, int n) { return a.GetLevelText(i, t, n); }, &value, {}, -FLT_MIN))
								a.SetLevel(value);
							break;

						case 8:
							Label("Max channels:");
							ImGui::TableSetColumnIndex(1);
							if (ModelCombo("##channels", a.GetChannels() - 1, [&](int i, char *t, int n) { return a.GetChannelsText(i + 1, t, n); }, &value, {}, -FLT_MIN))
								a.SetChannels(value + 1);
							break;

						case 32:
							Label("Max channels:");
							ImGui::TableSetColumnIndex(1);
							if (IntField("##channels3d", a.GetChannels3D(), 2, {true, a.IsValidChannels3D(), true}, &value, S(64)))
								a.SetChannels3D(value);
							ImGui::SameLine();
							UnitLabel("(1-32)");
							break;
					}
					ImGui::EndTable();
				}
			}
		}
		EndCard();
		ImGui::Spacing();

		// Sample rates: the format decides which rates exist (127 all, 31 up to 96 kHz, 86 = 44.1/48/96/192)
		if (BeginCard("rates", "Sample rates"))
		{
			static const char *const names[] = {"32.0 kHz", "44.1 kHz", "48.0 kHz", "88.2 kHz", "96.0 kHz", "176.4 kHz", "192.0 kHz"};
			const int rates = a.GetSampleRates();
			const bool known = rates == 127 || rates == 31 || rates == 86;
			int visible[7], count = 0;
			for (int i = 0; i < 7; i++)
				if (!known || (rates & (1 << i)))
					visible[count++] = i;
			int half = (count + 1) / 2;
			if (ImGui::BeginTable("sr", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				for (int k = 0; k < half; k++)
				{
					int i = visible[k];
					if (Check(names[i], a.GetSampleRate(i), &checked))
						a.SetSampleRate(i, checked);
				}
				ImGui::TableSetColumnIndex(1);
				for (int k = half; k < count; k++)
				{
					int i = visible[k];
					if (Check(names[i], a.GetSampleRate(i), &checked))
						a.SetSampleRate(i, checked);
				}
				ImGui::EndTable();
			}
		}
		EndCard();
		ImGui::Spacing();

		const int type = a.GetType();

		if (type == AUDIO_BIT_DEPTHS)
		{
			if (BeginCard("depths", "Bit depths"))
			{
				static const char *const names[] = {"16-bit", "20-bit", "24-bit"};
				if (ImGui::BeginTable("bd", 3, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableNextRow();
					for (int i = 0; i < 3; i++)
					{
						ImGui::TableSetColumnIndex(i);
						if (Check(names[i], a.GetBitDepth(i), &checked))
							a.SetBitDepth(i, checked);
					}
					ImGui::EndTable();
				}
			}
			EndCard();
		}

		if (type == AUDIO_BIT_RATE)
		{
			if (BeginCard("bitrate", "Maximum bit rate"))
			{
				if (IntField("##bitrate", a.GetBitRate(), 4, {true, a.IsValidBitRate(), true}, &value, S(80)))
					a.SetBitRate(value);
				ImGui::SameLine();
				UnitLabel("kbit/s");
			}
			EndCard();
		}

		if (type == AUDIO_FLAGS)
		{
			if (BeginCard("flags", "Flags"))
			{
				if (IntField("##flags", a.GetFlags(), 3, {true, a.IsValidFlags(), true}, &value, S(72)))
					a.SetFlags(value);
				ImGui::SameLine();
				UnitLabel("(0-255)");
			}
			EndCard();
		}

		if (type == AUDIO_PROFILE)
		{
			if (BeginCard("profile", "Profile"))
			{
				if (IntField("##profile", a.GetProfile(), 1, {true, a.IsValidProfile(), true}, &value, S(56)))
					a.SetProfile(value);
				ImGui::SameLine();
				UnitLabel("(0-7)");
			}
			EndCard();
		}

		if (type == AUDIO_MPEG4 || type == AUDIO_MPEG4_H || type == AUDIO_MPEG4_MPS)
		{
			if (BeginCard("frames", "Frame lengths"))
			{
				if (ImGui::BeginTable("fl", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					if (Check("960 samples", a.GetFrameLength960(), &checked))
						a.SetFrameLength960(checked);
					ImGui::TableSetColumnIndex(1);
					if (Check("1024 samples", a.GetFrameLength1024(), &checked))
						a.SetFrameLength1024(checked);
					ImGui::EndTable();
				}
			}
			EndCard();
		}

		if (type == AUDIO_MPEG4_H)
		{
			ImGui::Spacing();
			if (BeginCard("systemh", "Multichannel audio"))
			{
				if (Check("22.2-channel System H", a.GetSystemH(), &checked))
					a.SetSystemH(checked);
			}
			EndCard();
		}

		if (type == AUDIO_MPEG4_MPS)
		{
			ImGui::Spacing();
			if (BeginCard("mps", "MPEG Surround"))
			{
				if (ImGui::BeginTable("mpstbl", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					if (Radio("Implicit only", !a.GetExplicitMPS()))
						a.SetExplicitMPS(false);
					ImGui::TableSetColumnIndex(1);
					if (Radio("Implicit and explicit", a.GetExplicitMPS()))
						a.SetExplicitMPS(true);
					ImGui::EndTable();
				}
			}
			EndCard();
		}

		if (type == AUDIO_MPEGH_3D)
		{
			if (BeginCard("profiles", "Profiles"))
			{
				if (ImGui::BeginTable("prof", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					if (Check("Low complexity", a.GetLowComplexity(), &checked))
						a.SetLowComplexity(checked);
					ImGui::TableSetColumnIndex(1);
					if (Check("Baseline", a.GetBaseline(), &checked))
						a.SetBaseline(checked);
					ImGui::EndTable();
				}
			}
			EndCard();
		}

		if (type == AUDIO_EXTENSION)
		{
			if (BeginCard("extension", "Extension"))
			{
				if (IntField("##extension", a.GetExtension(), 2, {true, a.IsValidExtension(), true}, &value, S(64)))
					a.SetExtension(value);
				ImGui::SameLine();
				UnitLabel("(0-31)");
			}
			EndCard();
			ImGui::Spacing();
		}

		if (type == AUDIO_EXTENSION_FLAGS || type == AUDIO_EXTENSION)
		{
			if (BeginCard("extflags", "Flags"))
			{
				if (IntField("##extflags", a.GetExtensionFlags(), 1, {true, a.IsValidExtensionFlags(), true}, &value, S(56)))
					a.SetExtensionFlags(value);
				ImGui::SameLine();
				UnitLabel("(0-7)");
			}
			EndCard();
		}
	}
};

} // namespace

void OpenAudioFormatEditor(const AudioFormatClass &item, OnOk<AudioFormatClass> onOk)
{
	PushEditor(std::make_unique<AudioFormatEditor>(item, std::move(onOk)));
}
