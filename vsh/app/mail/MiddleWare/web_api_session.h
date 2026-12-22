/* The requests to the message servers that one thread makes, one at a time. */
#ifndef MAIL_MIDDLEWARE_WEB_API_SESSION_H
#define MAIL_MIDDLEWARE_WEB_API_SESSION_H

#include <np/np_common.h>
#include <scetypes.h>
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

class WebApiRequest;

class WebApiSession : public HeapObj {
public:
	WebApiSession();
	virtual ~WebApiSession();

	void Term();
	int Init(const SceNpOnlineId *onlineId, int context);
	int Abort();

	/* the progress of a series of requests */
	void ResetProgress();
	void SetRequestCount(SceUInt16 count);
	SceUInt32 GetProgress(int isReceiving);

	bool m_initialized;		/* +0x04 */
	int m_context;			/* +0x08 */
	Mutex m_mutex;			/* +0x10 */
	WebApiRequest *m_request;	/* +0x38: the current one */
	SceNpOnlineId m_onlineId;	/* +0x3C */
	SceUInt16 m_requestIndex;	/* +0x50 */
	SceUInt16 m_requestCount;	/* +0x52 */
};

}

#endif
