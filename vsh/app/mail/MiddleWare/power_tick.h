/* Keeps the system from suspending while the middleware works, for a limited time. */
#ifndef MAIL_MIDDLEWARE_POWER_TICK_H
#define MAIL_MIDDLEWARE_POWER_TICK_H

#include <scetypes.h>
#include "mw_sync.h"

namespace msgmw {

class PowerTick {
public:
	PowerTick();
	~PowerTick();

	/* to be called now and then */
	void Tick();
	void Acquire();
	void Release();
	void SetDisabled(int disabled);
	/* starts the time limit anew */
	void Reset();

	Mutex m_mutex;			/* +0x00 */
	int m_count;			/* +0x28 */
	SceUInt64 m_elapsed;		/* +0x30: milliseconds */
	SceUInt64 m_next;		/* +0x38 */
	int m_disabled;			/* +0x40 */
};

}

#endif
