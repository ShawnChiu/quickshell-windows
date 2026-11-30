#include "popup_positioner.hpp"
#include <algorithm>
#include <utility>

#include <qlogging.h>
#include <qrect.h>
#include <qscreen.h>
#include <qsize.h>
#include <qtypes.h>
#include <qwindow.h>

#include "../core/popupanchor.hpp"
#include "../core/types.hpp"

namespace {

// Where an anchor edge or gravity puts things along one axis: before (left or top), after
// (right or bottom), or centred when neither is set.
enum class Side : quint8 { Before, After, Centre };

Side side(Edges::Flags flags, Edges::Enum before, Edges::Enum after) {
	if (flags.testFlag(before)) return Side::Before;
	if (flags.testFlag(after)) return Side::After;
	return Side::Centre;
}

Side flipped(Side s) {
	return s == Side::Before ? Side::After : s == Side::After ? Side::Before : Side::Centre;
}

// The anchor rect's far edge is start + size, not QRect::right() / bottom().
int anchorPoint(int start, int size, Side edge) {
	return edge == Side::Before ? start : edge == Side::After ? start + size : start + size / 2;
}

int placeAt(int anchor, int size, Side gravity) {
	return gravity == Side::Before ? anchor - size
	     : gravity == Side::After  ? anchor
	                               : anchor - size / 2;
}

struct Axis {
	int rectStart;
	int rectSize;
	int size;
	int screenStart;
	int screenEnd;
	Side edge;
	Side gravity;

	[[nodiscard]] int place(Side edge, Side gravity) const {
		return placeAt(anchorPoint(this->rectStart, this->rectSize, edge), this->size, gravity);
	}

	[[nodiscard]] int visible(int pos) const {
		return std::min(pos + this->size, this->screenEnd) - std::max(pos, this->screenStart);
	}

	[[nodiscard]] std::pair<int, int> adjust(bool flip, bool slide, bool resize) const {
		auto pos = this->place(this->edge, this->gravity);

		auto overflows = (this->gravity == Side::Before && pos < this->screenStart)
		              || (this->gravity == Side::After && pos + this->size > this->screenEnd);

		if (flip && overflows) {
			auto flippedPos = this->place(flipped(this->edge), flipped(this->gravity));
			if (this->visible(flippedPos) > this->visible(pos)) pos = flippedPos;
		}

		if (slide) {
			if (pos + this->size > this->screenEnd) pos = this->screenEnd - this->size;
			pos = std::max(pos, this->screenStart);
		}

		auto size = this->size;
		if (resize) {
			auto end = std::min(pos + size, this->screenEnd);
			pos = std::max(pos, this->screenStart);
			size = end - pos;
		}

		return {pos, size};
	}
};

} // namespace

void WinPopupPositioner::reposition(PopupAnchor* anchor, QWindow* window, bool onlyIfDirty) {
	auto* parentWindow = window->transientParent();
	if (!parentWindow) {
		qFatal() << "Cannot reposition popup that does not have a transient parent.";
	}

	auto parentGeometry = parentWindow->geometry();
	auto windowSize = window->geometry().size();

	anchor->updateAnchor();
	anchor->updatePlacement(parentGeometry.topLeft(), windowSize);

	if (onlyIfDirty && !anchor->isDirty()) return;
	anchor->markClean();

	auto adjustment = anchor->adjustment();
	auto screen = parentWindow->screen()->geometry();
	auto rect = anchor->windowRect().translated(parentGeometry.topLeft());
	auto edges = anchor->edges();
	auto gravity = anchor->gravity();

	auto horizontal = Axis {
	    .rectStart = rect.x(),
	    .rectSize = rect.width(),
	    .size = windowSize.width(),
	    .screenStart = screen.x(),
	    .screenEnd = screen.x() + screen.width(),
	    .edge = side(edges, Edges::Left, Edges::Right),
	    .gravity = side(gravity, Edges::Left, Edges::Right),
	};

	auto vertical = Axis {
	    .rectStart = rect.y(),
	    .rectSize = rect.height(),
	    .size = windowSize.height(),
	    .screenStart = screen.y(),
	    .screenEnd = screen.y() + screen.height(),
	    .edge = side(edges, Edges::Top, Edges::Bottom),
	    .gravity = side(gravity, Edges::Top, Edges::Bottom),
	};

	auto [x, width] = horizontal.adjust(
	    adjustment.testFlag(PopupAdjustment::FlipX),
	    adjustment.testFlag(PopupAdjustment::SlideX),
	    adjustment.testFlag(PopupAdjustment::ResizeX)
	);

	auto [y, height] = vertical.adjust(
	    adjustment.testFlag(PopupAdjustment::FlipY),
	    adjustment.testFlag(PopupAdjustment::SlideY),
	    adjustment.testFlag(PopupAdjustment::ResizeY)
	);

	window->setGeometry({x, y, width, height});
}
