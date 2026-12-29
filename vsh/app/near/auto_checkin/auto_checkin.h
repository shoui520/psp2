/*
 * SceNearAutoCheckin (vs0:app/NPXS10025/eboot.bin): shared declarations.
 */
#ifndef VSH_APP_NEAR_AUTO_CHECKIN_H
#define VSH_APP_NEAR_AUTO_CHECKIN_H

#include <scetypes.h>
#include <rtc.h>
#include <std/string>
#include <std/vector>
#include <file/httpfile.h>
#include <thread/thread.h>
#include <common/shared_ptr.h>
#include <vsh/lowlayer/src/ipmi/server.h>
#include <vsh/lowlayer/src/ipmi/session.h>
#include <vsh/lowlayer/src/ipmi/ipmi_error.h>

#define NEAR_AUTO_CHECKIN_ERR_CANCELED		((int)0x80104501)
#define NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING	((int)0x80104502)
#define NEAR_AUTO_CHECKIN_ERR_INVALID_ARG	((int)0x80104503)
#define NEAR_AUTO_CHECKIN_ERR_NOT_READY		((int)0x80104504)
#define NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY	((int)0x80104505)
#define NEAR_AUTO_CHECKIN_ERR_UNSUPPORTED	((int)0x80104506)
#define NEAR_AUTO_CHECKIN_ERR_HTTP_STATUS	((int)0x80104508)
#define NEAR_AUTO_CHECKIN_ERR_NOT_INITIALIZED	((int)0x80104519)
#define NEAR_AUTO_CHECKIN_ERR_NOT_ALLOWED	((int)0x8010451B)
#define NEAR_AUTO_CHECKIN_ERR_EXPIRED		((int)0x8010451C)
#define NEAR_AUTO_CHECKIN_ERR_PARTIAL_CHECKIN	((int)0x8010451D)

#define NEAR_BG_SERVICE_NAME			"NearBGService"
#define NEAR_BG_SERVICE_QUEUE_SIZE		0xF00
#define NEAR_BG_SERVICE_MAX_SESSIONS		1
#define NEAR_BG_SERVICE_EVENT_BUF_SIZE		0x100

#define NEAR_BG_SERVICE_METHOD_GET_ITEM_DOWNLOAD_STATUS	0x12340000u
#define NEAR_BG_SERVICE_METHOD_CANCEL_ITEM_DOWNLOAD	0x12340001u
#define NEAR_BG_SERVICE_METHOD_GET_CHECKIN_STATUS	0x12340002u
#define NEAR_BG_SERVICE_METHOD_CANCEL_CHECKIN		0x12340003u
#define NEAR_BG_SERVICE_METHOD_GET_MODE			0x12340004u
#define NEAR_BG_SERVICE_METHOD_IS_BUSY			0x12340005u
#define NEAR_BG_SERVICE_METHOD_GET_READY		0x12340006u

#define NEAR_BG_SERVICE_ERR_BAD_PARAM		(-1)
#define NEAR_BG_SERVICE_ERR_BUSY		(-2)
#define NEAR_BG_SERVICE_ERR_REJECTED		(-3)
#define NEAR_BG_SERVICE_ERR_NOT_STARTED		(-4)
#define NEAR_BG_SERVICE_ERR_NULL_OUT		(-6)
#define NEAR_BG_SERVICE_ERR_NO_MEMORY		(-100)
#define NEAR_BG_SERVICE_ERR_MAX_SESSIONS	(-102)
#define NEAR_BG_SERVICE_ERR_UNKNOWN		(-999)

enum NearAutoCheckinMode {
	NEAR_MODE_NONE = 0,
	NEAR_MODE_AUTO_CHECKIN = 1,
	NEAR_MODE_MANUAL_CHECKIN_LIVEAREA = 2,
	NEAR_MODE_MANUAL_CHECKIN_TOPMENU = 3,
	NEAR_MODE_MANUAL_CHECKIN_PUBLIC = 4,
	NEAR_MODE_MANUAL_CHECKIN_FRIEND = 5,
	NEAR_MODE_MANUAL_POST = 6,
	NEAR_MODE_MANUAL_POST_EXIT = 7,
	NEAR_MODE_CHECKIN_EXIT = 8,
	NEAR_MODE_SDK_CHECKIN = 9,
	NEAR_MODE_SDK_CHECKIN_RETRY = 10,
	NEAR_MODE_SDK_ITEM_DL = 11,
};

struct NearItemDownloadStatus {
	bool inProgress;
	SceInt32 progress;
	SceInt32 error;
};

struct NearGiftDownloadParam {
	paf::string ownerJid;
	bool slot;
	paf::string npCommId;
	SceUInt32 giftId;
};

struct NearGiftDownloadProgress {
	SceUInt32 downloaded;
	SceUInt32 total;
};

struct NearLocationResult {
	SceInt32 spotId;
	char country[3];
	float latitude;
	float longitude;
	SceInt32 resultCode;
};

struct NearCheckinStatus {
	SceInt32 stepState[4];
	SceInt32 error;
	bool completed;
	SceInt32 progress;
	bool cancelRequested;
	SceInt32 spotId;
	char country[3];
	float latitude;
	float longitude;
	SceInt32 resultCode;
};

struct NearBGServiceReady {
	bool initialized;
	bool permitted;
};

struct NearManualPostParam {
	SceInt64 id;
	paf::vector<SceUInt64> items;
	paf::vector<SceUInt64> gifts;
	bool option1;
	bool option2;
	bool option3;
};

struct NearGiftDiscoveringId {
	paf::string name;
	paf::string code;
	SceUInt32 number;
};

/* auto_checkin_trigger.cpp */
namespace auto_checkin_trigger {
int getInterval();
int registerTimer(int flag, int interval);
int calcNextIntervalMinutes(const SceRtcTick *nowUtc, const SceRtcTick *baseUtc, int *outMinutes);
bool isEnabled();
}

/* auto_checkin_param.cpp */
namespace auto_checkin_param {
int parseMode(const paf::string &param);
int parseModeData(const paf::string &param, void *outData);
}

/* near_bg_service_server.cpp */
class NearBGServiceServer : public IPMI::Server::EventHandler {
public:
	NearBGServiceServer() : m_server(NULL) {}
	virtual ~NearBGServiceServer();

	int Initialize();
	int Finalize();
	int Run();
	int Shutdown();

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
	int DispatchSync(IPMI::Session *pSession, SceUInt32 methodId,
			 const IPMI::DataInfo *pInList, SceUInt32 inCount,
			 IPMI::BufferInfo *pOutList, SceUInt32 outCount);
	int DispatchAsync();

	int HandleGetItemDownloadStatus(IPMI::Session *pSession, NearItemDownloadStatus *outStatus);
	int HandleCancelItemDownload(IPMI::Session *pSession);
	int HandleGetCheckinStatus(IPMI::Session *pSession, NearCheckinStatus *outStatus);
	int HandleCancelCheckin(IPMI::Session *pSession);
	int HandleGetMode(IPMI::Session *pSession, SceInt32 *outMode);
	int HandleIsBusy(IPMI::Session *pSession, bool *outBusy);
	int HandleGetReady(IPMI::Session *pSession, NearBGServiceReady *outReady);

	IPMI::Server *m_server;
	IPMI::Session *m_sessions[NEAR_BG_SERVICE_MAX_SESSIONS];
	SceInt32 m_sessionCount;
	void *m_workBuffer;
	SceSize m_workBufferSize;
};

class NearIPCServerThread : public paf::thread::Thread {
public:
	NearIPCServerThread();
	virtual ~NearIPCServerThread();
	virtual void EntryFunction();

	NearBGServiceServer *m_ipcServer;
};

int nearBGServiceStart();
void nearBGServiceWait(int timeoutMs, int intervalMs);
void nearBGServiceStop();

struct NearLiveAreaStats {
	int numItems;
	int numTitles;
	int numUsers;
	int distanceMeters;
	int useMiles;
};

struct NearLiveAreaUpdateParam {
	int numItems;
	int numTitles;
	int numUsers;
	int distanceMeters;
	int useMiles;
	bool async;
};

/* eula_url.cpp */
int nearBuildLegalDocUrl(int docType, paf::string *outUrl, int *outLang);

/* eula_downloader.cpp */
class EulaVersionChecker {
public:
	EulaVersionChecker();
	virtual ~EulaVersionChecker();
	int FetchVersion(int *outVersion);
	int Abort();

private:
	int m_unused;
	paf::HttpFile m_httpFile;
};

/* locale_num_fmt.cpp */
paf::string nearFormatNumberString(const paf::string &numStr, int language, const paf::string &country);
paf::string nearFormatLocaleInt(int value, int language, const paf::string &country);

/* livearea_updater.cpp */
int nearUpdateLiveArea(const NearLiveAreaUpdateParam *param);

/* near_bg_gift_downloader.cpp */
bool nearBgGiftDownloadInit();
bool nearBgGiftDownloadTerm();
int nearBgGiftDownloadStart(const NearGiftDownloadParam &param);
int nearBgGiftDownloadRun(const NearGiftDownloadParam &param);
int nearBgGiftDownloadSetError(int error);
int nearGetItemDownloadStatus(NearItemDownloadStatus *outStatus);
void nearCancelItemDownload();

/* main.cpp */
int nearGetMode();
bool nearIsBusy();
void nearGetReady(bool *outInitialized, bool *outPermitted);
void nearGetCheckinStatus(NearCheckinStatus *outStatus);
void nearRequestCancelCheckin();
bool nearBgSdkUpdateInit();
bool nearBgSdkUpdateTerm();
bool nearBgSdkUpdateIsCancelRequested();
bool nearBgSdkUpdateSetStepState(int step, int state, int error);
bool nearBgSdkUpdateSetError(int error);
bool nearBgSdkUpdateSetLocationDone(bool ok);
bool nearBgSdkUpdateSetLocation(int spotId, int resultCode, const char *country, float lat, float lon);
bool nearBgSdkUpdateSetDeviceStatus(int status);
bool nearBgSdkUpdateSetCompleted(bool completed);
int readDiscloseOnlineId(bool *outVal);
int readDiscloseOnlineIdAskAgain(bool *outVal);
int readItemDownloadPlayedOnly(bool *outVal);
int readEulaApproval(bool *outVal);
int readEulaVersion(int *outVal);
int checkAccountRegionChanged(bool *outChanged);
int setNetCtlAutoConnect(bool enable);
int readDistanceType(int *outVal);
int getNpCountry(paf::string *outCountry);
extern bool g_cancelRequested;
extern paf::thread::Mutex g_cancelMutex;
extern EulaVersionChecker *g_activeEulaChecker;
extern void *g_activeLocationSession;
extern void *g_activePlaylogSession;
extern void *g_activeCheckinSession;
extern void *g_activeDiscoverSession;
extern void *g_activeStatusSession;

#if FW_TYPE_TOOL
extern int g_nearFirstError;
extern int g_nearFirstErrorLine;
extern paf::string g_nearFirstErrorFunc;
extern paf::string g_nearFirstErrorFile;

static inline void nearRecordFirstError(int ret, const char *func, const char *file, int line)
{
	paf::string funcStr(func);
	paf::string fileStr(file);
	if (g_nearFirstError == 0) {
		g_nearFirstError = ret;
		g_nearFirstErrorFunc = funcStr;
		g_nearFirstErrorFile = fileStr;
		g_nearFirstErrorLine = line;
	}
}
#define NEAR_RECORD_ERR_AT(ret, func, line) nearRecordFirstError((ret), (func), "main.cpp", (line))
#define NEAR_RECORD_ERR(ret, func) nearRecordFirstError((ret), (func), "main.cpp", __LINE__)
#else
#define NEAR_RECORD_ERR_AT(ret, func, line) ((void)0)
#define NEAR_RECORD_ERR(ret, func) ((void)0)
#endif

static inline int getCancelFlag()
{
	return g_cancelRequested;
}
static inline void nearSetActiveEulaChecker(EulaVersionChecker *checker)
{
	g_cancelMutex.Lock();
	g_activeEulaChecker = checker;
	g_cancelMutex.Unlock();
}
static inline void nearSetActiveLocationSession(void *session)
{
	g_cancelMutex.Lock();
	g_activeLocationSession = session;
	g_cancelMutex.Unlock();
}
static inline void nearSetActivePlaylogSession(void *session)
{
	g_cancelMutex.Lock();
	g_activePlaylogSession = session;
	g_cancelMutex.Unlock();
}
static inline void nearSetActiveCheckinSession(void *session)
{
	g_cancelMutex.Lock();
	g_activeCheckinSession = session;
	g_cancelMutex.Unlock();
}
static inline void nearSetActiveDiscoverSession(void *session)
{
	g_cancelMutex.Lock();
	g_activeDiscoverSession = session;
	g_cancelMutex.Unlock();
}
static inline void nearSetActiveStatusSession(void *session)
{
	g_cancelMutex.Lock();
	g_activeStatusSession = session;
	g_cancelMutex.Unlock();
}

/* checkin_runner.cpp */
int nearInitModules();
int nearTermModules();
int nearCheckEulaVersion(bool *outValid);
int nearIsTitlePrivate(const paf::string &titleId, bool *outPrivate);
int nearCheckSdkCheckinPermissions(const paf::string &titleId);
int nearUpdatePostStatus(SceInt64 spotId, const float coords[2], int result);
int nearUpdateStatusColumn(const paf::string &table, const paf::string &column);
int nearUpdateDiscoverStatusTimestamp();
int nearUpdateDownloadStatusTimestamp();
int nearReadStatusCounts(int *outItems, int *outTitles, int *outUsers, int *outDistance);
int nearUpdateLiveAreaStatus();
int nearReportSdkLocation(int spotId, const float coords[2]);
int nearRunMode(void *core, int mode, const paf::string &param);

#endif /* VSH_APP_NEAR_AUTO_CHECKIN_H */
