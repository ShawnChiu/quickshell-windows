#include "window_rects.hpp"

#include <dwmapi.h>
#include <qcontainerfwd.h>
#include <qlist.h>
#include <qnamespace.h>
#include <qobject.h>
#include <qrect.h>
#include <qscreen.h>
#include <qscreen_platform.h>
#include <qtmetamacros.h>
#include <qtypes.h>
#include <qvariant.h>
#include <windows.h>

#include "../core/qmlscreen.hpp"

namespace qs::windows {

namespace {

// One pair of hooks for every tracker in the process, installed while any tracker exists.
QList<WindowRects*>& trackers() {
	static QList<WindowRects*> list; // NOLINT
	return list;
}

HWINEVENTHOOK objectHook = nullptr;   // NOLINT
HWINEVENTHOOK minimizeHook = nullptr; // NOLINT

void CALLBACK onWinEvent(
    HWINEVENTHOOK /*hook*/,
    DWORD /*event*/,
    HWND hwnd,
    LONG idObject,
    LONG idChild,
    DWORD /*thread*/,
    DWORD /*time*/
) {
	if (idObject != OBJID_WINDOW || idChild != CHILDID_SELF || !hwnd) return;

	auto handle = reinterpret_cast<quintptr>(hwnd); // NOLINT
	for (auto* tracker: trackers()) {
		if (tracker->tracks(handle)) tracker->scheduleUpdate();
	}
}

void installHooks() {
	if (objectHook) return;

	// EVENT_OBJECT_DESTROY through EVENT_OBJECT_UNCLOAKED covers show, hide, location changes
	// and cloaking. Out of context, so the callback runs on this thread's message loop.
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

bool shown(HWND hwnd) {
	if (!IsWindow(hwnd) || !IsWindowVisible(hwnd) || IsIconic(hwnd)) return false;

	DWORD cloaked = 0;
	DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
	return cloaked == 0;
}

// GetWindowRect includes the invisible resize borders around a Windows 10+ frame.
RECT frameBounds(HWND hwnd) {
	RECT rect {};
	if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rect, sizeof(rect)))) {
		GetWindowRect(hwnd, &rect);
	}
	return rect;
}

} // namespace

WindowRects::WindowRects(QObject* parent): QObject(parent) {
	if (trackers().isEmpty()) installHooks();
	trackers().append(this);
}

WindowRects::~WindowRects() {
	trackers().removeOne(this);
	if (trackers().isEmpty()) removeHooks();
}

void WindowRects::setWindows(const QVariantList& windows) {
	if (windows == this->mWindows) return;
	this->mWindows = windows;

	this->handles.clear();
	for (const auto& window: windows) {
		this->handles.append(static_cast<quintptr>(window.toLongLong()));
	}

	emit this->windowsChanged();
	this->scheduleUpdate();
}

void WindowRects::setScreen(QuickshellScreenInfo* screen) {
	if (screen == this->mScreen) return;

	if (this->mScreen && this->mScreen->screen) {
		QObject::disconnect(this->mScreen->screen, nullptr, this, nullptr);
	}

	this->mScreen = screen;

	if (screen && screen->screen) {
		QObject::connect(screen->screen, &QScreen::geometryChanged, this, &WindowRects::scheduleUpdate);
		QObject::connect(
		    screen->screen,
		    &QScreen::logicalDotsPerInchChanged,
		    this,
		    &WindowRects::scheduleUpdate
		);
	}

	emit this->screenChanged();
	this->scheduleUpdate();
}

void WindowRects::scheduleUpdate() {
	if (this->updateQueued) return;
	this->updateQueued = true;

	QMetaObject::invokeMethod(
	    this,
	    [this]() {
		    this->updateQueued = false;
		    this->update();
	    },
	    Qt::QueuedConnection
	);
}

void WindowRects::update() {
	QList<QRectF> rects;

	auto* qscreen = this->mScreen ? this->mScreen->screen : nullptr;
	auto* native = qscreen ? qscreen->nativeInterface<QNativeInterface::QWindowsScreen>() : nullptr;
	auto info = MONITORINFO {};
	info.cbSize = sizeof(MONITORINFO);

	if (native && GetMonitorInfoW(native->handle(), &info)) {
		auto scale = qscreen->devicePixelRatio();

		for (auto handle: this->handles) {
			auto* hwnd = reinterpret_cast<HWND>(handle); // NOLINT
			if (!shown(hwnd)) continue;

			auto rect = frameBounds(hwnd);
			rects.append(QRectF(
			    static_cast<qreal>(rect.left - info.rcMonitor.left) / scale,
			    static_cast<qreal>(rect.top - info.rcMonitor.top) / scale,
			    static_cast<qreal>(rect.right - rect.left) / scale,
			    static_cast<qreal>(rect.bottom - rect.top) / scale
			));
		}
	}

	if (rects == this->mRects) return;
	this->mRects = rects;
	emit this->rectsChanged();
}

} // namespace qs::windows
