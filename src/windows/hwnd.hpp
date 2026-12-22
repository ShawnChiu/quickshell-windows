#pragma once

#include <qcolor.h>
#include <qobject.h>
#include <qqmlintegration.h>
#include <qtmetamacros.h>
#include <qtypes.h>

namespace qs::windows {

///! Actions on top level windows by handle.
/// Takes window handles (HWNDs) as numbers, as window managers such as komorebi report them.
class HwndActions: public QObject {
	Q_OBJECT;
	QML_NAMED_ELEMENT(Hwnd);
	QML_SINGLETON;

public:
	explicit HwndActions(QObject* parent = nullptr): QObject(parent) {}

	/// Restores the window if minimized and brings it to the foreground.
	/// Returns false if Windows refused, which it does unless this process received
	/// the last input event (a click on one of its windows does).
	Q_INVOKABLE static bool activate(qint64 hwnd);
	/// Asks the window to close (WM_CLOSE). It may refuse or prompt first.
	Q_INVOKABLE static bool close(qint64 hwnd);
	/// The id of the process that owns the window, or 0 if there is no such window.
	Q_INVOKABLE static qint32 processId(qint64 hwnd);
	/// Fades the whole window to `opacity`, from 0 to 1, as a layered window
	/// ([SetLayeredWindowAttributes]). A window faded once stays layered at 1, since making it
	/// layered again on the next fade makes some windows flash.
	///
	/// Returns false for a window that is layered by its own program, which then draws its own
	/// alpha, and for one Windows refuses, such as a window of an elevated program. Faded windows
	/// are restored when Quickshell exits. A window a crashed instance left faded is still
	/// recognized, so it can be faded or set back to 1.
	///
	/// [SetLayeredWindowAttributes]: https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setlayeredwindowattributes
	Q_INVOKABLE static bool setOpacity(qint64 hwnd, qreal opacity);
	/// Colours the border Windows 11 draws round the window ([DWMWA_BORDER_COLOR]), as window
	/// managers draw a focus ring. The colour is drawn opaque; a fully transparent one removes
	/// the border. The border is antialiased, follows the window's corners and moves with it.
	///
	/// Returns false if Windows refused, as it does for a window of an elevated program unless
	/// Quickshell is elevated too, and before Windows 11. Borders are given back to Windows when
	/// Quickshell exits, or by @@resetBorderColor.
	///
	/// [DWMWA_BORDER_COLOR]: https://learn.microsoft.com/windows/win32/api/dwmapi/ne-dwmapi-dwmwindowattribute
	Q_INVOKABLE static bool setBorderColor(qint64 hwnd, const QColor& color);
	/// Gives the window's border back to Windows (DWMWA_COLOR_DEFAULT).
	Q_INVOKABLE static bool resetBorderColor(qint64 hwnd);
};

} // namespace qs::windows
