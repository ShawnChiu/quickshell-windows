#pragma once

#include <qwindow.h>

#include "../core/popupanchor.hpp"

// Places popups as xdg_positioner does, so configs land where they do on Wayland.
class WinPopupPositioner: public PopupPositioner {
public:
	void reposition(PopupAnchor* anchor, QWindow* window, bool onlyIfDirty = true) override;
};
