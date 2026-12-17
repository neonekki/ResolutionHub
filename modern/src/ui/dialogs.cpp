#include "dialogs.h"
#include <windows.h>
#include <shobjidl.h>
#include "app.h"

namespace ui {

static std::string Utf8(const wchar_t *w)
{
	int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
	std::string s(n ? n - 1 : 0, '\0');
	WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
	return s;
}

static std::vector<COMDLG_FILTERSPEC> Specs(const std::vector<FileType> &types)
{
	std::vector<COMDLG_FILTERSPEC> specs;
	for (const FileType &t : types)
		specs.push_back({t.name, t.pattern});
	return specs;
}

static bool ResultPath(IFileDialog *dialog, std::string &path)
{
	IShellItem *item = nullptr;
	if (FAILED(dialog->GetResult(&item)))
		return false;
	PWSTR name = nullptr;
	bool ok = SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &name));
	if (ok)
		path = Utf8(name);
	CoTaskMemFree(name);
	item->Release();
	return ok;
}

bool OpenFileDialog(const wchar_t *title, const std::vector<FileType> &types, std::string &path, const wchar_t *checkLabel, bool *checked)
{
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	IFileOpenDialog *dialog = nullptr;
	if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
		return false;
	std::vector<COMDLG_FILTERSPEC> specs = Specs(types);
	dialog->SetTitle(title);
	dialog->SetFileTypes((UINT)specs.size(), specs.data());
	dialog->SetOptions(FOS_FILEMUSTEXIST | FOS_FORCEFILESYSTEM);

	IFileDialogCustomize *custom = nullptr;
	const DWORD checkId = 100;
	if (checkLabel && checked && SUCCEEDED(dialog->QueryInterface(IID_PPV_ARGS(&custom))))
		custom->AddCheckButton(checkId, checkLabel, *checked);

	bool ok = SUCCEEDED(dialog->Show(AppWindow())) && ResultPath(dialog, path);
	if (ok && custom)
	{
		BOOL state = FALSE;
		custom->GetCheckButtonState(checkId, &state);
		*checked = state != FALSE;
	}
	if (custom)
		custom->Release();
	dialog->Release();
	return ok;
}

bool SaveFileDialog(const wchar_t *title, const std::vector<FileType> &types, const wchar_t *defaultExt, std::string &path, int &typeIndex)
{
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
	IFileSaveDialog *dialog = nullptr;
	if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog))))
		return false;
	std::vector<COMDLG_FILTERSPEC> specs = Specs(types);
	dialog->SetTitle(title);
	dialog->SetFileTypes((UINT)specs.size(), specs.data());
	dialog->SetDefaultExtension(defaultExt);
	dialog->SetOptions(FOS_OVERWRITEPROMPT | FOS_FORCEFILESYSTEM | FOS_STRICTFILETYPES);
	bool ok = SUCCEEDED(dialog->Show(AppWindow())) && ResultPath(dialog, path);
	UINT index = 1;
	if (ok)
		dialog->GetFileTypeIndex(&index);
	typeIndex = (int)index;
	dialog->Release();
	return ok;
}

} // namespace ui
