// Port of THDMISupportForm. Edits the HDMI vendor block and the extension block's color formats.
#include <cstring>
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class HDMISupportEditor : public Editor
{
public:
	HDMISupportEditor(const HDMISupportClass &item, const ColorFormatListClass &colorFormats, std::function<void(HDMISupportClass &, ColorFormatListClass &)> onOk)
		: support(item), colors(colorFormats), onOk(std::move(onOk)) {}
	std::string Title() override { return "HDMI Support"; }
	float Width() override { return 640; }
	bool CanCommit() override { return support.IsValid(); }
	void Commit() override
	{
		if (onOk)
			onOk(support, colors);
	}

	void Draw() override
	{
		DrawPhysicalAddress();
		ImGui::Spacing();
		DrawColorFormats();
		ImGui::Spacing();
		DrawFeatures();
		ImGui::Spacing();
		DrawTMDSClock();
		ImGui::Spacing();
		DrawContentTypes();
		ImGui::Spacing();
		DrawLatency();
		ImGui::Spacing();
		DrawResolutions();
	}

private:
	HDMISupportClass support;
	ColorFormatListClass colors;
	std::function<void(HDMISupportClass &, ColorFormatListClass &)> onOk;
	int selected = -1;

	void DrawPhysicalAddress()
	{
		if (BeginCard("address", "Source physical address"))
		{
			char text[TEXTSIZE];
			std::string value;
			support.GetPhysicalAddressText(text, TEXTSIZE);
			if (TextField("##address", text, 11, {true, support.IsValidPhysicalAddress(), true}, &value, S(128)))
				support.SetPhysicalAddressText(value.c_str());
			ImGui::SameLine();
			UnitLabel("(A.B.C.D)");
		}
		EndCard();
	}

	void DrawColorFormats()
	{
		const bool possible = support.ExtensionPossible();
		if (BeginCard("colors", possible ? "Color formats" : "Color formats (no space for deep color)"))
		{
			if (ImGui::BeginTable("cf", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				bool checked;
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				if (Check("YCbCr 4:2:2", colors.GetYCbCr422(), &checked))
					colors.SetYCbCr422(checked);
				ImGui::TableSetColumnIndex(1);
				if (Check("30-bit deep color (10 bpc)", support.GetDeepColor30bit(), &checked, possible))
					support.SetDeepColor30bit(checked);

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				if (Check("YCbCr 4:4:4", colors.GetYCbCr444(), &checked))
					colors.SetYCbCr444(checked);
				ImGui::TableSetColumnIndex(1);
				if (Check("36-bit deep color (12 bpc)", support.GetDeepColor36bit(), &checked, possible))
					support.SetDeepColor36bit(checked);

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				if (Check("YCbCr 4:4:4 deep color", support.GetDeepColorYCbCr444(), &checked, possible))
					support.SetDeepColorYCbCr444(checked);
				ImGui::TableSetColumnIndex(1);
				if (Check("48-bit deep color (16 bpc)", support.GetDeepColor48bit(), &checked, possible))
					support.SetDeepColor48bit(checked);
				ImGui::EndTable();
			}
		}
		EndCard();
	}

	void DrawFeatures()
	{
		const bool possible = support.ExtensionPossible();
		if (BeginCard("features", possible ? "Features" : "Features (no space left)"))
		{
			if (ImGui::BeginTable("feat", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				bool checked;
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				if (Check("Supports ACP/ISRC", support.GetSupportsAI(), &checked, possible))
					support.SetSupportsAI(checked);
				ImGui::TableSetColumnIndex(1);
				if (Check("Supports dual-link DVI", support.GetDualLinkDVI(), &checked, possible))
					support.SetDualLinkDVI(checked);
				ImGui::EndTable();
			}
		}
		EndCard();
	}

	void DrawTMDSClock()
	{
		const bool possible = support.TMDSClockPossible();
		const bool overridden = possible && support.GetOverrideTMDSClock();
		if (BeginCard("tmds", possible ? "TMDS clock" : "TMDS clock (no space left)"))
		{
			bool checked;
			int value;
			if (FrameCheck("Maximum TMDS clock:", support.GetOverrideTMDSClock(), &checked, possible))
				support.SetOverrideTMDSClock(checked);
			ImGui::SameLine();
			if (IntField("##tmds", support.GetTMDSClock(), 4, {overridden, support.IsValidTMDSClock(), overridden}, &value, S(80)))
				support.SetTMDSClock(value);
			ImGui::SameLine();
			UnitLabel("MHz", overridden);
		}
		EndCard();
	}

	void DrawContentTypes()
	{
		const bool possible = support.ContentTypesPossible();
		if (BeginCard("content", possible ? "Content types" : "Content types (no space left)"))
		{
			static const char *captions[] = {"Graphics", "Photo", "Cinema", "Game"};
			if (ImGui::BeginTable("ct", 4, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableNextRow();
				for (int type = 0; type < 4; type++)
				{
					bool checked;
					ImGui::TableSetColumnIndex(type);
					ImGui::PushID(type);
					if (Check(captions[type], support.GetContentType(type), &checked, possible))
						support.SetContentType(type, checked);
					ImGui::PopID();
				}
				ImGui::EndTable();
			}
		}
		EndCard();
	}

	// One "Video:"/"Audio:" row inside the 3-column latency table.
	void LatencyRow(const char *id, const char *caption, bool supported, bool (HDMISupportClass::*setSupported)(bool), bool supportedEnabled,
	                int latency, bool (HDMISupportClass::*setLatency)(int), bool latencyEnabled, bool valid)
	{
		bool checked;
		int value;
		ImGui::TableNextRow();
		ImGui::PushID(id);
		ImGui::TableSetColumnIndex(0);
		if (FrameCheck(caption, supported, &checked, supportedEnabled))
			(support.*setSupported)(checked);
		ImGui::TableSetColumnIndex(1);
		if (IntField("##latency", latency, 3, {latencyEnabled, valid, true}, &value, -FLT_MIN))
			(support.*setLatency)(value);
		ImGui::TableSetColumnIndex(2);
		UnitLabel("ms", latencyEnabled);
		ImGui::PopID();
	}

	void DrawLatency()
	{
		const bool latencyPossible = support.IncludeLatencyPossible();
		const bool interlacedPossible = support.IncludeInterlacedLatencyPossible();
		const char *caption = latencyPossible && interlacedPossible ? "Latency" : latencyPossible ? "Latency (no space for interlaced info)" : "Latency (no space left)";
		if (BeginCard("latency", caption))
		{
			const bool include = latencyPossible && support.GetIncludeLatency();
			const bool interlaced = include && interlacedPossible && support.GetIncludeInterlacedLatency();
			bool checked;

			if (ImGui::BeginTable("lat_cols", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				if (Check("Include latency info:", support.GetIncludeLatency(), &checked, latencyPossible))
					support.SetIncludeLatency(checked);
				ImGui::Indent(S(24));
				if (ImGui::BeginTable("lat_p", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(88));
					ImGui::TableSetupColumn("val", ImGuiTableColumnFlags_WidthFixed, S(64));
					ImGui::TableSetupColumn("unit", ImGuiTableColumnFlags_WidthStretch);
					LatencyRow("video", "Video:", support.GetVideoSupported(), &HDMISupportClass::SetVideoSupported, include,
					           support.GetVideoLatency(), &HDMISupportClass::SetVideoLatency, include && support.GetVideoSupported(), support.IsValidVideoLatency());
					LatencyRow("audio", "Audio:", support.GetAudioSupported(), &HDMISupportClass::SetAudioSupported, include,
					           support.GetAudioLatency(), &HDMISupportClass::SetAudioLatency, include && support.GetAudioSupported(), support.IsValidAudioLatency());
					ImGui::EndTable();
				}
				ImGui::Unindent(S(24));

				ImGui::TableSetColumnIndex(1);
				if (Check("Include interlaced info:", support.GetIncludeInterlacedLatency(), &checked, include && interlacedPossible))
					support.SetIncludeInterlacedLatency(checked);
				ImGui::Indent(S(24));
				if (ImGui::BeginTable("lat_i", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(88));
					ImGui::TableSetupColumn("val", ImGuiTableColumnFlags_WidthFixed, S(64));
					ImGui::TableSetupColumn("unit", ImGuiTableColumnFlags_WidthStretch);
					LatencyRow("ivideo", "Video:", support.GetInterlacedVideoSupported(), &HDMISupportClass::SetInterlacedVideoSupported, interlaced,
					           support.GetInterlacedVideoLatency(), &HDMISupportClass::SetInterlacedVideoLatency, interlaced && support.GetInterlacedVideoSupported(),
					           support.IsValidInterlacedVideoLatency());
					LatencyRow("iaudio", "Audio:", support.GetInterlacedAudioSupported(), &HDMISupportClass::SetInterlacedAudioSupported, interlaced,
					           support.GetInterlacedAudioLatency(), &HDMISupportClass::SetInterlacedAudioLatency, interlaced && support.GetInterlacedAudioSupported(),
					           support.IsValidInterlacedAudioLatency());
					ImGui::EndTable();
				}
				ImGui::Unindent(S(24));
				ImGui::EndTable();
			}
		}
		EndCard();
	}

	void DrawResolutions()
	{
		HDMIResolutionListClass *list = support.Resolutions();
		char caption[TEXTSIZE];
		list->GetSlotsLeftText("HDMI resolutions ", caption, TEXTSIZE);
		size_t length = strlen(caption);
		if (length > 0 && caption[length - 1] == ' ')
			caption[length - 1] = 0;

		if (BeginCard("resolutions", caption))
		{
			char text[TEXTSIZE];
			const bool listEnabled = list->GetMaxCount() > 0;
			if (!listEnabled || selected >= list->GetCount())
				selected = -1;

			std::vector<ListItem> items;
			HDMIResolutionClass resolution;
			int index;
			for (index = 0; list->Get(index, resolution); index++)
				if (resolution.GetText(text, TEXTSIZE))
					items.push_back({text, resolution.IsSupported(), false});
			if (index == 0)
				items.push_back({"No HDMI resolutions", false, false});

			ListResult result = ListBox("##list", items, &selected, 4, listEnabled, -FLT_MIN);
			if (selected >= list->GetCount())
				selected = -1;

			ListActions enabled = {list->AddPossible(), list->EditPossible(selected), list->DeletePossible(selected), list->DeleteAllPossible(),
			                       list->UndoPossible(), list->ExchangePossible(selected, selected - 1), list->ExchangePossible(selected, selected + 1)};

			int action = ListToolbar("toolbar", enabled);
			if (result.activated && enabled.edit)
				action = 2;

			switch (action)
			{
			case 1: // Add
				OpenHDMIResolutionEditor(HDMIResolutionClass(), [this](HDMIResolutionClass &resolution) {
					support.Resolutions()->Add(resolution);
					selected = support.Resolutions()->GetCount() - 1;
				});
				break;
			case 2: // Edit
			{
				HDMIResolutionClass edited;
				list->Get(selected, edited);
				OpenHDMIResolutionEditor(edited, [this](HDMIResolutionClass &resolution) {
					support.Resolutions()->Set(selected, resolution);
				});
				break;
			}
			case 3: // Delete
				list->Delete(selected);
				break;
			case 4: // Delete all
				list->DeleteAll();
				selected = -1;
				break;
			case 5: // Reset
				list->Undo();
				selected = -1;
				break;
			case 6: // Up
				list->Exchange(selected, selected - 1);
				selected--;
				break;
			case 7: // Down
				list->Exchange(selected, selected + 1);
				selected++;
				break;
			}
		}
		EndCard();
	}
};

} // namespace

void OpenHDMISupportEditor(const HDMISupportClass &item, const ColorFormatListClass &colorFormats, std::function<void(HDMISupportClass &, ColorFormatListClass &)> onOk)
{
	PushEditor(std::make_unique<HDMISupportEditor>(item, colorFormats, std::move(onOk)));
}
