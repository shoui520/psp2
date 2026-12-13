/*
 * tel_sync_object.h: waits for the answer of an asynchronous telephony service call
 * ("SceTelSyncObject"). The caller names the events that answer it and what each
 * one means; the service's event handler hands every event to OnEvent.
 */
#ifndef TEL_SYNC_OBJECT_H
#define TEL_SYNC_OBJECT_H

#include "tel_common.h"
#include "tel_event_cond.h"

namespace telephony {
namespace gui {
namespace common {

/* an event that answers a call, and the result the call then has */
struct TelSyncObjectAnswer {
	enum {
		/* the result is the event's argument */
		RESULT_EVENT_ARG = 100,
		/* the result is the event's result */
		RESULT_EVENT_RESULT = 101
	};

	int m_eventId;
	int m_result;
};

/* the answer was no single event */
#define TEL_SYNC_OBJECT_ERR_NO_ANSWER	(-2146424319)	/* 0x80102A01 */

class TelSyncObjectInterface {
public:
	virtual ~TelSyncObjectInterface() = 0;
	virtual TelephonyResult Wait(int timeout, const TelSyncObjectAnswer *answers,
				     SceUInt32 answerCount) = 0;
	virtual void OnEvent(const TelEventInfo &event) = 0;
	virtual void Cancel() = 0;
};

inline TelSyncObjectInterface::~TelSyncObjectInterface() {}

class TelSyncObject : public TelSyncObjectInterface {
public:
	TelSyncObject();
	virtual ~TelSyncObject();
	virtual TelephonyResult Wait(int timeout, const TelSyncObjectAnswer *answers,
				     SceUInt32 answerCount);
	virtual void OnEvent(const TelEventInfo &event);
	virtual void Cancel();

private:
	paf::thread::Mutex m_mutex;
	TelEventCond m_cond;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_SYNC_OBJECT_H */
