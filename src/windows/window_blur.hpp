#pragma once

#include <qcolor.h>
#include <qobject.h>
#include <qpointer.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>
#include <qtypes.h>

#include "backdrop.hpp"
#include "foreign_window.hpp"

namespace qs::windows {

///! Blur behind another program's window.
/// Blurs what is behind a top level window of another program, as @@BlurBehind does for
/// Quickshell's own. The blur stays directly below the window as it moves, resizes, hides or is
/// raised, so with @@xray a translucent window shows the blurred wallpaper and none of the
/// windows it covers.
///
/// It falls back to a solid colour when @@BlurBehind does.
///
/// #### Example
/// ```qml
/// Variants {
///   model: [someHwnd, otherHwnd]
///
///   WindowBlur {
///     required property var modelData
///     window: modelData
///     cornerRadius: 8
///     xray: true
///   }
/// }
/// ```
class WindowBlur
    : public QObject
    , private WindowListener {
	Q_OBJECT;
	QML_ELEMENT;
	// clang-format off
	/// Handle (HWND) of the window to blur behind, as a number. 0 for none.
	Q_PROPERTY(qint64 window READ window WRITE setWindow NOTIFY windowChanged);
	/// Radius of the blur's corners in logical pixels. Windows 11 rounds windows by 8.
	/// Defaults to 0.
	Q_PROPERTY(qreal cornerRadius READ cornerRadius WRITE setCornerRadius NOTIFY cornerRadiusChanged);
	/// Standard deviation of the blur in logical pixels. Defaults to 30.
	Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged);
	/// Saturation applied after the blur, 1 leaves colours as they are. Defaults to 1.25.
	Q_PROPERTY(qreal saturation READ saturation WRITE setSaturation NOTIFY saturationChanged);
	/// See @@BlurBehind.xray. Defaults to false.
	Q_PROPERTY(bool xray READ xray WRITE setXray NOTIFY xrayChanged);
	/// See @@BlurBehind.tint. Defaults to transparent.
	Q_PROPERTY(QColor tint READ tint WRITE setTint NOTIFY tintChanged);
	// clang-format on

public:
	explicit WindowBlur(QObject* parent = nullptr): QObject(parent) {}

	[[nodiscard]] qint64 window() const { return static_cast<qint64>(this->handle); }
	void setWindow(qint64 window);

	[[nodiscard]] qreal cornerRadius() const { return this->mCornerRadius; }
	void setCornerRadius(qreal cornerRadius);

	[[nodiscard]] qreal radius() const { return this->mRadius; }
	void setRadius(qreal radius);

	[[nodiscard]] qreal saturation() const { return this->mSaturation; }
	void setSaturation(qreal saturation);

	[[nodiscard]] bool xray() const { return this->mXray; }
	void setXray(bool xray);

	[[nodiscard]] QColor tint() const { return this->mTint; }
	void setTint(const QColor& tint);

signals:
	void windowChanged();
	void cornerRadiusChanged();
	void radiusChanged();
	void saturationChanged();
	void xrayChanged();
	void tintChanged();

private:
	void onWindowChanged(quintptr hwnd) override;
	void onRestacked() override;
	void scheduleUpdate();
	void update();

	quintptr handle = 0;
	qreal mCornerRadius = 0;
	qreal mRadius = 30;
	qreal mSaturation = 1.25;
	bool mXray = false;
	QColor mTint = Qt::transparent;

	QPointer<BlurBackdrop> backdrop;
	bool updateQueued = false;
};

} // namespace qs::windows
