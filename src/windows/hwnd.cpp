#include "hwnd.hpp"

#include <dwmapi.h>
#include <qcolor.h>
#include <qcoreapplication.h>
#include <qminmax.h>
#include <qnumeric.h>
#include <qobject.h>
#include <qtypes.h>
#include <windows.h>

namespace qs::windows {

namespace {

HWND toHwnd(qint64 hwnd) { return reinterpret_cast<HWND>(static_cast<quintptr>(hwnd)); } // NOLINT

// Kept on the window itself, so a window an instance layered is still known as ours after that
// instance crashed without restoring it.
constexpr const wchar_t* LAYERED_PROP = L"Quickshell.Layered";

void unlayer(HWND window) {
	auto ex = GetWindowLongPtrW(window, GWL_EXSTYLE);
	SetWindowLongPtrW(window, GWL_EXSTYLE, ex & ~WS_EX_LAYERED);
	RemovePropW(window, LAYERED_PROP);
	// Windows leaves the window undrawn after WS_EX_LAYERED is removed until it is redrawn.
	RedrawWindow(window, nullptr, nullptr, RDW_ERASE | RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN);
}

void restoreLayered() {
	EnumWindows(
	    [](HWND window, LPARAM) -> BOOL {
		    if (GetPropW(window, LAYERED_PROP)) unlayer(window);
		    return TRUE;
	    },
	    0
	);
}

void restoreOnExit() {
	static auto connected = false; // NOLINT
	if (connected) return;
	connected = true;
	QObject::connect(qApp, &QCoreApplication::aboutToQuit, &restoreLayered);
}

// From the Windows 11 SDK, which this may build without.
constexpr DWORD BORDER_COLOR_ATTRIBUTE = 34; // DWMWA_BORDER_COLOR
constexpr COLORREF COLOR_DEFAULT = 0xFFFFFFFF;
constexpr COLORREF COLOR_NONE = 0xFFFFFFFE;

constexpr const wchar_t* BORDER_PROP = L"Quickshell.Border";

bool setBorder(HWND window, COLORREF color) {
	return SUCCEEDED(DwmSetWindowAttribute(window, BORDER_COLOR_ATTRIBUTE, &color, sizeof(color)));
}

void restoreBorders() {
	EnumWindows(
	    [](HWND window, LPARAM) -> BOOL {
		    if (GetPropW(window, BORDER_PROP)) {
			    setBorder(window, COLOR_DEFAULT);
			    RemovePropW(window, BORDER_PROP);
		    }
		    return TRUE;
	    },
	    0
	);
}

void restoreBordersOnExit() {
	static auto connected = false; // NOLINT
	if (connected) return;
	connected = true;
	QObject::connect(qApp, &QCoreApplication::aboutToQuit, &restoreBorders);
}

} // namespace

bool HwndActions::activate(qint64 hwnd) {
	auto* window = toHwnd(hwnd);
	if (!IsWindow(window)) return false;

	if (IsIconic(window)) ShowWindow(window, SW_RESTORE);
	if (SetForegroundWindow(window)) return true;

	// Only the process with the last input event may take the foreground. An empty
	// input event makes this process that one.
	INPUT input {};
	input.type = INPUT_MOUSE;
	SendInput(1, &input, sizeof(input));
	return SetForegroundWindow(window) != 0;
}

bool HwndActions::close(qint64 hwnd) {
	auto* window = toHwnd(hwnd);
	return IsWindow(window) && PostMessageW(window, WM_CLOSE, 0, 0) != 0;
}

qint32 HwndActions::processId(qint64 hwnd) {
	DWORD pid = 0;
	auto* window = toHwnd(hwnd);
	if (IsWindow(window)) GetWindowThreadProcessId(window, &pid);
	return static_cast<qint32>(pid);
}

bool HwndActions::setOpacity(qint64 hwnd, qreal opacity) {
	auto* window = toHwnd(hwnd);
	if (!IsWindow(window)) return false;

	auto ex = GetWindowLongPtrW(window, GWL_EXSTYLE);
	auto ours = GetPropW(window, LAYERED_PROP) != nullptr;
	if ((ex & WS_EX_LAYERED) && !ours) return false;

	auto alpha = static_cast<BYTE>(qRound(qBound(0.0, opacity, 1.0) * 255));

	if (!ours) {
		if (alpha == 255) return true;
		if (!SetPropW(window, LAYERED_PROP, reinterpret_cast<HANDLE>(1))) return false; // NOLINT

		SetWindowLongPtrW(window, GWL_EXSTYLE, ex | WS_EX_LAYERED);
		if (!(GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_LAYERED)) {
			RemovePropW(window, LAYERED_PROP);
			return false;
		}

		restoreOnExit();
	}

	// Left layered at 255 instead of unlayered: toggling WS_EX_LAYERED on every focus change
	// makes flip model windows (Windows Terminal, browsers) flash.
	return SetLayeredWindowAttributes(window, 0, alpha, LWA_ALPHA) != 0;
}

bool HwndActions::setBorderColor(qint64 hwnd, const QColor& color) {
	auto* window = toHwnd(hwnd);
	if (!IsWindow(window)) return false;

	auto ref = color.alpha() == 0 ? COLOR_NONE : RGB(color.red(), color.green(), color.blue());
	if (!setBorder(window, ref)) return false;

	SetPropW(window, BORDER_PROP, reinterpret_cast<HANDLE>(1)); // NOLINT
	restoreBordersOnExit();
	return true;
}

bool HwndActions::resetBorderColor(qint64 hwnd) {
	auto* window = toHwnd(hwnd);
	if (!IsWindow(window)) return false;

	RemovePropW(window, BORDER_PROP);
	return setBorder(window, COLOR_DEFAULT);
}

} // namespace qs::windows
