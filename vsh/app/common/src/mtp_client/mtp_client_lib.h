/*
 * mtp_client_lib.h: the MTP client library the shell links (a header of ours: no record
 * names one), the IPMI connection to SceMtpService that MTPR2's protocol 2 downloads over.
 * Sony's messages name finalizeClient, initializeClient, observerThreadEntry,
 * BeginHttpGetDataWithUrl, EndHttpGetDataWithUrl and RecvData, and the context manager's
 * methods. No record names the classes or the header; those names say what each one is.
 */
#ifndef _MTP_CLIENT_LIB_H
#define _MTP_CLIENT_LIB_H

#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/map>

#include "../../../../lowlayer/src/ipmi/client.h"

/*
 * The errors the library returns and tests for. SceMtpClient's error table names the
 * 0x805401xx codes (MTP_SERVICE_ERROR_NOMEM...) and gives the others a message, which the
 * other names follow ("MTP general error", "MTP already initialized, invoked etc.", ...).
 */
#define MTP_CLIENT_ERROR_GENERAL		((int)0x80540001)
#define MTP_CLIENT_ERROR_ALREADY		((int)0x80540002)
#define MTP_CLIENT_ERROR_NO_MEMORY		((int)0x80540007)
#define MTP_SERVICE_ERROR_NO_DATA		((int)0x80540013)	/* RecvData2: the transfer ended early */
#define MTP_SERVICE_ERROR_TERMINATED		((int)0x80540014)
#define MTP_SERVICE_ERROR_HOST_DISCONNECTED	((int)0x80540016)	/* "host network is disconnected" */
#define MTP_SERVICE_ERROR_EXECUTION_CANCELED	((int)0x8054001A)
#define MTP_SERVICE_ERROR_INCOMPLETE_TRANSFER	((int)0x80540040)
#define MTP_SERVICE_ERROR_NOMEM			((int)0x80540101)
#define MTP_SERVICE_ERROR_INVAL			((int)0x80540102)
#define MTP_SERVICE_ERROR_BUSY			((int)0x80540103)
#define MTP_SERVICE_ERROR_ALREADY		((int)0x80540106)
#define MTP_SERVICE_ERROR_NOTINIT		((int)0x80540107)
#define MTP_SERVICE_ERROR_FATAL			((int)0x805401FF)

/* the connection's status */
struct MtpClientStatus {
	int state;			/* 3 and 4: connected */
	int transport;			/* 1 and 10: backup_restore writes half-size chunks */
	SceUInt32 version;		/* the host's protocol, major * 10000 + minor * 10 */
	int linkType;			/* 2, 3, or 4..6 (av_content_handler's link kinds 2, 3 and 1) */
	char hostName[64];
	int flags;			/* 1: host busy */
	int kind;			/* the object's kind: 1 (PC), 2 (PS3) */
	char hostVersion[8];		/* a nasne's software version, "2.50" */
	int reason;			/* 0, 3, 8: disconnected/timeout */
	int registered;			/* 1: the host is registered with this console */
};

/* network host info returned by method 0x1234005E (200 bytes) */
struct MtpClientNetHost {
	char name[126];
	SceUInt8 hostId[16];		/* what a registered host is found by */
	SceUInt8 hostIdPad[2];
	int hostType;			/* 1..3: PC, 4: PS3 */
	SceUInt8 tail[52];
};

/*
 * what the observer thread hands a message of its type to: SceMtpClient's MtpStatusObserver
 * and MtpCallbackObserver have this vtable (the destructor, then onEvent)
 */
class MtpClientEventListener {
public:
	virtual ~MtpClientEventListener();
	virtual void onEvent(const void *data) = 0;
};

/*
 * The calls under way: a ticket per call, each with its own client event flag (Sony's class
 * name is unknown; its messages say CLTCNT and name the methods).
 */
class MtpClientContextMgr {
public:
	MtpClientContextMgr()
		: m_count(0), m_tickets(NULL), m_eventFlagBase(0)
	{
	}

	~MtpClientContextMgr();

	int Initialize(int count, SceUInt32 eventFlagBase);
	int Finalize(void);
	int Create(int *id, IPMI::EventFlagInfo *eventFlag);
	int Set(int id, int requestId);
	int Get(int id, int *requestId);
	int WaitResult(IPMI::Client *client, int id, int *requestId);
	int Delete(int id);
	int CreateSendRecvEvent(int id, IPMI::EventFlagInfo *eventFlag);
	int WaitSendRecvResult(IPMI::Client *client, int id);

	SceKernelLwMutexWork m_lock;
	int m_count;
	int *m_tickets;			/* the request of each call, -1 when free */
	SceUInt32 m_eventFlagBase;	/* the client event flag of ticket 0 */

	static int s_serial;		/* the serial of the next id */

private:
	void lock(void);
	void unlock(void);
};

class MtpClient {
public:
	MtpClient()
		: m_client(NULL), m_callbackClient(NULL), m_contexts(), m_requests(),
		  m_observerThread(-1), m_observerRunning(0), m_session(-1)
	{
		m_listeners[0] = NULL;
		m_listeners[1] = NULL;
		m_listeners[2] = NULL;
	}

	~MtpClient();

	int finalizeClient(void);
	int Bgdl_81137ADE(void);				/* finalize, if initialized */
	int initializeClient(IPMI::Client **client, IPMI::Client::Config config);
	int Bgdl_81137C7C(IPMI::Client::Config *config, int callback);	/* the config */
	int Bgdl_81137CF0(void);				/* connect */
	int Bgdl_81138068(int handle, int mode);		/* abort the transfer */
	int BeginHttpGetDataWithUrl(const char *url, SceSize size, SceInt64 offset, int *handle);
	int EndHttpGetDataWithUrl(int handle);
	int BeginGetSystemSetting(int settingType, int *handle);
	int EndGetSystemSetting(int handle);
	int BeginSetSystemSetting(int settingType, SceSize size, int *handle);
	int EndSetSystemSetting(int handle);
	int BeginGetNpAccountInfo(SceSize size, int *handle);
	int EndGetNpAccountInfo(int handle, int *outError);
	int RecvData(int handle, void *buf, SceSize size, SceSize *received,
		     SceUInt64 *remaining);
	int SendData(int handle, const void *buf, SceSize size, SceSize *sent,
		     SceUInt64 *remaining);
	int Bgdl_81138432(MtpClientStatus *status);		/* the status */
	int Bgdl_8113844A(int handle);				/* cancel the transfer */
	int Bgdl_81138498(int *mode);
	int GetNetHost(MtpClientNetHost *host);
	int Bgdl_811384AE(int arg);
	int Bgdl_811384C4(void);

	IPMI::Client *m_client;
	IPMI::Client *m_callbackClient;		/* SceMtpServiceCa */
	MtpClientContextMgr m_contexts;
	int m_ended;				/* the transfer has been ended or aborted */
	paf::map<int, SceUInt32 *> m_requests;	/* resolver request -> where its address goes */
	MtpClientEventListener *m_listeners[3];	/* by message type */
	SceUID m_observerThread;		/* SceMtpStatusObserver */
	int m_observerRunning;
	int m_session;

private:
	int startObserver(SceKernelThreadOptParam *opt, MtpClient **arg, SceUID *thread);
};

#endif
