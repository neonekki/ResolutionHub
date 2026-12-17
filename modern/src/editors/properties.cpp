// Port of TPropertiesForm. Same model calls, same valid/enabled rules.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/theme.h"

using namespace ui;

namespace {

class PropertiesEditor : public ItemEditor<PropertiesClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Display Properties"; }
	float Width() override { return 520; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		PropertiesClass &p = item;
		char text[TEXTSIZE];
		std::string str;
		int value;
		bool checked;

		const float labelCol = S(160);

		// Device ID
		if (BeginCard("deviceid", "Device ID"))
		{
			if (ImGui::BeginTable("dev", 3, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, labelCol);
				ImGui::TableSetupColumn("field", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthFixed, ButtonWidth("Reset") + S(4));

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("ID:");
				ImGui::TableSetColumnIndex(1);
				p.GetDeviceID(text, TEXTSIZE);
				// The model upper-cases the ID (original TEdit CharCase = ecUpperCase).
				if (TextField("##deviceid", text, 7, {true, p.IsValidDeviceID(), true}, &str, -FLT_MIN))
					p.SetDeviceID(str.c_str());
				ImGui::TableSetColumnIndex(2);
				if (Button("Reset", p.ResetDeviceIDPossible()))
					p.ResetDeviceID();

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("ID serial #:");
				ImGui::TableSetColumnIndex(1);
				long long serialID;
				if (DecimalField("##serialid", p.GetSerialID(), 0, 10, {true, p.IsValidSerialID(), true}, &serialID, -FLT_MIN))
					p.SetSerialID(serialID);
				ImGui::EndTable();
			}
		}
		EndCard();
		ImGui::Spacing();

		// Color formats
		if (p.ColorFormatsSupported())
		{
			if (BeginCard("colorformats", "Color formats"))
			{
				if (ImGui::BeginTable("cf_chk", 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					if (Check("YCbCr 4:2:2", p.GetYCbCr422(), &checked))
						p.SetYCbCr422(checked);
					ImGui::TableSetColumnIndex(1);
					if (Check("YCbCr 4:4:4", p.GetYCbCr444(), &checked))
						p.SetYCbCr444(checked);
					ImGui::EndTable();
				}
				ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
				if (ImGui::BeginTable("cf_depth", 2, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
				{
					ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, labelCol);
					ImGui::TableSetupColumn("field", ImGuiTableColumnFlags_WidthStretch);
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					Label("Maximum color depth:");
					ImGui::TableSetColumnIndex(1);
					if (ModelCombo("##colordepth", p.GetColorDepth(), [&](int i, char *t, int n) { return p.GetColorDepthText(i, t, n); }, &value, {}, -FLT_MIN))
						p.SetColorDepth(value);
					ImGui::EndTable();
				}
			}
			EndCard();
			ImGui::Spacing();
		}

		// Name
		if (BeginCard("name", "Name (13 characters max)"))
		{
			p.GetName(text, TEXTSIZE);
			if (TextField("##name", text, 13, {true, p.IsValidName(), true}, &str, -FLT_MIN))
				p.SetName(str.c_str());
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			if (Check("Include if slot available##name", p.GetIncludeName(), &checked))
				p.SetIncludeName(checked);
		}
		EndCard();
		ImGui::Spacing();

		// Serial number
		if (BeginCard("serialnumber", "Serial number"))
		{
			p.GetSerialNumber(text, TEXTSIZE);
			if (TextField("##serialnumber", text, 13, {true, p.IsValidSerialNumber(), true}, &str, -FLT_MIN))
				p.SetSerialNumber(str.c_str());
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			if (Check("Include if slot available##serialnumber", p.GetIncludeSerialNumber(), &checked))
				p.SetIncludeSerialNumber(checked);
		}
		EndCard();
		ImGui::Spacing();

		// Range limits
		if (BeginCard("rangelimits", "Range limits"))
		{
			if (ImGui::BeginTable("r", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, labelCol);
				ImGui::TableSetupColumn("min", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("dash", ImGuiTableColumnFlags_WidthFixed, S(14));
				ImGui::TableSetupColumn("max", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("unit", ImGuiTableColumnFlags_WidthFixed, S(42));

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("V rate:");
				ImGui::TableSetColumnIndex(1);
				if (IntField("##minv", p.GetMinVRate(), 3, {true, p.IsValidMinVRate(), true}, &value, -FLT_MIN))
					p.SetMinVRate(value);
				ImGui::TableSetColumnIndex(2);
				UnitLabel("-");
				ImGui::TableSetColumnIndex(3);
				if (IntField("##maxv", p.GetMaxVRate(), 3, {true, p.IsValidMaxVRate(), true}, &value, -FLT_MIN))
					p.SetMaxVRate(value);
				ImGui::TableSetColumnIndex(4);
				UnitLabel("Hz");

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("H rate:");
				ImGui::TableSetColumnIndex(1);
				if (IntField("##minh", p.GetMinHRate(), 3, {true, p.IsValidMinHRate(), true}, &value, -FLT_MIN))
					p.SetMinHRate(value);
				ImGui::TableSetColumnIndex(2);
				UnitLabel("-");
				ImGui::TableSetColumnIndex(3);
				if (IntField("##maxh", p.GetMaxHRate(), 3, {true, p.IsValidMaxHRate(), true}, &value, -FLT_MIN))
					p.SetMaxHRate(value);
				ImGui::TableSetColumnIndex(4);
				UnitLabel("kHz");

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("Max pixel clock:");
				ImGui::TableSetColumnIndex(3);
				if (IntField("##maxp", p.GetMaxPClock(), 4, {true, p.IsValidMaxPClock(), true}, &value, -FLT_MIN))
					p.SetMaxPClock(value);
				ImGui::TableSetColumnIndex(4);
				UnitLabel("MHz");
				ImGui::EndTable();
			}
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			if (Check("Include if slot available##rangelimits", p.GetIncludeRangeLimits(), &checked))
				p.SetIncludeRangeLimits(checked);
		}
		EndCard();
	}
};

} // namespace

void OpenPropertiesEditor(const PropertiesClass &item, OnOk<PropertiesClass> onOk)
{
	PushEditor(std::make_unique<PropertiesEditor>(item, std::move(onOk)));
}
