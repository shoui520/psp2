/* The SceMwIPMIServer service: the applications' way to the message middleware. */
#ifndef MAIL_MIDDLEWARE_COMMAND_SERVER_H
#define MAIL_MIDDLEWARE_COMMAND_SERVER_H

#include <stddef.h>
#include <scetypes.h>
#include <ipmi/server.h>
#include <ipmi/session.h>
#include <std/map>
#include <thread/thread.h>
#include "command_request.h"
#include "command_session.h"
#include "mw_buffer.h"
#include "mw_sync.h"
#include "mw_types.h"

namespace msgmw {

class Server;

class CommandServer : public IPMI::Server::EventHandler, public paf::thread::Thread {
public:
	/* the result of a synchronous method, kept until the client asks for it */
	struct Result {
		int result;			/* +0x00 */
		IntrusivePtr<Buffer> data;	/* +0x04 */
	};

	/* what a synchronous method returns at once, and COMMAND_GET_SYNC_RESULT takes */
	struct Ticket {
		int result;			/* +0x00 */
		SceUInt32 id;			/* +0x04 */
	};

	/* what a client connects with */
	struct ConnectParam {
		int type;			/* +0x00 */
		int userId;			/* +0x04 */
		SceUInt64 sessionId;		/* +0x08: 0 for a new one */
	};

	typedef paf::map<IPMI::Session *, IntrusivePtr<CommandSession> > SessionMap;
	typedef paf::map<SceUInt8, Result> ResultMap;
	typedef paf::map<SceUID, int> NetworkMap;

	explicit CommandServer(Server *server);
	virtual ~CommandServer();

	int Init();
	void Term();

	void SetResult(SceUInt8 id, int result, const void *data, SceSize size);
	int UseNetwork(SceUID processId, bool use);
	void RemoveWorkDirectory(SceUInt64 sessionId);

	/*
	 * Tells the applications of the user, or the one of the session, of something; with no
	 * application to tell of a synchronization the middleware does it.
	 */
	void Notify(int userId, int kind, SceUInt64 sessionId);
	void SetAppSuspended(int appId, int suspended);

	virtual void onSyncMethodDispatch(IPMI::Session *session, SceUInt32 methodId, void *in,
					  SceSize inSize, SceUInt32 outCount, void *out,
					  SceSize outSize);
	virtual void onSyncMethodDispatch(IPMI::Session *, SceUInt32, const IPMI::DataInfo *,
					  SceUInt32, IPMI::BufferInfo *, SceUInt32) {}
	virtual void onAsyncMethodDispatch(IPMI::Session *session, SceUInt32 requestId,
					   SceUInt32 methodId, void *in, SceSize inSize, void *out,
					   SceSize outSize);
	virtual void onAsyncMethodDispatch(IPMI::Session *, SceUInt32, SceUInt32,
					   const IPMI::DataInfo *, SceUInt32) {}
	virtual int onNewClient(IPMI::Server *server, const IPMI::Session::Config *config,
				const void *param, SceSize paramSize);
	virtual void onSessionClosedByClient(IPMI::Session *session);
	virtual void onSessionKilled(IPMI::Session *session);

	virtual void EntryFunction();

private:
	void Dispatch(IntrusivePtr<CommandRequest> request, int userId);
	void CloseSession(IPMI::Session *session);

public:
	Mutex m_sessionMutex;			/* +0x10 */
	SessionMap m_sessions;			/* +0x38 */
	Mutex m_resultMutex;			/* +0x48 */
	ResultMap m_results;			/* +0x70 */
	EventFlag m_proxyEvent;			/* +0x7C: set as results arrive, one bit each */
	IPMI::Server *m_ipmi;			/* +0x84 */
	IntrusivePtr<Buffer> m_ipmiBuffer;	/* +0x88 */
	SceSize m_workSize;			/* +0x8C */
	Mutex m_networkMutex;			/* +0x90 */
	NetworkMap m_networkUses;		/* +0xB8 */
	Server *m_server;			/* +0xC4 */
	SceUInt64 m_lastSessionId;		/* +0xC8 */
};

}

#endif
