/*
 * The DTCP manager object (SwMwManager.cpp): the session lifecycle the manager dispatch
 * drives, the keybin and record setup, and the checked status helper.
 */

#pragma once

#include <scetypes.h>
#include "SwMwContent.h"
#include "../../../DTCPIP-SW/core/src/ake/sw_ake_transport.h"

/* content interface slice used by SwMwManagerSinkSlots::resetNetwork */
struct SwMwManagerContentInterface {
	virtual void destroy();				/* 0x00 */
	virtual void dispose();				/* 0x04 */
	virtual void init();				/* 0x08 */
	virtual void term();				/* 0x0c */
	virtual void start();				/* 0x10 */
	virtual void onNetworkDisconnected();		/* 0x14 */
};

/* the activation worker's state: its flag, the worker's status and the activation result */
struct SwMwManagerActivation {
	unsigned char state;		/* 0x00 */
	unsigned char padding[3];	/* 0x01 */
	int status;			/* 0x04 */
	int result;			/* 0x08 */
};

/* the parameter table worker's buffer: 612 bytes, its state flag and its status */
struct SwMwManagerParamTbl {
	unsigned char data[612];	/* 0x000 */
	unsigned char state;		/* 0x264 */
	unsigned char padding[3];	/* 0x265 */
	int status;			/* 0x268 */
};

/* one of the manager's threads: its entry, its id once started and its argument */
struct SwMwManagerThread {
	int (*entry)(void *argument);	/* 0x00 */
	SceUID id;			/* 0x04 */
	void *argument;			/* 0x08 */
};

struct SwMwManager;
struct SwMwMoveSink;

extern "C" int SwMwCoreNotifyDevice(int device, int value);

/* the device object the manager keeps at +4 (vtable 0x81099FBC): the AKE observer the
 * SWS library notifies, the two 35-entry session tables, the manager that owns it and
 * the SWS objects the session start builds */
class SwMwManagerSinkSlots : public SwAkeObserverBase {
public:
	SwMwManagerSinkSlots() { owner = NULL; }
	virtual ~SwMwManagerSinkSlots() {}

	virtual void onSinkSrmTxFailed(const SwNetAddress &addr, int err);
	virtual bool isValidConnection(int sock)
	{
		bool valid = false;

		if (SwMwCoreNotifyDevice((int)(uintptr_t)owner, sock) != 0)
			valid = true;
		return valid;
	}
	virtual void onSrmUpdated(const SwNetAddress &addr, const void *data, size_t len);
	virtual void onMoveAuthSucceeded(const SwNetAddress &addr, const SwString &host,
					 uint8_t label, uint32_t sessionId);
	virtual void onMoveAuthFailed(const SwNetAddress &addr, uint32_t sessionId, int err);
	virtual void onMoveFinalizeAccepted(const SwNetAddress &addr, uint8_t label);
	virtual void onMoveFinalizeFailed(const SwNetAddress &addr, uint8_t label, int err);
	virtual void onMoveCompleteAccepted(const SwNetAddress &addr, uint8_t label);
	virtual void onMoveCompleteFailed(const SwNetAddress &addr, uint8_t label, int err);
	virtual void onMoveCancelReceived(const SwNetAddress &addr, uint8_t label);
	virtual void onSinkAuthSuccess(const SwNetAddress &addr, const SwString &host,
				       uint32_t sessionId);
	virtual void onSinkAuthFailed(const SwNetAddress &addr, uint32_t sessionId, int err);

	int sinks[35];			/* 0x004: the sinks */
	struct SwMwMoveSink *moveSinks[35];	/* 0x090: the move sinks */
	struct SwMwManager *owner;	/* 0x11C: the manager, set at session start */
	void *support;			/* 0x120: the content support */
	void *content;			/* 0x124: the content object (the streams' manager) */
	void *manager;			/* 0x128: the manager object */
};

/* the certification descriptor the manager create takes: the template
 * pointer, the device certificate's three bytes at +4, the template type at +0x88 and its
 * length at +0x8c */
struct SwMwManagerCertificate {
	void *templatePtr;		/* 0x000 */
	unsigned char device[3];	/* 0x004 */
	unsigned char padding[129];	/* 0x007 */
	int type;			/* 0x088 */
	int size;			/* 0x08c */
};

struct SwMwMoveRecord;

/* the manager object: its first word, the device slots the session start uses, then the
 * key bin, the started flag, the four record handles and the two parameters */
struct SwMwManager {
	SwMwManager()
		: drv(NULL), keyBin(NULL), started(0), recordA(0), recordB(0), recordC(0),
		  recordD(0), lastNetCheckMs(0), unusedWord(0), parameter0(0), parameter1(0),
		  sinkResumeList(NULL), sinkResumeCount(0), sourceResumeList(NULL),
		  sourceResumeCount(0)
	{
	}
	~SwMwManager() {}

	SwDrv *drv;				/* 0x000: the SWS driver session */
	struct SwMwManagerSinkSlots slots;	/* 0x004 */
	void *keyBin;				/* 0x130: the SWS key bin object */
	int started;				/* 0x134: network-state checker handle */
	int recordA;				/* 0x138 */
	int recordB;				/* 0x13C: label notification store */
	int recordC;				/* 0x140: source resume record store */
	int recordD;				/* 0x144: sink resume record store */
	unsigned int lastNetCheckMs;		/* 0x148: last network poll timestamp (ms) */
	int unusedWord;				/* 0x14C */
	int parameter0;				/* 0x150 */
	int parameter1;				/* 0x154 */
	struct SwMwMoveRecord *sinkResumeList;	/* 0x158 */
	unsigned int sinkResumeCount;		/* 0x15C */
	struct SwMwMoveRecord *sourceResumeList;/* 0x160 */
	unsigned int sourceResumeCount;		/* 0x164 */
};


/* the SWS content support singleton's interface the start builds ('s class) */
struct SwMwContentSupport {
	virtual ~SwMwContentSupport();					/* 0x00/0x04 */
	virtual int createContent(void **content, void *observer) = 0;	/* 0x08 */
	virtual int releaseContent() = 0;				/* 0x0c */
	virtual int createManager(void **manager) = 0;			/* 0x10 */
	virtual int releaseManager() = 0;				/* 0x14 */
	virtual int setSrm(const void *data, size_t size) = 0;		/* 0x18 */
};

extern "C" {
int SwMwManagerMapStatus(int status);
int SwMwManagerCancel(void);
int SwMwManagerCheckActivation(void);
int SwMwManagerJoinThread(struct SwMwManagerThread *thread);
int SwMwManagerStartActivation(void);
int SwMwManagerGetActivationResult(int *result);
int SwMwManagerActivationThread(void *argument);
int SwMwManagerParamTblThread(void *argument);
int SwMwManagerDownloadParamTbl(void);
int SwMwManagerEnsureSession(struct SwMwManager *manager, int mode);
int SwMwManagerSyncKeyBin(struct SwMwManager *manager);
int SwMwManagerCreate(struct SwMwManager **out, const int *config,
		      struct SwMwManagerCertificate *certificate, int argument);
int SwMwManagerTeardown(struct SwMwManager *manager);
int SwMwManagerWriteRecord(struct SwMwManager *manager, void *buffer, unsigned int size);
int SwMwManagerWriteRecordDone(struct SwMwManager *manager, void *buffer, unsigned int size,
			       int *done);
int SwMwManagerExchangeRecord(struct SwMwManager *manager, void *buffer, unsigned int size,
			      int *value);
int SwMwManagerThreadCreate(struct SwMwManagerThread *thread, int (*entry)(void *),
			    void *argument, int type);
int SwMwManagerSessionStart(struct SwMwManagerSinkSlots *slots, int mode);
int SwMwContentSupportCreate(struct SwMwContentSupport **support);
int SwMwManagerRegisterMoveSink(struct SwMwManagerSinkSlots *slots, struct SwMwMoveSink *sink);
int SwMwManagerUnregisterMoveSink(struct SwMwManagerSinkSlots *slots,
				  struct SwMwMoveSink *sink);
}
