/*
 * SceNearUtilService (vs0:app/NPXS10032/eboot.bin): IPMI service providing
 * Near database and gift file operations to libSceNearUtil clients.
 */
#ifndef VSH_APP_NEAR_UTIL_SERVICE_H
#define VSH_APP_NEAR_UTIL_SERVICE_H

#include <scetypes.h>
#include <near_util.h>
#include <appmgr/appmgr.h>
#include <ipmi/server.h>
#include <ipmi/session.h>
#include <ipmi/ipmi_error.h>
#include <sys/internal/usermode/src/libSceNearUtil/near_util_internal.h>

#define NEAR_IPC_METHOD_NOOP			0x1234000Au

#define NEAR_UTIL_ERR_REMOVE_IMG_PATH		((int)0x8010490E)
#define NEAR_UTIL_ERR_REMOVE_DAT_PATH		((int)0x8010490F)
#define NEAR_UTIL_ERR_CREATE_IMG_PATH		((int)0x80104910)
#define NEAR_UTIL_ERR_CREATE_DAT_PATH		((int)0x80104911)
#define NEAR_UTIL_ERR_JID_CONVERT		((int)0x80104930)
#define NEAR_UTIL_ERR_PATH_TOO_LONG		((int)0x80104931)
#define NEAR_UTIL_ERR_FILE_MISSING		((int)0x80104932)
#define NEAR_UTIL_ERR_APPDATA_MOUNT		((int)0x80104933)
#define NEAR_UTIL_ERR_TITLE_MOUNT		((int)0x80104934)
#define NEAR_UTIL_ERR_DB_MANAGER		((int)0x80104935)
#define NEAR_UTIL_ERR_DB_TYPE_MISMATCH		((int)0x80104936)
#define NEAR_UTIL_ERR_WRITE_IMG_SHORT		((int)0x80104937)
#define NEAR_UTIL_ERR_WRITE_DAT_SHORT		((int)0x80104938)

#define NEAR_UTIL_MAX_SESSIONS			10u
#define NEAR_UTIL_MAX_COMM_IDS			900u
#define NEAR_UTIL_MAX_SEND_GIFTS		50
#define NEAR_UTIL_MAX_IGNORED_GIFTS		99u
#define NEAR_UTIL_MAX_NEIGHBORS			100

struct NearUtilSession {
	IPMI::Session *session;
};

class NearUtilServiceServer : public IPMI::Server::EventHandler {
public:
	NearUtilServiceServer() : m_server(NULL), m_closing(false) {}
	virtual ~NearUtilServiceServer() {}

	int Start();
	int Stop();
	int TryDispatch();

	virtual void onSyncMethodDispatch(IPMI::Session *pSession, SceUInt32 methodId,
					  const IPMI::DataInfo *pInList, SceUInt32 inCount,
					  IPMI::BufferInfo *pOutList, SceUInt32 outCount);
	virtual void onAsyncMethodDispatch(IPMI::Session *pSession, SceUInt32 requestId,
					   SceUInt32 methodId, const IPMI::DataInfo *pInList,
					   SceUInt32 inCount);
	virtual int onNewClient(IPMI::Server *pServer, const IPMI::Session::Config *pConfig,
				const void *pParam, SceSize paramSize);
	virtual void onSessionClosedByClient(IPMI::Session *pSession);
	virtual void onSessionKilled(IPMI::Session *pSession);

private:
	IPMI::Server *m_server;
	void *m_workBuffer;
	SceSize m_workBufferSize;
	bool m_closing;
};

void nearUtilDestroySelfIfNeeded();

int nearUtilGetSessionCount();
NearUtilSession *nearUtilFindSession(IPMI::Session *session);
int nearUtilCreateSession(NearUtilSession **outSession);
void nearUtilDestroySession(NearUtilSession *session);
int nearUtilInitService();
int nearUtilTermService();

int nearUtilRegisterApp(IPMI::Session *session, const SceNpCommunicationId *commId,
			const SceAppMgrAppStatus *appStatus, SceUInt32 version);
int nearUtilSetGift(IPMI::Session *session, SceUInt32 sdkVersion,
		    const SceNpCommunicationId *commId, const SceAppMgrAppStatus *appStatus,
		    const NearGiftRecord *record, SceSize imageSize, const void *image,
		    SceSize dataSize, const void *data);
int nearUtilSetGift2(IPMI::Session *session, SceUInt32 sdkVersion,
		     const SceNpCommunicationId *commId, const SceAppMgrAppStatus *appStatus,
		     const NearGiftRecord *record, const SceNearGiftInfo2 *localizedInfos,
		     SceSize imageSize, const void *image, SceSize dataSize, const void *data);
int nearUtilGetGift(IPMI::Session *session, const SceNpCommunicationId *commId,
		    const SceAppMgrAppStatus *appStatus, SceUInt32 version,
		    NearGiftRecord *outRecord, NearGiftPayload *outPayload);
int nearUtilDeleteGift(IPMI::Session *session, const SceNpCommunicationId *commId,
		       const SceAppMgrAppStatus *appStatus, SceNearGiftId giftId);
int nearUtilGetDiscoveredGifts(IPMI::Session *session, const SceNpCommunicationId *commId,
			       SceUInt32 version, SceUInt32 maxCount, SceUInt32 *outCount,
			       NearGiftRecord *outRecords);
int nearUtilDeleteDiscoveredGift(IPMI::Session *session, const SceNpCommunicationId *commId,
				 const SceNpId *senderNpId, SceNearGiftId giftId);
int nearUtilIgnoreDiscoveredGift(IPMI::Session *session, const SceNpCommunicationId *commId,
				 const SceNpId *senderNpId, SceNearGiftId giftId);
int nearUtilGetNeighbors(IPMI::Session *session, SceUInt32 maxCount, SceInt32 *outCount,
			 NearNeighborEntry *outEntries, SceRtcTick *outLastFoundTime);
int nearUtilGetMyStatus(IPMI::Session *session, SceNearMyStatus *outStatus);
int nearUtilNoop();

__attribute__((noinline)) int nearUtilDispatchSync(IPMI::Session *pSession, SceUInt32 methodId,
						   const IPMI::DataInfo *pInList, SceUInt32 inCount,
						   IPMI::BufferInfo *pOutList, SceUInt32 outCount);
__attribute__((noinline)) int nearUtilDispatchAsync(IPMI::Session *pSession, SceUInt32 requestId,
						    SceUInt32 methodId,
						    const IPMI::DataInfo *pInList,
						    SceUInt32 inCount);

#endif /* VSH_APP_NEAR_UTIL_SERVICE_H */
