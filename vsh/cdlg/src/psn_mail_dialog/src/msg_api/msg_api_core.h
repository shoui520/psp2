/*
 * Central coordinator object (MsgApiCore) owning paths, DB, unique IDs,
 * IPMI client, and the four background workers.
 */
#ifndef MSG_API_CORE_H
#define MSG_API_CORE_H

#include <stddef.h>
#include <scetypes.h>
#include <np/np_common.h>
#include <std/string>
#include "msg_api_types.h"

namespace msg_api {

class PathConfig;
class MsgApiDb;
class UniqueId;
class IpmiClient;
class WorkerBase;
class MasterWorker;
class ReceiveWorker;
class SendWorker;
class SearchWorker;

class MsgApiCore : public RefObj {
public:
	MsgApiCore(MsgApiCallback cb, void *userData);
	virtual ~MsgApiCore();

	SceInt32 Init();
	void Term();
	SceInt32 ConnectIpmi(SceInt32 budget);
	const paf::string &GetSelfOnlineId();
	void InvokeCallback(const MsgApiCallbackData *event);

	SceUInt32 m_clientVersion;               /* +0x08: sent with the IPMI connect request */
	SceNpOnlineId m_selfNpOnlineId;          /* +0x0C (20B) */
	paf::string m_selfOnlineId;              /* +0x20 (12B) */
	PathConfig *m_paths;                     /* +0x2C */
	MsgApiDb *m_db;                          /* +0x30 */
	UniqueId *m_uid;                         /* +0x34 */
	IpmiClient *m_ipmi;                      /* +0x38 */
	IntrusivePtr<MasterWorker> m_masterWorker;   /* +0x3C */
	IntrusivePtr<ReceiveWorker> m_recvWorker;    /* +0x40 */
	IntrusivePtr<SendWorker> m_sendWorker;       /* +0x44 */
	IntrusivePtr<SearchWorker> m_searchWorker;   /* +0x48 */
	MsgApiCallback m_cb;                     /* +0x4C */
	void *m_userData;                        /* +0x50 */
};

} /* namespace msg_api */

#endif
