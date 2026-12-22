// Editor stack: replaces the original modal dialog chain (TForm::ShowModal) with a
// centered dialog. Each editor edits its own copy of an item; OK hands the copy to
// a callback (like the caller's `if (ShowModal() == mrOk) List->Set(...)`), Cancel drops it.
// Nested editors push on top; parents stay alive below them.
#pragma once
#include <functional>
#include <memory>
#include <string>

namespace ui {

class Editor
{
public:
	virtual ~Editor() = default;
	virtual std::string Title() = 0;
	virtual void Draw() = 0;            // body only; OK/Cancel are drawn by the stack
	virtual bool CanCommit() { return true; } // FormOKButton->Enabled
	virtual void Commit() = 0;          // OK pressed
	virtual float Width() { return 640; } // preferred panel width at 96 DPI
};

// Typical editor: owns a working copy, calls onOk(copy) on OK.
template <class T>
class ItemEditor : public Editor
{
public:
	ItemEditor(const T &value, std::function<void(T &)> onOk) : item(value), onOk(std::move(onOk)) {}
	void Commit() override
	{
		if (onOk)
			onOk(item);
	}

protected:
	T item;
	std::function<void(T &)> onOk;
};

void PushEditor(std::unique_ptr<Editor> editor);
bool EditorOpen();
// Draws the top editor over the whole viewport. Call once per frame after the main view.
// keys: Enter and Esc press OK and Cancel; off while another dialog is on top.
void DrawEditors(bool keys);

} // namespace ui
