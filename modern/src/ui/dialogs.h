// Native Windows file dialogs (IFileDialog). Paths are returned as UTF-8.
#pragma once
#include <string>
#include <vector>

namespace ui {

struct FileType
{
	const wchar_t *name;
	const wchar_t *pattern;
};

// Open dialog. When checkLabel is set, adds a checkbox (e.g. "Import complete EDID").
bool OpenFileDialog(const wchar_t *title, const std::vector<FileType> &types, std::string &path, const wchar_t *checkLabel = nullptr, bool *checked = nullptr);
// Save dialog. typeIndex receives the 1-based selected type (matches CRU's nFilterIndex).
bool SaveFileDialog(const wchar_t *title, const std::vector<FileType> &types, const wchar_t *defaultExt, std::string &path, int &typeIndex);

} // namespace ui
