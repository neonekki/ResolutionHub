// Win32 window + D3D11 + DirectComposition host for ImGui.
// A premultiplied-alpha composition swap chain lets the Windows 11 Mica backdrop show
// through transparent UI areas. The device is recreated after a driver restart.
#include <windows.h>
#include <d3d11.h>
#include <dcomp.h>
#include <dwmapi.h>
#include <dxgi1_3.h>
#include "app.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_win32.h"
#include "background.h"
#include "theme.h"

#pragma comment(lib, "dcomp.lib")

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

namespace {

HWND window;
ID3D11Device *device;
bool deviceReady; // device and its ImGui backend are usable
ID3D11DeviceContext *context;
IDXGISwapChain1 *swapChain;
ID3D11RenderTargetView *target;
IDCompositionDevice *dcomp;
IDCompositionTarget *dcompTarget;
IDCompositionVisual *dcompVisual;
UINT width = 1, height = 1;
bool mica;
bool needFontRebuild;
float dpiScale = 1;
int idleFrames;
bool active = true;

// Background texture: the web is drawn into mip 0, mips are generated, and a low mip serves as the blur.
ID3D11Texture2D *bgTexture;
ID3D11RenderTargetView *bgTarget;
ID3D11ShaderResourceView *bgAll, *bgSharp, *bgBlur;
bool bgEnabled = true;
const UINT bgMips = 5, bgBlurMip = 3;
CaptionButton hover, pressed;

int FrameX() { UINT dpi = GetDpiForWindow(window); return GetSystemMetricsForDpi(SM_CXFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi); }
int FrameY() { UINT dpi = GetDpiForWindow(window); return GetSystemMetricsForDpi(SM_CYFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi); }

// Caption buttons sit at the top right of the client area, right to left: close, max, min.
CaptionButton ButtonAt(POINT client)
{
	RECT r;
	GetClientRect(window, &r);
	if (client.y < 0 || client.y >= (LONG)AppCaptionHeight())
		return CaptionNone;
	int fromRight = (int)((r.right - client.x) / AppCaptionButtonWidth());
	return fromRight == 0 ? CaptionClose : fromRight == 1 ? CaptionMax : fromRight == 2 ? CaptionMin : CaptionNone;
}

LRESULT ToHit(CaptionButton b) { return b == CaptionClose ? HTCLOSE : b == CaptionMax ? HTMAXBUTTON : HTMINBUTTON; }
CaptionButton FromHit(WPARAM hit) { return hit == HTCLOSE ? CaptionClose : hit == HTMAXBUTTON ? CaptionMax : hit == HTMINBUTTON ? CaptionMin : CaptionNone; }

template <class T> void Release(T *&p)
{
	if (p)
		p->Release();
	p = nullptr;
}

bool IsWindows11Mica()
{
	typedef LONG(WINAPI * RtlGetVersionProc)(OSVERSIONINFOW *);
	auto rtlGetVersion = (RtlGetVersionProc)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
	OSVERSIONINFOW info = {sizeof info};
	return rtlGetVersion && rtlGetVersion(&info) == 0 && info.dwBuildNumber >= 22621;
}

bool UseMica() { return mica && ui::Colors().mica; }

void ApplyWindowTheme()
{
	BOOL dark = ui::Colors().dark;
	DwmSetWindowAttribute(window, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof dark);
	if (mica)
	{
		int backdrop = ui::Colors().mica ? 2 : 1; // DWMSBT_MAINWINDOW (Mica) or DWMSBT_NONE (OLED)
		DwmSetWindowAttribute(window, 38 /*DWMWA_SYSTEMBACKDROP_TYPE*/, &backdrop, sizeof backdrop);
		// Bottom-only margin: Mica fills the transparent client area, but DWM draws no caption buttons.
		MARGINS margins = {0, 0, 0, 1};
		DwmExtendFrameIntoClientArea(window, &margins);
	}
}

void ReleaseBackground()
{
	if (bgSharp) bgSharp->Release();
	if (bgBlur) bgBlur->Release();
	if (bgAll) bgAll->Release();
	if (bgTarget) bgTarget->Release();
	if (bgTexture) bgTexture->Release();
	bgSharp = bgBlur = bgAll = nullptr;
	bgTarget = nullptr;
	bgTexture = nullptr;
}

void CreateBackground()
{
	ReleaseBackground();
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = bgMips;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
	desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
	if (FAILED(device->CreateTexture2D(&desc, nullptr, &bgTexture)))
		return;
	D3D11_RENDER_TARGET_VIEW_DESC rtv = {};
	rtv.Format = desc.Format;
	rtv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	device->CreateRenderTargetView(bgTexture, &rtv, &bgTarget);
	D3D11_SHADER_RESOURCE_VIEW_DESC srv = {};
	srv.Format = desc.Format;
	srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srv.Texture2D.MipLevels = bgMips;
	device->CreateShaderResourceView(bgTexture, &srv, &bgAll);
	srv.Texture2D.MipLevels = 1;
	device->CreateShaderResourceView(bgTexture, &srv, &bgSharp);
	srv.Texture2D.MostDetailedMip = bgBlurMip;
	device->CreateShaderResourceView(bgTexture, &srv, &bgBlur);
}

void RenderBackground()
{
	if (!bgEnabled || !bgTarget)
		return;
	static ImDrawList *dl = new ImDrawList(ImGui::GetDrawListSharedData());
	dl->_ResetForNewFrame();
	dl->PushTextureID(ImGui::GetIO().Fonts->TexID);
	dl->PushClipRect(ImVec2(0, 0), ImVec2((float)width, (float)height));
	POINT cursor;
	GetCursorPos(&cursor);
	ScreenToClient(window, &cursor);
	RECT client;
	GetClientRect(window, &client);
	ImVec2 mouse = PtInRect(&client, cursor) && active ? ImVec2((float)cursor.x, (float)cursor.y) : ImVec2(-1, -1);
	ui::DrawWebBackground(dl, ImVec2((float)width, (float)height), mouse, ImGui::GetTime());

	ImDrawData data;
	data.Valid = true;
	data.DisplayPos = ImVec2(0, 0);
	data.DisplaySize = ImVec2((float)width, (float)height);
	data.FramebufferScale = ImVec2(1, 1);
	data.AddDrawList(dl);
	const ImVec4 &bg = ui::Colors().background;
	float clear[4] = {bg.x, bg.y, bg.z, UseMica() ? 0.0f : 1.0f};
	if (UseMica())
		clear[0] = clear[1] = clear[2] = 0;
	context->OMSetRenderTargets(1, &bgTarget, nullptr);
	context->ClearRenderTargetView(bgTarget, clear);
	ImGui_ImplDX11_RenderDrawData(&data);
	context->GenerateMips(bgAll);
}

void CreateTarget()
{
	ID3D11Texture2D *buffer = nullptr;
	if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&buffer))))
	{
		device->CreateRenderTargetView(buffer, nullptr, &target);
		buffer->Release();
	}
}

bool CreateDevice()
{
	const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
	UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
	HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 2, D3D11_SDK_VERSION, &device, nullptr, &context);
	if (FAILED(hr)) // no usable GPU driver (e.g. during recovery): fall back to WARP
		hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags, levels, 2, D3D11_SDK_VERSION, &device, nullptr, &context);
	if (FAILED(hr))
		return false;

	IDXGIDevice *dxgiDevice = nullptr;
	IDXGIAdapter *adapter = nullptr;
	IDXGIFactory2 *factory = nullptr;
	device->QueryInterface(IID_PPV_ARGS(&dxgiDevice));
	dxgiDevice->GetAdapter(&adapter);
	adapter->GetParent(IID_PPV_ARGS(&factory));

	RECT rect;
	GetClientRect(window, &rect);
	width = rect.right > 1 ? rect.right : 1;
	height = rect.bottom > 1 ? rect.bottom : 1;

	DXGI_SWAP_CHAIN_DESC1 desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	desc.BufferCount = 2;
	desc.Scaling = DXGI_SCALING_STRETCH;
	desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
	desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
	hr = factory->CreateSwapChainForComposition(device, &desc, nullptr, &swapChain);

	if (SUCCEEDED(hr))
		hr = DCompositionCreateDevice(dxgiDevice, IID_PPV_ARGS(&dcomp));
	if (SUCCEEDED(hr))
		hr = dcomp->CreateTargetForHwnd(window, TRUE, &dcompTarget);
	if (SUCCEEDED(hr))
		hr = dcomp->CreateVisual(&dcompVisual);
	if (SUCCEEDED(hr))
	{
		dcompVisual->SetContent(swapChain);
		dcompTarget->SetRoot(dcompVisual);
		hr = dcomp->Commit();
	}
	factory->Release();
	adapter->Release();
	dxgiDevice->Release();
	if (FAILED(hr))
		return false;

	CreateTarget();
	CreateBackground();
	return true;
}

void DestroyDevice()
{
	ReleaseBackground();
	Release(target);
	Release(dcompVisual);
	Release(dcompTarget);
	Release(dcomp);
	Release(swapChain);
	Release(context);
	Release(device);
}

bool RecreateDevice()
{
	if (deviceReady)
		ImGui_ImplDX11_Shutdown();
	deviceReady = false;
	DestroyDevice();
	if (CreateDevice())
		deviceReady = ImGui_ImplDX11_Init(device, context);
	else
		DestroyDevice(); // driver still restarting; the main loop tries again
	return deviceReady;
}

void Resize(UINT w, UINT h)
{
	if (!swapChain || w == 0 || h == 0 || (w == width && h == height))
		return;
	width = w;
	height = h;
	Release(target);
	if (FAILED(swapChain->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0)))
		RecreateDevice();
	else
	{
		CreateTarget();
		CreateBackground();
	}
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	idleFrames = 0;
	if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
		return 1;

	switch (msg)
	{
	case WM_NCCALCSIZE:
		if (wParam)
		{
			// Client area covers the title bar. Keep the invisible resize borders on the
			// other sides; a maximized window also loses the frame that hangs off screen.
			RECT &r = ((NCCALCSIZE_PARAMS *)lParam)->rgrc[0];
			int fx = FrameX(), fy = FrameY();
			r.left += fx;
			r.right -= fx;
			r.bottom -= fy;
			if (IsZoomed(hwnd))
				r.top += fy;
			return 0;
		}
		break;
	case WM_NCHITTEST:
	{
		LRESULT hit = DefWindowProcW(hwnd, msg, wParam, lParam);
		if (hit != HTCLIENT)
			return hit;
		POINT pt = {(short)LOWORD(lParam), (short)HIWORD(lParam)};
		ScreenToClient(hwnd, &pt);
		if (!IsZoomed(hwnd) && pt.y < FrameY())
			return HTTOP;
		if (pt.y >= (LONG)AppCaptionHeight())
			return HTCLIENT;
		CaptionButton b = ButtonAt(pt);
		return b ? ToHit(b) : HTCAPTION;
	}
	case WM_NCMOUSEMOVE:
	{
		CaptionButton b = FromHit(wParam);
		if (b != hover)
		{
			hover = b;
			TRACKMOUSEEVENT tme = {sizeof tme, TME_LEAVE | TME_NONCLIENT, hwnd, 0};
			TrackMouseEvent(&tme);
		}
		break;
	}
	case WM_NCMOUSELEAVE:
	case WM_MOUSEMOVE:
		hover = CaptionNone;
		if (msg == WM_NCMOUSELEAVE)
			pressed = CaptionNone;
		break;
	case WM_NCLBUTTONDOWN:
	case WM_NCLBUTTONDBLCLK:
		if (FromHit(wParam))
		{
			pressed = FromHit(wParam);
			return 0;
		}
		break;
	case WM_NCLBUTTONUP:
		if (FromHit(wParam))
		{
			CaptionButton b = FromHit(wParam);
			if (b == pressed)
			{
				if (b == CaptionClose)
					PostMessageW(hwnd, WM_SYSCOMMAND, SC_CLOSE, 0);
				else if (b == CaptionMin)
					PostMessageW(hwnd, WM_SYSCOMMAND, SC_MINIMIZE, 0);
				else
					PostMessageW(hwnd, WM_SYSCOMMAND, IsZoomed(hwnd) ? SC_RESTORE : SC_MAXIMIZE, 0);
			}
			pressed = CaptionNone;
			return 0;
		}
		break;
	case WM_ACTIVATE:
		active = LOWORD(wParam) != WA_INACTIVE;
		break;
	case WM_SIZE:
		if (wParam != SIZE_MINIMIZED)
			Resize(LOWORD(lParam), HIWORD(lParam));
		return 0;
	case WM_GETMINMAXINFO:
	{
		auto *info = (MINMAXINFO *)lParam;
		info->ptMinTrackSize = {(LONG)(900 * dpiScale), (LONG)(620 * dpiScale)};
		return 0;
	}
	case WM_DPICHANGED:
	{
		dpiScale = HIWORD(wParam) / 96.0f;
		needFontRebuild = true;
		RECT *r = (RECT *)lParam;
		SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
		return 0;
	}
	case WM_SETTINGCHANGE:
		if (lParam && lstrcmpW((LPCWSTR)lParam, L"ImmersiveColorSet") == 0)
		{
			ApplyWindowTheme();
			ui::ApplyTheme(dpiScale);
		}
		break;
	case WM_DWMCOLORIZATIONCOLORCHANGED:
		ui::ApplyTheme(dpiScale);
		break;
	case WM_DISPLAYCHANGE:
		AppDisplaysChanged();
		break;
	case WM_ENDSESSION:
		if (wParam)
			AppSessionEnding();
		return 0;
	case WM_CLOSE:
		if (!AppRequestClose())
			return 0;
		DestroyWindow(hwnd);
		return 0;
	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

HWND AppWindow() { return window; }
float AppCaptionHeight() { return 40 * dpiScale; }
float AppCaptionButtonWidth() { return 46 * dpiScale; }
CaptionButton AppCaptionHover() { return hover; }
CaptionButton AppCaptionPressed() { return pressed; }
bool AppWindowActive() { return active; }
bool AppMaximized() { return IsZoomed(window) != FALSE; }
ImTextureID AppBackground(bool blurred) { return bgEnabled ? (ImTextureID)(blurred ? bgBlur : bgSharp) : (ImTextureID)0; }
void AppSetBackgroundEnabled(bool enabled) { bgEnabled = enabled; }
void AppApplyWindowTheme() { ApplyWindowTheme(); }

void AppWake() { idleFrames = 0; }

int RunGui(HINSTANCE instance, int show)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	mica = IsWindows11Mica();

	WNDCLASSEXW wc = {sizeof wc};
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = WndProc;
	wc.hInstance = instance;
	wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
	wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	wc.lpszClassName = L"ResolutionHub";
	RegisterClassExW(&wc);

	POINT origin = {0, 0};
	HMONITOR monitor = MonitorFromPoint(origin, MONITOR_DEFAULTTOPRIMARY);
	UINT dpiX = 96, dpiY = 96;
	typedef HRESULT(WINAPI * GetDpiForMonitorProc)(HMONITOR, int, UINT *, UINT *);
	if (HMODULE shcore = LoadLibraryW(L"shcore.dll"))
		if (auto getDpi = (GetDpiForMonitorProc)GetProcAddress(shcore, "GetDpiForMonitor"))
			getDpi(monitor, 0, &dpiX, &dpiY);
	dpiScale = dpiX / 96.0f;

	int w = (int)(1280 * dpiScale), h = (int)(820 * dpiScale);
	MONITORINFO mi = {sizeof mi};
	GetMonitorInfoW(monitor, &mi);
	int x = mi.rcWork.left + (mi.rcWork.right - mi.rcWork.left - w) / 2;
	int y = mi.rcWork.top + (mi.rcWork.bottom - mi.rcWork.top - h) / 2;

	window = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, wc.lpszClassName, L"ResolutionHub", WS_OVERLAPPEDWINDOW, x, y, w, h, nullptr, nullptr, instance, nullptr);
	if (!window)
		return 1;
	ApplyWindowTheme();
	SetWindowPos(window, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	ImGuiIO &io = ImGui::GetIO();
	io.IniFilename = nullptr;
#ifdef NDEBUG
	io.ConfigDebugHighlightIdConflicts = false; // a programmer warning, never shown to users
#endif
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

	if (!CreateDevice())
	{
		MessageBoxW(nullptr, L"Failed to initialize Direct3D 11.", L"ResolutionHub", MB_ICONERROR);
		return 1;
	}
	ImGui_ImplWin32_Init(window);
	deviceReady = ImGui_ImplDX11_Init(device, context);
	ui::BuildFonts(dpiScale);
	ui::ApplyTheme(dpiScale);

	if (!AppInit())
		return 1;

	ShowWindow(window, show);
	UpdateWindow(window);

	bool running = true;
	while (running)
	{
		// Render continuously while there is input or animation, then idle at ~10 fps.
		if (idleFrames > 30 && !AppAnimating() && (!bgEnabled || !active || IsIconic(window))) // the web only animates in the focused window
			MsgWaitForMultipleObjects(0, nullptr, FALSE, 100, QS_ALLINPUT);
		MSG msg;
		while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&msg);
			DispatchMessageW(&msg);
			if (msg.message == WM_QUIT)
				running = false;
		}
		if (!running)
			break;
		AppTick();
		if (IsIconic(window))
		{
			Sleep(50);
			continue;
		}
		if (!deviceReady && !RecreateDevice())
		{
			Sleep(200);
			continue;
		}

		if (needFontRebuild)
		{
			needFontRebuild = false;
			ui::BuildFonts(dpiScale);
			ui::ApplyTheme(dpiScale);
			ImGui_ImplDX11_InvalidateDeviceObjects();
		}

		ImGui_ImplDX11_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();
		AppFrame();
		ImGui::Render();

		const ImVec4 &bg = ui::Colors().background;
		float clear[4] = {0, 0, 0, 0};
		if (!UseMica()) // OLED, or no Mica on this Windows: paint the theme's base color
			clear[0] = bg.x, clear[1] = bg.y, clear[2] = bg.z, clear[3] = 1;
		RenderBackground();
		if (target)
		{
			context->OMSetRenderTargets(1, &target, nullptr);
			context->ClearRenderTargetView(target, clear);
			ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
		}
		HRESULT hr = swapChain ? swapChain->Present(1, 0) : DXGI_ERROR_DEVICE_REMOVED;
		if (FAILED(hr))
			RecreateDevice();
		idleFrames++;
	}

	AppShutdown();
	if (deviceReady)
		ImGui_ImplDX11_Shutdown();
	ImGui_ImplWin32_Shutdown();
	ImGui::DestroyContext();
	DestroyDevice();
	return 0;
}
