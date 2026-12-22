#include "window_rects.hpp"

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
#include "foreign_window.hpp"

namespace qs::windows {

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

void WindowRects::onWindowChanged(quintptr hwnd) {
	if (this->handles.contains(hwnd)) this->scheduleUpdate();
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
			if (!windowShown(handle)) continue;

			auto frame = windowFrame(handle);
			rects.append(QRectF(
			    static_cast<qreal>(frame.left() - info.rcMonitor.left) / scale,
			    static_cast<qreal>(frame.top() - info.rcMonitor.top) / scale,
			    static_cast<qreal>(frame.width()) / scale,
			    static_cast<qreal>(frame.height()) / scale
			));
		}
	}

	if (rects == this->mRects) return;
	this->mRects = rects;
	emit this->rectsChanged();
}

} // namespace qs::windows
