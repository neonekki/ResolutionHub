// Widgets that bind ImGui controls to the CRU model the way the original VCL forms did:
// a field shows the model value unless the user is typing in it, every keystroke is parsed
// and pushed to the model, invalid text turns red, computed (not user-set) values are gray.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "imgui.h"
#include "imgui_internal.h"
#include "Common.h"

namespace ui {

// Text <-> number conversion, ported from TCommonForm (same BLANK/INVALID semantics).
int TextToInteger(const char *text);
bool IntegerToText(int value, char *text, int size);
long long TextToDecimal(const char *text, int digits);
bool DecimalToText(long long value, int maxLength, int digits, char *text, int size);

struct FieldState
{
	bool enabled = true; // false: read-only, drawn disabled
	bool valid = true;   // false: red text
	bool set = true;     // false: value is computed, drawn gray (light red if invalid)
};

// Label helpers: standard field label, secondary unit/hint label, and label aligned with compact checkboxes.
void Label(const char *text, bool enabled = true);
void UnitLabel(const char *text, bool enabled = true);
void CheckLabel(const char *text, bool enabled = true);

// Integer text box (TEdit + TextToInteger). Returns true and writes *out when edited.
bool IntField(const char *id, int value, int maxLength, const FieldState &state, int *out, float width = 0);
// Fixed-point decimal text box (TEdit + TextToDecimal). value is scaled by 10^digits.
bool DecimalField(const char *id, long long value, int digits, int maxLength, const FieldState &state, long long *out, float width = 0);
// Free text box. Returns true and writes out when edited.
bool TextField(const char *id, const char *value, int maxLength, const FieldState &state, std::string *out, float width = 0);
// Hex byte string box (HexToData style), for raw data fields.
bool HexField(const char *id, const char *value, int maxLength, const FieldState &state, std::string *out, float width = 0);

// Accent line under the text box that has the focus; call it right after ImGui::InputText.
void FocusLine(bool valid = true);

// Combo box filled from a model text getter like GetTimingText(index, text, size).
using TextGetter = std::function<bool(int, char *, int)>;
bool ModelCombo(const char *id, int current, const TextGetter &getText, int *out, const FieldState &state = {}, float width = 0);
bool Combo(const char *id, int current, const std::vector<const char *> &items, int *out, const FieldState &state = {}, float width = 0);

bool Check(const char *label, bool value, bool *out, bool enabled = true);
bool Radio(const char *label, bool active, bool enabled = true);
// Checkbox / radio vertically centered inside a full FrameHeight row (for sharing a line with inputs or buttons).
bool FrameCheck(const char *label, bool value, bool *out, bool enabled = true);
bool FrameRadio(const char *label, bool active, bool enabled = true);
// On/off switch, one control row high.
bool Toggle(const char *id, bool value, bool *out, bool enabled = true);

// Owner-drawn list box. Clicking the selected row deselects it (original behavior).
struct ListItem
{
	std::string text;
	bool enabled = true; // gray when the model says the row is unsupported
	bool bold = false;
};
struct ListResult
{
	bool selectionChanged = false;
	bool activated = false; // double-click or Enter
};
ListResult ListBox(const char *id, const std::vector<ListItem> &items, int *selected, int rows, bool enabled = true, float width = -1);

// Buttons. Icon is a Segoe Fluent Icons glyph (UTF-8) or nullptr.
float ButtonWidth(const char *label, const char *icon = nullptr);
bool Button(const char *label, bool enabled = true, const char *icon = nullptr, float width = 0);
bool AccentButton(const char *label, bool enabled = true, const char *icon = nullptr, float width = 0);
bool DangerButton(const char *label, bool enabled = true, const char *icon = nullptr, float width = 0); // deletes or resets
// One choice of a group, outlined when selected.
bool ChoiceButton(const char *label, bool selected, const char *icon = nullptr);
bool IconButton(const char *id, const char *icon, const char *tooltip, bool enabled = true, bool danger = false);

// List toolbar used under every list: Add, Edit, Delete, Delete all, Reset, Up, Down.
struct ListActions
{
	bool add, edit, del, delAll, reset, up, down;
};
// Returns which button was pressed: 0 none, 1 add, 2 edit, 3 delete, 4 delete all, 5 reset, 6 up, 7 down.
int ListToolbar(const char *id, const ListActions &enabled);

// Group box with a caption, drawn as a Fluent card.
bool BeginCard(const char *id, const char *caption, float height = 0);
void EndCard();
void CardGap(); // 12 px between stacked cards

std::string Format(const char *fmt, ...);
void Tooltip(const char *fmt, ...); // wrapped, with tooltip padding
// Cuts text with "..." to fit maxW pixels.
std::string Ellipsize(ImFont *font, const char *text, float maxW, bool *truncated = nullptr);
// Page heading with a one-line subtitle, and the gap to the content.
void PageTitle(const char *title, const char *subtitle);

// Animation: eases a stored value toward `target` (about 120 ms to settle), keyed by id.
// While any value is still moving, Animating() is true so the window keeps rendering.
float Smooth(ImGuiID id, float target, float speed = 18.0f);
bool Animating();
void KeepAnimating(double seconds); // for time-based transitions that do not use Smooth
inline ImVec4 Lerp(const ImVec4 &a, const ImVec4 &b, float t) { return ImVec4(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t); }

// Small rounded tag drawn on the same line, e.g. Badge("Advanced").
void Badge(const char *text);
inline void AdvancedBadge() { Badge("Advanced"); }

} // namespace ui
