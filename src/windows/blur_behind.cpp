#include "blur_behind.hpp"
#include <algorithm>
#include <cmath>

#include <qcolor.h>
#include <qlist.h>
#include <qnamespace.h>
#include <qnumeric.h>
#include <qobject.h>
#include <qqmllist.h>
#include <qquickitem.h>
#include <qquickwindow.h>
#include <qrect.h>
#include <qregion.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "../core/region.hpp"
#include "../window/proxywindow.hpp"
#include "../window/windowinterface.hpp"
#include "backdrop.hpp"

namespace qs::windows {

namespace {

// Scales each edge rather than each rect, so touching rects still touch.
QRegion scaleRegion(const QRegion& region, qreal scale) {
	QRegion scaled;

	for (const auto& rect: region) {
		auto left = qRound(rect.left() * scale);
		auto top = qRound(rect.top() * scale);
		auto right = qRound((rect.right() + 1) * scale);
		auto bottom = qRound((rect.bottom() + 1) * scale);
		scaled += QRect(left, top, right - left, bottom - top);
	}

	return scaled;
}

// The region as rounded rects in device pixels, for a union of rects that each round all four
// corners alike. False for anything else, which is then drawn from its QRegion.
bool roundedRects(PendingRegion* region, qreal scale, QList<RoundedRect>& out) {
	if (region->mIntersection != Intersection::Combine) return false;

	if (!region->empty()) {
		auto radius = region->topLeftRadius();
		if (region->mShape != RegionShape::Rect || region->topRightRadius() != radius
		    || region->bottomLeftRadius() != radius || region->bottomRightRadius() != radius)
		{
			return false;
		}

		// As PendingRegion::build places it.
		QRect rect;
		if (auto* item = region->property("item").value<QQuickItem*>()) {
			auto origin = item->mapToScene(QPointF(0, 0));
			auto extent = item->mapToScene(QPointF(item->width(), item->height()));
			rect = QRect(
			    static_cast<int>(origin.x()),
			    static_cast<int>(origin.y()),
			    static_cast<int>(std::ceil(extent.x() - origin.x())),
			    static_cast<int>(std::ceil(extent.y() - origin.y()))
			);
		} else {
			rect = QRect(
			    region->property("x").toInt(),
			    region->property("y").toInt(),
			    region->property("width").toInt(),
			    region->property("height").toInt()
			);
		}

		if (!rect.isEmpty()) {
			// Edges as scaleRegion scales them, so the rects match the region.
			auto left = qRound(rect.left() * scale);
			auto top = qRound(rect.top() * scale);
			auto right = qRound((rect.right() + 1) * scale);
			auto bottom = qRound((rect.bottom() + 1) * scale);
			auto scaled = QRect(left, top, right - left, bottom - top);
			auto half = std::min(scaled.width(), scaled.height()) / 2.0;
			out.append({.rect = scaled, .radius = std::min(std::max(radius, 0) * scale, half)});
		}
	}

	auto children = region->regions();
	for (qsizetype i = 0; i < children.count(&children); i++) {
		if (!roundedRects(children.at(&children, i), scale, out)) return false;
	}

	return true;
}

} // namespace

BlurBehind* BlurBehind::qmlAttachedProperties(QObject* object) {
	auto* proxyWindow = qobject_cast<ProxyWindowBase*>(object);

	if (!proxyWindow) {
		if (auto* iface = qobject_cast<WindowInterface*>(object)) {
			proxyWindow = iface->proxyWindow();
		}
	}

	if (!proxyWindow) return nullptr;
	return new BlurBehind(proxyWindow);
}

BlurBehind::BlurBehind(ProxyWindowBase* window): QObject(window), proxyWindow(window) {
	QObject::connect(window, &ProxyWindowBase::windowConnected, this, &BlurBehind::onWindowConnected);
	QObject::connect(window, &ProxyWindowBase::polished, this, &BlurBehind::onWindowPolished);
	QObject::connect(window, &ProxyWindowBase::widthChanged, this, &BlurBehind::updateRegion);
	QObject::connect(window, &ProxyWindowBase::heightChanged, this, &BlurBehind::updateRegion);

	QObject::connect(
	    window,
	    &ProxyWindowBase::devicePixelRatioChanged,
	    this,
	    &BlurBehind::updateRegion
	);

	// Sent before the window's children, the region among them, are deleted.
	QObject::connect(window, &QObject::destroyed, this, &BlurBehind::onProxyWindowDestroyed);

	if (window->backingWindow()) {
		this->onWindowConnected();
	}
}

BlurBehind::~BlurBehind() {
	if (!this->mWindow) return;

	if (auto* backdrop = this->mWindow->findChild<BlurBackdrop*>(Qt::FindDirectChildrenOnly)) {
		backdrop->release(this);
	}
}

void BlurBehind::setRegion(PendingRegion* region) {
	if (region == this->mRegion) return;

	if (this->mRegion) {
		QObject::disconnect(this->mRegion, nullptr, this, nullptr);
	}

	this->mRegion = region;

	if (region) {
		QObject::connect(region, &QObject::destroyed, this, &BlurBehind::onRegionDestroyed);
		QObject::connect(region, &PendingRegion::changed, this, &BlurBehind::updateRegion);
	}

	this->updateRegion();
	emit this->regionChanged();
}

void BlurBehind::setRadius(qreal radius) {
	if (qFuzzyCompare(radius, this->mRadius)) return;
	this->mRadius = radius;
	this->updateRegion();
	emit this->radiusChanged();
}

void BlurBehind::setSaturation(qreal saturation) {
	if (qFuzzyCompare(saturation, this->mSaturation)) return;
	this->mSaturation = saturation;
	this->updateRegion();
	emit this->saturationChanged();
}

void BlurBehind::setXray(bool xray) {
	if (xray == this->mXray) return;
	this->mXray = xray;
	this->updateRegion();
	emit this->xrayChanged();
}

void BlurBehind::setTint(const QColor& tint) {
	if (tint == this->mTint) return;
	this->mTint = tint;
	this->updateRegion();
	emit this->tintChanged();
}

void BlurBehind::onRegionDestroyed() {
	this->mRegion = nullptr;
	this->updateRegion();
	emit this->regionChanged();
}

void BlurBehind::onProxyWindowDestroyed() { this->proxyWindow = nullptr; }

void BlurBehind::updateRegion() {
	if (!this->proxyWindow || !this->mWindow) return;

	this->pendingRegion = true;
	this->proxyWindow->schedulePolish();
}

void BlurBehind::onWindowPolished() {
	if (!this->pendingRegion || !this->mWindow) return;
	this->pendingRegion = false;
	auto* backdrop = this->mWindow->findChild<BlurBackdrop*>(Qt::FindDirectChildrenOnly);
	if (!this->mRegion && !backdrop) return;

	auto scale = this->mWindow->devicePixelRatio();

	QRegion region;
	QList<RoundedRect> rounded;
	if (this->mRegion) {
		region = this->mRegion->applyTo(QRect(0, 0, this->mWindow->width(), this->mWindow->height()));
		region = scaleRegion(region, scale);

		auto round = roundedRects(this->mRegion, scale, rounded)
		          && std::ranges::any_of(rounded, [](const auto& r) { return r.radius > 0; });
		if (!round) rounded.clear();
	}

	if (!backdrop) backdrop = BlurBackdrop::forWindow(this->mWindow);
	backdrop->claim(this);
	backdrop->setRadius(this->mRadius * scale);
	backdrop->setSaturation(this->mSaturation);
	backdrop->setXray(this->mXray);
	backdrop->setTint(this->mTint.rgba());
	backdrop->setRegion(region, rounded);
}

void BlurBehind::onWindowConnected() {
	this->mWindow = this->proxyWindow->backingWindow();
	this->updateRegion();
}

} // namespace qs::windows
