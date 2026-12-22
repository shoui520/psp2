/* The thread that sends messages. */
#ifndef MAIL_MIDDLEWARE_SEND_MANAGER_H
#define MAIL_MIDDLEWARE_SEND_MANAGER_H

#include <scetypes.h>
#include <std/list>
#include <thread/thread.h>
#include "cancel_entry.h"
#include "command_request.h"
#include "event_manager.h"
#include "mw_sync.h"
#include "mw_types.h"
#include "send_param.h"
#include "web_api_session.h"

namespace msgmw {

class UserSession;

/* a request in the queue */
class SendTask : public RefObj, public HeapObj {
public:
	explicit SendTask(IntrusivePtr<CommandRequest> request) :
		m_request(request), m_canceled(false), m_running(false), m_id(0), m_retryCount(0)
	{
	}
	virtual ~SendTask() {}

	IntrusivePtr<CommandRequest> m_request;		/* +0x0C */
	bool m_canceled;				/* +0x10 */
	bool m_running;					/* +0x11 */
	int m_id;					/* +0x14 */
	int m_retryCount;				/* +0x18 */
};

class SendManager : public EventListener, public paf::thread::Thread, public HeapObj {
public:
	typedef paf::list<IntrusivePtr<SendTask> > TaskList;

	explicit SendManager(UserSession *session);
	virtual ~SendManager();

	int Init();
	void Term();
	void CancelAll();
	void Push(IntrusivePtr<CommandRequest> request);

	/* forgets the message that could not be sent */
	int DiscardUnsent();

	virtual int OnEvent(IntrusivePtr<Event> event);
	virtual void EntryFunction();

	int Send(const SendParam *param, const paf::string &onlineId, int flags, SendResult *result);
	/* the message that could not be sent */
	int LoadUnsent(SendParam *param);
	int Resend(const paf::string &onlineId, SendResult *result);
	int StoreUnsent(const SendParam *param, const paf::string &onlineId);

	UserSession *m_session;				/* +0x18 */
	WebApiSession m_webApi;				/* +0x20 */
	TaskList m_tasks;				/* +0x78 */
	Mutex m_taskMutex;				/* +0x88 */
	Semaphore m_taskSemaphore;			/* +0xB0 */
	Mutex m_cancelMutex;				/* +0xC0 */
	CancelList m_canceled;				/* +0xE8 */
	Mutex m_functionMutex;				/* +0xF8 */
};

}

#endif
