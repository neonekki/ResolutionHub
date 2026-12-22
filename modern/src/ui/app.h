// Contract between the window host (window.cpp) and the application (main_view.cpp).
#pragma once
#include <windows.h>
#include "imgui.h"

int RunGui(HINSTANCE instance, int show);
HWND AppWindow();
void AppWake(); // request a few fresh frames (e.g. after a background task finishes)

bool AppInit();          // load displays; false aborts startup
void AppFrame();         // build the UI for one frame
bool AppAnimating();     // true while something needs continuous frames
bool AppRequestClose();  // false keeps the window open (unsaved changes prompt)
void AppShutdown();
void AppTick();            // restart and auto-revert logic; runs even while minimized or without a D3D device
void AppDisplaysChanged(); // Windows changed a display mode or a monitor was plugged in or out
void AppSessionEnding();   // Windows is shutting down: undo a save that was never confirmed

// Custom title bar: the app draws it in the top AppCaptionHeight() pixels of the client area.
// The window reports the caption buttons to Windows (snap layouts on maximize) and tracks them.
enum CaptionButton { CaptionNone, CaptionMin, CaptionMax, CaptionClose };
float AppCaptionHeight();
float AppCaptionButtonWidth();
CaptionButton AppCaptionHover();
CaptionButton AppCaptionPressed();
bool AppWindowActive();
bool AppMaximized();

// True for the app's own controls in the title bar, which get normal mouse input instead of dragging the window.
bool AppTitleBarItemAt(float x, float y);

// Animated web background: OLED only, and its clock stops while the window is not in use.
bool AppWebVisible();
double AppWebTime();
void AppSetBackgroundEnabled(bool enabled);
// Re-applies dark title bar and Mica after a theme change (ui::SetThemeMode + ApplyTheme).
void AppApplyWindowTheme();
