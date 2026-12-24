/*
 * IPMI client manager for msg_api: connects to ScePsnMailRs (resident monitor)
 * and SceMwIPMIServer (worker server) on a background paf::thread::Thread.
 */
#ifndef MSG_API_IPMI_H
#define MSG_API_IPMI_H

#include <stddef.h>
#include <scetypes.h>
#include <thread/thread.h>
#include <ipmi/client.h>
#include "msg_api_types.h"
#include "msg_api_sync.h"

namespace msg_api {

class MsgApiCore;

class IpmiClient : public virtual paf::thread::Thread {
public:
	IpmiClient();
	virtual ~IpmiClient();

	SceInt32 Start(SceInt32 budget, MsgApiCore *core);
	SceInt32 Stop();

	SceInt32 NotifyDbCorrupt();
	bool WaitConnected();

	SceInt32 InvokeSync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
			    void *outBuf, SceSize outSize);
	SceInt32 InvokeAsync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
			     SceInt32 *outReqId);
	SceInt32 WaitAsyncResult(SceUInt32 methodId, void *outBuf, SceSize outSize,
				 SceInt32 *reqId, SceUInt32 *timeout);
	__attribute__((noinline)) SceInt32 WaitAsyncResultLocked(
		SceUInt32 methodId, void *outBuf, SceSize outSize,
		SceInt32 *reqId, SceUInt32 *timeout);

	virtual void EntryFunction();

private:
	__attribute__((noinline)) SceInt32 HandleIpmiError(SceUInt32 methodId, IPMI::Client *client, SceInt32 err);
	SceInt32 SubmitAsync(SceUInt32 methodId, const void *inBuf, SceSize inSize,
			     SceInt32 *outReqId);
	SceInt32 FetchInitialPaths();
	__attribute__((noinline)) void PollResidentMsg();

	void *m_mwBuf;                 /* +0x04 */

public:
	Semaphore m_callSema;          /* +0x08 (12B): number of concurrent calls */

private:
	Semaphore m_wakeupSema;        /* +0x14 (12B) */
	IPMI::Client *m_rsClient;      /* +0x20 */
	bool m_disconnected;           /* +0x24 */
	IPMI::Client::Config m_mwCfg;  /* +0x28 */
	IPMI::Client *m_mwClient;      /* +0xE4 */
	MsgApiCore *m_core;            /* +0xE8 */
	SceUInt64 m_sessionToken;      /* +0xF0 */
};

} /* namespace msg_api */

#endif
