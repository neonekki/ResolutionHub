// Port of TDetailedResolutionForm. Same model calls, same enable/valid/gray rules;
// adds the timing diagram and link bandwidth check below.
#include <cmath>
#include <cstdio>
#include "editors.h"
#include "ui/aspect.h"
#include "ui/editor.h"
#include "ui/fields.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/timing_view.h"

using namespace ui;

namespace {

double maxRateHint; // highest native refresh rate of the display being edited, in Hz
int nativeWHint, nativeHHint; // native active size of the display being edited

// CRU stores every timing as numbers, so an edited entry always opens as Manual.
// Returns the automatic or standard mode that produces exactly these numbers, or -1.
// The entry stays Manual so every field remains editable; the combo only names the match.
int MatchingTiming(const DetailedResolutionClass &src)
{
	DetailedResolutionClass d = src;
	if (d.GetTiming() != TIMING_MANUAL)
		return -1;
	for (int mode = TIMING_AUTOMATIC_PC; mode <= TIMING_GTF_STANDARD; mode++)
	{
		DetailedResolutionClass t = d;
		if (!t.SetTiming(mode) || !t.IsValid())
			continue;
		if (t.GetHActive() == d.GetHActive() && t.GetVActive() == d.GetVActive() &&
		    t.GetHFront() == d.GetHFront() && t.GetHSync() == d.GetHSync() && t.GetHBack() == d.GetHBack() &&
		    t.GetVFront() == d.GetVFront() && t.GetVSync() == d.GetVSync() && t.GetVBack() == d.GetVBack() &&
		    t.GetHPolarity() == d.GetHPolarity() && t.GetVPolarity() == d.GetVPolarity() &&
		    std::llabs(t.GetActualPClock() - d.GetActualPClock()) <= 1)
			return mode;
	}
	return -1;
}

void SetMaxRate(DetailedResolutionClass &d)
{
	if (maxRateHint <= 0)
		return;
	if (d.GetTiming() == TIMING_MANUAL || d.GetTiming() == TIMING_MANUAL_VTOTAL)
		d.SetLastRate(0);
	d.SetVRate(std::llround(maxRateHint) * (long long)std::pow(10.0, d.GetVRateDigits()));
}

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

		// Timing row: combo stretches so Copy / Paste / Reset sit flush right.
		const float sp = ImGui::GetStyle().ItemSpacing.x;
		const float copyW = ButtonWidth("Copy", ICON_COPY);
		const float pasteW = ButtonWidth("Paste", ICON_PASTE);
		const float resetW = ButtonWidth("Reset", ICON_UNDO);
		Label("Timing");
		ImGui::SameLine(0, S(8));
		float comboW = ImMax(S(160), ImGui::GetContentRegionAvail().x - (copyW + pasteW + resetW + sp * 3));
		int value;
		const int match = timing == TIMING_MANUAL ? MatchingTiming(d) : -1;
		auto timingText = [&](int i, char *t, int n) {
			if (!d.GetTimingText(i, t, n))
				return false;
			char preset[TEXTSIZE];
			if (i == TIMING_MANUAL && match >= 0 && d.GetTimingText(match, preset, TEXTSIZE))
				std::snprintf(t, n, "Manual (matches %s)", preset);
			return true;
		};
		if (ModelCombo("##timing", timing, timingText, &value, {}, comboW))
			d.SetTiming(value);
		ImGui::SameLine();
		if (Button("Copy", d.CopyPossible(), ICON_COPY, copyW))
			d.Copy();
		ImGui::SameLine();
		if (Button("Paste", d.PastePossible(), ICON_PASTE, pasteW))
			d.Paste();
		ImGui::SameLine();
		if (Button("Reset", d.ResetPossible(), ICON_UNDO, resetW))
			d.Reset();
		if (maxRateHint > 0)
		{
			std::string label = Format("Max refresh (%.0f Hz)", maxRateHint);
			if (Button(label.c_str(), true, ICON_FLASH))
				SetMaxRate(d);
			if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
				ImGui::SetTooltip("Sets the refresh rate to the highest one this monitor lists at its native resolution");
			ImGui::SameLine();
		}
		if (showAspect ? AccentButton("Aspect ratio", true, ICON_CALC) : Button("Aspect ratio", true, ICON_CALC))
			showAspect = !showAspect;
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayShort))
			ImGui::SetTooltip("Pick a resolution by aspect ratio and preview how it fits your screen");
		if (showAspect)
		{
			ImGui::Spacing();
			if (BeginCard("aspect", "Aspect ratio helper"))
			{
				int w = 0, h = 0;
				auto canUse = [](int width, int height) { return width >= 1 && height >= 1; };
				if (AspectHelper("detailed_aspect", nativeWHint, nativeHHint, "Use", canUse,
				                 "Choose display or GPU scaling in the AMD or NVIDIA control panel.", &w, &h))
				{
					d.SetHActive(w);
					d.SetVActive(h);
				}
			}
			EndCard();
		}
		ImGui::Spacing();

		// Parameters
		if (BeginCard("params", "Parameters"))
		{
			char text[TEXTSIZE];
			if (ImGui::BeginTable("p", 5, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(120));
				ImGui::TableSetupColumn("h", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("hu", ImGuiTableColumnFlags_WidthFixed, S(54));
				ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("vu", ImGuiTableColumnFlags_WidthFixed, S(54));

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
			if (ImGui::BeginTable("f", 4, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoPadOuterX))
			{
				ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed, S(120));
				ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 1.0f);
				ImGui::TableSetupColumn("unit", ImGuiTableColumnFlags_WidthFixed, S(54));
				ImGui::TableSetupColumn("actual", ImGuiTableColumnFlags_WidthStretch, 1.0f);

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

private:
	bool showAspect = false;
};

} // namespace

void SetDetailedRateHint(double hz) { maxRateHint = hz; }
void SetDetailedNativeHint(int w, int h) { nativeWHint = w; nativeHHint = h; }

void ApplyMaxRate(DetailedResolutionClass &item) { SetMaxRate(item); }

void OpenDetailedResolutionEditor(const DetailedResolutionClass &item, OnOk<DetailedResolutionClass> onOk)
{
	PushEditor(std::make_unique<DetailedResolutionEditor>(item, std::move(onOk)));
}
