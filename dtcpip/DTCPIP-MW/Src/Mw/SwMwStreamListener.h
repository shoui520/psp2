/*
 * The listener a stream registers with its reader (SwMwSinkStream.h, SwMwMoveSinkStream.h):
 * the interfaces the SdiBuffer reports the reader's events through.
 */

#pragma once

#include <scetypes.h>

/* the reader's notification interfaces, the SdiBuffer's callbacks into the middleware.
 * The observer is the listener's virtual base; neither carries data. The listener's
 * methods are named from the middleware's handlers ("detected EEMI", "TransitToDiscardStream",
 * "KeyBeingExpired"); every slot is empty until a stream's event overrides it. */
class SwMwEventObserver {
public:
	SwMwEventObserver();
	virtual ~SwMwEventObserver();
	virtual void onNotifyBase(const char *device, double value, int *flags) {}
};

class SwMwStreamListener : public virtual SwMwEventObserver {
public:
	virtual ~SwMwStreamListener() {}
	virtual void onTxEvent() {}
	virtual void onEmiChange(SceUInt32 emi) {}
	virtual void onEemi(int eemi, int cci, unsigned char retention) {}
	virtual void onTransitToDiscardStream(unsigned char reason) {}
	virtual void onKeyBeingExpired() {}
};
