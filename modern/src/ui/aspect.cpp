// Aspect ratio helper shared by Scaled resolutions and the Detailed Resolution editor:
// pick a ratio, edit width or height, see how it fits the native screen, then apply it.
#include <cmath>
#include <cstring>
#include <unordered_map>
#include "aspect.h"
#include "fields.h"
#include "icons.h"
#include "theme.h"

using namespace ui;

bool AspectHelper(const char *id, int nativeW, int nativeH, const char *action,
                  const std::function<bool(int, int)> &canAct, const char *note,
                  int *outW, int *outH)
{
	const Palette &c = Colors();
	struct Preset
	{
		const char *label;
		int w, h; // 0, 0 for Custom
	};
	static const Preset presets[] = {
		{"1:1", 1, 1},
		{"5:4", 5, 4},
		{"4:3", 4, 3},
		{"3:2", 3, 2},
		{"16:10", 16, 10},
		{"16:9", 16, 9},
		{"21:9 (64:27)", 64, 27},
		{"21:9 (43:18)", 43, 18},
		{"32:9", 32, 9},
		{"Custom", 0, 0},
	};
	constexpr int presetCount = (int)(sizeof presets / sizeof presets[0]);

	struct State
	{
		int preset = 2; // 4:3
		int customW = 4, customH = 3;
		int width = 0, height = 0;
		int nativeW = 0, nativeH = 0;
	};
	static std::unordered_map<ImGuiID, State> states;

	if (nativeW <= 0 || nativeH <= 0)
		nativeW = 1920, nativeH = 1080;

	auto clampDim = [](int v) { return v < 1 ? 1 : v > 8192 ? 8192 : v; };
	auto evenDim = [](float v) {
		int e = (int)lroundf(v / 2.0f) * 2;
		return e < 2 ? 2 : e > 8192 ? 8192 : e;
	};

	ImGui::PushID(id);
	State &st = states[ImGui::GetID("##aspect")];
	auto currentRatio = [&]() {
		int rw = presets[st.preset].w ? presets[st.preset].w : st.customW;
		int rh = presets[st.preset].h ? presets[st.preset].h : st.customH;
		return (float)rw / (float)rh;
	};

	if (st.nativeW != nativeW || st.nativeH != nativeH)
	{
		st.nativeW = nativeW;
		st.nativeH = nativeH;
		st.height = nativeH;
		st.width = evenDim(st.height * currentRatio());
	}

	// Ratio chips, wrapped to available width.
	float right = ImGui::GetContentRegionMax().x;
	for (int i = 0; i < presetCount; i++)
	{
		float bw = ButtonWidth(presets[i].label);
		if (i > 0)
		{
			ImGui::SameLine();
			if (ImGui::GetCursorPosX() + bw > right)
				ImGui::NewLine();
		}
		ImGui::PushID(i);
		bool clicked = ChoiceButton(presets[i].label, st.preset == i);
		if (clicked)
		{
			st.preset = i;
			st.width = evenDim(st.height * currentRatio());
		}
		ImGui::PopID();
	}

	if (presets[st.preset].w == 0)
	{
		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(c.textSecondary, "Custom ratio");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(S(64));
		bool cwChanged = ImGui::InputInt("##cw", &st.customW, 0, 0);
		FocusLine();
		ImGui::SameLine();
		ImGui::TextUnformatted(":");
		ImGui::SameLine();
		ImGui::SetNextItemWidth(S(64));
		bool chChanged = ImGui::InputInt("##ch", &st.customH, 0, 0);
		FocusLine();
		st.customW = ImClamp(st.customW, 1, 999);
		st.customH = ImClamp(st.customH, 1, 999);
		if (cwChanged || chChanged)
			st.width = evenDim(st.height * currentRatio());
	}

	float ratio = currentRatio();
	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(c.textSecondary, "Width");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(S(84));
	bool wChanged = ImGui::InputInt("##aspect_w", &st.width, 0, 0);
	FocusLine();
	if (wChanged)
	{
		st.width = clampDim(st.width);
		st.height = evenDim(st.width / ratio);
	}
	ImGui::SameLine();
	ImGui::TextUnformatted("x");
	ImGui::SameLine();
	ImGui::TextColored(c.textSecondary, "Height");
	ImGui::SameLine();
	ImGui::SetNextItemWidth(S(84));
	bool hChanged = ImGui::InputInt("##aspect_h", &st.height, 0, 0);
	FocusLine();
	if (hChanged)
	{
		st.height = clampDim(st.height);
		st.width = evenDim(st.height * ratio);
	}
	st.width = clampDim(st.width);
	st.height = clampDim(st.height);

	const char *actLabel = (action && *action) ? action : "Add";
	const char *actIcon = std::strcmp(actLabel, "Add") == 0 ? ICON_ADD : ICON_CHECK;
	std::string actText = Format("%s %d x %d", actLabel, st.width, st.height);
	ImGui::SameLine();
	if (ImGui::GetCursorPosX() + ButtonWidth(actText.c_str(), actIcon) > right)
		ImGui::NewLine();
	bool acted = Button(actText.c_str(), canAct(st.width, st.height), actIcon);
	if (acted)
		*outW = st.width, *outH = st.height;

	// Letterbox picture: the native panel with the chosen aspect outlined inside it.
	float panelAspect = (float)nativeW / (float)nativeH;
	float imageAspect = (float)st.width / (float)st.height;
	float boxW = S(150), boxH = boxW / panelAspect;
	ImVec2 p = ImGui::GetCursorScreenPos();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 a(p.x, p.y + S(4)), b(a.x + boxW, a.y + boxH);
	dl->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, 0.10f)), S(3));
	ImVec2 ia = a, ib = b;
	if (imageAspect < panelAspect)
	{
		float iw = boxH * imageAspect;
		ia.x += (boxW - iw) * 0.5f, ib.x = ia.x + iw;
	}
	else
	{
		float ih = boxW / imageAspect;
		ia.y += (boxH - ih) * 0.5f, ib.y = ia.y + ih;
	}
	dl->AddRect(ia, ib, ImGui::GetColorU32(c.accent), S(2), 0, S(1.5f));
	dl->AddRect(a, b, ImGui::GetColorU32(c.controlBorderStrong), S(3));
	ImGui::Dummy(ImVec2(boxW, boxH + S(8)));

	ImGui::SameLine(0, S(16));
	ImGui::BeginGroup();
	ImGui::PushTextWrapPos(0);
	float stretch = panelAspect / imageAspect;
	if (fabsf(stretch - 1.0f) < 0.01f)
	{
		ImGui::TextColored(c.textSecondary, "On your %d x %d screen: Same shape as your screen, fills it with no stretching or black bars.", nativeW, nativeH);
	}
	else if (imageAspect < panelAspect)
	{
		int pct = (int)lroundf((stretch - 1.0f) * 100.0f);
		int bars = (int)lroundf((nativeW - nativeH * imageAspect) * 0.5f);
		ImGui::TextColored(c.textSecondary, "On your %d x %d screen: Stretched fills the screen, picture %d%% wider.", nativeW, nativeH, pct);
		ImGui::TextColored(c.textSecondary, "Keep aspect ratio shows %d px black bars left and right.", bars);
	}
	else
	{
		int pct = (int)lroundf((1.0f / stretch - 1.0f) * 100.0f);
		int bars = (int)lroundf((nativeH - nativeW / imageAspect) * 0.5f);
		ImGui::TextColored(c.textSecondary, "On your %d x %d screen: Stretched fills the screen, picture %d%% taller.", nativeW, nativeH, pct);
		ImGui::TextColored(c.textSecondary, "Keep aspect ratio shows %d px black bars top and bottom.", bars);
	}
	if (note && *note)
		ImGui::TextColored(c.textDisabled, "%s", note);
	ImGui::PopTextWrapPos();
	ImGui::EndGroup();

	ImGui::PopID();
	return acted;
}
