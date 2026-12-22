/* The thread that brings messages from the servers to the database. */
#ifndef MAIL_MIDDLEWARE_RECEIVE_MANAGER_H
#define MAIL_MIDDLEWARE_RECEIVE_MANAGER_H

#include <scetypes.h>
#include <std/list>
#include <std/string>
#include <thread/thread.h>
#include "cancel_entry.h"
#include "command_request.h"
#include "event_manager.h"
#include "mw_sync.h"
#include "mw_types.h"
#include "send_param.h"
#include "sync_status.h"
#include "web_api_session.h"

namespace msgmw {

class UserSession;

/* a request in the queue, with those that want the same */
class ReceiveTask : public RefObj, public HeapObj {
public:
	explicit ReceiveTask(IntrusivePtr<CommandRequest> request) :
		m_request(request), m_canceled(false), m_running(false), m_id(0)
	{
	}
	virtual ~ReceiveTask() {}

	IntrusivePtr<CommandRequest> m_request;			/* +0x0C */
	paf::list<IntrusivePtr<CommandRequest> > m_joined;	/* +0x10 */
	bool m_canceled;					/* +0x1C */
	bool m_running;						/* +0x1D */
	int m_id;						/* +0x20 */
};

typedef paf::list<IntrusivePtr<CommandRequest> > RequestList;
typedef paf::list<IntrusivePtr<ReceiveTask> > TaskList;

class ReceiveManager : public EventListener, public paf::thread::Thread, public HeapObj {
public:
	explicit ReceiveManager(UserSession *session);
	virtual ~ReceiveManager();

	int Init();
	void Term();
	void CancelAll();
	void Push(IntrusivePtr<CommandRequest> request);

	virtual int OnEvent(IntrusivePtr<Event> event);
	virtual void EntryFunction();

	/* puts the first message in the database when the middleware is new to the user */
	void StoreWelcomeMessage();
	int StoreThumbnailFile(const ThumbnailParam *param);
	/* tell the server of the flags, and bring what it has that the database lacks */
	int SyncSystemMessages(const paf::string &onlineId, SceUInt64 flags, SyncStatus *status);
	int SyncGameData(const paf::string &onlineId, SceUInt64 flags, SyncStatus *status);
	int SyncInvitations(const paf::string &onlineId, SceUInt64 flags, SyncStatus *status);
	int SyncGroups(const paf::string &onlineId, SceUInt64 flags, SyncStatus *status);
	/* takes out of the targets what has nothing new */
	int CheckUpdates(const paf::string &onlineId, SceUInt32 *targets);
	int DeleteMessages(const MessageListParam *param, const paf::string &onlineId);
	int SetMessagesFlags(const MessageListParam *param);
	int SetMessageFlags(const MessageFlagsParam *param, const paf::string &onlineId);
	int GetAttachments(const AttachmentParam *param, const paf::string &onlineId);
	int LeaveGroup(const GroupParam *param, const paf::string &onlineId);
	int AddMembers(const GroupMembersParam *param, const paf::string &onlineId,
		       SceUInt64 *localId);
	static int StoreLocalMessages(int arg, void *data);

	UserSession *m_session;					/* +0x18 */
	WebApiSession m_webApi;					/* +0x20 */
	paf::string m_lastId;					/* +0x78 */
	paf::list<IntrusivePtr<ReceiveTask> > m_tasks;		/* +0x84 */
	Mutex m_taskMutex;					/* +0x90 */
	Semaphore m_taskSemaphore;				/* +0xB8 */
	Mutex m_cancelMutex;					/* +0xC8 */
	CancelList m_canceled;					/* +0xF0 */
	paf::list<IntrusivePtr<CommandRequest> > m_waiting;	/* +0xFC */
	Mutex m_waitingMutex;					/* +0x108 */
};

}

#endif
