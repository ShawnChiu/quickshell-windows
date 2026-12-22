#include "window_blur.hpp"
#include <algorithm>

#include <qcolor.h>
#include <qlist.h>
#include <qnamespace.h>
#include <qnumeric.h>
#include <qobject.h>
#include <qrect.h>
#include <qregion.h>
#include <qtmetamacros.h>
#include <qtypes.h>
#include <shellscalingapi.h>
#include <windows.h>

#include "backdrop.hpp"
#include "foreign_window.hpp"

namespace qs::windows {

namespace {

// The monitor's, not GetDpiForWindow's, which is 96 for a program that isn't DPI aware.
qreal windowScale(HWND hwnd) {
	UINT x = USER_DEFAULT_SCREEN_DPI;
	UINT y = USER_DEFAULT_SCREEN_DPI;
	GetDpiForMonitor(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), MDT_EFFECTIVE_DPI, &x, &y);
	return static_cast<qreal>(x) / USER_DEFAULT_SCREEN_DPI;
}

} // namespace

void WindowBlur::setWindow(qint64 window) {
	auto handle = static_cast<quintptr>(window);
	if (handle == this->handle) return;
	this->handle = handle;

	delete this->backdrop;
	if (handle != 0) this->backdrop = BlurBackdrop::forForeignWindow(handle, this);

	this->scheduleUpdate();
	emit this->windowChanged();
}

void WindowBlur::setCornerRadius(qreal cornerRadius) {
	if (qFuzzyCompare(cornerRadius, this->mCornerRadius)) return;
	this->mCornerRadius = cornerRadius;
	this->scheduleUpdate();
	emit this->cornerRadiusChanged();
}

void WindowBlur::setRadius(qreal radius) {
	if (qFuzzyCompare(radius, this->mRadius)) return;
	this->mRadius = radius;
	this->scheduleUpdate();
	emit this->radiusChanged();
}

void WindowBlur::setSaturation(qreal saturation) {
	if (qFuzzyCompare(saturation, this->mSaturation)) return;
	this->mSaturation = saturation;
	this->scheduleUpdate();
	emit this->saturationChanged();
}

void WindowBlur::setXray(bool xray) {
	if (xray == this->mXray) return;
	this->mXray = xray;
	this->scheduleUpdate();
	emit this->xrayChanged();
}

void WindowBlur::setTint(const QColor& tint) {
	if (tint == this->mTint) return;
	this->mTint = tint;
	this->scheduleUpdate();
	emit this->tintChanged();
}

void WindowBlur::onWindowChanged(quintptr hwnd) {
	if (hwnd == this->handle) this->scheduleUpdate();
}

void WindowBlur::onRestacked() { this->scheduleUpdate(); }

void WindowBlur::scheduleUpdate() {
	if (this->updateQueued || !this->backdrop) return;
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

void WindowBlur::update() {
	if (!this->backdrop) return;

	if (!windowShown(this->handle)) {
		this->backdrop->setRegion(QRegion());
		return;
	}

	auto* hwnd = reinterpret_cast<HWND>(this->handle); // NOLINT
	auto scale = windowScale(hwnd);

	RECT outer {};
	GetWindowRect(hwnd, &outer);
	auto frame = windowFrame(this->handle).translated(-outer.left, -outer.top);

	QList<RoundedRect> rounded;
	auto corner =
	    std::min(this->mCornerRadius * scale, std::min(frame.width(), frame.height()) / 2.0);
	if (corner > 0) rounded.append({.rect = frame, .radius = corner});

	this->backdrop->setRadius(this->mRadius * scale);
	this->backdrop->setSaturation(this->mSaturation);
	this->backdrop->setXray(this->mXray);
	this->backdrop->setTint(this->mTint.rgba());
	this->backdrop->setRegion(QRegion(frame), rounded);
	this->backdrop->sync();
}

} // namespace qs::windows
