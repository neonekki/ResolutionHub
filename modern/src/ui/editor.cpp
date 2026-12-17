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
	float width = S(top->Width());
	if (width > workSize.x - S(48))
		width = workSize.x - S(48);

	// Slide in from the right over 180 ms.
	float t = (float)((ImGui::GetTime() - openedAt) / 0.18);
	t = t > 1 ? 1 : t;
	float ease = 1 - (1 - t) * (1 - t) * (1 - t);
	float x = workPos.x + workSize.x - width * ease;

	// Dim everything below; clicks on the dimmed area do nothing (modal like the original).
	ImGui::SetNextWindowPos(workPos);
	ImGui::SetNextWindowSize(workSize);
	ImGui::PushStyleColor(ImGuiCol_WindowBg, c.overlay);
	ImGui::Begin("##editor_overlay", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus);
	// Child windows created later (new pages, cards) are appended above everything; keep the overlay over them so nothing behind it is hovered or clicked.
	ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
	{
		// Soft Fluent elevation shadow to the left of the drawer.
		float shadowW = S(20);
		ImU32 clearCol = IM_COL32(0, 0, 0, 0);
		ImU32 edgeCol = ImGui::GetColorU32(ImVec4(0, 0, 0, c.dark ? 0.30f : 0.14f));
		ImGui::GetWindowDrawList()->AddRectFilledMultiColor(ImVec2(x - shadowW, workPos.y), ImVec2(x, workPos.y + workSize.y), clearCol, edgeCol, edgeCol, clearCol);
	}
	ImGui::End();
	ImGui::PopStyleColor();

	ImGui::SetNextWindowPos(ImVec2(x, workPos.y));
	ImGui::SetNextWindowSize(ImVec2(width, workSize.y));
	ImGui::SetNextWindowFocus();
	ImGui::PushStyleColor(ImGuiCol_WindowBg, c.panel);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(24), S(20)));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
	ImGui::Begin("##editor_panel", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

	// Subtle 1px left and top hairlines separating the drawer from the backdrop and title bar.
	ImDrawList *dl = ImGui::GetWindowDrawList();
	dl->AddLine(ImVec2(x, workPos.y), ImVec2(x, workPos.y + workSize.y), ImGui::GetColorU32(c.controlBorder));
	dl->AddLine(ImVec2(x, workPos.y), ImVec2(x + width, workPos.y), ImGui::GetColorU32(c.layerBorder));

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
	ImGui::PushFont(FontTitle);
	ImGui::TextUnformatted(top->Title().c_str());
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));

	float footer = S(20) + ImGui::GetFrameHeight();
	ImGui::BeginChild("##editor_body", ImVec2(0, -footer), ImGuiChildFlags_None);
	ImGui::PushID(top);
	top->Draw();
	ImGui::PopID();
	ImGui::EndChild();

	ImVec2 sep = ImGui::GetCursorScreenPos();
	dl->AddLine(sep, ImVec2(x + width - S(24), sep.y), ImGui::GetColorU32(c.layerBorder));
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(12));
	bool canCommit = top->CanCommit();
	float buttonWidth = S(112);
	ImGui::SetCursorPosX(ImGui::GetWindowWidth() - S(24) - buttonWidth * 2 - ImGui::GetStyle().ItemSpacing.x);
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
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor();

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
