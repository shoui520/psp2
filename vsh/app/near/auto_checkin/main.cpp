/*
 * SceNearAutoCheckin (vs0:app/NPXS10025/eboot.bin) entry point, event thread,
 * SDK update status store, and INI/registry helpers.
 * Reimplemented from 3.650.011-CEX IDA dump (0x81003290..0x81004e9c).
 */
#include "auto_checkin.h"
#include "../core/near_core.h"

#include <scetypes.h>
#include <appmgr.h>
#include <kernel/appmgr.h>
#include <kernel/regmgr.h>
#include <np/np_manager.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <allocator/heap_allocator.h>
#include "../near_common/near_common.h"
#include "../near_common/near_common_ext.h"
#include "../near_common/near_db_helpers.h"
#include "../near_common/near_debug_flags.h"

extern "C" {
extern const char sceUserMainThreadName[] = "SceNearAutoCheckin";
extern const char sceProcessName[] = "SceNearAutoCheckin";
extern const SceInt32 sceUserMainThreadPriority = 0x10000114;
int sceAppMgrGetAppParam(char *param);
int vshSblAimgrIsDolce(void);
int SceNetCtl_777FE4C2(SceUID npProcessId, SceUID selfProcessId);
int SceNetCtl_8B2FEFAA(SceUID npProcessId, SceUID selfProcessId);
}

using namespace near_common;

static int s_mode = NEAR_MODE_NONE;
static bool s_isFormatting = false;
static bool s_ux0Exists = false;
static bool s_host0Exists = false;
bool g_cancelRequested = false;
static bool s_postCompleted = false;

void *g_activeCheckinSession = NULL;
void *g_activeLocationSession = NULL;
void *g_activePlaylogSession = NULL;
void *g_activeDiscoverSession = NULL;
void *g_activeStatusSession = NULL;
EulaVersionChecker *g_activeEulaChecker = NULL;

static NearCheckinStatus *s_sdkUpdateStatus = NULL;
static bool s_sdkCancelRequested = false;
static paf::thread::Mutex s_sdkUpdateMutex("SceNearBgSdkUpdateMutex", 0);
paf::thread::Mutex g_cancelMutex("SceNearAutoCheckinMutex", 0);
#if FW_TYPE_TOOL
int g_nearFirstError = 0;
int g_nearFirstErrorLine = 0;
paf::string g_nearFirstErrorFunc;
paf::string g_nearFirstErrorFile;
#endif

/* 0x81003b98 */
int nearGetMode()
{
	return s_mode;
}

/* 0x81003ba4 */
bool nearIsBusy()
{
	return s_isFormatting;
}

/* 0x81003bb0 */
void nearGetReady(bool *outInitialized, bool *outPermitted)
{
	*outInitialized = s_ux0Exists;
	*outPermitted = s_host0Exists;
}

/* 0x81003c06 */
static int cancelActiveOperations()
{
	int ret = 0;
	g_cancelMutex.Lock();
	g_cancelRequested = true;

	switch (s_mode) {
	case NEAR_MODE_MANUAL_CHECKIN_LIVEAREA:
	case NEAR_MODE_MANUAL_CHECKIN_TOPMENU:
	case NEAR_MODE_MANUAL_CHECKIN_PUBLIC:
	case NEAR_MODE_MANUAL_CHECKIN_FRIEND:
	case NEAR_MODE_MANUAL_POST:
		if (g_activeCheckinSession != NULL)
			ret = NearCore::GetInstance()->CancelCheckin(&g_activeCheckinSession);
		break;

	case NEAR_MODE_SDK_CHECKIN:
	case NEAR_MODE_SDK_CHECKIN_RETRY:
		if (g_activeEulaChecker != NULL) {
			ret = g_activeEulaChecker->Abort();
			if (ret != 0) {
				nearBgSdkUpdateSetStepState(0, 1, ret);
				break;
			}
			nearBgSdkUpdateSetStepState(0, 5, 0);
		}
		if (g_activeLocationSession != NULL) {
			ret = NearCore::GetInstance()->CancelLocation(&g_activeLocationSession);
			if (ret != 0)
				break;
		}
		if (g_activePlaylogSession != NULL) {
			ret = NearCore::GetInstance()->CancelPlaylog(*(void **)g_activePlaylogSession);
			if (ret != 0)
				break;
		}
		if (g_activeCheckinSession != NULL) {
			ret = NearCore::GetInstance()->CancelCheckin(&g_activeCheckinSession);
			if (ret != 0)
				break;
		}
		if (g_activeDiscoverSession != NULL) {
			ret = NearCore::GetInstance()->CancelDiscover(&g_activeDiscoverSession);
			if (ret != 0)
				break;
		}
		if (g_activeStatusSession != NULL)
			ret = NearCore::GetInstance()->CancelStatusUpdate(*(void **)g_activeStatusSession);
		break;

	default:
		break;
	}

	g_cancelMutex.Unlock();
	return ret;
}


/* 0x81003d6c */
class NearAutoCheckinEventThread : public paf::thread::Thread {
public:
	NearAutoCheckinEventThread()
		: paf::thread::Thread(0x10000114, 0x400, "SceNearAutoCheckinEventThread", NULL)
	{
	}
	virtual ~NearAutoCheckinEventThread() {}

	virtual void EntryFunction()
	{
		g_cancelRequested = false;
		while (!IsCanceled()) {
			int eventNum = 0;
			if (sceAppMgrReceiveEventNum(&eventNum) == 0) {
				bool cancelNow = false;
				for (int i = 0; i < eventNum; ++i) {
					SceAppMgrAppEvent ev;
					if (sceAppMgrReceiveEvent(&ev) != 0)
						break;
					if (ev.eventId == 0x20000004u) {
						char param[1024];
						sce_paf_memset(param, 0, sizeof(param));
						if (sceAppMgrGetAppParam(param) == 0) {
							paf::string paramStr(param);
							int mode = auto_checkin_param::parseMode(paramStr);
							if (mode == NEAR_MODE_CHECKIN_EXIT ||
							    (mode == NEAR_MODE_MANUAL_POST_EXIT && s_mode == NEAR_MODE_MANUAL_POST)) {
								cancelActiveOperations();
								cancelNow = true;
								break;
							}
						}
					}
				}
				if (!cancelNow &&
				    (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY) &&
				    nearBgSdkUpdateIsCancelRequested()) {
					cancelActiveOperations();
				}
			}
			paf::thread::Sleep(1000);
		}
	}
};

/* 0x81003f0c */
int checkContentRating()
{
	int isRestricted = 0;
	int age = 0;
	int ret = sceNpManagerGetContentRatingFlag(&isRestricted, &age);
	if (ret == 0 && age < 18)
		ret = NEAR_AUTO_CHECKIN_ERR_NOT_READY;
	return ret;
}

static inline int readSettingIniBool(const char *key, bool *outVal)
{
	paf::vector<char> heapBuf(10240);
	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(&heapBuf[0], heapBuf.size(), "ScePafHeap", NULL);

	int ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
	if (heap != NULL) {
		if (IniFileManager::s_instance == NULL)
			IniFileManager::s_instance = new IniFileManager();
		IniFileManager *mgr = IniFileManager::s_instance;
		if (mgr != NULL) {
			mgr->Initialize(heap, false);
			*outVal = false;
			ret = IniFileManager::s_instance->m_settingIni->GetBool(key, outVal);
			mgr->Finalize();
			delete mgr;
		}
	}
	if (heap != NULL)
		delete heap;
	return ret;
}

static int readSettingIniInt(const char *key, int *outVal)
{
	paf::vector<char> heapBuf(10240);
	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(&heapBuf[0], heapBuf.size(), "ScePafHeap", NULL);

	int ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
	if (heap != NULL) {
		if (IniFileManager::s_instance == NULL)
			IniFileManager::s_instance = new IniFileManager();
		IniFileManager *mgr = IniFileManager::s_instance;
		if (mgr != NULL) {
			mgr->Initialize(heap, false);
			*outVal = 0;
			ret = IniFileManager::s_instance->m_settingIni->GetInt(key, outVal);
			mgr->Finalize();
			delete mgr;
		}
	}
	if (heap != NULL)
		delete heap;
	return ret;
}

static int readSystemIniBool(const char *key, bool *outVal)
{
	paf::vector<char> heapBuf(10240);
	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(&heapBuf[0], heapBuf.size(), "ScePafHeap", NULL);

	int ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
	if (heap != NULL) {
		if (IniFileManager::s_instance == NULL)
			IniFileManager::s_instance = new IniFileManager();
		IniFileManager *mgr = IniFileManager::s_instance;
		if (mgr != NULL) {
			mgr->Initialize(heap, false);
			*outVal = false;
			ret = IniFileManager::s_instance->m_systemIni->GetBool(key, outVal);
			mgr->Finalize();
			delete mgr;
		}
	}
	if (heap != NULL)
		delete heap;
	return ret;
}

static int readSystemIniInt(const char *key, int *outVal)
{
	paf::vector<char> heapBuf(10240);
	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(&heapBuf[0], heapBuf.size(), "ScePafHeap", NULL);

	int ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
	if (heap != NULL) {
		if (IniFileManager::s_instance == NULL)
			IniFileManager::s_instance = new IniFileManager();
		IniFileManager *mgr = IniFileManager::s_instance;
		if (mgr != NULL) {
			mgr->Initialize(heap, false);
			*outVal = 0;
			ret = IniFileManager::s_instance->m_systemIni->GetInt(key, outVal);
			mgr->Finalize();
			delete mgr;
		}
	}
	if (heap != NULL)
		delete heap;
	return ret;
}

/* 0x81003f48 */
int readDiscloseOnlineId(bool *outVal)
{
	return readSettingIniBool("key_disclose_online_id", outVal);
}

/* 0x81004044 */
int readDiscloseOnlineIdAskAgain(bool *outVal)
{
	return readSettingIniBool("key_disclose_online_id_ask_again", outVal);
}

/* 0x81004140 */
int readItemDownloadPlayedOnly(bool *outVal)
{
	return readSettingIniBool("key_item_download_played_only", outVal);
}

/* 0x8100423e */
int readEulaApproval(bool *outVal)
{
	return readSystemIniBool("key_near_eula_approval", outVal);
}

/* 0x8100433c */
int readEulaVersion(int *outVal)
{
	return readSystemIniInt("key_near_eula_version", outVal);
}

/* 0x81004438 */
int checkAccountRegionChanged(bool *outChanged)
{
	char country[3] = { 0 };
	int ret = sceRegMgrGetKeyStr("/CONFIG/NP", "country", country, sizeof(country));
	if (ret != 0)
		return ret;

	char lang[6] = { 0 };
	ret = sceRegMgrGetKeyStr("/CONFIG/NP", "lang", lang, sizeof(lang));
	if (ret != 0)
		return ret;

	paf::string current(country);
	current += lang;
	paf::string saved;

	paf::vector<char> heapBuf(10240);
	paf::memory::HeapAllocator *heap =
		new paf::memory::HeapAllocator(&heapBuf[0], heapBuf.size(), "ScePafHeap", NULL);

	bool changed = false;
	if (heap != NULL) {
		if (IniFileManager::s_instance == NULL)
			IniFileManager::s_instance = new IniFileManager();
		IniFileManager *mgr = IniFileManager::s_instance;
		if (mgr != NULL) {
			mgr->Initialize(heap, false);
			ret = IniFileManager::s_instance->m_systemIni->GetString("key_np_account_region", &saved);
			mgr->Finalize();
			delete mgr;
		} else {
			ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
		}
		delete heap;
	} else {
		ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
	}

	if (ret == 0) {
		if (saved != current)
			changed = true;
		*outChanged = changed;
	}
	return ret;
}

/* 0x810046f2 */
int setNetCtlAutoConnect(bool enable)
{
	SceAppMgrAppStatus npStatus;
	SceAppMgrAppStatus selfStatus;
	int ret = sceAppMgrGetStatusByName("NPXS10000", &npStatus);
	if (ret != 0)
		return ret;
	ret = sceAppMgrGetStatusByAppId(-2, &selfStatus);
	if (ret != 0)
		return ret;
	if (enable)
		return SceNetCtl_777FE4C2(npStatus.processId, selfStatus.processId);
	return SceNetCtl_8B2FEFAA(npStatus.processId, selfStatus.processId);
}

/* 0x81004746 */
int readDistanceType(int *outVal)
{
	return readSettingIniInt("key_distance_type", outVal);
}

/* 0x81004844 */
int getNpCountry(paf::string *outCountry)
{
	char country[3] = { 0 };
	int ret = sceRegMgrGetKeyStr("/CONFIG/NP", "country", country, sizeof(country));
	if (ret == 0)
		outCountry->assign(country, sce_paf_strlen(country));
	return ret;
}

/* 0x810048b4 */
int checkUx0Exists(DebugFlags *flags, bool *outExists)
{
	*outExists = false;
	DebugFlags copy;
	int ret = debugFlagsCopy(flags, &copy);
	if (ret != 0)
		return ret;
	if (copy.debugMode && copy.useUx0Dummy)
		return existsFile(paf::string("ux0:"), outExists);
	*outExists = true;
	return 0;
}

/* 0x81004976 */
int checkHost0Exists(DebugFlags *flags, bool *outExists)
{
	*outExists = false;
	DebugFlags copy;
	int ret = debugFlagsCopy(flags, &copy);
	if (ret != 0)
		return ret;
	if (copy.debugMode && !copy.useUx0Dummy)
		return existsFile(paf::string("host0:"), outExists);
	*outExists = true;
	return 0;
}

/* 0x81004a38 */
int updateDummyMode(DebugFlags *flags)
{
	bool enabled = false;
	int ret = debugFlagsReadDummyMode(flags, &enabled);
	if (ret == 0)
		ret = debugFlagsWriteDummyMode(flags, enabled);
	return ret;
}

/* 0x81004a78 */
void nearGetCheckinStatus(NearCheckinStatus *outStatus)
{
	s_sdkUpdateMutex.Lock();
	if (s_sdkUpdateStatus != NULL) {
		*outStatus = *s_sdkUpdateStatus;
	} else {
		outStatus->cancelRequested = false;
		outStatus->completed = false;
		outStatus->progress = 0;
		outStatus->spotId = 0;
		outStatus->latitude = 0.0f;
		outStatus->longitude = 0.0f;
		outStatus->resultCode = 0;
		outStatus->stepState[3] = 2;
		outStatus->error = NEAR_AUTO_CHECKIN_ERR_NOT_INITIALIZED;
		outStatus->stepState[2] = 2;
		outStatus->stepState[1] = 2;
		outStatus->stepState[0] = 2;
		sce_paf_memset(outStatus->country, 0, sizeof(outStatus->country));
	}
	s_sdkUpdateMutex.Unlock();
}

/* 0x81004b08 */
void nearRequestCancelCheckin()
{
	s_sdkUpdateMutex.Lock();
	s_sdkCancelRequested = true;
	s_sdkUpdateMutex.Unlock();
}

/* 0x81004b2c */
bool nearBgSdkUpdateInit()
{
	if (s_sdkUpdateStatus != NULL)
		return false;

	s_sdkUpdateMutex.Lock();
	s_sdkUpdateStatus = new NearCheckinStatus();
	if (s_sdkUpdateStatus == NULL) {
		s_sdkUpdateMutex.Unlock();
		return false;
	}
	s_sdkUpdateStatus->stepState[0] = 2;
	s_sdkUpdateStatus->stepState[1] = 2;
	s_sdkUpdateStatus->stepState[2] = 2;
	s_sdkUpdateStatus->stepState[3] = 2;
	s_sdkUpdateStatus->error = NEAR_AUTO_CHECKIN_ERR_NOT_INITIALIZED;
	s_sdkUpdateStatus->completed = false;
	s_sdkUpdateStatus->progress = 0;
	s_sdkUpdateStatus->cancelRequested = false;
	s_sdkUpdateStatus->spotId = 0;
	s_sdkUpdateStatus->latitude = 0.0f;
	s_sdkUpdateStatus->longitude = 0.0f;
	s_sdkUpdateStatus->resultCode = 0;
	sce_paf_memset(s_sdkUpdateStatus->country, 0, sizeof(s_sdkUpdateStatus->country));
	s_sdkCancelRequested = false;
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81004bb0 */
bool nearBgSdkUpdateTerm()
{
	if (s_sdkUpdateStatus == NULL)
		return false;

	s_sdkUpdateMutex.Lock();
	delete s_sdkUpdateStatus;
	s_sdkUpdateStatus = NULL;
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81004bec */
bool nearBgSdkUpdateIsCancelRequested()
{
	return s_sdkCancelRequested;
}

/* 0x81004bf8 */
bool nearBgSdkUpdateSetStepState(int step, int state, int error)
{
	s_sdkUpdateMutex.Lock();
	if (s_sdkUpdateStatus == NULL || step >= 4) {
		s_sdkUpdateMutex.Unlock();
		return false;
	}
	s_sdkUpdateStatus->error = error;
	s_sdkUpdateStatus->stepState[step] = state;
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81004c46 */
bool nearBgSdkUpdateSetError(int error)
{
	s_sdkUpdateMutex.Lock();
	if (s_sdkUpdateStatus == NULL) {
		s_sdkUpdateMutex.Unlock();
		return false;
	}
	s_sdkUpdateStatus->error = error;
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81004c7a */
bool nearBgSdkUpdateSetLocationDone(bool ok)
{
	s_sdkUpdateMutex.Lock();
	if (s_sdkUpdateStatus == NULL) {
		s_sdkUpdateMutex.Unlock();
		return false;
	}
	s_sdkUpdateStatus->completed = ok;
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81004cae */
bool nearBgSdkUpdateSetLocation(int spotId, int resultCode, const char *country, float lat, float lon)
{
	if (country == NULL)
		return false;

	s_sdkUpdateMutex.Lock();
	if (s_sdkUpdateStatus == NULL) {
		s_sdkUpdateMutex.Unlock();
		return false;
	}
	s_sdkUpdateStatus->spotId = spotId;
	s_sdkUpdateStatus->latitude = lat;
	s_sdkUpdateStatus->longitude = lon;
	s_sdkUpdateStatus->resultCode = resultCode;
	sce_paf_memcpy(s_sdkUpdateStatus->country, country, sizeof(s_sdkUpdateStatus->country));
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81004d16 */
bool nearBgSdkUpdateSetDeviceStatus(int status)
{
	s_sdkUpdateMutex.Lock();
	if (s_sdkUpdateStatus == NULL) {
		s_sdkUpdateMutex.Unlock();
		return false;
	}
	s_sdkUpdateStatus->progress = status;
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81004d4a */
bool nearBgSdkUpdateSetCompleted(bool completed)
{
	s_sdkUpdateMutex.Lock();
	if (s_sdkUpdateStatus == NULL) {
		s_sdkUpdateMutex.Unlock();
		return false;
	}
	s_sdkUpdateStatus->cancelRequested = completed;
	s_sdkUpdateMutex.Unlock();
	return true;
}

/* 0x81003290 */
int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;

	char param[1024];
	sce_paf_memset(param, 0, sizeof(param));
	paf::string paramStr;
	int ret = sceAppMgrGetAppParam(param);
	if (ret == 0)
		paramStr = param;

	bool mounted = false;
	bool skipWork = false;
	bool modulesInited = false;
	NearCore *core = NULL;
	paf::common::SharedPtr<NearWatchDogThread> watchDog;
	paf::common::SharedPtr<NearAutoCheckinEventThread> evThread;

	bool shouldRunBody = false;
	do {
		if (ret != 0)
			break;

		s_mode = auto_checkin_param::parseMode(paramStr);
		ret = AppDataMount::GetInstance()->Mount(NULL);
		if (ret != 0)
			break;
		mounted = true;

		{
			DebugFlags *dbg = DebugFlags::GetInstance();
			ret = debugFlagsInit(dbg);
			if (ret != 0)
				break;
			if (debugFlagsGetAllowNearTest())
				updateDummyMode(dbg);

			ret = checkUx0Exists(dbg, &s_ux0Exists);
			if (ret != 0)
				break;
			if (!s_ux0Exists)
				skipWork = true;

			ret = checkHost0Exists(dbg, &s_host0Exists);
			if (ret != 0)
				break;
			if (!s_host0Exists)
				skipWork = true;
		}

		ret = isFormatting(&s_isFormatting);
		if (ret != 0)
			break;
		if (s_isFormatting) {
			skipWork = true;
			ret = nearBGServiceStart();
			shouldRunBody = true;
			break;
		}
		if (skipWork) {
			ret = nearBGServiceStart();
			shouldRunBody = true;
			break;
		}

		if (s_mode == NEAR_MODE_CHECKIN_EXIT || s_mode == NEAR_MODE_MANUAL_POST_EXIT)
			break;

		if (s_mode != NEAR_MODE_SDK_CHECKIN &&
		    s_mode != NEAR_MODE_SDK_CHECKIN_RETRY &&
		    s_mode != NEAR_MODE_SDK_ITEM_DL) {
			watchDog = paf::common::SharedPtr<NearWatchDogThread>(new NearWatchDogThread());
			if (watchDog.get() == NULL) {
				ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
				break;
			}
			watchDog->Start();
		}

		ret = nearInitModules();
		if (ret != 0)
			break;
		modulesInited = true;

		core = NearCore::GetInstance();
		if (core == NULL) {
			ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
			break;
		}

		{
			NearCoreInitParam initParam;
			initParam.backgroundMode = false;
			ret = core->Initialize(&initParam);
			if (ret != 0)
				break;
		}

		if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY) {
			if (!nearBgSdkUpdateInit()) {
				ret = NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
				break;
			}
		} else if (s_mode == NEAR_MODE_SDK_ITEM_DL) {
			if (!nearBgGiftDownloadInit()) {
				ret = NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
				break;
			}
		}

		ret = nearBGServiceStart();
		shouldRunBody = true;
	} while (0);

	if (shouldRunBody) {
		do {
			if (ret != 0)
				break;
			if (skipWork) {
				ret = NEAR_AUTO_CHECKIN_ERR_ALREADY_RUNNING;
				break;
			}

			if (s_mode != NEAR_MODE_SDK_ITEM_DL) {
				if (vshSblAimgrIsDolce() != 0) {
					ret = NEAR_AUTO_CHECKIN_ERR_NOT_ALLOWED;
					if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
						nearBgSdkUpdateSetStepState(0, 3, ret);
					break;
				}
				bool eulaApproved = false;
				ret = readEulaApproval(&eulaApproved);
				if (ret != 0) {
					if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
						nearBgSdkUpdateSetStepState(0, 1, ret);
					break;
				}
				if (!eulaApproved) {
					ret = NEAR_AUTO_CHECKIN_ERR_NOT_ALLOWED;
					if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
						nearBgSdkUpdateSetStepState(0, 3, ret);
					break;
				}
			}

			if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY) {
				if (!debugFlagsGetDebugMode()) {
					bool eulaValid = false;
					ret = nearCheckEulaVersion(&eulaValid);
					if (ret != 0)
						break;
					if (!eulaValid) {
						ret = NEAR_AUTO_CHECKIN_ERR_NOT_READY;
						break;
					}
				}
				bool regionChanged = false;
				ret = checkAccountRegionChanged(&regionChanged);
				if (ret != 0) {
					nearBgSdkUpdateSetStepState(0, 1, ret);
					break;
				}
				if (regionChanged) {
					ret = NEAR_AUTO_CHECKIN_ERR_NOT_READY;
					nearBgSdkUpdateSetStepState(0, 7, ret);
					break;
				}
			}

			if (s_mode == NEAR_MODE_MANUAL_POST) {
				ret = setNetCtlAutoConnect(true);
				if (ret != 0)
					break;
			}

			ret = checkContentRating();
			if (ret != 0) {
				nearBgGiftDownloadSetError(ret);
				if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
					nearBgSdkUpdateSetStepState(0, 8, ret);
				break;
			}

			evThread = paf::common::SharedPtr<NearAutoCheckinEventThread>(new NearAutoCheckinEventThread());
			if (evThread.get() == NULL) {
				ret = NEAR_AUTO_CHECKIN_ERR_OUT_OF_MEMORY;
				nearBgGiftDownloadSetError(ret);
				if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
					nearBgSdkUpdateSetStepState(0, 1, ret);
				break;
			}
			evThread->Start();

			{
				bool playedOnly = false;
				ret = readItemDownloadPlayedOnly(&playedOnly);
				if (ret != 0) {
					nearBgGiftDownloadSetError(ret);
					if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
						nearBgSdkUpdateSetStepState(0, 1, ret);
					break;
				}
				ret = core->GetActiveNpTitleCount(0, NULL);
				(void)playedOnly;
				if (ret != 0) {
					nearBgGiftDownloadSetError(ret);
					if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
						nearBgSdkUpdateSetStepState(0, 1, ret);
					break;
				}
			}

			ret = nearRunMode(core, s_mode, paramStr);
		} while (0);
	}
	if ((s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY) && !skipWork)
		nearBgSdkUpdateSetCompleted(true);

	if (s_mode == NEAR_MODE_MANUAL_POST && !s_postCompleted && core != NULL) {
		NearManualPostParam postParam;
		if (auto_checkin_param::parseModeData(paramStr, &postParam) == 0) {
			float coords[2] = { 0.0f, 0.0f };
			int postRet = nearUpdatePostStatus(postParam.id, coords, ret);
			if (postRet != 0)
				ret = postRet;
		}
	}

	if (ret == 0 && (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)) {
		if (!nearBgSdkUpdateSetError(0))
			ret = NEAR_AUTO_CHECKIN_ERR_INVALID_ARG;
	}

	nearBGServiceWait(2000, 100);
	nearBGServiceStop();

	if (s_mode == NEAR_MODE_SDK_CHECKIN || s_mode == NEAR_MODE_SDK_CHECKIN_RETRY)
		nearBgSdkUpdateTerm();
	else if (s_mode == NEAR_MODE_SDK_ITEM_DL)
		nearBgGiftDownloadTerm();

	if (s_mode == NEAR_MODE_AUTO_CHECKIN && ret == 0 && auto_checkin_trigger::isEnabled()) {
		SceRtcTick nowUtc;
		nowUtc.tick = 0;
		ret = getCurrentNetworkTick(&nowUtc);
		if (ret == 0) {
			SceRtcTick tomorrow;
			tomorrow.tick = 0;
			ret = sceRtcTickAddDays(&tomorrow, &nowUtc, 1);
			if (ret == 0) {
				int nextMin = 0;
				ret = auto_checkin_trigger::calcNextIntervalMinutes(&nowUtc, &tomorrow, &nextMin);
				if (ret == 0)
					ret = auto_checkin_trigger::registerTimer(nextMin, auto_checkin_trigger::getInterval());
			}
		}
	}

	if (evThread.get() != NULL) {
		evThread->Cancel();
		evThread->Join();
	}
	if (core != NULL)
		delete core;
	if (modulesInited) {
		int termRet = nearTermModules();
		if (termRet != 0)
			ret = termRet;
	}
	if (mounted) {
		int umRet = AppDataMount::GetInstance()->Umount();
		if (umRet != 0)
			ret = umRet;
	}
	if (watchDog.get() != NULL) {
		watchDog->Cancel();
		watchDog->Join();
	}
	return ret;
}
