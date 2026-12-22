/* The requests that the clients of the message middleware, or the middleware itself, make. */
#ifndef MAIL_MIDDLEWARE_COMMAND_REQUEST_H
#define MAIL_MIDDLEWARE_COMMAND_REQUEST_H

#include <stddef.h>
#include <scetypes.h>
#include "command_session.h"
#include "mw_buffer.h"
#include "mw_types.h"

namespace msgmw {

/* the methods of the SceMwIPMIServer service */
enum CommandMethod {
	COMMAND_CONNECT			= 0x00,
	COMMAND_GET_WORK_DIRECTORY	= 0x01,
	COMMAND_SYNC			= 0x02,
	COMMAND_RECV_LAST		= 0x0D,
	COMMAND_SEND_FIRST		= 0x0E,
	COMMAND_SEND_LAST		= 0x14,
	COMMAND_RECV_15			= 0x15,
	COMMAND_17			= 0x17,
	COMMAND_REQUEST_SYNC		= 0x18,
	COMMAND_GET_SYNC_RESULT		= 0x19
};

/* what COMMAND_SYNC takes */
struct SyncParam {
	SceUInt64 groupId;		/* +0x00 */
	SceUInt64 flags;		/* +0x08 */
	SceUInt32 targets;		/* +0x10 */
};

/* what COMMAND_REQUEST_SYNC takes */
struct RequestSyncParam {
	SceUInt32 flags;		/* +0x00 */
	SceUInt32 targets;		/* +0x04 */
};

/* what COMMAND_SYNC synchronizes: everything when the client names nothing */
enum {
	SYNC_TARGET_GROUPS	= 0x01,
	SYNC_TARGET_GAME_DATA	= 0x02,
	SYNC_TARGET_INVITATIONS	= 0x04,
	SYNC_TARGET_SYSTEM	= 0x08,
	SYNC_TARGET_ATTACHMENTS	= 0x10,
	SYNC_TARGET_ALL		= 0x1F
};

/* one request, with a copy of its parameter */
class CommandRequest : public RefObj, public HeapObj {
public:
	CommandRequest(IntrusivePtr<CommandSession> session, int method, const void *param,
		       SceSize size);
	virtual ~CommandRequest();

	virtual void BeginNetwork();
	virtual void Respond(int result, const void *data, SceSize size) = 0;
	virtual bool IsSessionActive();

	void ClearPendingSync(SceUInt32 targets);

	IntrusivePtr<CommandSession> m_session;	/* +0x0C */
	SceUInt64 m_sessionId;			/* +0x10 */
	int m_method;				/* +0x18 */
	IntrusivePtr<Buffer> m_param;		/* +0x1C */
	bool m_usesNetwork;			/* +0x20 */
};

/* a request of an asynchronous method */
class AsyncCommandRequest : public CommandRequest {
public:
	AsyncCommandRequest(IntrusivePtr<CommandSession> session, int method, const void *param,
			    SceSize size, int requestId);
	virtual ~AsyncCommandRequest();

	virtual void Respond(int result, const void *data, SceSize size);

	int m_requestId;			/* +0x24: -1 once it is answered */
};

/* a request of a synchronous method, whose result the client fetches later */
class SyncCommandRequest : public CommandRequest {
public:
	SyncCommandRequest(IntrusivePtr<CommandSession> session, int method, const void *param,
			   SceSize size, SceUInt8 resultId);
	virtual ~SyncCommandRequest();

	virtual void BeginNetwork() {}
	virtual void Respond(int result, const void *data, SceSize size);
	virtual bool IsSessionActive() { return false; }

	SceUInt8 m_resultId;			/* +0x21: MAX_RESULTS once it is answered */
};

/* a request of the middleware's own, which nobody waits for */
class LocalCommandRequest : public CommandRequest {
public:
	LocalCommandRequest(int method, const void *param, SceSize size);
	virtual ~LocalCommandRequest();

	virtual void BeginNetwork() {}
	virtual void Respond(int result, const void *data, SceSize size);
};

}

#endif
