#ifndef TEL_SET_JOB_QUEUE_H
#define TEL_SET_JOB_QUEUE_H

#include <common/shared_ptr.h>
#include <job/job.h>

namespace telephony {
namespace settings {

class TelSetJobQueue {
public:
	static int Initialize();
	static int Terminate();
	static int Enqueue(paf::common::SharedPtr<paf::job::JobItem> &item);
};

} /* namespace settings */
} /* namespace telephony */

#endif /* TEL_SET_JOB_QUEUE_H */
