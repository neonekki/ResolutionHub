// Port of TDetailedResolutionForm. Same model calls, same enable/valid/gray rules;
// adds the timing diagram and link bandwidth check below.
#include "editors.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/timing_view.h"

using namespace ui;

namespace {

class DetailedResolutionEditor : public ItemEditor<DetailedResolutionClass>
{
public:
	using ItemEditor::ItemEditor;
	std::string Title() override { return "Detailed Resolution"; }
	float Width() override { return 720; }
	bool CanCommit() override { return item.IsValid(); }

	void Draw() override
	{
		DetailedResolutionClass &d = item;
		const int timing = d.GetTiming();
		const bool manual = timing == TIMING_MANUAL;
		const bool manualVTotal = timing == TIMING_MANUAL_VTOTAL;
		const bool editable = manual || manualVTotal;

		// Timing row
		Label("Timing");
		ImGui::SameLine(0, S(8));
		int value;
		if (ModelCombo("##timing", timing, [&](int i, char *t, int n) { return d.GetTimingText(i, t, n); }, &value, {}, S(280)))
			d.SetTiming(value);
		ImGui::SameLine();
		if (Button("Copy", d.CopyPossible(), ICON_COPY))
			d.Copy();
		ImGui::SameLine();
		if (Button("Paste", d.PastePossible(), ICON_PASTE))
			d.Paste();
		ImGui::SameLine();
		if (Button("Reset", d.ResetPossible(), ICON_UNDO))
			d.Reset();
		ImGui::Spacing();

		// Parameters
		if (BeginCard("params", "Parameters"))
		{
			char text[TEXTSIZE];
			if (ImGui::BeginTable("p", 5, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(136));
				ImGui::TableSetupColumn("h", ImGuiTableColumnFlags_WidthFixed, S(104));
				ImGui::TableSetupColumn("hu", ImGuiTableColumnFlags_WidthFixed, S(64));
				ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthFixed, S(104));
				ImGui::TableSetupColumn("vu", ImGuiTableColumnFlags_WidthStretch);

				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(1);
				ImGui::PushFont(FontStrong);
				ImGui::TextColored(Colors().textSecondary, "Horizontal");
				ImGui::PopFont();
				ImGui::TableSetColumnIndex(3);
				ImGui::PushFont(FontStrong);
				ImGui::TextColored(Colors().textSecondary, "Vertical");
				ImGui::PopFont();

				// One row per parameter. `last` >= 0 marks the radio-selectable rows (back/blank/total).
				auto row = [&](const char *name, int last, int hValue, int hMax, bool hValid, bool hSet, bool hEnabled,
				               int vValue, bool vValid, bool vSet, bool vEnabled, bool (DetailedResolutionClass::*vLines)(char *, int),
				               bool (DetailedResolutionClass::*setH)(int), bool (DetailedResolutionClass::*setV)(int), bool labelEnabled) {
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					ImGui::PushID(name);
					if (last >= 0 && editable)
					{
						if (FrameRadio(name, d.IsLast(last)))
							d.SetLast(last);
					}
					else
						Label(name, labelEnabled);
					int out;
					ImGui::TableSetColumnIndex(1);
					if (IntField("##h", hValue, hMax, {hEnabled, hValid, hSet}, &out, -FLT_MIN))
						(d.*setH)(out);
					ImGui::TableSetColumnIndex(2);
					UnitLabel("pixels", hEnabled);
					ImGui::TableSetColumnIndex(3);
					if (IntField("##v", vValue, hMax, {vEnabled, vValid, vSet}, &out, -FLT_MIN))
						(d.*setV)(out);
					ImGui::TableSetColumnIndex(4);
					(d.*vLines)(text, TEXTSIZE);
					UnitLabel(text, vEnabled || vSet);
					ImGui::PopID();
				};

				row("Active", -1, d.GetHActive(), 5, d.IsValidHActive(), true, true,
				    d.GetVActive(), d.IsValidVActive(), true, true, &DetailedResolutionClass::GetVActiveLinesText,
				    &DetailedResolutionClass::SetHActive, &DetailedResolutionClass::SetVActive, true);
				row("Front porch", -1, d.GetHFront(), 5, d.IsValidHFront(), editable, editable,
				    d.GetVFront(), d.IsValidVFront(), editable, editable, &DetailedResolutionClass::GetVFrontLinesText,
				    &DetailedResolutionClass::SetHFront, &DetailedResolutionClass::SetVFront, editable);
				row("Sync width", -1, d.GetHSync(), 5, d.IsValidHSync(), editable, editable,
				    d.GetVSync(), d.IsValidVSync(), editable, editable, &DetailedResolutionClass::GetVSyncLinesText,
				    &DetailedResolutionClass::SetHSync, &DetailedResolutionClass::SetVSync, editable);
				row("Back porch", 0, d.GetHBack(), 5, d.IsValidHBack(), editable && d.IsLast(0), editable,
				    d.GetVBack(), d.IsValidVBack(), manual && d.IsLast(0), manual, &DetailedResolutionClass::GetVBackLinesText,
				    &DetailedResolutionClass::SetHBack, &DetailedResolutionClass::SetVBack, editable);
				row("Blanking", 1, d.GetHBlank(), 5, d.IsValidHBlank(), editable && d.IsLast(1), editable,
				    d.GetVBlank(), d.IsValidVBlank(), manual && d.IsLast(1), manual, &DetailedResolutionClass::GetVBlankLinesText,
				    &DetailedResolutionClass::SetHBlank, &DetailedResolutionClass::SetVBlank, editable);
				row("Total", 2, d.GetHTotal(), 6, d.IsValidHTotal(), editable && d.IsLast(2), editable,
				    d.GetVTotal(), d.IsValidVTotal(), manual && d.IsLast(2), manual, &DetailedResolutionClass::GetVTotalLinesText,
				    &DetailedResolutionClass::SetHTotal, &DetailedResolutionClass::SetVTotal, editable);

				// Sync polarity
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				Label("Sync polarity", editable);
				ImGui::TableSetColumnIndex(1);
				if (Combo("##hpol", d.GetHPolarity(), {"-", "+"}, &value, {editable, true, editable}, -FLT_MIN))
					d.SetHPolarity(value != 0);
				ImGui::TableSetColumnIndex(3);
				if (Combo("##vpol", d.GetVPolarity(), {"-", "+"}, &value, {editable, true, editable}, -FLT_MIN))
					d.SetVPolarity(value != 0);
				ImGui::EndTable();
			}
		}
		EndCard();
		ImGui::Spacing();

		// Frequency
		if (BeginCard("freq", "Frequency"))
		{
			char text[TEXTSIZE];
			const int vDigits = d.GetVRateDigits(), hDigits = d.GetHRateDigits(), pDigits = d.GetPClockDigits();
			if (ImGui::BeginTable("f", 4, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(136));
				ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthFixed, S(128));
				ImGui::TableSetupColumn("unit", ImGuiTableColumnFlags_WidthFixed, S(48));
				ImGui::TableSetupColumn("actual", ImGuiTableColumnFlags_WidthStretch);

				auto rate = [&](const char *name, int index, bool radioVisible, bool labelVisible, bool enabled, bool set, bool valid,
				                long long v, int digits, int maxLength, bool (DetailedResolutionClass::*setter)(long long), const char *unit,
				                bool actualVisible, bool (DetailedResolutionClass::*actual)(char *, int, const char *)) {
					ImGui::TableNextRow();
					ImGui::TableSetColumnIndex(0);
					ImGui::PushID(name);
					if (radioVisible)
					{
						if (FrameRadio(name, d.IsLastRate(index)))
							d.SetLastRate(index);
					}
					else if (labelVisible)
						Label(name, enabled);
					ImGui::TableSetColumnIndex(1);
					long long out;
					if (DecimalField("##r", v, digits, maxLength, {enabled, valid, set}, &out, -FLT_MIN))
						(d.*setter)(out);
					ImGui::TableSetColumnIndex(2);
					UnitLabel(unit, enabled);
					ImGui::TableSetColumnIndex(3);
					if (actualVisible && (d.*actual)(text, TEXTSIZE, "-"))
						UnitLabel(text, true);
					ImGui::PopID();
				};

				rate("Refresh rate", 0, editable, !editable, true, (manual && d.IsLastRate(0)) || !manual, d.IsValidVRate(),
				     d.GetVRate(), vDigits, 15, &DetailedResolutionClass::SetVRate, "Hz", true, &DetailedResolutionClass::GetActualVRateText);
				rate("Horizontal", 1, manual, !manual, manual, manual && d.IsLastRate(1), d.IsValidHRate(),
				     d.GetHRate(), hDigits, 12, &DetailedResolutionClass::SetHRate, "kHz", !manualVTotal, &DetailedResolutionClass::GetActualHRateText);
				rate("Pixel clock", 2, editable, !editable, editable, (manual && d.IsLastRate(2)) || manualVTotal, d.IsValidPClock(),
				     d.GetPClock(), pDigits, 9, &DetailedResolutionClass::SetPClock, "MHz", manualVTotal, &DetailedResolutionClass::GetActualPClockText);
				ImGui::EndTable();
			}

			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			bool checked;
			if (Check("Interlaced", d.GetInterlaced(), &checked, d.InterlacedPossible()))
				d.SetInterlaced(checked);
			if (d.PreferredPossible())
			{
				ImGui::SameLine(0, S(24));
				if (Check("Preferred", d.GetPreferred(), &checked))
					d.SetPreferred(checked);
			}
		}
		EndCard();
		ImGui::Spacing();

		if (BeginCard("insights", nullptr))
		{
			ImGui::PushFont(FontStrong);
			ImGui::TextUnformatted("Timing preview");
			ImGui::PopFont();
			AdvancedBadge();
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
			TimingInsights(d);
		}
		EndCard();
	}
};

} // namespace

void OpenDetailedResolutionEditor(const DetailedResolutionClass &item, OnOk<DetailedResolutionClass> onOk)
{
	PushEditor(std::make_unique<DetailedResolutionEditor>(item, std::move(onOk)));
}
