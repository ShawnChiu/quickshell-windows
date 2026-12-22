#pragma once

#include <memory>

#include <qcoreevent.h>
#include <qlist.h>
#include <qobject.h>
#include <qpointer.h>
#include <qregion.h>
#include <qrgb.h>
#include <qtmetamacros.h>
#include <qtypes.h>
#include <qwindow.h>

namespace qs::windows {

// A rounded rect of a backdrop's region in device pixels, drawn antialiased.
struct RoundedRect {
	QRect rect;
	qreal radius = 0;

	bool operator==(const RoundedRect& other) const = default;
};

// A window of its own, kept just below its target, that blurs what is behind the region with
// Windows.UI.Composition. A Qt window can't host the blur: Qt composes it with
// DirectComposition, which leaves no room for a visual under its content, and the accent policy
// blur (SetWindowCompositionAttribute) always covers the whole window.
//
// The backdrop of a Qt window is its child, so it survives reloads that reuse the window.
class BlurBackdrop: public QObject {
	Q_OBJECT;

public:
	~BlurBackdrop() override;
	Q_DISABLE_COPY_MOVE(BlurBackdrop);

	// Finds or creates the backdrop of the window.
	static BlurBackdrop* forWindow(QWindow* window);
	// Creates a backdrop below another program's window, whose changes aren't seen here: call
	// sync() on them.
	static BlurBackdrop* forForeignWindow(quintptr hwnd, QObject* parent);

	// The region in device pixels, relative to the window. Empty hides the backdrop.
	// `rounded`, when not empty, is the same region as rounded rects, and is drawn in its place
	// so round corners are antialiased instead of stepped.
	void setRegion(const QRegion& region, const QList<RoundedRect>& rounded = {});
	// Standard deviation of the blur in device pixels.
	void setRadius(qreal radius);
	void setSaturation(qreal saturation);
	// Shows the monitor's blurred wallpaper (WallpaperBlurService) instead of blurring what is
	// behind. Radius and saturation are then the wallpaper's.
	void setXray(bool xray);
	// Unpremultiplied, laid over the xray blur. Unused without xray.
	void setTint(QRgb tint);

	// Keeps the backdrop until the owner releases it. A reload claims it again before the
	// release takes effect, so the blur stays up across the reload.
	void claim(QObject* owner);
	void release(QObject* owner);

	// Follows the target's position, stacking and visibility.
	void sync();
	void updateEffects();

	bool eventFilter(QObject* watched, QEvent* event) override;

	// Win32 and composition state, see backdrop.cpp.
	struct Native;

private:
	explicit BlurBackdrop(QObject* parent);

	void onSurfaceCreated();
	void onSurfaceDestroyed();
	void ensureCreated();
	void updateShape();
	void updateBrush();
	void updateXrayOffset();
	void retainTint();

	// Null for another program's window.
	QWindow* window = nullptr;
	QPointer<QObject> owner;
	QRegion region;
	QList<RoundedRect> rounded;
	qreal radius = 0;
	qreal saturation = 1;
	bool xray = false;
	QRgb tint = 0;
	// The tint retained from WallpaperBlurService.
	QRgb retainedTint = 0;

	std::unique_ptr<Native> native;
};

} // namespace qs::windows
