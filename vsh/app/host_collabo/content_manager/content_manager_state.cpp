/*
 * content_manager_state.cpp: Application state machine, MTP status monitor,
 * account-bind integration, and host_select_plugin loader for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81006fc4..0x81007240, 0x8100858c..0x81008caa, 0x81009906..0x8100be56).
 */
#include "content_manager_state.h"
#include "content_manager_pages.h"
#include "content_manager_ui.h"
#include "content_manager_shell_ui.h"
#include "content_manager_dialogs.h"
#include "content_manager_mtp.h"
#include "content_manager_net_check.h"
#include "content_manager_storage_list.h"
#include "host_select_plugin.h"

#include <appmgr.h>
#include <sysupchk.h>
#include <vshbridge.h>
#include <file/localfile.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <std/vector>
#include <std/string.h>

extern "C" {
int SceMtpClient_C15D8AAB(MtpClient *self, void *listener);
int SceMtpClient_D0C57E1A(MtpClient *self);
int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);
int sceAppMgrGetAppParam(char *param);
}

/* Defined in content_manager_backup.cpp (Wave 4 part 2) */
int cmCancelBackupRestore(void);
bool cmIsBackupActive(void);

struct CmMtpStatusEvent {
	int type;
	MtpClientStatus status;
};

struct CmMtpMonitorEntry {
	void (*onRawStatus)(const MtpClientStatus *status);
	void (*onStatus)(bool isConnected, const MtpClientStatus *status);
	int id;
};

static paf::vector<CmMtpMonitorEntry> *s_mtpMonitorEntries = NULL;

/* 0x8108db0e */
MtpClientEventListener::~MtpClientEventListener()
{
}

/* 0x8108dae8 */
CmMtpStatusMonitor::CmMtpStatusMonitor()
	: m_client(NULL), m_registered(false), m_lastRawState(-1), m_nextId(0)
{
	s_mtpMonitorEntries = NULL;
}

/* 0x8108dc1c */
CmMtpStatusMonitor::~CmMtpStatusMonitor()
{
	Shutdown();
}

static bool cmIsMtpHostConnected(const MtpClientStatus *status)
{
	if ((status->flags & 0x1) == 0 && (status->flags & 0x20) == 0)
		return false;
	if (status->kind == 2 && status->state == 5)
		return false;
	return true;
}

/* 0x8108de44 */
void CmMtpStatusMonitor::onEvent(const void *data)
{
	if (data == NULL || s_mtpMonitorEntries == NULL)
		return;
	const CmMtpStatusEvent *ev = static_cast<const CmMtpStatusEvent *>(data);
	bool prevConnected = m_registered;
	int mode = 0;
	m_client->Bgdl_81138498(&mode);
	int state = ev->status.state;
	if (mode == 1) {
		m_registered = cmIsMtpHostConnected(&ev->status);
	} else if (mode == 2) {
		if (!m_registered) {
			m_registered = cmIsMtpHostConnected(&ev->status);
			if (state == 7 || (m_lastRawState == 7 && state == 0))
				prevConnected = true;
		} else {
			if ((ev->status.flags & 0x200) != 0) {
				m_registered = false;
			} else if (ev->status.reason == 3 || ev->status.reason == 8 ||
				   ev->status.reason == 0 || ev->status.reason == 9) {
				m_registered = false;
			} else if (state == 4) {
				if (ev->status.registered == 4 || ev->status.registered == 3 ||
				    ev->status.registered == 2)
					m_registered = false;
			} else if (cmIsMtpHostConnected(&ev->status)) {
				prevConnected = false;
			}
		}
	}
	m_lastRawState = state;
	for (size_t i = 0; i < s_mtpMonitorEntries->size(); ++i) {
		CmMtpMonitorEntry &entry = s_mtpMonitorEntries->at(i);
		if (entry.onRawStatus != NULL)
			entry.onRawStatus(&ev->status);
		if (entry.onStatus != NULL && prevConnected != m_registered)
			entry.onStatus(m_registered, &ev->status);
	}
}

/* 0x8108dce6 */
int CmMtpStatusMonitor::Init(MtpClient *client)
{
	if (client == NULL)
		return MTP_SERVICE_ERROR_INVAL;
	m_client = client;
	if (s_mtpMonitorEntries != NULL)
		return MTP_SERVICE_ERROR_ALREADY;
	s_mtpMonitorEntries = new paf::vector<CmMtpMonitorEntry>();
	if (s_mtpMonitorEntries == NULL) {
		m_client = NULL;
		return MTP_SERVICE_ERROR_NOMEM;
	}
	return 0;
}

/* 0x8108dd40 */
int CmMtpStatusMonitor::Register(void (*onStatus)(bool, const MtpClientStatus *),
				 void (*onRawStatus)(const MtpClientStatus *))
{
	if (m_client == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	MtpClientStatus status;
	sce_paf_memset(&status, 0, sizeof(status));
	int ret = m_client->Bgdl_81138432(&status);
	if (ret != 0)
		return ret;
	if (s_mtpMonitorEntries->empty()) {
		m_registered = false;
		ret = SceMtpClient_C15D8AAB(m_client, this);
		if (ret != 0)
			return ret;
	}
	int id = m_nextId;
	CmMtpMonitorEntry entry;
	entry.onRawStatus = onRawStatus;
	entry.onStatus = onStatus;
	entry.id = id;
	s_mtpMonitorEntries->push_back(entry);
	++m_nextId;
	if (status.state == 4 || status.state == 3) {
		CmMtpStatusEvent ev;
		ev.type = 1;
		sce_paf_memcpy(&ev.status, &status, sizeof(status));
		onEvent(&ev);
	} else {
		m_lastRawState = status.state;
	}
	return id;
}

/* 0x8108db10 */
int CmMtpStatusMonitor::Unregister(int id)
{
	if (m_client == NULL || s_mtpMonitorEntries == NULL)
		return MTP_SERVICE_ERROR_NOTINIT;
	if (id == -1) {
		s_mtpMonitorEntries->clear();
		int ret = SceMtpClient_D0C57E1A(m_client);
		m_nextId = 0;
		return ret;
	}
	for (size_t i = 0; i < s_mtpMonitorEntries->size(); ++i) {
		if (s_mtpMonitorEntries->at(i).id == id) {
			s_mtpMonitorEntries->erase(s_mtpMonitorEntries->begin() + i);
			break;
		}
	}
	if (s_mtpMonitorEntries->empty()) {
		int ret = SceMtpClient_D0C57E1A(m_client);
		m_nextId = 0;
		return ret;
	}
	return 0;
}

/* 0x8108dbd8 */
void CmMtpStatusMonitor::Shutdown(void)
{
	Unregister(-1);
	if (s_mtpMonitorEntries != NULL) {
		delete s_mtpMonitorEntries;
		s_mtpMonitorEntries = NULL;
	}
	m_client = NULL;
}

CmMtpStatusMonitor *g_cmMtpMonitor = NULL;
paf::thread::RMutex g_cmMtpStatusMutex("SceGameDataMtpStatusEv", 0);
static paf::thread::RMutex s_stateTickMutex("SceGameDataMtpImmediate", 0);
MtpClientStatus g_cmCachedMtpStatus;
bool g_cmCachedMtpIsError = false;
static bool s_inStateTick = false;
static bool s_forceImmediateTick = false;
static int s_statePollCounter = 0;
static int s_retryCounter = 0;
static int s_selectedHostType = 0;
static bool s_hasSeenHost = false;
static bool s_memCardChecked = false;
static bool s_netCheckTransferDone = false;
static bool s_sysupchkPassed = false;
static bool s_sysupchkRunning = false;
static int s_connectErrorCode = 0;

int g_cmAppState = CM_STATE_INIT;
int g_cmResumeState = CM_STATE_LOAD_HOST_SELECT;
int g_cmPendingAction = 0;
int g_cmPendingMediaApp = 0;
int g_cmPendingHostType = 0;
int g_cmStorageMgmtMode = 0;
int g_cmSelectedCategory = 0;
bool g_cmStorageListOpen = false;
bool g_cmStorageMgmtPending = false;
bool g_cmMediaAppLaunchMode = false;
bool g_cmAppResumed = false;
bool g_cmConnectedPageOpen = false;
bool g_cmHostSelectLoading = false;
bool g_cmHostSelectDone = false;
bool g_cmHostSelectCancelled = false;
int g_cmHostSelectResult = 0;
int g_cmHostSelectMode = 0;
int g_cmHostTypeSelected = 0;
bool g_cmGamedataLoaded = false;
int g_cmInfoDialogId = 0;
bool g_cmSaveScrollOnReturn = false;
float g_cmSavedStorageScrollY = 0.0f;
bool g_cmSkipFirstTouchUnlock = true;
paf::IDParam g_cmNextPageId;
AccountBindPluginInterface *g_cmAccountBindIface = NULL;
ContentSizeManager *g_cmSizeManager = NULL;
void *g_cmGamedataPrivateHeapBase = NULL;
void *g_cmGamedataPrivateHeap = NULL;
bool g_cmBindCheckActive = false;
bool g_cmBindCheckOk = false;
bool g_cmBindCheckFailed = false;
bool g_cmBindCheckNeedSignup = false;
int g_cmBindCheckError = 0;
int g_cmBindCheckHostKind = 0;

static uint32_t cmGetIdParamHash(const paf::IDParam &param)
{
	return param.m_idhash;
}

/* 0x810cb300 */
const CmPageEventEntry g_cmInitEventTable[] = {
	{ 0xDA071F41u, cmOnButtonExportCB },
	{ 0xA6A662A8u, cmOnButtonImportCB },
	{ 0x90EB64ADu, cmOnButtonBackupCB },
	{ 0x6C933F1Du, cmOnButtonRestoreCB },
	{ 0x30FABC60u, cmOnButtonDeleteBackupCB },
	{ 0x8EC26AC2u, cmShowBackupUtilityHelp },
	{ 0xED4644EBu, cmOnOpenStorageMgmtCB },
	{ 0x3B4614BFu, cmOnHostConnectCB },
	{ 0x86F363C5u, cmOnSelectAppsCB },
	{ 0x7ECF65A5u, cmOnSelectVideoCB },
	{ 0x502C3EB9u, cmOnSelectMusicCB },
	{ 0xCFBE99C0u, cmOnSelectPhotoCB },
	{ 0xF23E3708u, cmOnPsPlusExportCB },
	{ 0xCF1E1298u, cmOnPsPlusImportCB },
	{ 0x20D590EBu, cmOnPsPlusAutoUploadCB },
	{ 0xFDD22D87u, cmOnPsPlusErrorHistoryCB },
	{ 0x686B2169u, cmShowAutoUploadHelp },
	{ 0x054C2DA8u, cmOnBackupUtilityHostCB },
	{ 0xA97AFCDAu, cmOnBackButtonCB },
	{ cmGetIdParamHash(paf::IDParam(0u)), NULL },
};

static void cmOnHostSelectResult(int32_t result, void *userData);
static void cmOnHostSelectUnloaded(const char *name);

/* 0x8100b6f2 */
void cmOnSizeUpdated(int category, SceUInt64 size)
{
	cmSetStorageCategorySize(static_cast<unsigned int>(category), size);
	if (g_cmSaveScrollOnReturn) {
		cmRestoreStorageListFocus(g_cmSaveScrollOnReturn ? 1 : 0, g_cmSavedStorageScrollY);
		g_cmSavedStorageScrollY = 0.0f;
		g_cmSaveScrollOnReturn = false;
	}
	if (category == CM_SIZE_CAT_PSP2_APP) {
		SceUInt64 tvRec = 0;
		SceUInt64 ebook = 0;
		if (g_cmSizeManager != NULL) {
			tvRec = g_cmSizeManager->m_umassSize;
			ebook = g_cmSizeManager->m_bookSize;
		}
		cmInsertExtraStorageRows(tvRec, ebook);
	}
	if (g_cmSizeManager == NULL)
		return;
	if (category == CM_SIZE_CAT_MC_FREE)
		cmSetStorageTotalSize(g_cmSizeManager->m_mcMaxSize);
	if ((g_cmSizeManager->m_doneMask & 0x000Fu) == 0x000Fu) {
		SceUInt64 gamesTotal = g_cmSizeManager->m_psp2AppSize +
				       g_cmSizeManager->m_pspGameSize +
				       g_cmSizeManager->m_ps1GameSize +
				       g_cmSizeManager->m_psmSize;
		cmSetStorageCategorySize(0, gamesTotal);
		g_cmSizeManager->m_doneMask =
			static_cast<SceUInt16>((g_cmSizeManager->m_doneMask & ~0x000Fu) | 0x0800u);
	}
	if ((g_cmSizeManager->m_doneMask & 0x0030u) == 0x0030u) {
		SceUInt64 saveTotal = g_cmSizeManager->m_pspSavedataSize +
				      g_cmSizeManager->m_ps1SavedataSize;
		cmSetStorageCategorySize(5, saveTotal);
		g_cmSizeManager->m_doneMask =
			static_cast<SceUInt16>((g_cmSizeManager->m_doneMask & ~0x0030u) | 0x1000u);
	}
	if ((g_cmSizeManager->m_doneMask & 0x3FC0u) == 0x3FC0u) {
		g_cmSizeManager->m_systemOtherSize = g_cmSizeManager->GetOtherSize();
		cmSetStorageCategorySize(14, g_cmSizeManager->m_systemOtherSize);
		g_cmSizeManager->m_otherTotalSize = g_cmSizeManager->m_systemOtherSize +
						    g_cmSizeManager->m_downloadDirSize +
						    g_cmSizeManager->m_umassSize +
						    g_cmSizeManager->m_bookSize;
		cmSetStorageCategorySize(13, g_cmSizeManager->m_otherTotalSize);
		g_cmSizeManager->m_hasCachedFreeSpace = true;
		g_cmSizeManager->m_doneMask = 0;
		cmMarkStorageBarsReady();
	}
	cmUpdateStorageBars();
}

/* 0x8100b86a */
void cmOnAccountBindCheckDone(const AccountBindResult *result, void *userData)
{
	(void)userData;
	if (result->status == 0) {
		g_cmBindCheckFailed = false;
		g_cmBindCheckOk = true;
		if (result->hostKind == 1) {
			g_cmBindCheckHostKind = 1;
			g_cmBindCheckOk = true;
		} else if (result->hostKind == 2) {
			g_cmBindCheckHostKind = 2;
			if (result->bindState == 2) {
				g_cmBindCheckOk = true;
			} else {
				g_cmBindCheckOk = false;
				g_cmBindCheckNeedSignup = false;
			}
		}
	} else if (result->status == -3) {
		g_cmBindCheckOk = false;
		g_cmBindCheckFailed = true;
	} else if (result->status == -4) {
		g_cmBindCheckOk = false;
		g_cmBindCheckNeedSignup = true;
	} else if (result->errorCode != 0) {
		g_cmBindCheckError = result->errorCode;
	}
	if (g_cmAccountBindIface != NULL)
		g_cmAccountBindIface->stop();
	g_cmBindCheckActive = false;
}

/* 0x8100b946 */
void cmOnAccountBindPluginLoaded(paf::Plugin *plugin)
{
	if (plugin != NULL) {
		g_cmAccountBindIface = static_cast<AccountBindPluginInterface *>(
			plugin->GetInterface(1));
	}
}

/* 0x8100bd38 */
void cmOnMtpStatusEvent(bool isError, const MtpClientStatus *status)
{
	g_cmMtpStatusMutex.Lock();
	sce_paf_memcpy(&g_cmCachedMtpStatus, status, sizeof(MtpClientStatus));
	g_cmCachedMtpIsError = isError;
	g_cmMtpStatusMutex.Unlock();
	if (s_inStateTick) {
		s_stateTickMutex.Lock();
		s_forceImmediateTick = true;
		s_stateTickMutex.Unlock();
	} else {
		paf::thread::RMutex::main_thread_mutex.Lock();
		cmScheduleStateTick(g_cmHeaderScene, 0.0f);
		paf::thread::RMutex::main_thread_mutex.Unlock();
	}
}

void cmOnMtpDisconnectEvent(const MtpClientStatus *status)
{
	(void)status;
}

/* 0x8100bdc6 */
static void cmOnHostSelectUnloaded(const char *name)
{
	(void)name;
	g_cmHostSelectLoading = false;
	g_cmHostSelectDone = true;
	if (g_cmHostSelectResult >= 0)
		s_selectedHostType = g_cmHostSelectResult;
	if (g_cmHostSelectResult != -3 && g_cmHostSelectResult != -2)
		g_cmHostSelectCancelled = true;
	if (g_cmMediaAppLaunchMode)
		g_cmHostSelectCancelled = false;
}

/* 0x8100be2a */
static void cmOnHostSelectResult(int32_t result, void *userData)
{
	(void)userData;
	g_cmHostSelectResult = result;
	paf::Plugin *plugin = paf::Plugin::Find("host_select_plugin");
	if (plugin != NULL)
		paf::Plugin::UnloadAsync(plugin, cmOnHostSelectUnloaded, 0);
}

/* 0x81006fc4 */
void cmLoadHostSelectPlugin(int mode)
{
	g_cmHostSelectMode = mode;
	g_cmHostSelectDone = false;
	g_cmHostSelectCancelled = false;
	g_cmHostSelectLoading = true;
	paf::Plugin::InitParam param;
	param.name = "host_select_plugin";
	param.caller_name = "__main__";
	param.resource_file = "vs0:app/NPXS10026/host_select_plugin.rco";
	param.set_param_func = host_select_plugin_set_param;
	param.init_func = host_select_plugin_init;
	param.start_func = host_select_plugin_start;
	param.stop_func = host_select_plugin_stop;
	param.exit_func = host_select_plugin_exit;
	param.draw_priority = 80;
	param.arguments["mode"] = paf::Plugin::Argument(mode);
	param.arguments["client"] = paf::Plugin::Argument(
		reinterpret_cast<int32_t>(cmGetMtpClient()));
	param.notify_callback = cmOnHostSelectResult;
	cmShowBusyIndicator(350.0f, 1.0f);
	paf::Plugin::LoadAsync(param, NULL, 0);
}

/* 0x8100858c */
int cmGetMtpStatusSnapshot(CmMtpStatusSnapshot *outSnapshot)
{
	if (g_cmMtpMonitor == NULL || outSnapshot == NULL)
		return -1;
	MtpClientStatus status;
	g_cmMtpStatusMutex.Lock();
	sce_paf_memcpy(&status, &g_cmCachedMtpStatus, sizeof(status));
	bool isErr = g_cmCachedMtpIsError;
	g_cmMtpStatusMutex.Unlock();
	outSnapshot->isConnected = (status.state == 4 || status.state == 3);
	outSnapshot->rawState = status.state;
	int hostType = 0;
	if (status.kind == 2) {
		hostType = 1;
	} else if (status.kind == 1) {
		hostType = (status.linkType == 6) ? 3 : 2;
	}
	outSnapshot->hostType = hostType;
	outSnapshot->hostKind = status.version;
	outSnapshot->isSignedOut = ((status.flags & 1) != 0);
	outSnapshot->isBoundFlag = isErr;
	return 0;
}

/* 0x81008644 */
void cmScheduleStateTick(paf::ui::Handler *handler, float delayMs)
{
	if (handler == NULL)
		return;
	if (s_forceImmediateTick) {
		s_stateTickMutex.Lock();
		s_forceImmediateTick = false;
		delayMs = 0.0f;
		s_stateTickMutex.Unlock();
	}
	handler->SetTimerListener(0x1000000, delayMs,
				  new paf::ui::EventCBListener(cmStateTick, NULL));
}

/* 0x810086d0 */
int cmHandleAppParam(void)
{
	char param[1024];
	sce_paf_memset(param, 0, sizeof(param));
	int ret = sceAppMgrGetAppParam(param);
	if (ret != 0)
		return ret;
	param[sizeof(param) - 1] = '\0';

	if (sce_paf_strncmp(param, "hostselect?app=video", sce_paf_strlen("hostselect?app=video")) == 0) {
		g_cmMediaAppLaunchMode = true;
		g_cmPendingMediaApp = 1;
	}
	if (sce_paf_strncmp(param, "hostselect?app=music", sce_paf_strlen("hostselect?app=music")) == 0) {
		g_cmMediaAppLaunchMode = true;
		g_cmPendingMediaApp = 2;
	}
	if (sce_paf_strncmp(param, "hostselect?app=photo", sce_paf_strlen("hostselect?app=photo")) == 0) {
		g_cmMediaAppLaunchMode = true;
		g_cmPendingMediaApp = 3;
	}

	if (sce_paf_strncmp(param, "hostconnect", sce_paf_strlen("hostconnect")) == 0 ||
	    sce_paf_strncmp(param, "psla:hostconnect", sce_paf_strlen("psla:hostconnect")) == 0) {
		if (g_cmAppState > CM_STATE_WAIT_GAMEDATA_UNLOAD_HOST) {
			if (g_cmSizeManager != NULL)
				g_cmSizeManager->Cancel();
			g_cmStorageMgmtPending = false;
			g_cmPendingAction = 0;
			bool needClose = (g_cmCurrentPageId.GetIDHash() == 0xC50D20F8u ||
					  g_cmCurrentPageId.GetIDHash() == 0xC9C8D9C4u);
			if (needClose)
				cmCloseCurrentPageCore(3);
			cmHideFooterNotice();
			if (paf::Plugin::Find("gamedata_plugin") != NULL) {
				paf::Plugin::UnloadAsync("gamedata_plugin", NULL, 0);
				g_cmAppState = CM_STATE_WAIT_GAMEDATA_UNLOAD_HOST;
			} else {
				if (g_cmStorageListOpen) {
					g_cmSaveScrollOnReturn = false;
					g_cmSavedStorageScrollY = 0.0f;
					cmDestroyStorageList();
					cmFurlDestroy();
					cmHideBackButton(0.0f);
					g_cmStorageListOpen = false;
				}
				g_cmAppState = CM_STATE_LOAD_HOST_SELECT;
			}
		} else if (g_cmAppState == CM_STATE_WAIT_HOST_SELECT && g_cmMediaAppLaunchMode) {
			g_cmMediaAppLaunchMode = false;
			cmCancelNetCheck();
			cmClosePsPlusDialog();
			cmShowBusyIndicator(350.0f, 1.0f);
			if (g_cmHostSelectLoading) {
				paf::Plugin *plugin = paf::Plugin::Find("host_select_plugin");
				if (plugin != NULL) {
					void (**iface)(void) = static_cast<void (**)(void)>(
						plugin->GetInterface(1));
					if (iface != NULL)
						(*iface)();
				}
			}
			g_cmHostSelectResult = 0;
			g_cmHostSelectDone = false;
			g_cmHostSelectCancelled = false;
			g_cmAppState = CM_STATE_LOAD_HOST_SELECT;
		}
		return 0;
	}

	if (sce_paf_strncmp(param, "mc_mgmt", sce_paf_strlen("mc_mgmt")) == 0 ||
	    sce_paf_strncmp(param, "psla:mc_mgmt", sce_paf_strlen("psla:mc_mgmt")) == 0) {
		g_cmMediaAppLaunchMode = false;
		if (g_cmAppState <= CM_STATE_ROOT_IDLE) {
			cmCancelNetCheck();
			cmClosePsPlusDialog();
			cmShowBusyIndicator(350.0f, 1.0f);
			g_cmConnectedPageOpen = false;
			s_memCardChecked = false;
			s_netCheckTransferDone = false;
			g_cmSelectedCategory = 0;
			if (g_cmAccountBindIface != NULL)
				g_cmAccountBindIface->stop();
			g_cmBindCheckHostKind = 0;
			g_cmBindCheckFailed = false;
			g_cmBindCheckOk = false;
			g_cmBindCheckNeedSignup = false;
			g_cmBindCheckActive = false;
			if (paf::Plugin::Find("sysupchk_plugin") != NULL)
				paf::Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
			if (paf::Plugin::Find("gamedata_plugin") != NULL) {
				paf::Plugin::UnloadAsync("gamedata_plugin", NULL, 0);
				g_cmAppState = CM_STATE_WAIT_GAMEDATA_UNLOAD_MC;
			} else {
				if (cmHasActiveDialog(-1))
					cmCloseActiveDialog();
				if (g_cmInfoDialogId > 0) {
					cmCloseDialog(g_cmInfoDialogId);
					g_cmInfoDialogId = 0;
				}
				if (g_cmCurrentPageId.GetIDHash() == 0x71902819u) {
					cmCancelBackupRestore();
					g_cmAppState = CM_STATE_WAIT_BACKUP_ERROR;
				} else {
					g_cmAppState = CM_STATE_ENTER_STORAGE_MGMT;
				}
			}
			if (g_cmHostSelectLoading) {
				paf::Plugin *plugin = paf::Plugin::Find("host_select_plugin");
				if (plugin != NULL) {
					void (**iface)(void) = static_cast<void (**)(void)>(
						plugin->GetInterface(1));
					if (iface != NULL)
						(*iface)();
				}
			}
			g_cmHostSelectResult = 0;
			g_cmHostSelectDone = false;
			g_cmHostSelectCancelled = false;
			g_cmStorageMgmtPending = true;
		} else if (g_cmAppState < CM_STATE_ENTER_STORAGE_MGMT) {
			g_cmAppState = CM_STATE_ENTER_STORAGE_MGMT;
		}
		g_cmStorageMgmtMode = 3;
		return 0;
	}

	if (!g_cmMediaAppLaunchMode)
		g_cmAppState = CM_STATE_ENTER_ROOT_PAGE;
	return ret;
}

/* 0x81009906 */
void cmOnPageReady(int32_t eventType, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	paf::ui::Widget *page = static_cast<paf::ui::Widget *>(userData);
	if (page == NULL)
		return;
	paf::IDParam pageId = page->m_name;
	if (pageId.GetIDHash() == 0x5E5BC488u) {
		paf::ui::Widget *btn = NULL;
		switch (g_cmPendingAction) {
		case 0:
			btn = page->FindChild(paf::IDParam(0xA6A662A8u), 0);
			break;
		case 1:
			btn = page->FindChild(paf::IDParam(0xDA071F41u), 0);
			break;
		case 2:
			btn = page->FindChild(paf::IDParam(0x90EB64ADu), 0);
			break;
		case 3:
			btn = page->FindChild(paf::IDParam(0x6C933F1Du), 0);
			break;
		case 4:
			btn = page->FindChild(paf::IDParam(0x30FABC60u), 0);
			break;
		case 5:
			btn = page->FindChild(paf::IDParam(0x054C2DA8u), 0);
			break;
		default:
			break;
		}
		if (btn != NULL) {
			btn->SetFocus(0);
			g_cmPendingAction = 0;
		}
	}
	if (pageId.GetIDHash() == 0x5BC245F4u) {
		paf::ui::Widget *btn = NULL;
		switch (g_cmPendingAction) {
		case 0:
			btn = page->FindChild(paf::IDParam(0xCF1E1298u), 0);
			break;
		case 1:
			btn = page->FindChild(paf::IDParam(0xF23E3708u), 0);
			break;
		case 2:
			btn = page->FindChild(paf::IDParam(0x20D590EBu), 0);
			break;
		case 3:
			btn = page->FindChild(paf::IDParam(0xFDD22D87u), 0);
			break;
		default:
			break;
		}
		if (btn != NULL) {
			btn->SetFocus(0);
			g_cmPendingAction = 0;
		}
	}
	if (pageId.GetIDHash() == 0xE8F15A1Cu) {
		if (g_cmPendingAction == 1)
			cmUpdateTitleForWidget(paf::IDParam(0x142DDFCEu));
		else if (g_cmPendingAction == 0)
			cmUpdateTitleForWidget(paf::IDParam(0x67A0BF77u));
	}
}

static void cmLaunchPendingMediaAppUri(void)
{
	char uri[0x40];
	sce_paf_memset(uri, 0, sizeof(uri));
	if (g_cmPendingMediaApp == 2)
		sce_paf_strncpy(uri, "music:", sizeof(uri) - 1);
	if (g_cmPendingMediaApp == 1)
		sce_paf_strncpy(uri, "video:", sizeof(uri) - 1);
	if (g_cmPendingMediaApp == 3)
		sce_paf_strncpy(uri, "photo:", sizeof(uri) - 1);
	g_cmMediaAppLaunchMode = false;
	sceAppMgrLaunchAppByUri(0x20000, uri);
}

#if FW_TYPE_CEX
static void cmOnSysupchkResult(int result, void *)
{
	if (result < 0) {
		paf::Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
		s_connectErrorCode = result;
	} else {
		if ((result & 0xf) != 1)
			s_sysupchkPassed = true;
		paf::Plugin::UnloadAsync("sysupchk_plugin", NULL, 0);
	}
}

static void cmOnSysupchkUnloaded(const char *)
{
	s_sysupchkRunning = false;
}

static void cmStartSysupchk(bool forced)
{
	if (vshSysconIsIduMode() != 0) {
		s_sysupchkPassed = true;
	} else if (!s_sysupchkRunning) {
		s_sysupchkRunning = true;
		s_connectErrorCode = 0;
		ShellSysupchkParam param;
		param.caller = "__main__";
		param.callback = cmOnSysupchkResult;
		param.reserved = reinterpret_cast<void *>(cmOnSysupchkUnloaded);
		param.checkMode = forced ? 1 : 2;
		param.dialogMode = 4;
		param.launchMode = 1;
		param.acceptedFlag = 0;
		param.npCacheOpt = 1;
		param.npCheckLevel = s_selectedHostType == 1 ? 1 : 4;
		ShellSysupchkInitParam init;
		init.SetParam(param);
		init.Load(NULL, 0);
	}
}
#endif

float cmStateTickCore()
{
	CmMtpStatusSnapshot snap;
	sce_paf_memset(&snap, 0, sizeof(snap));
	float nextDelayMs = 16.0f;
	if (s_inStateTick)
		return 0.0f;
	s_inStateTick = true;

	switch (g_cmAppState) {
	case CM_STATE_INIT:
		if (cmGetMtpStatusSnapshot(&snap) < 0)
			break;
		if (!snap.isBoundFlag && s_selectedHostType == 0) {
			g_cmAppState = CM_STATE_HANDLE_DISCONNECT;
			break;
		}
		if (g_cmHostTypeSelected != snap.hostType && g_cmAppResumed)
			g_cmAppResumed = false;
		if (s_selectedHostType == 2) {
			g_cmAppState = CM_STATE_PREPARE_PSPLUS_PAGE;
			break;
		}
		s_retryCounter = 0;
		/* fall through */
	case CM_STATE_CHECK_HOST_VERSION: {
		g_cmAppState = CM_STATE_CHECK_HOST_VERSION;
		SceInt32 versionInfo[9];
		if (cmMtpGetHostVersion(versionInfo) != 0)
			break;
		if (versionInfo[0] == CM_ERROR_WAIT_VERSION) {
			if (!s_sysupchkRunning) {
#if FW_TYPE_CEX
				s_sysupchkPassed = false;
				cmStartSysupchk(true);
#else
				s_sysupchkPassed = true;
#endif
			}
			g_cmAppState = CM_STATE_WAIT_CONNECT_DIALOG;
			break;
		}
		if (versionInfo[0] != 0) {
			cmShowErrorDialog(versionInfo[0], snap.hostType);
			g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
			break;
		}
		if (!snap.isBoundFlag) {
			if (++s_retryCounter <= 16)
				g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
			else
				nextDelayMs = 1000.0f;
			break;
		}
		s_hasSeenHost = true;
		g_cmHostTypeSelected = snap.hostType;
	}
		/* fall through */
	case CM_STATE_SHOW_CONNECT_WAIT:
		if (s_sysupchkPassed) {
			g_cmAppState = CM_STATE_START_ACCOUNT_BIND;
			break;
		}
		if (!s_sysupchkRunning) {
			g_cmAppState = CM_STATE_SHOW_CONNECT_WAIT;
			if (!cmHasActiveDialog(-1))
				cmShowWaitDialog();
#if FW_TYPE_CEX
			s_sysupchkPassed = false;
			cmStartSysupchk(false);
#else
			s_sysupchkPassed = true;
#endif
		}
		/* fall through */
	case CM_STATE_WAIT_CONNECT_DIALOG:
		g_cmAppState = CM_STATE_WAIT_CONNECT_DIALOG;
		if (s_sysupchkRunning) {
			nextDelayMs = 1000.0f;
			break;
		}
		if (!s_sysupchkPassed) {
			if (s_connectErrorCode < 0)
				cmShowErrorDialog(s_connectErrorCode, g_cmHostTypeSelected);
			g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
			break;
		}
		/* fall through */
	case CM_STATE_START_ACCOUNT_BIND:
		g_cmAppState = CM_STATE_START_ACCOUNT_BIND;
		if (g_cmAccountBindIface != NULL && !g_cmBindCheckActive) {
			if (cmHasActiveDialog(-1))
				cmCloseActiveDialog();
			g_cmBindCheckNeedSignup = false;
			g_cmBindCheckError = 0;
			g_cmBindCheckActive = true;
			g_cmAccountBindIface->start(cmOnAccountBindCheckDone, NULL);
			g_cmAppState = CM_STATE_WAIT_ACCOUNT_BIND;
		}
		break;

	case CM_STATE_WAIT_ACCOUNT_BIND:
		if (cmGetMtpStatusSnapshot(&snap) >= 0) {
			if (g_cmBindCheckActive) {
				if (!snap.isConnected) {
					g_cmAccountBindIface->stop();
					g_cmBindCheckActive = false;
					g_cmAppState = CM_STATE_HANDLE_DISCONNECT;
				}
			} else if (g_cmBindCheckNeedSignup) {
				g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
				sceAppMgrLaunchAppByName(0x60000, "NPXS10018", NULL);
			} else if (g_cmBindCheckFailed) {
				g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
			} else if (!g_cmBindCheckOk) {
				if (g_cmBindCheckError != 0)
					cmShowErrorDialog(g_cmBindCheckError, snap.hostType);
				g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
			} else {
				g_cmAppState = CM_STATE_CHECK_MEMORY_CARD;
			}
		}
		break;

	case CM_STATE_CHECK_MEMORY_CARD:
		if (!s_memCardChecked) {
			if (!paf::LocalFile::Exists("ux0:")) {
				const wchar_t *msg = g_cmPlugin->GetString(paf::IDParam(0x5197ACEAu));
				paf::wstring ws;
				if (msg != NULL)
					ws.assign(msg, sce_paf_wcslen(msg));
				cmShowFooterNotice(ws);
				g_cmAppState = CM_STATE_NO_MEMORY_CARD;
				break;
			}
			s_memCardChecked = true;
		}
		g_cmAppState = CM_STATE_ENTER_CONNECTED_PAGE;
		break;

	case CM_STATE_START_NET_CHECK_TRANSFER:
		if (s_netCheckTransferDone && g_cmConnectedPageOpen) {
			g_cmAppState = CM_STATE_ENTER_CONNECTED_PAGE;
		} else {
			cmStartNetCheck(NULL, 4);
			g_cmAppState = CM_STATE_WAIT_NET_CHECK_TRANSFER;
		}
		break;

	case CM_STATE_WAIT_NET_CHECK_TRANSFER: {
		int ncResult = 0;
		if (cmGetNetCheckResult(&ncResult)) {
			if (ncResult != 0) {
				g_cmAppState = CM_STATE_LOAD_HOST_SELECT;
			} else {
				s_netCheckTransferDone = true;
				g_cmAppState = CM_STATE_CHECK_MEMORY_CARD;
			}
		}
		break;
	}

	case CM_STATE_RESET_TO_HOST_SELECT:
		if (cmHasActiveDialog(-1))
			cmCloseActiveDialog();
		if (g_cmBindCheckActive && g_cmAccountBindIface != NULL) {
			g_cmAccountBindIface->stop();
			g_cmBindCheckActive = false;
		}
		cmHideBackButton(0.0f);
		g_cmConnectedPageOpen = false;
		g_cmAppResumed = false;
		s_hasSeenHost = false;
		g_cmHostTypeSelected = 0;
		g_cmBindCheckOk = false;
		g_cmBindCheckFailed = false;
		g_cmBindCheckNeedSignup = false;
		cmShowBusyIndicator(350.0f, 1.0f);
		cmCloseCurrentPageCore(0);
		g_cmAppState = CM_STATE_LOAD_HOST_SELECT;
		break;

	case CM_STATE_WAIT_DISCONNECT_DIALOG:
		if (cmGetMtpStatusSnapshot(&snap) >= 0) {
			if (snap.isConnected && cmHasActiveDialog(-1) && snap.hostType == 0) {
				cmCloseActiveDialog();
				g_cmAppState = CM_STATE_INIT;
			}
		}
		break;

	case CM_STATE_ENTER_CONNECTED_PAGE:
		if (g_cmMediaAppLaunchMode) {
			cmLaunchPendingMediaAppUri();
			g_cmAppState = CM_STATE_WAIT_MEDIA_APP_RETURN;
			break;
		}
		if (cmHasActiveDialog(-1) &&
		    ((g_cmPendingAction != 2 && g_cmPendingAction != 3 && g_cmPendingAction != 4) ||
		     !cmIsBackupActive())) {
			cmCloseActiveDialog();
		}
		if (g_cmAppResumed) {
			if (g_cmCurrentPage != NULL)
				cmHideWidgetHeld(g_cmCurrentPage);
			g_cmAppResumed = false;
			if (g_cmConnectedPageOpen) {
				cmHideBusyIndicator(350.0f);
				g_cmAppState = CM_STATE_MONITOR_CONNECTION;
				s_statePollCounter = 0;
				break;
			}
		}
		cmSetTransferState(g_cmHostTypeSelected, s_selectedHostType, "");
		cmApplyHostTypeUi(g_cmHostTypeSelected);
		g_cmConnectedPageOpen = true;
		cmSwitchPage(g_cmNextPageId, 3);
		cmHideBusyIndicator(-1.0f);
		g_cmAppState = CM_STATE_MONITOR_CONNECTION;
		s_statePollCounter = 0;
		break;

	case CM_STATE_MONITOR_CONNECTION: {
		int prevPoll = s_statePollCounter;
		s_statePollCounter = (s_statePollCounter + 1) % 10;
		if (prevPoll != 0 || cmGetMtpStatusSnapshot(&snap) < 0)
			break;
		if (s_selectedHostType == 0) {
			if (snap.isSignedOut && snap.isConnected) {
				if (g_cmCurrentPageId.GetIDHash() != 0x71902819u)
					g_cmAppState = CM_STATE_HANDLE_DISCONNECT;
				break;
			}
			if (!snap.isConnected) {
				if (g_cmCurrentPageId.GetIDHash() == 0x71902819u &&
				    cmCancelBackupRestore() == -4)
					g_cmAppState = CM_STATE_WAIT_BACKUP_ERROR;
				else
					g_cmAppState = CM_STATE_HANDLE_DISCONNECT;
				break;
			}
		} else if (s_selectedHostType == 1 && !snap.isBoundFlag) {
			if (g_cmCurrentPageId.GetIDHash() != 0x71902819u) {
				g_cmAppState = CM_STATE_HANDLE_DISCONNECT;
				break;
			}
		}
		if (g_cmAppResumed)
			g_cmAppState = CM_STATE_CHECK_RETURN_FROM_APP;
		break;
	}

	case CM_STATE_HANDLE_DISCONNECT:
		if (cmGetMtpStatusSnapshot(&snap) < 0)
			break;
		cmShowBusyIndicator(350.0f, 1.0f);
		if (snap.hostKind == 6) {
			cmShowErrorDialog(CM_ERROR_HOST_DB_ERROR, g_cmHostTypeSelected);
		} else if (s_hasSeenHost) {
			if (g_cmHostTypeSelected == 1) {
				uint32_t msgHash = snap.isSignedOut ? 0xFC667251u : 0xE6446368u;
				cmShowSimpleMessageDialog(paf::wstring(g_cmPlugin->GetString(paf::IDParam(msgHash))));
			} else if (snap.isConnected) {
				cmShowErrorDialog(CM_ERROR_HOST_CONNECT_FAILED, g_cmHostTypeSelected);
			} else {
				paf::IDParam message;
				message.m_idhash = (g_cmHostTypeSelected == 3)
					? 0xF23551C7u : 0x4CC21C81u;
				cmShowSimpleMessageDialog(paf::wstring(g_cmPlugin->GetString(message)));
			}
		} else if (snap.isConnected) {
			SceInt32 err = (snap.hostType == 1)
				? CM_ERROR_HOST_REJECTED : CM_ERROR_HOST_CONNECT_FAILED;
			cmShowErrorDialog(err, g_cmHostTypeSelected);
		}
		g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
		break;

	case CM_STATE_WAIT_BACKUP_ERROR:
		if (g_cmCurrentPageId.GetIDHash() != 0x71902819u ||
		    cmCancelBackupRestore() != -4) {
			g_cmAppState = g_cmStorageMgmtPending
				? CM_STATE_ENTER_STORAGE_MGMT : CM_STATE_HANDLE_DISCONNECT;
		}
		break;

	case CM_STATE_LOAD_HOST_SELECT:
		if (g_cmStorageMgmtPending) {
			g_cmAppState = CM_STATE_ENTER_STORAGE_MGMT;
			break;
		}
		if (!g_cmHostSelectLoading) {
			int mode = g_cmMediaAppLaunchMode ? 3 : (g_cmHostSelectCancelled ? 1 : 0);
			cmLoadHostSelectPlugin(mode);
			g_cmAppState = CM_STATE_WAIT_HOST_SELECT;
		}
		break;

	case CM_STATE_WAIT_HOST_SELECT:
		if (g_cmMediaAppLaunchMode && g_cmAppResumed) {
			g_cmAppResumed = false;
			if (g_cmHostSelectMode != 3) {
				g_cmConnectedPageOpen = false;
				int nextState = CM_STATE_LOAD_HOST_SELECT;
				if (g_cmHostSelectLoading) {
					paf::Plugin *plugin = paf::Plugin::Find("host_select_plugin");
					if (plugin != NULL) {
						void (**iface)(void) = static_cast<void (**)(void)>(
							plugin->GetInterface(1));
						if (iface != NULL) {
							(*iface)();
							nextState = CM_STATE_WAIT_HOST_SELECT_UNLOAD;
						}
					}
				}
				g_cmAppState = nextState;
				break;
			}
		}
		if (!g_cmHostSelectDone) {
			nextDelayMs = 1000.0f;
			break;
		}
		if (cmGetMtpStatusSnapshot(&snap) < 0)
			break;
		g_cmAppResumed = false;
		if (g_cmHostSelectResult >= 0 && g_cmHostSelectResult <= 1) {
			g_cmNextPageId = paf::IDParam(0x5E5BC488u);
			g_cmConnectedPageOpen = false;
			g_cmAppState = CM_STATE_INIT;
		} else if (g_cmHostSelectResult == 2) {
			g_cmNextPageId = paf::IDParam(0x5BC245F4u);
			g_cmConnectedPageOpen = false;
			g_cmAppState = CM_STATE_WAIT_NET_CHECK_PSPLUS;
			cmStartNetCheck(NULL, 1);
		} else if (g_cmHostSelectResult == -1) {
			if (g_cmHostSelectMode == 3) {
				cmLaunchPendingMediaAppUri();
				g_cmAppState = CM_STATE_WAIT_MEDIA_APP_RETURN;
			} else {
				g_cmAppState = g_cmConnectedPageOpen
					? CM_STATE_INIT : CM_STATE_ENTER_ROOT_PAGE;
			}
		} else {
			g_cmAppState = CM_STATE_LOAD_HOST_SELECT;
		}
		break;

	case CM_STATE_WAIT_HOST_SELECT_UNLOAD:
		if (g_cmHostSelectDone)
			g_cmAppState = CM_STATE_LOAD_HOST_SELECT;
		break;

	case CM_STATE_WAIT_NET_CHECK_PSPLUS: {
		int ncResult = 0;
		if (cmGetNetCheckResult(&ncResult))
			g_cmAppState = (ncResult == 0)
				? CM_STATE_PREPARE_PSPLUS_PAGE : CM_STATE_LOAD_HOST_SELECT;
		break;
	}

	case CM_STATE_PREPARE_PSPLUS_PAGE:
		g_cmNextPageId = paf::IDParam(0x5BC245F4u);
		g_cmAppState = CM_STATE_CHECK_MEMORY_CARD;
		break;

	case CM_STATE_CHECK_RETURN_FROM_APP:
		if (g_cmMediaAppLaunchMode) {
			g_cmAppResumed = false;
			int nextState = CM_STATE_LOAD_HOST_SELECT;
			if (g_cmHostSelectLoading) {
				paf::Plugin *plugin = paf::Plugin::Find("host_select_plugin");
				if (plugin != NULL) {
					void (**iface)(void) = static_cast<void (**)(void)>(
						plugin->GetInterface(1));
					if (iface != NULL) {
						(*iface)();
						nextState = CM_STATE_WAIT_HOST_SELECT_UNLOAD;
					}
				}
			}
			g_cmAppState = nextState;
		} else if (g_cmConnectedPageOpen) {
			if (g_cmCurrentPageId.GetIDHash() == 0x5BC245F4u) {
				g_cmAppState = CM_STATE_PREPARE_PSPLUS_PAGE;
			} else {
				s_retryCounter = 0;
				g_cmAppState = CM_STATE_WAIT_RECONNECT;
			}
		} else {
			g_cmAppState = CM_STATE_RESET_TO_HOST_SELECT;
		}
		break;

	case CM_STATE_WAIT_RECONNECT:
		if (cmGetMtpStatusSnapshot(&snap) >= 0 &&
		    (snap.isConnected || ++s_retryCounter >= 32)) {
			if (g_cmCurrentPageId.GetIDHash() == 0x71902819u) {
				g_cmAppState = CM_STATE_ENTER_CONNECTED_PAGE;
			} else if (g_cmHostTypeSelected == snap.hostType || s_selectedHostType != 0) {
				g_cmAppState = CM_STATE_INIT;
			} else if (g_cmCurrentPageId.GetIDHash() == 0x71902819u &&
				   cmCancelBackupRestore() == -4) {
				g_cmAppState = CM_STATE_WAIT_BACKUP_ERROR;
			} else {
				g_cmAppState = CM_STATE_HANDLE_DISCONNECT;
			}
		}
		break;

	case CM_STATE_WAIT_MEDIA_APP_RETURN:
		if (g_cmAppResumed)
			g_cmAppState = CM_STATE_CHECK_RETURN_FROM_APP;
		break;

	case CM_STATE_NO_MEMORY_CARD:
		break;

	case CM_STATE_ENTER_ROOT_PAGE:
		g_cmNextPageId = paf::IDParam(0xC50D20F8u);
		cmSwitchPage(g_cmNextPageId, 3);
		cmHideBusyIndicator(-1.0f);
		g_cmConnectedPageOpen = false;
		g_cmAppState = CM_STATE_ROOT_IDLE;
		break;

	case CM_STATE_ROOT_IDLE:
		if (g_cmAppResumed) {
			if (g_cmCurrentPage != NULL)
				cmHideWidgetHeld(g_cmCurrentPage);
			g_cmAppResumed = false;
		}
		break;

	case CM_STATE_ENTER_STORAGE_MGMT:
		if (g_cmHostSelectLoading)
			break;
		g_cmNextPageId = paf::IDParam(0xC9C8D9C4u);
		cmResetAndOpenRootPage(g_cmStorageMgmtMode);
		if (!g_cmStorageListOpen) {
			CmStorageListContext *ctx = cmFurlCreate(g_cmPlugin, g_cmCurrentPage);
			cmCreateStorageList(ctx);
			for (int i = 0; i < 11; ++i) {
				cmSetStorageCategoryCallback(
					g_cmStorageClickTable[i].callback,
					g_cmStorageClickTable[i].categoryIndex);
			}
			cmShowBackButton(0.0f);
			g_cmStorageListOpen = true;
		}
		cmHideBusyIndicator(350.0f);
		if (g_cmStorageMgmtPending) {
			if (g_cmSizeManager != NULL)
				g_cmSizeManager->Start();
			g_cmStorageMgmtPending = false;
			g_cmHostSelectCancelled = false;
		}
		g_cmAppState = CM_STATE_STORAGE_MGMT_IDLE;
		/* fall through */

	case CM_STATE_STORAGE_MGMT_IDLE:
		if (g_cmAppResumed) {
			if (g_cmCurrentPage != NULL) {
				cmHideWidgetHeld(g_cmCurrentPage);
				if (g_cmSizeManager != NULL)
					g_cmSizeManager->Start();
			}
			g_cmAppResumed = false;
		}
		break;

	default:
		break;
	}

	s_inStateTick = false;
	return nextDelayMs;
}

/* 0x8100a00a */
void cmStateTick(int32_t eventType, paf::ui::Handler *self, paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)e;
	(void)userData;
	float delayMs = cmStateTickCore();
	cmScheduleStateTick(self, delayMs);
}
