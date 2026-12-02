#ifndef WP_PROG_NP_TROPHY_H
#define WP_PROG_NP_TROPHY_H

#include "wp_sdk.h"
#include <stdint.h>

namespace wp {

/* Welcome Park (NPWR02174) 13 trophies */
enum WpTrophyId {
	WP_TROPHY_WELCOME_PARK_MASTER = 0,
	WP_TROPHY_QUICK_TOUCH_STAGE_1 = 1,
	WP_TROPHY_QUICK_TOUCH_STAGE_2 = 2,
	WP_TROPHY_QUICK_TOUCH_STAGE_3 = 3,
	WP_TROPHY_DIGIT_CHASER        = 4,
	WP_TROPHY_SKATE_LOOP_500      = 5,
	WP_TROPHY_SKATE_LOOP_1000     = 6,
	WP_TROPHY_SNAP_SLIDE_7        = 7,
	WP_TROPHY_SNAP_SLIDE_8        = 8,
	WP_TROPHY_SNAP_SLIDE_15       = 9,
	WP_TROPHY_SNAP_SLIDE_MASTER   = 10,
	WP_TROPHY_LOOP_IT_PLAYER      = 11,
	WP_TROPHY_HELLO_FACE_FRIEND   = 12,
	WP_TROPHY_COUNT               = 13
};

class TrophySys {
public:
	TrophySys();
	~TrophySys();

	bool initialize();
	void finalize();
	void requestRefresh();
	void unlockTrophy(WpTrophyId trophyId);
	bool isUnlocked(WpTrophyId trophyId) const;
	uint32_t unlockedCount() const;

private:
	static int unlockThreadEntry(SceSize args, void *argp);
	static int queryThreadEntry(SceSize args, void *argp);

	bool mInitialized;
	int32_t mContext;
	int32_t mHandle;
	uint32_t mUnlockedMask;
	int32_t mPendingTrophyId;
	SceUID mWorkerThread;
	WpKernelLwMutexWork mLock;
};

TrophySys &getTrophySys();

} /* namespace wp */

#endif
