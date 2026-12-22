#include "foreign_window.hpp"

#include <dwmapi.h>
#include <qlist.h>
#include <qrect.h>
#include <qtypes.h>
#include <windows.h>

namespace qs::windows {

namespace {

QList<WindowListener*>& listeners() {
	static QList<WindowListener*> list; // NOLINT
	return list;
}

HWINEVENTHOOK objectHook = nullptr;   // NOLINT
HWINEVENTHOOK minimizeHook = nullptr; // NOLINT

void CALLBACK onWinEvent(
    HWINEVENTHOOK /*hook*/,
    DWORD event,
    HWND hwnd,
    LONG idObject,
    LONG idChild,
    DWORD /*thread*/,
    DWORD /*time*/
) {
	if (idChild != CHILDID_SELF || !hwnd) return;

	// Sent for the desktop, the parent of every top level window.
	if (event == EVENT_OBJECT_REORDER && hwnd == GetDesktopWindow()) {
		for (auto* listener: listeners()) listener->onRestacked();
		return;
	}

	if (idObject != OBJID_WINDOW) return;

	auto handle = reinterpret_cast<quintptr>(hwnd); // NOLINT
	for (auto* listener: listeners()) listener->onWindowChanged(handle);
}

void installHooks() {
	if (objectHook) return;

	// EVENT_OBJECT_DESTROY through EVENT_OBJECT_UNCLOAKED covers show, hide, restacking, location
	// changes and cloaking. Out of context, so the callback runs on this thread's message loop.
	objectHook = SetWinEventHook(
	    EVENT_OBJECT_DESTROY,
	    EVENT_OBJECT_UNCLOAKED,
	    nullptr,
	    onWinEvent,
	    0,
	    0,
	    WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
	);

	minimizeHook = SetWinEventHook(
	    EVENT_SYSTEM_MINIMIZESTART,
	    EVENT_SYSTEM_MINIMIZEEND,
	    nullptr,
	    onWinEvent,
	    0,
	    0,
	    WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS
	);
}

void removeHooks() {
	if (objectHook) UnhookWinEvent(objectHook);
	if (minimizeHook) UnhookWinEvent(minimizeHook);
	objectHook = nullptr;
	minimizeHook = nullptr;
}

} // namespace

WindowListener::WindowListener() {
	if (listeners().isEmpty()) installHooks();
	listeners().append(this);
}

WindowListener::~WindowListener() {
	listeners().removeOne(this);
	if (listeners().isEmpty()) removeHooks();
}

bool windowShown(quintptr handle) {
	auto* hwnd = reinterpret_cast<HWND>(handle); // NOLINT
	if (!IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd)) return false;

	DWORD cloaked = 0;
	DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
	return cloaked == 0;
}

QRect windowFrame(quintptr handle) {
	auto* hwnd = reinterpret_cast<HWND>(handle); // NOLINT

	RECT rect {};
	if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect)))) {
		GetWindowRect(hwnd, &rect);
	}

	return {rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top};
}

} // namespace qs::windows
