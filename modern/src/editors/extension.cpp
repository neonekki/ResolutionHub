// Port of TExtensionBlockForm.
#include <algorithm>
#include <string>
#include <vector>
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/icons.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class ExtensionBlockEditor : public ItemEditor<ExtensionBlockClass>
{
public:
	ExtensionBlockEditor(const ExtensionBlockClass &value, const DetailedResolutionClass &newNative, const PropertiesClass &newProperties, OnOk<ExtensionBlockClass> onOk)
		: ItemEditor(value, std::move(onOk)), native(newNative), properties(newProperties) {}

	std::string Title() override { return "Extension Block"; }
	float Width() override { return 720; }

	void Draw() override
	{
		const float sp = ImGui::GetStyle().ItemSpacing.x;
		const float copyW = ButtonWidth("Copy", ICON_COPY);
		const float pasteW = ButtonWidth("Paste", ICON_PASTE);
		const float resetW = ButtonWidth("Reset", ICON_UNDO);
		Label("Type:");
		ImGui::SameLine(0, S(8));
		float comboW = ImMax(S(160), ImGui::GetContentRegionAvail().x - (copyW + pasteW + resetW + sp * 3));
		int type;
		if (ModelCombo("##type", item.GetType(), [&](int i, char *t, int n) { return item.GetTypeText(i, t, n); }, &type, {}, comboW))
		{
			item.SetType(type);
			ClearSelections();
		}
		ImGui::SameLine();
		if (Button("Copy", item.ExtensionCopyPossible(), ICON_COPY, copyW))
			item.ExtensionCopy();
		ImGui::SameLine();
		if (Button("Paste", item.ExtensionPastePossible(), ICON_PASTE, pasteW))
		{
			item.ExtensionPaste();
			ClearSelections();
		}
		ImGui::SameLine();
		if (Button("Reset", item.ExtensionResetPossible(), ICON_UNDO, resetW))
		{
			item.ExtensionReset();
			ClearSelections();
		}
		ImGui::Spacing();

		switch (item.GetType())
		{
			case CEA_EXT:
				// Refresh coupled max sizes before DetailedGetExtensionText reads CEAData bytes left.
				item.DetailedResolutions();
				item.CEAData();
				DrawDetailed();
				ImGui::Spacing();
				DrawCEAData();
				break;

			case VTB_EXT:
				// Refresh coupled max sizes before DetailedGetExtensionText reads Standard slots left.
				item.DetailedResolutions();
				item.StandardResolutions();
				DrawDetailed();
				ImGui::Spacing();
				DrawStandard();
				break;

			case DISPLAYID_EXT:
			case DISPLAYID2_EXT:
				DrawDIDData();
				break;

			case DEFAULT_EXT:
				DrawDefault();
				break;
		}
	}

private:
	DetailedResolutionClass native;
	PropertiesClass properties;
	int detailedSel = -1;
	int ceaSel = -1;
	int standardSel = -1;
	int didSel = -1;

	void ClearSelections()
	{
		detailedSel = -1;
		ceaSel = -1;
		standardSel = -1;
		didSel = -1;
	}

	void DrawDetailed()
	{
		DetailedResolutionListClass *list = item.DetailedResolutions();
		char caption[TEXTSIZE];
		list->GetSlotsLeftText(" Detailed resolutions ", caption, TEXTSIZE);
		Trim(caption);

		if (BeginCard("detailed", caption))
		{
			bool listEnabled = list->GetMaxCount() > 0;
			if (!listEnabled || detailedSel >= list->GetCount())
				detailedSel = -1;

			char text[TEXTSIZE];
			std::vector<ListItem> items;
			DetailedResolutionClass resolution;
			int index;
			for (index = 0; list->Get(index, resolution); index++)
				if (resolution.GetText(text, TEXTSIZE, "-"))
					items.push_back({text, list->EditPossible(index), false});

			if (index == 0 && list->GetMaxCount() > 0)
				items.push_back({"No detailed resolutions", false, false});

			for (index = 0; item.DetailedGetExtensionText(index, text, TEXTSIZE); index++)
				items.push_back({text, false, false});

			ListResult result = ListBox("##detailed", items, &detailedSel, 6, listEnabled);
			if (detailedSel >= list->GetCount())
				detailedSel = -1;

			int s = detailedSel;
			ListActions enabled = {
				list->AddPossible(),
				list->EditPossible(s),
				list->DeletePossible(s),
				list->DeleteAllPossible(),
				list->UndoPossible(),
				list->ExchangePossible(s, s - 1),
				list->ExchangePossible(s, s + 1),
			};
			int action = ListToolbar("detailed_tb", enabled);
			if (result.activated && list->EditPossible(s))
				action = 2;

			switch (action)
			{
				case 1:
				{
					DetailedResolutionClass detailed = native;
					OpenDetailedResolutionEditor(detailed, [this](DetailedResolutionClass &res) {
						DetailedResolutionListClass *l = item.DetailedResolutions();
						l->Add(res);
						detailedSel = l->GetCount() - 1;
					});
					break;
				}

				case 2:
				{
					DetailedResolutionClass detailed;
					list->Get(s, detailed);
					OpenDetailedResolutionEditor(detailed, [this, s](DetailedResolutionClass &res) {
						DetailedResolutionListClass *l = item.DetailedResolutions();
						l->Set(s, res);
						detailedSel = s < l->GetCount() ? s : -1;
					});
					break;
				}

				case 3:
					list->Delete(s);
					if (detailedSel >= list->GetCount())
						detailedSel = -1;
					break;

				case 4:
					list->DeleteAll();
					detailedSel = -1;
					break;

				case 5:
					list->Undo();
					detailedSel = -1;
					break;

				case 6:
					list->Exchange(s, s - 1);
					detailedSel = s - 1;
					break;

				case 7:
					list->Exchange(s, s + 1);
					detailedSel = s + 1;
					break;
			}
		}
		EndCard();
	}

	void DrawCEAData()
	{
		CEADataListClass *list = item.CEAData();
		char caption[TEXTSIZE];
		list->GetBytesLeftText(" Data blocks ", caption, TEXTSIZE);
		Trim(caption);

		if (BeginCard("cea", caption))
		{
			if (ceaSel >= list->GetCount())
				ceaSel = -1;

			std::vector<ListItem> items;
			for (int i = 0; i < list->GetCount(); i++)
			{
				char typeText[TEXTSIZE] = "";
				char infoText[TEXTSIZE] = "";
				list->GetSlotTypeText(i, typeText, TEXTSIZE);
				int size = list->GetSlotSize(i);
				list->GetSlotInfoText(i, infoText, TEXTSIZE);
				std::string row = Format("%s    %d byte%s", typeText, size, size != 1 ? "s" : "");
				if (infoText[0])
					row += "    " + std::string(infoText);
				items.push_back({row, list->EditPossible(i), false});
			}

			if (list->GetCount() == 0)
				items.push_back({"No data blocks", false, false});

			ListResult result = ListBox("##cea", items, &ceaSel, 12);
			if (ceaSel >= list->GetCount())
				ceaSel = -1;

			int s = ceaSel;
			ListActions enabled = {
				list->AddPossible(),
				list->EditPossible(s),
				list->DeletePossible(s),
				list->DeleteAllPossible(),
				list->UndoPossible() || item.ColorFormats()->UndoPossible(),
				list->ExchangePossible(s, s - 1),
				list->ExchangePossible(s, s + 1),
			};
			int action = ListToolbar("cea_tb", enabled);
			if (result.activated && list->EditPossible(s))
				action = 2;

			switch (action)
			{
				case 1:
				{
					AddCEADataClass addData;
					addData.SetMaxSize(item.ExtensionGetBytesLeft());
					OpenAddCEADataEditor(addData, [this](AddCEADataClass &res) {
						CEADataAdd(res.GetType());
					});
					break;
				}

				case 2:
					CEADataEdit(s);
					break;

				case 3:
					list->Delete(s);
					if (!list->HDMISupported())
					{
						item.ColorFormats()->SetYCbCr422(false);
						item.ColorFormats()->SetYCbCr444(false);
					}
					if (ceaSel >= list->GetCount())
						ceaSel = -1;
					break;

				case 4:
					list->DeleteAll();
					item.ColorFormats()->SetYCbCr422(false);
					item.ColorFormats()->SetYCbCr444(false);
					ceaSel = -1;
					break;

				case 5:
					list->Undo();
					item.ColorFormats()->Undo();
					ceaSel = -1;
					break;

				case 6:
					list->Exchange(s, s - 1);
					ceaSel = s - 1;
					break;

				case 7:
					list->Exchange(s, s + 1);
					ceaSel = s + 1;
					break;
			}
		}
		EndCard();
	}

	void DrawStandard()
	{
		StandardResolutionListClass *list = item.StandardResolutions();
		char caption[TEXTSIZE];
		list->GetSlotsLeftText(" Standard resolutions ", caption, TEXTSIZE);
		Trim(caption);

		if (BeginCard("standard", caption))
		{
			if (standardSel >= list->GetCount())
				standardSel = -1;

			char text[TEXTSIZE];
			std::vector<ListItem> items;
			StandardResolutionClass resolution;
			int index;
			for (index = 0; list->Get(index, resolution); index++)
				if (resolution.GetText(text, TEXTSIZE))
					items.push_back({text, resolution.IsSupported(), false});

			if (index == 0)
				items.push_back({"No standard resolutions", false, false});

			// Original list uses 2 columns; ui::ListBox has one.
			ListResult result = ListBox("##standard", items, &standardSel, 12);
			if (standardSel >= list->GetCount())
				standardSel = -1;

			int s = standardSel;
			ListActions enabled = {
				list->AddPossible(),
				list->EditPossible(s),
				list->DeletePossible(s),
				list->DeleteAllPossible(),
				list->UndoPossible(),
				list->ExchangePossible(s, s - 1),
				list->ExchangePossible(s, s + 1),
			};
			int action = ListToolbar("standard_tb", enabled);
			if (result.activated && list->EditPossible(s))
				action = 2;

			switch (action)
			{
				case 1:
					OpenStandardResolutionEditor(StandardResolutionClass(), [this](StandardResolutionClass &res) {
						StandardResolutionListClass *l = item.StandardResolutions();
						l->Add(res);
						standardSel = l->GetCount() - 1;
					});
					break;

				case 2:
				{
					StandardResolutionClass standard;
					list->Get(s, standard);
					OpenStandardResolutionEditor(standard, [this, s](StandardResolutionClass &res) {
						StandardResolutionListClass *l = item.StandardResolutions();
						l->Set(s, res);
						standardSel = s < l->GetCount() ? s : -1;
					});
					break;
				}

				case 3:
					list->Delete(s);
					if (standardSel >= list->GetCount())
						standardSel = -1;
					break;

				case 4:
					list->DeleteAll();
					standardSel = -1;
					break;

				case 5:
					list->Undo();
					standardSel = -1;
					break;

				case 6:
					list->Exchange(s, s - 1);
					standardSel = s - 1;
					break;

				case 7:
					list->Exchange(s, s + 1);
					standardSel = s + 1;
					break;
			}
		}
		EndCard();
	}

	void DrawDIDData()
	{
		DIDDataListClass *list = item.DIDData();
		char caption[TEXTSIZE];
		list->GetBytesLeftText(" Data blocks ", caption, TEXTSIZE);
		Trim(caption);

		if (BeginCard("did", caption))
		{
			if (didSel >= list->GetCount())
				didSel = -1;

			std::vector<ListItem> items;
			for (int i = 0; i < list->GetCount(); i++)
			{
				char typeText[TEXTSIZE] = "";
				char infoText[TEXTSIZE] = "";
				list->GetSlotTypeText(i, typeText, TEXTSIZE);
				int size = list->GetSlotSize(i);
				list->GetSlotInfoText(i, infoText, TEXTSIZE);
				std::string row = Format("%s    %d byte%s", typeText, size, size != 1 ? "s" : "");
				if (infoText[0])
					row += "    " + std::string(infoText);
				items.push_back({row, list->EditPossible(i), false});
			}

			if (list->GetCount() == 0)
				items.push_back({"No data blocks", false, false});

			ListResult result = ListBox("##did", items, &didSel, 18);
			if (didSel >= list->GetCount())
				didSel = -1;

			int s = didSel;
			ListActions enabled = {
				list->AddPossible(),
				list->EditPossible(s),
				list->DeletePossible(s),
				list->DeleteAllPossible(),
				list->UndoPossible(),
				list->ExchangePossible(s, s - 1),
				list->ExchangePossible(s, s + 1),
			};
			int action = ListToolbar("did_tb", enabled);
			if (result.activated && list->EditPossible(s))
				action = 2;

			switch (action)
			{
				case 1:
				{
					AddDIDDataClass addData;
					addData.SetMaxSize(item.ExtensionGetBytesLeft());
					OpenAddDIDDataEditor(addData, [this](AddDIDDataClass &res) {
						DIDDataAdd(res.GetType());
					});
					break;
				}

				case 2:
					DIDDataEdit(s);
					break;

				case 3:
					list->Delete(s);
					if (didSel >= list->GetCount())
						didSel = -1;
					break;

				case 4:
					list->DeleteAll();
					didSel = -1;
					break;

				case 5:
					list->Undo();
					didSel = -1;
					break;

				case 6:
					list->Exchange(s, s - 1);
					didSel = s - 1;
					break;

				case 7:
					list->Exchange(s, s + 1);
					didSel = s + 1;
					break;
			}
		}
		EndCard();
	}

	void DrawDefault()
	{
		if (BeginCard("default", nullptr, S(280)))
		{
			const char *text = "Default extension block";
			ImGui::PushFont(FontSubtitle);
			ImVec2 textSize = ImGui::CalcTextSize(text);
			ImVec2 avail = ImGui::GetContentRegionAvail();
			ImGui::SetCursorPos(ImVec2(
				ImGui::GetCursorPosX() + std::max(0.0f, (avail.x - textSize.x) * 0.5f),
				ImGui::GetCursorPosY() + std::max(0.0f, (avail.y - textSize.y) * 0.5f)));
			ImGui::TextColored(Colors().textSecondary, "%s", text);
			ImGui::PopFont();
		}
		EndCard();
	}

	void CEADataAddTVResolutions()
	{
		TVResolutionListClass tvList;
		tvList.SetMaxSize(item.ExtensionGetBytesLeft() - 1);
		OpenTVResolutionListEditor(tvList, [this](TVResolutionListClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditTVResolutions(int slot)
	{
		TVResolutionListClass tvList;
		item.CEAData()->Get(slot, tvList);
		OpenTVResolutionListEditor(tvList, [this, slot](TVResolutionListClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddAudioFormats()
	{
		AudioFormatListClass audioList;
		audioList.SetMaxSize(item.ExtensionGetBytesLeft() - 1);
		OpenAudioFormatListEditor(audioList, [this](AudioFormatListClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditAudioFormats(int slot)
	{
		AudioFormatListClass audioList;
		item.CEAData()->Get(slot, audioList);
		OpenAudioFormatListEditor(audioList, [this, slot](AudioFormatListClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddSpeakerSetup()
	{
		SpeakerSetupClass speaker;
		OpenSpeakerSetupEditor(speaker, [this](SpeakerSetupClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditSpeakerSetup(int slot)
	{
		SpeakerSetupClass speaker;
		item.CEAData()->Get(slot, speaker);
		OpenSpeakerSetupEditor(speaker, [this, slot](SpeakerSetupClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddHDMISupport()
	{
		HDMISupportClass hdmi(item.ExtensionGetBytesLeft() - 1);
		ColorFormatListClass colors;
		colors.SetYCbCr422(true);
		colors.SetYCbCr444(true);
		OpenHDMISupportEditor(hdmi, colors, [this](HDMISupportClass &hdmiRes, ColorFormatListClass &colorsRes) {
			CEADataListClass *l = item.CEAData();
			l->Add(hdmiRes);
			item.ColorFormats()->Set(colorsRes);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditHDMISupport(int slot)
	{
		HDMISupportClass hdmi;
		ColorFormatListClass colors;
		item.CEAData()->Get(slot, hdmi);
		item.ColorFormats()->Get(colors);
		OpenHDMISupportEditor(hdmi, colors, [this, slot](HDMISupportClass &hdmiRes, ColorFormatListClass &colorsRes) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, hdmiRes);
			item.ColorFormats()->Set(colorsRes);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddHDMI2Support()
	{
		HDMI2SupportClass hdmi2(item.ExtensionGetBytesLeft() - 1);
		OpenHDMI2SupportEditor(hdmi2, [this](HDMI2SupportClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditHDMI2Support(int slot)
	{
		HDMI2SupportClass hdmi2;
		item.CEAData()->Get(slot, hdmi2);
		OpenHDMI2SupportEditor(hdmi2, [this, slot](HDMI2SupportClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddFreeSyncRange()
	{
		FreeSyncRangeClass freesync;
		OpenFreeSyncRangeEditor(freesync, [this](FreeSyncRangeClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditFreeSyncRange(int slot)
	{
		FreeSyncRangeClass freesync;
		item.CEAData()->Get(slot, freesync);
		OpenFreeSyncRangeEditor(freesync, [this, slot](FreeSyncRangeClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddColorimetry()
	{
		ColorimetryClass colorimetry;
		OpenColorimetryEditor(colorimetry, [this](ColorimetryClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditColorimetry(int slot)
	{
		ColorimetryClass colorimetry;
		item.CEAData()->Get(slot, colorimetry);
		OpenColorimetryEditor(colorimetry, [this, slot](ColorimetryClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddVideoCapability()
	{
		VideoCapabilityClass videoCapability;
		OpenVideoCapabilityEditor(videoCapability, [this](VideoCapabilityClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditVideoCapability(int slot)
	{
		VideoCapabilityClass videoCapability;
		item.CEAData()->Get(slot, videoCapability);
		OpenVideoCapabilityEditor(videoCapability, [this, slot](VideoCapabilityClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAddHDRStaticMetadata()
	{
		HDRStaticMetadataClass hdr(item.ExtensionGetBytesLeft() - 1);
		OpenHDRStaticMetadataEditor(hdr, [this](HDRStaticMetadataClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Add(res);
			ceaSel = l->GetCount() - 1;
		});
	}

	void CEADataEditHDRStaticMetadata(int slot)
	{
		HDRStaticMetadataClass hdr;
		item.CEAData()->Get(slot, hdr);
		OpenHDRStaticMetadataEditor(hdr, [this, slot](HDRStaticMetadataClass &res) {
			CEADataListClass *l = item.CEAData();
			l->Set(slot, res);
			ceaSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void CEADataAdd(int type)
	{
		switch (type)
		{
			case ADD_CEA_VIDEO:
				CEADataAddTVResolutions();
				break;

			case ADD_CEA_AUDIO:
				CEADataAddAudioFormats();
				break;

			case ADD_CEA_SPEAKER_ALLOCATION:
				CEADataAddSpeakerSetup();
				break;

			case ADD_CEA_HDMI:
				CEADataAddHDMISupport();
				break;

			case ADD_CEA_HDMI2:
				CEADataAddHDMI2Support();
				break;

			case ADD_CEA_FREESYNC:
				CEADataAddFreeSyncRange();
				break;

			case ADD_CEA_COLORIMETRY:
				CEADataAddColorimetry();
				break;

			case ADD_CEA_VIDEO_CAPABILITY:
				CEADataAddVideoCapability();
				break;

			case ADD_CEA_HDR_STATIC:
				CEADataAddHDRStaticMetadata();
				break;
		}
	}

	void CEADataEdit(int slot)
	{
		switch (item.CEAData()->GetSlotType(slot))
		{
			case CEA_VIDEO:
			case CEA_YCC420_VIDEO:
				CEADataEditTVResolutions(slot);
				break;

			case CEA_AUDIO:
				CEADataEditAudioFormats(slot);
				break;

			case CEA_SPEAKER_ALLOCATION:
				CEADataEditSpeakerSetup(slot);
				break;

			case CEA_HDMI:
				CEADataEditHDMISupport(slot);
				break;

			case CEA_HDMI2:
			case CEA_HDMI21:
				CEADataEditHDMI2Support(slot);
				break;

			case CEA_FREESYNC:
				CEADataEditFreeSyncRange(slot);
				break;

			case CEA_COLORIMETRY:
				CEADataEditColorimetry(slot);
				break;

			case CEA_VIDEO_CAPABILITY:
				CEADataEditVideoCapability(slot);
				break;

			case CEA_HDR_STATIC_METADATA:
				CEADataEditHDRStaticMetadata(slot);
				break;
		}
	}

	void DIDDataAddDetailedResolutions(int type)
	{
		DIDDetailedResolutionListClass detailedList(type);
		detailedList.SetMaxSize(item.ExtensionGetBytesLeft() - 3);
		OpenDIDDetailedResolutionListEditor(detailedList, native, [this](DIDDetailedResolutionListClass &res) {
			DIDDataListClass *l = item.DIDData();
			l->Add(res);
			didSel = l->GetCount() - 1;
		});
	}

	void DIDDataEditDetailedResolutions(int type, int slot)
	{
		DIDDetailedResolutionListClass detailedList(type);
		item.DIDData()->Get(slot, detailedList);
		OpenDIDDetailedResolutionListEditor(detailedList, native, [this, slot](DIDDetailedResolutionListClass &res) {
			DIDDataListClass *l = item.DIDData();
			l->Set(slot, res);
			didSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void DIDDataAddTiledDisplayTopology(int version)
	{
		TiledDisplayTopologyClass topology(version);
		char deviceID[TEXTSIZE];
		properties.GetDeviceID(deviceID, TEXTSIZE);
		topology.SetDeviceID(deviceID);
		topology.SetSerialID(properties.GetSerialID());
		topology.SetHSize(native.GetHActive());
		topology.SetVSize(native.GetVActive());
		OpenTiledDisplayTopologyEditor(topology, [this](TiledDisplayTopologyClass &res) {
			DIDDataListClass *l = item.DIDData();
			l->Add(res);
			didSel = l->GetCount() - 1;
		});
	}

	void DIDDataEditTiledDisplayTopology(int version, int slot)
	{
		TiledDisplayTopologyClass topology(version);
		item.DIDData()->Get(slot, topology);
		OpenTiledDisplayTopologyEditor(topology, [this, slot](TiledDisplayTopologyClass &res) {
			DIDDataListClass *l = item.DIDData();
			l->Set(slot, res);
			didSel = slot < l->GetCount() ? slot : -1;
		});
	}

	void DIDDataAdd(int type)
	{
		switch (item.GetType())
		{
			case DISPLAYID_EXT:
				switch (type)
				{
					case ADD_DID_DETAILED_RESOLUTIONS:
						DIDDataAddDetailedResolutions(1);
						break;

					case ADD_DID_TILED_DISPLAY_TOPOLOGY:
						DIDDataAddTiledDisplayTopology(1);
						break;
				}
				break;

			case DISPLAYID2_EXT:
				switch (type)
				{
					case ADD_DID_DETAILED_RESOLUTIONS:
						DIDDataAddDetailedResolutions(7);
						break;

					case ADD_DID_TILED_DISPLAY_TOPOLOGY:
						DIDDataAddTiledDisplayTopology(2);
						break;
				}
				break;
		}
	}

	void DIDDataEdit(int slot)
	{
		switch (item.DIDData()->GetSlotType(slot))
		{
			case DID_DETAILED_RESOLUTIONS:
				DIDDataEditDetailedResolutions(1, slot);
				break;

			case DID_TILED_DISPLAY_TOPOLOGY:
				DIDDataEditTiledDisplayTopology(1, slot);
				break;

			case DID2_DETAILED_RESOLUTIONS:
				DIDDataEditDetailedResolutions(7, slot);
				break;

			case DID2_TILED_DISPLAY_TOPOLOGY:
				DIDDataEditTiledDisplayTopology(2, slot);
				break;
		}
	}
};

} // namespace

void OpenExtensionBlockEditor(const ExtensionBlockClass &item, const DetailedResolutionClass &native, const PropertiesClass &properties, OnOk<ExtensionBlockClass> onOk)
{
	PushEditor(std::make_unique<ExtensionBlockEditor>(item, native, properties, std::move(onOk)));
}
