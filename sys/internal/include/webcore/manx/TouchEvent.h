#ifndef MANX_TOUCH_EVENT_H
#define MANX_TOUCH_EVENT_H

#include <manx/DataTypes.h>

namespace Manx {

struct TouchPoint {
	enum State {
		StateUndefined  = 0,
		StateReleased   = 1,
		StatePressed    = 2,
		StateMoved      = 3,
		StateStationary = 4,
		StateCancelled  = 5,
	};

	TouchPoint()
		: id(0)
		, state(StateUndefined)
	{
		screenPosition.x = 0;
		screenPosition.y = 0;
		position.x = 0;
		position.y = 0;
	}

	int id;
	State state;
	Point screenPosition;
	Point position;
};

struct TouchEvent {
	static const int MaxTouchPoints = 16;

	TouchEvent()
		: touchPointsLength(0)
	{
	}

	int touchPointsLength;
	TouchPoint touchPoints[MaxTouchPoints];
};

} // namespace Manx

#endif /* MANX_TOUCH_EVENT_H */
