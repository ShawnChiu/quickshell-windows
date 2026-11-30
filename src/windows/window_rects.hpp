#pragma once

#include <qlist.h>
#include <qobject.h>
#include <qpointer.h>
#include <qqmlintegration.h>
#include <qrect.h>
#include <qtmetamacros.h>
#include <qtypes.h>
#include <qvariant.h>

#include "../core/qmlscreen.hpp"

namespace qs::windows {

///! Where top level windows of other programs are on a screen.
/// Follows the windows in @@windows as they move, resize, show, hide, minimize or close, through
/// [SetWinEventHook], so a window manager's animation is followed frame by frame. Changes that
/// arrive together are applied once.
///
/// Rects are the visible frame ([DWMWA_EXTENDED_FRAME_BOUNDS]), in the logical pixels of
/// @@screen and relative to its top left corner, as a @@Quickshell.PanelWindow covering the
/// screen places its content. A window that is minimized, hidden or cloaked has no rect.
///
/// #### Example
/// ```qml
/// PanelWindow {
///   id: root
///   anchors { left: true; right: true; top: true; bottom: true }
///
///   WindowRects {
///     id: tracked
///     screen: root.screen
///     windows: [someHwnd, otherHwnd]
///   }
///
///   Repeater {
///     model: tracked.rects
///     Rectangle {
///       required property rect modelData
///       x: modelData.x; y: modelData.y
///       width: modelData.width; height: modelData.height
///     }
///   }
/// }
/// ```
///
/// [SetWinEventHook]: https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setwineventhook
/// [DWMWA_EXTENDED_FRAME_BOUNDS]: https://learn.microsoft.com/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute
class WindowRects: public QObject {
	Q_OBJECT;
	QML_ELEMENT;
	// clang-format off
	/// Window handles (HWNDs) to follow, as numbers.
	Q_PROPERTY(QVariantList windows READ windows WRITE setWindows NOTIFY windowsChanged);
	/// The screen @@rects are relative to.
	Q_PROPERTY(QuickshellScreenInfo* screen READ screen WRITE setScreen NOTIFY screenChanged);
	/// The rects of the windows in @@windows that are shown, in the same order.
	Q_PROPERTY(QList<QRectF> rects READ rects NOTIFY rectsChanged);
	// clang-format on

public:
	explicit WindowRects(QObject* parent = nullptr);
	~WindowRects() override;
	Q_DISABLE_COPY_MOVE(WindowRects);

	[[nodiscard]] QVariantList windows() const { return this->mWindows; }
	void setWindows(const QVariantList& windows);

	[[nodiscard]] QuickshellScreenInfo* screen() const { return this->mScreen; }
	void setScreen(QuickshellScreenInfo* screen);

	[[nodiscard]] QList<QRectF> rects() const { return this->mRects; }

	[[nodiscard]] bool tracks(quintptr hwnd) const { return this->handles.contains(hwnd); }
	void scheduleUpdate();

signals:
	void windowsChanged();
	void screenChanged();
	void rectsChanged();

private:
	void update();

	QVariantList mWindows;
	QList<quintptr> handles;
	QPointer<QuickshellScreenInfo> mScreen;
	QList<QRectF> mRects;
	bool updateQueued = false;
};

} // namespace qs::windows
