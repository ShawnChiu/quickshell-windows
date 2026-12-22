#pragma once

#include <qrect.h>
#include <qtclasshelpermacros.h>
#include <qtypes.h>

namespace qs::windows {

// Told about other programs' top level windows through SetWinEventHook. The hooks are
// installed while any listener exists.
class WindowListener {
public:
	WindowListener();
	virtual ~WindowListener();
	Q_DISABLE_COPY_MOVE(WindowListener);

	// The window moved, resized, showed, hid, minimized, cloaked or closed.
	virtual void onWindowChanged(quintptr hwnd) = 0;
};

// False for a window that is hidden, minimized, cloaked or gone.
bool windowShown(quintptr handle);
// The visible frame in physical pixels, without the invisible resize borders that
// GetWindowRect includes.
QRect windowFrame(quintptr handle);

} // namespace qs::windows
