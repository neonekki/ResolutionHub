#include "fields.h"
#include <cstdarg>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include "icons.h"
#include "theme.h"

namespace ui {

//---------------------------------------------------------------------------
// Conversions, ported from TCommonForm
//---------------------------------------------------------------------------
int TextToInteger(const char *text)
{
	long long result = TextToDecimal(text, 0);
	if (result == DECIMAL_BLANK)
		return BLANK;
	if (result == DECIMAL_INVALID || result > INT_MAX || result < -INT_MAX)
		return INVALID;
	return (int)result;
}

bool IntegerToText(int value, char *text, int size)
{
	if (value == BLANK)
	{
		text[0] = 0;
		return true;
	}
	if (value == INVALID)
		return false;
	return DecimalToText(value, size, 0, text, size);
}

long long TextToDecimal(const char *text, int digits)
{
	const char *p = text;
	while (IsSpace(*p))
		p++;
	if (*p == 0)
		return DECIMAL_BLANK;

	int sign = 1;
	if (*p == '-')
	{
		sign = -1;
		p++;
	}
	else if (*p == '+')
		p++;

	bool invalid = true;
	long long value = 0;
	// Cap at 18 digits so the original long long arithmetic cannot overflow.
	int total = 0;
	while (IsDigit(*p))
	{
		invalid = false;
		if (++total > 18)
			return DECIMAL_INVALID;
		value = value * 10 + (*p - '0');
		p++;
	}

	int count = 0;
	if (*p == '.')
	{
		p++;
		while (count < digits && IsDigit(*p))
		{
			invalid = false;
			if (++total > 18)
				return DECIMAL_INVALID;
			value = value * 10 + (*p - '0');
			p++;
			count++;
		}
	}
	if (invalid)
		return DECIMAL_INVALID;
	while (IsDigit(*p))
		p++;
	while (IsSpace(*p))
		p++;
	if (*p != 0)
		return DECIMAL_INVALID;
	while (count < digits)
	{
		value *= 10;
		count++;
	}
	return sign * value;
}

bool DecimalToText(long long value, int maxLength, int digits, char *text, int size)
{
	if (value == DECIMAL_BLANK)
	{
		text[0] = 0;
		return true;
	}
	if (value == DECIMAL_INVALID)
		return false;

	int sign = value < 0 ? -1 : 1;
	int count = 1;
	char *p = text;
	while (count <= digits && count < size)
	{
		*p++ = (char)(sign * (value % 10) + '0');
		value /= 10;
		count++;
	}
	if (count < size)
	{
		if (digits > 0)
		{
			*p++ = '.';
			count++;
		}
		if (count < size)
		{
			do
			{
				*p++ = (char)(sign * (value % 10) + '0');
				value /= 10;
				count++;
			} while (value != 0 && count < size);
			if (sign < 0 && count < size)
				*p++ = '-';
		}
	}
	*p = 0;
	_strrev(text);
	if (maxLength < size && (int)std::strlen(text) > maxLength)
	{
		if (text[maxLength - 1] == '.')
			text[maxLength - 1] = 0;
		else
			text[maxLength] = 0;
	}
	return true;
}

std::string Format(const char *fmt, ...)
{
	char buffer[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf(buffer, sizeof buffer, fmt, args);
	va_end(args);
	return buffer;
}

//---------------------------------------------------------------------------
// Fields
//---------------------------------------------------------------------------
static ImVec4 TextColor(const FieldState &state)
{
	const Palette &c = Colors();
	if (!state.set)
		return state.valid ? c.textSecondary : c.textInvalidComputed;
	return state.valid ? c.text : c.textInvalid;
}

void Label(const char *text, bool enabled)
{
	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(enabled ? Colors().text : Colors().textDisabled, "%s", text);
}

void UnitLabel(const char *text, bool enabled)
{
	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(enabled ? Colors().textSecondary : Colors().textDisabled, "%s", text);
}

void CheckLabel(const char *text, bool enabled)
{
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(2), S(2)));
	ImGui::AlignTextToFramePadding();
	ImGui::TextColored(enabled ? Colors().text : Colors().textDisabled, "%s", text);
	ImGui::PopStyleVar();
}

void FocusLine(bool valid)
{
	if (!ImGui::IsItemActive())
		return;
	const Palette &c = Colors();
	ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
	ImDrawList *dl = ImGui::GetWindowDrawList();
	// The bottom slice of a full rounded box, so the line follows the corners.
	dl->PushClipRect(ImVec2(mn.x, mx.y - S(2)), mx, true);
	dl->AddRectFilled(mn, mx, ImGui::GetColorU32(valid ? c.accent : c.danger), ImGui::GetStyle().FrameRounding);
	dl->PopClipRect();
}

void Tooltip(const char *fmt, ...)
{
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(10), S(7)));
	if (ImGui::BeginTooltip())
	{
		ImGui::PushTextWrapPos(S(380));
		va_list args;
		va_start(args, fmt);
		ImGui::TextV(fmt, args);
		va_end(args);
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
	ImGui::PopStyleVar();
}

std::string Ellipsize(ImFont *font, const char *text, float maxW, bool *truncated)
{
	if (truncated)
		*truncated = false;
	if (!text || !*text)
		return {};
	if (font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, text).x <= maxW)
		return text;
	if (truncated)
		*truncated = true;
	const char *dots = "...";
	float dotsW = font->CalcTextSizeA(font->FontSize, FLT_MAX, 0.0f, dots).x;
	float keepW = ImMax(0.0f, maxW - dotsW);
	const char *end = text;
	font->CalcTextSizeA(font->FontSize, keepW, 0.0f, text, nullptr, &end);
	while (end > text && end[-1] == ' ')
		end--;
	return std::string(text, end) + dots;
}

// Buffers live per widget ID so the user's partial text survives while they type.
static std::unordered_map<ImGuiID, std::string> buffers;

static bool BoundText(const char *id, const char *shown, int maxLength, const FieldState &state, float width, ImGuiInputTextFlags flags, std::string *edited)
{
	const Palette &c = Colors();
	ImGuiID gid = ImGui::GetID(id);
	std::string &buffer = buffers[gid];
	bool active = ImGui::GetActiveID() == gid;
	if (!active)
		buffer = shown;

	char text[TEXTSIZE];
	strncpy_s(text, buffer.c_str(), _TRUNCATE);

	ImGui::SetNextItemWidth(width != 0 ? width : S(96));
	ImGui::PushStyleColor(ImGuiCol_Text, TextColor(state));
	if (!state.valid && state.enabled)
		ImGui::PushStyleColor(ImGuiCol_Border, c.danger);
	ImGui::BeginDisabled(!state.enabled);
	bool changed = ImGui::InputText(id, text, (size_t)(maxLength + 1 < TEXTSIZE ? maxLength + 1 : TEXTSIZE), flags);
	FocusLine(state.valid);
	ImGui::EndDisabled();
	if (!state.valid && state.enabled)
		ImGui::PopStyleColor();
	ImGui::PopStyleColor();
	if (changed)
	{
		buffer = text;
		*edited = text;
	}
	return changed;
}

bool IntField(const char *id, int value, int maxLength, const FieldState &state, int *out, float width)
{
	char shown[TEXTSIZE] = "";
	IntegerToText(value, shown, TEXTSIZE);
	std::string edited;
	if (!BoundText(id, shown, maxLength, state, width, ImGuiInputTextFlags_CharsDecimal, &edited))
		return false;
	*out = TextToInteger(edited.c_str());
	return true;
}

bool DecimalField(const char *id, long long value, int digits, int maxLength, const FieldState &state, long long *out, float width)
{
	char shown[TEXTSIZE] = "";
	DecimalToText(value, maxLength, digits, shown, TEXTSIZE);
	std::string edited;
	if (!BoundText(id, shown, maxLength, state, width, ImGuiInputTextFlags_CharsDecimal, &edited))
		return false;
	*out = TextToDecimal(edited.c_str(), digits);
	return true;
}

bool TextField(const char *id, const char *value, int maxLength, const FieldState &state, std::string *out, float width)
{
	return BoundText(id, value, maxLength, state, width, 0, out);
}

bool HexField(const char *id, const char *value, int maxLength, const FieldState &state, std::string *out, float width)
{
	return BoundText(id, value, maxLength, state, width, ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase, out);
}

bool ModelCombo(const char *id, int current, const TextGetter &getText, int *out, const FieldState &state, float width)
{
	const Palette &c = Colors();
	char preview[TEXTSIZE] = "";
	if (current >= 0)
		getText(current, preview, TEXTSIZE);
	ImGui::SetNextItemWidth(width != 0 ? width : S(224));
	const float boxW = ImGui::CalcItemWidth();
	const ImVec2 boxMin = ImGui::GetCursorScreenPos();
	// Text stops short of the chevron, which replaces ImGui's arrow button.
	const float chevronW = ImGui::CalcTextSize(ICON_DOWN).x;
	std::string shown = Ellipsize(ImGui::GetFont(), preview, boxW - chevronW - ImGui::GetStyle().FramePadding.x * 2.5f);
	ImGui::PushStyleColor(ImGuiCol_Text, TextColor(state));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(4), S(4)));
	ImGui::BeginDisabled(!state.enabled);
	bool changed = false;
	bool open = ImGui::BeginCombo(id, shown.c_str(), ImGuiComboFlags_HeightLarge | ImGuiComboFlags_NoArrowButton);
	{
		// While open, the popup is the current window.
		ImDrawList *dl = open ? ImGui::GetCurrentWindow()->ParentWindow->DrawList : ImGui::GetWindowDrawList();
		dl->AddText(ImVec2(IM_ROUND(boxMin.x + boxW - chevronW - S(10)), IM_ROUND(boxMin.y + (ImGui::GetFrameHeight() - ImGui::GetTextLineHeight()) * 0.5f)), ImGui::GetColorU32(c.textSecondary), ICON_DOWN);
	}
	if (open)
	{
		float rowH = ImGui::GetTextLineHeight() + S(12);
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, S(2)));
		ImGui::PushStyleColor(ImGuiCol_Text, c.text);
		ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
		char text[TEXTSIZE];
		for (int i = 0; getText(i, text, TEXTSIZE); i++)
		{
			ImGui::PushID(i);
			bool isSelected = i == current;
			ImVec2 textSize = ImGui::CalcTextSize(text);
			float itemW = ImMax(ImGui::GetContentRegionAvail().x, textSize.x + S(24));
			if (ImGui::Selectable("##opt", isSelected, ImGuiSelectableFlags_NoPadWithHalfSpacing, ImVec2(itemW, rowH)))
			{
				*out = i;
				changed = true;
			}
			bool hovered = ImGui::IsItemHovered();
			bool held = ImGui::IsItemActive();
			ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
			ImDrawList *dl = ImGui::GetWindowDrawList();
			if (isSelected || hovered)
			{
				ImVec4 bg = isSelected ? (held ? c.activeFill : hovered ? c.listSelectedHover : c.listSelected) : (held ? c.activeFill : c.hoverFill);
				dl->AddRectFilled(mn, mx, ImGui::GetColorU32(bg), S(6));
			}
			if (isSelected)
				dl->AddRectFilled(ImVec2(mn.x + S(1), mn.y + (rowH - S(16)) * 0.5f), ImVec2(mn.x + S(4), mn.y + (rowH + S(16)) * 0.5f), ImGui::GetColorU32(c.accent), S(2));
			dl->PushClipRect(ImVec2(mn.x + S(10), mn.y), ImVec2(mx.x - S(8), mx.y), true);
			dl->AddText(ImVec2(mn.x + S(10), IM_ROUND(mn.y + (rowH - textSize.y) * 0.5f)), ImGui::GetColorU32(c.text), text);
			dl->PopClipRect();
			if (isSelected)
				ImGui::SetItemDefaultFocus();
			ImGui::PopID();
		}
		ImGui::PopStyleColor(4);
		ImGui::PopStyleVar();
		ImGui::EndCombo();
	}
	ImGui::EndDisabled();
	ImGui::PopStyleVar();
	ImGui::PopStyleColor();
	return changed;
}

bool Combo(const char *id, int current, const std::vector<const char *> &items, int *out, const FieldState &state, float width)
{
	return ModelCombo(
		id, current,
		[&](int i, char *text, int size) {
			if (i < 0 || i >= (int)items.size())
				return false;
			strncpy_s(text, size, items[i], _TRUNCATE);
			return true;
		},
		out, state, width);
}

// Vertically centers a compact FramePadding(2) toggle inside a full FrameHeight row.
template <class Fn>
static bool WithFrameAlign(Fn &&draw)
{
	ImGuiWindow *w = ImGui::GetCurrentWindow();
	if (w->SkipItems)
		return false;
	const ImGuiStyle &style = ImGui::GetStyle();
	float fullH = ImGui::GetFrameHeight();
	float dy = ImMax(0.0f, style.FramePadding.y - S(2));
	float lineY = w->DC.IsSameLine ? w->DC.CursorPosPrevLine.y : w->DC.CursorPos.y;
	w->DC.CursorPos.y = lineY + dy;
	bool result = draw();
	w->DC.CursorPosPrevLine.y = lineY;
	float finalH = ImMax(w->DC.PrevLineSize.y, fullH);
	w->DC.PrevLineSize.y = finalH;
	w->DC.PrevLineTextBaseOffset = ImMax(w->DC.PrevLineTextBaseOffset, style.FramePadding.y);
	w->DC.CursorPos.y = IM_TRUNC(lineY + finalH + style.ItemSpacing.y);
	w->DC.CursorMaxPos.y = ImMax(w->DC.CursorMaxPos.y, w->DC.CursorPos.y - style.ItemSpacing.y);
	return result;
}

bool Check(const char *label, bool value, bool *out, bool enabled)
{
	const Palette &c = Colors();
	ImGui::BeginDisabled(!enabled);
	bool v = value;
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(2), S(2)));
	ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, S(4));
	ImGui::PushStyleColor(ImGuiCol_FrameBg, v ? c.accent : c.control);
	ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, v ? c.accentHover : c.controlHover);
	ImGui::PushStyleColor(ImGuiCol_FrameBgActive, v ? c.accentActive : c.controlActive);
	ImGui::PushStyleColor(ImGuiCol_Border, v ? ImVec4(0, 0, 0, 0) : c.controlBorderStrong);
	ImGui::PushStyleColor(ImGuiCol_CheckMark, c.onAccent);
	bool changed = ImGui::Checkbox(label, &v);
	ImGui::PopStyleColor(5);
	ImGui::PopStyleVar(2);
	ImGui::EndDisabled();
	if (changed)
		*out = v;
	return changed;
}

bool Radio(const char *label, bool active, bool enabled)
{
	ImGuiWindow *window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return false;

	const Palette &c = Colors();
	ImGui::BeginDisabled(!enabled);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(2), S(2)));
	const ImGuiStyle &style = ImGui::GetStyle();
	const ImGuiID id = window->GetID(label);
	const ImVec2 labelSize = ImGui::CalcTextSize(label, nullptr, true);

	const float squareSz = ImGui::GetFrameHeight();
	const ImVec2 pos = window->DC.CursorPos;
	const ImRect checkBb(pos, ImVec2(pos.x + squareSz, pos.y + squareSz));
	const ImRect totalBb(pos, ImVec2(pos.x + squareSz + (labelSize.x > 0 ? style.ItemInnerSpacing.x + labelSize.x : 0), pos.y + ImMax(squareSz, labelSize.y + style.FramePadding.y * 2)));
	ImGui::ItemSize(totalBb, style.FramePadding.y);
	bool pressed = false;
	if (ImGui::ItemAdd(totalBb, id))
	{
		bool hovered = false, held = false;
		pressed = ImGui::ButtonBehavior(totalBb, id, &hovered, &held);
		if (pressed)
			ImGui::MarkItemEdited(id);

		ImVec2 center(IM_ROUND((checkBb.Min.x + checkBb.Max.x) * 0.5f), IM_ROUND((checkBb.Min.y + checkBb.Max.y) * 0.5f));
		float radius = (squareSz - 1.0f) * 0.5f;
		ImDrawList *dl = window->DrawList;
		ImGui::RenderNavCursor(totalBb, id);
		if (active)
		{
			ImVec4 bg = (held && hovered) ? c.accentActive : hovered ? c.accentHover : c.accent;
			dl->AddCircleFilled(center, radius, ImGui::GetColorU32(bg), 24);
			float dotRatio = (held && hovered) ? 0.38f : hovered ? 0.50f : 0.44f;
			dl->AddCircleFilled(center, radius * dotRatio, ImGui::GetColorU32(c.onAccent), 16);
		}
		else
		{
			ImVec4 bg = (held && hovered) ? c.controlActive : hovered ? c.controlHover : c.control;
			dl->AddCircleFilled(center, radius, ImGui::GetColorU32(bg), 24);
			dl->AddCircle(center, radius - 0.5f, ImGui::GetColorU32(c.controlBorderStrong), 24, 1.0f);
		}
		if (labelSize.x > 0)
			ImGui::RenderText(ImVec2(checkBb.Max.x + style.ItemInnerSpacing.x, checkBb.Min.y + style.FramePadding.y), label);
	}
	ImGui::PopStyleVar();
	ImGui::EndDisabled();
	return pressed && !active;
}

bool FrameCheck(const char *label, bool value, bool *out, bool enabled)
{
	return WithFrameAlign([&] { return Check(label, value, out, enabled); });
}

bool FrameRadio(const char *label, bool active, bool enabled)
{
	return WithFrameAlign([&] { return Radio(label, active, enabled); });
}

bool Toggle(const char *id, bool value, bool *out, bool enabled)
{
	const Palette &c = Colors();
	ImGui::BeginDisabled(!enabled);
	const float w = S(40), h = S(20);
	ImVec2 p = ImGui::GetCursorScreenPos();
	p.y = IM_ROUND(p.y + (ImGui::GetFrameHeight() - h) * 0.5f);
	bool pressed = ImGui::InvisibleButton(id, ImVec2(w, ImGui::GetFrameHeight()), ImGuiButtonFlags_EnableNav);
	bool hovered = ImGui::IsItemHovered();
	float on = Smooth(ImGui::GetItemID(), value ? 1.0f : 0.0f), hot = Smooth(ImGui::GetItemID() + 1, hovered ? 1.0f : 0.0f);
	ImVec2 b(p.x + w, p.y + h);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	dl->AddRectFilled(p, b, ImGui::GetColorU32(Lerp(Lerp(c.control, c.controlHover, hot), Lerp(c.accent, c.accentHover, hot), on)), h * 0.5f);
	if (!value)
		dl->AddRect(p, b, ImGui::GetColorU32(c.controlBorderStrong), h * 0.5f);
	dl->AddCircleFilled(ImVec2(p.x + S(10) + S(20) * on, p.y + h * 0.5f), S(6 + hot), ImGui::GetColorU32(Lerp(c.textSecondary, c.onAccent, on)), 24);
	ImGui::EndDisabled();
	if (pressed)
		*out = !value;
	return pressed;
}

void Badge(const char *text)
{
	const Palette &c = Colors();
	ImGui::SameLine(0, S(8));
	ImGuiWindow *win = ImGui::GetCurrentWindow();
	float baseOffset = win->DC.CurrLineTextBaseOffset;
	float refH = ImGui::GetTextLineHeight();
	ImVec2 p = ImGui::GetCursorScreenPos();

	ImGui::PushFont(FontSmall);
	ImVec2 size = ImGui::CalcTextSize(text);
	ImVec2 pad(S(8), S(2));
	float pillW = size.x + pad.x * 2;
	float pillH = size.y + pad.y * 2;
	float y = IM_ROUND(p.y + baseOffset + (refH - pillH) * 0.5f);
	ImDrawList *dl = ImGui::GetWindowDrawList();
	ImVec2 a(p.x, y), b(p.x + pillW, y + pillH);
	float r = S(6);
	dl->AddRectFilled(a, b, ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.16f : 0.12f)), r);
	dl->AddRect(a, b, ImGui::GetColorU32(ImVec4(c.accent.x, c.accent.y, c.accent.z, c.dark ? 0.36f : 0.28f)), r);
	dl->AddText(ImVec2(IM_ROUND(a.x + pad.x), IM_ROUND(a.y + pad.y)), ImGui::GetColorU32(c.accent), text);
	ImGui::PopFont();
	ImGui::Dummy(ImVec2(pillW, ImMax(pillH, refH)));
}

ListResult ListBox(const char *id, const std::vector<ListItem> &items, int *selected, int rows, bool enabled, float width)
{
	ListResult result;
	const Palette &c = Colors();
	float rowHeight = ImGui::GetTextLineHeight() + S(12);
	float rowGap = S(2);
	// rows <= 0: fill the remaining height, leaving room for a toolbar row below.
	// rows > 0: size dynamically to the item count (min 3, capped at min(rows, 10) so dialogs stay compact).
	int visibleRows = rows > 0 ? ImClamp((int)items.size(), 3, ImMin(rows, 10)) : 0;
	float listH = visibleRows > 0 ? rowHeight * visibleRows + rowGap * (visibleRows - 1) + S(8) + 2.0f : -(ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y);
	ImVec2 size(width < 0 ? 0.0f : width, listH);

	ImGui::PushStyleColor(ImGuiCol_ChildBg, c.inputBg);
	ImGui::PushStyleColor(ImGuiCol_Border, c.controlBorder);
	ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, S(6));
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(4), S(4)));
	ImGui::BeginDisabled(!enabled);
	if (ImGui::BeginChild(id, size, ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding))
	{
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, rowGap));
		ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0, 0, 0, 0));
		ImDrawList *dl = ImGui::GetWindowDrawList();
		for (int i = 0; i < (int)items.size(); i++)
		{
			const ListItem &item = items[i];
			ImGui::PushID(i);
			bool isSelected = *selected == i;
			if (ImGui::Selectable("##row", isSelected, ImGuiSelectableFlags_AllowDoubleClick | ImGuiSelectableFlags_NoPadWithHalfSpacing, ImVec2(0, rowHeight)))
			{
				if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
				{
					*selected = i;
					result.activated = true;
				}
				else
					*selected = isSelected ? -1 : i;
				result.selectionChanged = true;
			}
			bool hovered = ImGui::IsItemHovered();
			bool held = ImGui::IsItemActive();
			if (isSelected && ImGui::IsItemFocused() && ImGui::IsKeyPressed(ImGuiKey_Enter))
				result.activated = true;

			ImVec2 mn = ImGui::GetItemRectMin(), mx = ImGui::GetItemRectMax();
			if (isSelected || hovered)
			{
				ImVec4 bg = isSelected ? (held ? c.activeFill : hovered ? c.listSelectedHover : c.listSelected) : (held ? c.activeFill : c.hoverFill);
				dl->AddRectFilled(mn, mx, ImGui::GetColorU32(bg), S(6));
			}
			if (isSelected)
				dl->AddRectFilled(ImVec2(mn.x + S(1), mn.y + (rowHeight - S(16)) * 0.5f), ImVec2(mn.x + S(4), mn.y + (rowHeight + S(16)) * 0.5f), ImGui::GetColorU32(c.accent), S(2));

			if (item.bold)
				ImGui::PushFont(FontStrong);
			float textY = IM_ROUND(mn.y + (rowHeight - ImGui::GetTextLineHeight()) * 0.5f);
			dl->PushClipRect(ImVec2(mn.x + S(12), mn.y), ImVec2(mx.x - S(8), mx.y), true);
			dl->AddText(ImVec2(mn.x + S(12), textY), ImGui::GetColorU32(item.enabled ? c.text : c.textDisabled), item.text.c_str());
			dl->PopClipRect();
			if (item.bold)
				ImGui::PopFont();
			ImGui::PopID();
		}
		ImGui::PopStyleColor(3);
		ImGui::PopStyleVar();
	}
	ImGui::EndChild();
	ImGui::EndDisabled();
	ImGui::PopStyleVar(2);
	ImGui::PopStyleColor(2);
	return result;
}

float ButtonWidth(const char *label, const char *icon)
{
	const ImGuiStyle &style = ImGui::GetStyle();
	const char *end = ImGui::FindRenderedTextEnd(label);
	ImVec2 labelSize = ImGui::CalcTextSize(label, end, true);
	float iconW = icon ? ImGui::CalcTextSize(icon).x : 0;
	float gap = (icon && labelSize.x > 0) ? S(6) : 0;
	return style.FramePadding.x * 2 + iconW + gap + labelSize.x;
}

static std::unordered_map<ImGuiID, float> smoothValues;
static double movingUntil;

float Smooth(ImGuiID id, float target, float speed)
{
	auto it = smoothValues.find(id);
	if (it == smoothValues.end())
		return smoothValues[id] = target; // first sight: no animation from zero
	float &v = it->second;
	float dt = ImMin(ImGui::GetIO().DeltaTime, 0.05f);
	v += (target - v) * (1 - expf(-speed * dt));
	if (fabsf(target - v) < 0.002f)
		v = target;
	else
		movingUntil = ImGui::GetTime() + 0.1;
	return v;
}

bool Animating() { return ImGui::GetTime() < movingUntil; }
void KeepAnimating(double seconds) { movingUntil = ImMax(movingUntil, ImGui::GetTime() + seconds); }

enum ButtonKind { ButtonNormal, ButtonAccent, ButtonSelected, ButtonDanger };

static bool ButtonImpl(const char *label, bool enabled, const char *icon, float width, ButtonKind kind)
{
	ImGuiWindow *window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return false;

	const bool accent = kind == ButtonAccent;
	const Palette &c = Colors();
	const ImGuiStyle &style = ImGui::GetStyle();
	const char *textEnd = ImGui::FindRenderedTextEnd(label);
	ImVec2 labelSize = ImGui::CalcTextSize(label, textEnd, true);
	ImVec2 iconSize = icon ? ImGui::CalcTextSize(icon) : ImVec2(0, 0);
	float gap = (icon && labelSize.x > 0) ? S(6) : 0;
	float contentW = iconSize.x + gap + labelSize.x;
	float h = ImGui::GetFrameHeight();
	float w = width > 0 ? width : (width < 0 ? ImGui::GetContentRegionAvail().x : contentW + style.FramePadding.x * 2);

	ImGui::BeginDisabled(!enabled);
	const ImGuiID id = window->GetID(label);
	const ImVec2 pos = window->DC.CursorPos;
	const ImRect bb(pos, ImVec2(pos.x + w, pos.y + h));
	ImGui::ItemSize(ImVec2(w, h), style.FramePadding.y);
	bool pressed = false;
	if (ImGui::ItemAdd(bb, id))
	{
		bool hovered = false, held = false;
		pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);

		// Hover and press fade instead of snapping.
		float hot = Smooth(id, hovered ? 1.0f : 0.0f), down = Smooth(id + 1, held && hovered ? 1.0f : 0.0f, 30.0f);
		ImVec4 bg = accent ? Lerp(Lerp(c.accent, c.accentHover, hot), c.accentActive, down)
		                   : Lerp(Lerp(c.control, c.controlHover, hot), c.controlActive, down);
		ImDrawList *dl = window->DrawList;
		ImGui::RenderNavCursor(bb, id);
		dl->AddRectFilled(bb.Min, bb.Max, ImGui::GetColorU32(bg), style.FrameRounding);
		if (kind == ButtonSelected)
			dl->AddRectFilled(bb.Min, bb.Max, ImGui::GetColorU32(c.listSelected), style.FrameRounding);
		if (!accent)
			dl->AddRect(bb.Min, bb.Max, ImGui::GetColorU32(kind == ButtonSelected ? c.accent : c.controlBorder), style.FrameRounding, 0, 1.0f);

		ImU32 fg = ImGui::GetColorU32(accent ? c.onAccent : kind == ButtonDanger ? c.danger : c.text);
		float startX = IM_ROUND(bb.Min.x + ImMax(S(4), (w - contentW) * 0.5f));
		dl->PushClipRect(bb.Min, bb.Max, true);
		if (icon)
		{
			dl->AddText(ImVec2(startX, IM_ROUND(bb.Min.y + (h - iconSize.y) * 0.5f)), fg, icon);
			startX += iconSize.x + gap;
		}
		if (labelSize.x > 0)
			dl->AddText(ImVec2(IM_ROUND(startX), IM_ROUND(bb.Min.y + (h - labelSize.y) * 0.5f)), fg, label, textEnd);
		dl->PopClipRect();
	}
	ImGui::EndDisabled();
	return pressed;
}

bool Button(const char *label, bool enabled, const char *icon, float width) { return ButtonImpl(label, enabled, icon, width, ButtonNormal); }
bool AccentButton(const char *label, bool enabled, const char *icon, float width) { return ButtonImpl(label, enabled, icon, width, ButtonAccent); }
bool DangerButton(const char *label, bool enabled, const char *icon, float width) { return ButtonImpl(label, enabled, icon, width, ButtonDanger); }
bool ChoiceButton(const char *label, bool selected, const char *icon) { return ButtonImpl(label, true, icon, 0, selected ? ButtonSelected : ButtonNormal); }

bool IconButton(const char *id, const char *icon, const char *tooltip, bool enabled, bool danger)
{
	ImGuiWindow *window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return false;

	const Palette &c = Colors();
	const ImGuiStyle &style = ImGui::GetStyle();
	float side = ImGui::GetFrameHeight();
	ImVec2 iconSize = ImGui::CalcTextSize(icon);

	ImGui::PushID(id);
	ImGui::BeginDisabled(!enabled);
	const ImGuiID gid = window->GetID("##icon");
	const ImVec2 pos = window->DC.CursorPos;
	const ImRect bb(pos, ImVec2(pos.x + side, pos.y + side));
	ImGui::ItemSize(ImVec2(side, side), style.FramePadding.y);
	bool pressed = false;
	if (ImGui::ItemAdd(bb, gid))
	{
		bool hovered = false, held = false;
		pressed = ImGui::ButtonBehavior(bb, gid, &hovered, &held);

		float hot = Smooth(gid, hovered ? 1.0f : 0.0f), down = Smooth(gid + 1, held && hovered ? 1.0f : 0.0f, 30.0f);
		ImVec4 bg = Lerp(Lerp(c.control, c.controlHover, hot), c.controlActive, down);
		ImDrawList *dl = window->DrawList;
		ImGui::RenderNavCursor(bb, gid);
		dl->AddRectFilled(bb.Min, bb.Max, ImGui::GetColorU32(bg), style.FrameRounding);
		dl->AddRect(bb.Min, bb.Max, ImGui::GetColorU32(c.controlBorder), style.FrameRounding, 0, 1.0f);
		dl->AddText(ImVec2(IM_ROUND(bb.Min.x + (side - iconSize.x) * 0.5f), IM_ROUND(bb.Min.y + (side - iconSize.y) * 0.5f)), ImGui::GetColorU32(danger ? c.danger : c.text), icon);
	}
	ImGui::EndDisabled();
	if (tooltip && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled | ImGuiHoveredFlags_DelayShort))
		Tooltip("%s", tooltip);
	ImGui::PopID();
	return pressed;
}

int ListToolbar(const char *id, const ListActions &e)
{
	struct Item
	{
		const char *label, *icon;
		bool enabled;
	} items[] = {{"Add", ICON_ADD, e.add}, {"Edit", ICON_EDIT, e.edit}, {"Delete", ICON_DELETE, e.del}, {"Delete all", ICON_CLEAR, e.delAll}, {"Reset", ICON_UNDO, e.reset}};
	const ImGuiStyle &style = ImGui::GetStyle();
	float side = ImGui::GetFrameHeight();
	float textWidth = 0;
	for (const Item &item : items)
		textWidth += ButtonWidth(item.label) + style.ItemSpacing.x;
	// Narrow cards fall back to icon buttons with tooltips.
	bool compact = textWidth + side * 2 + style.ItemSpacing.x * 2 > ImGui::GetContentRegionAvail().x;

	int result = 0;
	ImGui::PushID(id);
	for (int i = 0; i < 5; i++)
	{
		if (i)
			ImGui::SameLine();
		const bool danger = i == 2 || i == 3;
		if (compact ? IconButton(items[i].label, items[i].icon, items[i].label, items[i].enabled, danger)
		            : (danger ? DangerButton : Button)(items[i].label, items[i].enabled, nullptr, 0))
			result = i + 1;
	}
	float minRightX = ImGui::GetCurrentWindow()->DC.CursorPosPrevLine.x - ImGui::GetWindowPos().x + style.ItemSpacing.x;
	float rightX = ImGui::GetContentRegionMax().x - side * 2 - style.ItemSpacing.x;
	ImGui::SameLine(ImMax(minRightX, rightX));
	if (IconButton("up", ICON_UP, "Move up", e.up)) result = 6;
	ImGui::SameLine();
	if (IconButton("down", ICON_DOWN, "Move down", e.down)) result = 7;
	ImGui::PopID();
	return result;
}

bool BeginCard(const char *id, const char *caption, float height)
{
	const Palette &c = Colors();
	ImGui::PushStyleColor(ImGuiCol_ChildBg, c.card);
	ImGui::PushStyleColor(ImGuiCol_Border, c.cardBorder);
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(16), S(16)));
	bool open = ImGui::BeginChild(id, ImVec2(0, height), ImGuiChildFlags_Borders | ImGuiChildFlags_AlwaysUseWindowPadding | (height == 0 ? ImGuiChildFlags_AutoResizeY : 0));
	ImGui::PopStyleVar();
	ImGui::PopStyleColor(2);
	if (open && caption && *caption)
	{
		ImGui::PushFont(FontStrong);
		ImGui::TextUnformatted(caption);
		ImGui::PopFont();
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(4));
	}
	return open;
}

void EndCard()
{
	ImGui::EndChild();
}

void PageTitle(const char *title, const char *subtitle)
{
	ImGui::PushFont(FontTitle);
	ImGui::TextUnformatted(title);
	ImGui::PopFont();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() - S(6));
	ImGui::TextColored(Colors().textSecondary, "%s", Ellipsize(FontBody, subtitle, ImGui::GetContentRegionAvail().x).c_str());
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(16) - ImGui::GetStyle().ItemSpacing.y);
}

void CardGap()
{
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() + S(12) - ImGui::GetStyle().ItemSpacing.y);
}

} // namespace ui
