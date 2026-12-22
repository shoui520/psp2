/* A client's connection to the message middleware. */
#ifndef MAIL_MIDDLEWARE_COMMAND_SESSION_H
#define MAIL_MIDDLEWARE_COMMAND_SESSION_H

#include <stddef.h>
#include <scetypes.h>
#include <ipmi/server.h>
#include <ipmi/session.h>
#include "mw_buffer.h"
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

class CommandServer;

class CommandSession : public RefObj {
public:
	/* what the client connects as */
	enum Type {
		TYPE_APP	= 0,
		TYPE_RESIDENT	= 1
	};

	enum Notification {
		NOTIFY_SYNC	= 1,	/* the client is to ask for a synchronization */
		NOTIFY_2	= 2
	};

	/* the results of synchronous methods that a client can have waiting */
	static const SceUInt32 MAX_RESULTS = 0x20;

	CommandSession(CommandServer *server, int userId, int type, SceUInt64 id);
	virtual ~CommandSession();

	int Open(IPMI::Server *server, const IPMI::Session::Config *config,
		 IPMI::Session **session);
	void Close();
	/* counts a use of the network by the client's process */
	void UseNetwork(bool use);
	void Respond(SceUInt32 method, int requestId, int result, const void *data, SceSize size);
	void SetResult(SceUInt8 id, int result, const void *data, SceSize size);
	bool Notify(int kind, SceUInt32 targets);
	void SetSuspended(int suspended);
	void SetPendingSync(SceUInt32 targets);

	bool IsActive() const { return m_suspended == 0 && m_session != NULL; }
	int GetAppId() { return m_session != NULL ? m_session->getAppId() : -1; }

	CommandServer *m_server;	/* +0x08 */
	IPMI::Session *m_session;	/* +0x0C */
	IntrusivePtr<Buffer> m_buffer;	/* +0x10 */
	int m_type;			/* +0x14 */
	SceUID m_processId;		/* +0x18 */
	int m_userId;			/* +0x1C */
	SceUInt64 m_id;			/* +0x20 */
	int m_suspended;		/* +0x28 */
	SceUInt32 m_pendingSync;	/* +0x2C: what the client was told to synchronize */
	Mutex m_mutex;			/* +0x30 */
};

}

#endif
