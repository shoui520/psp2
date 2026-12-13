/*
 * tel_reg_job_queue.h: the plugin's one job queue ("SceTelRegJobQueue"), shared by the
 * GUI pages and actions through static calls under a mutex.
 */
#ifndef TEL_REG_JOB_QUEUE_H
#define TEL_REG_JOB_QUEUE_H

#include <common/shared_ptr.h>
#include <job/job.h>
#include "plugins.h"

namespace telephony {
namespace reg {
namespace gui {

class TelRegJobQueue {
public:
	enum {
		ERROR_NOT_INITIALIZED = -2136014847,	/* 0x80AF0001 */
		ERROR_NO_MEMORY = -2136014814		/* 0x80AF0022 */
	};

	static TelephonyResult Initialize();
	static TelephonyResult Terminate();
	static TelephonyResult Enqueue(paf::common::SharedPtr<paf::job::JobItem> &item);
	static TelephonyResult CancelAll();
	static paf::job::JobQueue *GetJobQueue();
};

} /* namespace gui */
} /* namespace reg */
} /* namespace telephony */

#endif /* TEL_REG_JOB_QUEUE_H */
