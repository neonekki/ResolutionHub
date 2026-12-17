#include "editor.h"
#include <algorithm>
#include <vector>
#include "app.h"
#include "fields.h"
#include "icons.h"
#include "theme.h"

namespace ui {

static std::vector<std::unique_ptr<Editor>> stack;
static double openedAt = 0;

void PushEditor(std::unique_ptr<Editor> editor)
{
	stack.push_back(std::move(editor));
	openedAt = ImGui::GetTime();
}

bool EditorOpen() { return !stack.empty(); }

void DrawEditors()
{
	if (stack.empty())
		return;

	const Palette &c = Colors();
	ImGuiViewport *vp = ImGui::GetMainViewport();
	// Keep the title bar (and its window buttons) clear.
	ImVec2 workPos(vp->WorkPos.x, vp->WorkPos.y + AppCaptionHeight()), workSize(vp->WorkSize.x, vp->WorkSize.y - AppCaptionHeight());

	Editor *top = stack.back().get();
	float pad = S(24);
	float width = S(top->Width());
	if (width > workSize.x - S(48))
		width = workSize.x - S(48);

	// Fade and grow in over 160 ms, like a dialog opening.
	float t = (float)((ImGui::GetTime() - openedAt) / 0.16);
	t = t > 1 ? 1 : t;
	float ease = 1 - (1 - t) * (1 - t) * (1 - t);

	// Dim everything below; clicks on the dimmed area do nothing (modal like the original).
	ImGui::SetNextWindowPos(workPos);
	ImGui::SetNextWindowSize(workSize);
	ImVec4 dim = c.overlay;
	dim.w *= ease;
	ImGui::PushStyleColor(ImGuiCol_WindowBg, dim);
	ImGui::Begin("##editor_overlay", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);
	// Child windows created later (new pages, cards) are appended above everything; keep the overlay over them so nothing behind it is hovered or clicked.
	// While the dialog's own combo or popup is open, leave the order alone so the popup stays on top.
	const bool popupOpen = ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
	if (!popupOpen)
		ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
	ImGui::End();
	ImGui::PopStyleColor();

	// Centered dialog sized to its content: the body scrolls only past the window height.
	ImVec2 center(workPos.x + workSize.x * 0.5f, workPos.y + workSize.y * 0.5f + (1 - ease) * S(16));
	ImGui::SetNextWindowPos(center, ImGuiCond_Always, ImVec2(0.5f, 0.5f));
	// Keep the dialog above the overlay, but never take focus from its own open combo or popup.
	if (!popupOpen)
		ImGui::SetNextWindowFocus();
	ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.2f + 0.8f * ease);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, c.panel);
	ImGui::PushStyleColor(ImGuiCol_Border, c.controlBorder);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(pad, S(20)));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(16));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1);
	ImGui::Begin("##editor_panel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 winPos = ImGui::GetWindowPos();

	// Breadcrumb: parent editors in secondary text, current one as the title.
	if (stack.size() > 1)
	{
		for (size_t i = 0; i + 1 < stack.size(); i++)
		{
			ImGui::TextColored(c.textSecondary, "%s", stack[i]->Title().c_str());
			ImGui::SameLine(0, S(6));
			ImGui::TextColored(c.textSecondary, ICON_CHEVRON_R);
			ImGui::SameLine(0, S(6));
		}
		ImGui::NewLine();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() - S(4));
	}
	ImGui::PushFont(FontSubtitle);
	ImGui::TextUnformatted(top->Title().c_str());
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

	float bodyW = width - pad * 2;
	float chrome = S(112) + (stack.size() > 1 ? ImGui::GetTextLineHeightWithSpacing() : 0);
	ImGui::SetNextWindowSizeConstraints(ImVec2(bodyW, 0), ImVec2(bodyW, ImMax(S(120), workSize.y - S(32) - chrome)));
	ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, S(6));
	ImGui::BeginChild("##editor_body", ImVec2(bodyW, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoBackground);
	ImGui::PopStyleVar();
	ImGui::PushID(top);
	top->Draw();
	ImGui::PopID();
	ImGui::EndChild();

	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(8));
	ImVec2 sep = ImGui::GetCursorScreenPos();
	dl->AddLine(ImVec2(winPos.x, sep.y), ImVec2(winPos.x + width, sep.y), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(12));
	bool canCommit = top->CanCommit();
	float buttonWidth = S(112);
	ImGui::SetCursorPosX(pad + bodyW - buttonWidth * 2 - ImGui::GetStyle().ItemSpacing.x);
	bool ok = AccentButton("OK", canCommit, nullptr, buttonWidth);
	ImGui::SameLine();
	bool cancel = Button("Cancel", true, nullptr, buttonWidth);

	bool typing = ImGui::GetIO().WantTextInput;
	if (ImGui::IsKeyPressed(ImGuiKey_Escape, false))
		cancel = true;
	if (canCommit && !typing && (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false)))
		ok = true;
	if (canCommit && typing && ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Enter, false))
		ok = true;

	ImGui::End();
	ImGui::PopStyleVar(4);
	ImGui::PopStyleColor(2);

	if (ok || cancel)
	{
		// Remove the editor that drew these buttons (Draw may have pushed a child above it),
		// before Commit, so a commit callback that pushes a new editor is kept.
		auto at = std::find_if(stack.begin(), stack.end(), [top](const std::unique_ptr<Editor> &e) { return e.get() == top; });
		std::unique_ptr<Editor> done = std::move(*at);
		stack.erase(at);
		if (ok)
			done->Commit();
	}
}

} // namespace ui
