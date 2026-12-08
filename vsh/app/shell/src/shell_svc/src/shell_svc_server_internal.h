/*
 * shell_svc_server_internal.h: ShellSvcServer class declaration shared between
 * shell_svc_server_instance.cpp and shell_svc_server.cpp.
 */
#ifndef SHELL_SVC_SERVER_INTERNAL_H
#define SHELL_SVC_SERVER_INTERNAL_H

#include <stddef.h>
#include <scetypes.h>
#include <ipmi/server.h>
#include <ipmi/session.h>

struct ShellSvcSessionSlot {
	ShellSvcSessionSlot *next;				/* +0 */
	IPMI::Session *session;					/* +4 */
	SceUInt8 buf[640];					/* +8 */
};

class ShellSvcServer : public IPMI::Server::EventHandler {
public:
	ShellSvcServer()
		: m_server(NULL), m_activeCount(0), m_freeHead(NULL),
		  m_state(0), m_threadId(-1), m_workBuf(NULL), m_workBufSize(0)
	{
	}
	virtual ~ShellSvcServer() {}

	int Init();
	int Start();

	virtual void onSyncMethodDispatch(IPMI::Session *session, SceUInt32 methodId,
		const IPMI::DataInfo *inList, SceUInt32 inCount,
		IPMI::BufferInfo *outList, SceUInt32 outCount);
	virtual void onAsyncMethodDispatch(IPMI::Session *session, SceUInt32 reqId,
		SceUInt32 methodId, const IPMI::DataInfo *inList, SceUInt32 inCount);
	virtual int onNewClient(IPMI::Server *server, const IPMI::Session::Config *cfg,
		const void *userData, SceSize userDataSize);
	virtual void onSessionClosedByClient(IPMI::Session *session);
	virtual void onSessionKilled(IPMI::Session *session);

private:
	static int ThreadEntry(SceSize args, void *argp);

	IPMI::Server *m_server;					/* +4 */
	ShellSvcSessionSlot m_slots[16];			/* +8 (16 * 648 = 10368 bytes) */
	int m_activeCount;					/* +10376 */
	ShellSvcSessionSlot *m_freeHead;			/* +10380 */
	int m_state;						/* +10384 */
	SceUID m_threadId;					/* +10388 */
	void *m_workBuf;					/* +10392 */
	SceSize m_workBufSize;					/* +10396 */
};

extern ShellSvcServer g_shellSvcServer;

#endif
