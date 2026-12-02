/*
 * AutoLocationTrigger: SceTriggerUtil periodic wakeup registration for
 * SceNearAutoLocation (NPXS10024).
 */
#ifndef NEAR_AUTO_LOCATION_TRIGGER_UTIL_H
#define NEAR_AUTO_LOCATION_TRIGGER_UTIL_H

#include <scetypes.h>

class AutoLocationTrigger {
public:
	int GetInterval();
	int GetFlag();
	int Register(int flag, int interval);
	bool IsEnabled();
};

#endif /* NEAR_AUTO_LOCATION_TRIGGER_UTIL_H */
