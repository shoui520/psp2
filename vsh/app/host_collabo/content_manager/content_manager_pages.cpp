/*
 * content_manager_pages.cpp: Page navigation callbacks, storage category click
 * handlers, gamedata_plugin loader, and FurlStack helper for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL
 * 0x81006d40..0x81006f86, 0x81007240..0x8100858c, 0x81009186..0x81009906, 0x81013bb8..0x81013cc2).
 */
#include "content_manager_pages.h"
#include "content_manager_state.h"
#include "content_manager_ui.h"
#include "content_manager_shell_ui.h"
#include "content_manager_dialogs.h"
#include "content_manager_mtp.h"
#include "content_manager_storage_list.h"

#include <appmgr.h>
#include <framework.h>
#include <inputdevice/inputdevice.h>
#include <kernel/sysmem/memblock.h>
#include <common/job_slots.h>
#include <job/job.h>
#include <common/shared_ptr.h>
#include <allocator/heap_allocator.h>
#include <timer/timer.h>
#include <widget/core/animlistener.h>
#include <widget/core/widget.h>
#include <std/stdio.h>
#include <std/string.h>

#include "savedata_dialog/furl_stack.h"

extern "C" {
int sceRegMgrGetKeyInt(const char *category, const char *key, int *outValue);
int sceAppMgrLaunchAppByName(int flags, const char *name, const char *param);
int sceAppMgrSaveSafeMemory(const void *buf, SceSize size, SceInt64 offset, int flags);
}

/* Defined in content_manager_backup.cpp (Wave 4 part 2) */
int cmStartBackupRestore(paf::Plugin *plugin, paf::ui::Scene *page,
			 int mode, int hostType, void (*onFinish)(int));
int cmCancelBackupRestore(void);

struct CmFurlManager {
	paf::Plugin *plugin;
	paf::ui::Scene *page;
	FurlStack stack;
	FurlStackNotifyCallback onPopCallback;
	void *onPopUserData;
	bool isPopping;

	CmFurlManager(paf::Plugin *p, paf::ui::Scene *sc)
		: plugin(p), page(sc), stack(false),
		  onPopCallback(NULL), onPopUserData(NULL), isPopping(false)
	{
	}
};

static CmFurlManager *s_furlMgr = NULL;

static void cmFurlOnPopNotify(FurlStack *stack, void *userData);

/* 0x81013bb8 */
paf::string cmFurlMakeListId(CmStorageListContext *ctx)
{
	CmFurlManager *mgr = reinterpret_cast<CmFurlManager *>(ctx);
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf), "view_%p_%p_%p_%u",
			 mgr->plugin, mgr->page, mgr, mgr->stack.GetCount());
	return paf::string(buf);
}

/* 0x81013c32 */
CmStorageListContext *cmFurlCreate(paf::Plugin *plugin, paf::ui::Scene *page)
{
	if (s_furlMgr == NULL) {
		s_furlMgr = new CmFurlManager(plugin, page);
		if (s_furlMgr != NULL)
			s_furlMgr->stack.SetNotifyCallback(cmFurlOnPopNotify, s_furlMgr);
	}
	return reinterpret_cast<CmStorageListContext *>(s_furlMgr);
}

/* 0x81013c8a */
void cmFurlDestroy(void)
{
	if (s_furlMgr != NULL) {
		delete s_furlMgr;
		s_furlMgr = NULL;
	}
}

/* 0x81013a40 */
void cmFurlPush(CmStorageListContext *ctx, paf::ui::Widget *widget)
{
	CmFurlManager *mgr = reinterpret_cast<CmFurlManager *>(ctx);
	ScePafMisc_CAABF0B0(127, 200.0f);
	widget->SetMetaAlpha(0.0f, NULL, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	paf::Timer *timer = new paf::Timer(200.0f, 0, 0, -1, NULL);
	widget->SetMetaAlpha(1.0f, timer, paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	mgr->stack.Push(widget);
}

static void OnFadeOutFinish(paf::Timer *, paf::ui::AnimListener *listener,
			    void *, void *, void *)
{
	listener->m_widget->DestroyWidget();
}

static void cmFurlPop(CmFurlManager *mgr)
{
	if (mgr->isPopping)
		return;

	ScePafMisc_CAABF0B0(127, 200.0f);
	if (mgr->onPopCallback != NULL)
		mgr->onPopCallback(&mgr->stack, mgr->onPopUserData);
	paf::ui::Widget *widget = mgr->stack.Pop();
	if (widget != NULL)
		widget->SetMetaAlpha(0.0f, new paf::Timer(200.0f),
				     paf::ui::Widget::ANIM_META_ALPHA, 0, 0.0f,
				     OnFadeOutFinish, NULL);
}

/* 0x81013cb8 */
static void cmFurlOnPopNotify(FurlStack *, void *userData)
{
	cmFurlPop(static_cast<CmFurlManager *>(userData));
}

/* 0x81009186 */
static void cmOnBackupRestoreFinished(int result)
{
	if (g_cmCurrentPageId.GetIDHash() == 0x71902819u && result != -3)
		cmSwitchPage(paf::IDParam(0x5E5BC488u), 1);
	cmFurlDestroy();
}

/* 0x81009286 */
static void cmOnGameDataPluginLoaded(paf::Plugin *plugin)
{
	(void)plugin;
	g_cmPendingMediaApp = 0;
	if (g_cmAppState > CM_STATE_ROOT_IDLE) {
		paf::Plugin::UnloadAsync("gamedata_plugin", NULL, 0);
		g_cmAppState = CM_STATE_WAIT_GAMEDATA_UNLOAD_MC;
	}
}

/* 0x810092c0 */
static void cmOnGameDataPluginUnloaded(void *userData)
{
	(void)userData;
	g_cmGamedataLoaded = false;
	if (g_cmGamedataPrivateHeap != NULL) {
		delete static_cast<paf::memory::HeapAllocator *>(g_cmGamedataPrivateHeap);
		g_cmGamedataPrivateHeap = NULL;
	}
	if (g_cmAppState <= CM_STATE_ROOT_IDLE) {
		if (g_cmAppState != CM_STATE_RESET_TO_HOST_SELECT &&
		    g_cmAppState != CM_STATE_LOAD_HOST_SELECT &&
		    g_cmAppState != CM_STATE_WAIT_HOST_SELECT)
			cmSwitchBackToPrevPage(1);
	} else if (g_cmAppState == CM_STATE_WAIT_GAMEDATA_UNLOAD_MC) {
		g_cmAppState = CM_STATE_ENTER_STORAGE_MGMT;
	}
}

/* 0x81009324 */
static void cmOnStorageMgrPluginLoaded(paf::Plugin *plugin)
{
	(void)plugin;
	g_cmPendingMediaApp = 0;
	if (g_cmAppState <= CM_STATE_ROOT_IDLE) {
		paf::Plugin::UnloadAsync("gamedata_plugin", NULL, 0);
		g_cmResumeState = g_cmAppState;
		g_cmAppState = CM_STATE_WAIT_GAMEDATA_UNLOAD_HOST;
	}
}

/* 0x8100936a */
static void cmOnStorageMgrPluginUnloaded(void *userData)
{
	(void)userData;
	if (g_cmGamedataPrivateHeap != NULL) {
		delete static_cast<paf::memory::HeapAllocator *>(g_cmGamedataPrivateHeap);
		g_cmGamedataPrivateHeap = NULL;
	}
	if (g_cmAppState > CM_STATE_ROOT_IDLE) {
		cmSwitchBackToPrevPage(1);
		g_cmStorageMgmtPending = true;
		g_cmAppState = CM_STATE_ENTER_STORAGE_MGMT;
	} else if (g_cmAppState == CM_STATE_WAIT_GAMEDATA_UNLOAD_HOST) {
		g_cmAppState = g_cmResumeState;
		g_cmResumeState = CM_STATE_LOAD_HOST_SELECT;
		g_cmSaveScrollOnReturn = false;
		g_cmSavedStorageScrollY = 0.0f;
	}
}

/* 0x810093fc */
static void cmLaunchGameDataDeferredCB(int32_t eventType, paf::ui::Handler *self,
				       paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	(void)userData;
	if (g_cmBodyScene != NULL)
		g_cmBodyScene->FindChild(paf::IDParam(0xA97AFCDAu), 0);
	cmHideBackButton(0.0f);
	cmCloseCurrentPageCore(0);
	cmLoadGameDataPlugin(0);
}

/* 0x810094a2 */
static void cmLaunchMediaAppDeferredCB(int32_t eventType, paf::ui::Handler *self,
				       paf::ui::Event *e, void *userData)
{
	(void)eventType;
	(void)self;
	(void)e;
	(void)userData;
	char uri[0x40];
	sce_paf_memset(uri, 0, sizeof(uri));
	if (g_cmPendingMediaApp == 2)
		sce_paf_strncpy(uri, "music:", sizeof(uri) - 1);
	if (g_cmPendingMediaApp == 1)
		sce_paf_strncpy(uri, "video:", sizeof(uri) - 1);
	if (g_cmPendingMediaApp == 3)
		sce_paf_strncpy(uri, "photo:", sizeof(uri) - 1);
	const char *action = (g_cmPendingAction == 1) ? "export" : "import";
	sce_paf_strncat(uri, action, (sizeof(uri) - 1) - sce_paf_strlen(uri));
	struct CmSafeMemState {
		bool valid;
		SceUInt8 pad[3];
		int action;
		int mediaApp;
		int hostType;
	} safeState;
	safeState.valid = true;
	safeState.pad[0] = 0;
	safeState.pad[1] = 0;
	safeState.pad[2] = 0;
	safeState.action = g_cmPendingAction;
	safeState.mediaApp = g_cmPendingMediaApp;
	safeState.hostType = g_cmHostTypeSelected;
	sceAppMgrSaveSafeMemory(&safeState, sizeof(safeState), 0, 0);
	sceAppMgrLaunchAppByUri(0x20000, uri);
}

/* 0x8100959e */
static void cmOnHostStorageCheckDone(int error, const int *mediaTypePtr)
{
	if (g_cmAppState > CM_STATE_ROOT_IDLE)
		return;
	if (error != 0) {
		if (g_cmCurrentPage != NULL) {
			cmHideWidgetHeld(g_cmCurrentPage);
			if (!cmHasActiveDialog(-1))
				cmShowErrorDialog(error, g_cmHostTypeSelected);
		}
		return;
	}
	if (g_cmCurrentPage == NULL || mediaTypePtr == NULL)
		return;
	if (*mediaTypePtr == 4) {
		g_cmCurrentPage->SetTimerListener(
			0x1000000, 100.0f,
			new paf::ui::EventCBListener(cmLaunchGameDataDeferredCB,
						     const_cast<int *>(mediaTypePtr)));
		return;
	}
	if (*mediaTypePtr != 5) {
		g_cmCurrentPage->SetTimerListener(
			0x1000000, 100.0f,
			new paf::ui::EventCBListener(cmLaunchMediaAppDeferredCB,
						     const_cast<int *>(mediaTypePtr)));
		return;
	}
	if (g_cmPendingAction == 2)
		cmSetTitleTextId(paf::IDParam(0x6F48C5CEu));
	else if (g_cmPendingAction == 3)
		cmSetTitleTextId(paf::IDParam(0x5FC1295Cu));
	else if (g_cmPendingAction == 4)
		cmSetTitleTextId(paf::IDParam(0x06114667u));
	cmSwitchPage(paf::IDParam(0x71902819u), 0);
	cmFurlCreate(g_cmPlugin, g_cmCurrentPage);
	cmStartBackupRestore(g_cmPlugin, g_cmCurrentPage,
			     g_cmPendingAction, g_cmHostTypeSelected,
			     cmOnBackupRestoreFinished);
}

/* 0x810098b0 */
static int cmHostStorageCheckExec(const int *mediaTypePtr)
{
	if (mediaTypePtr == NULL)
		return -1;
	int mediaType = *mediaTypePtr;
	int storageId = 0;
	if (mediaType == 5)
		storageId = 6;
	if (mediaType == 2)
		storageId = 1;
	if (mediaType == 1)
		storageId = 3;
	if (mediaType == 3)
		storageId = 2;
	if (mediaType == 4)
		storageId = 10;
	SceUInt8 info[28];
	return cmMtpGetHostStorageSize(storageId, info);
}

typedef int (*CmCheckExecFn)(const int *);
typedef void (*CmCheckDoneFn)(int, const int *);

class CmHostStorageCheckJob : public paf::common::SlotJobItem {
public:
	CmHostStorageCheckJob(CmCheckExecFn execFn, CmCheckDoneFn doneFn, const int *arg)
		: paf::common::SlotJobItem("SceContentManagerMain", NULL),
		  m_execFn(execFn), m_doneFn(doneFn), m_arg(arg)
	{
	}

	virtual ~CmHostStorageCheckJob() {}

	virtual int32_t Run()
	{
		int result = 0;
		if (m_execFn != NULL)
			result = m_execFn(m_arg);
		return result;
	}

	virtual void Finish(int32_t result)
	{
		m_result = result;
		if (m_doneFn != NULL)
			m_doneFn(result, m_arg);
	}

private:
	CmCheckExecFn m_execFn;
	CmCheckDoneFn m_doneFn;
	const int *m_arg;
	int m_result;
};

/* 0x81007a2e */
static void cmEnqueueHostStorageCheck(CmCheckExecFn execFn, CmCheckDoneFn doneFn, const int *arg)
{
	paf::common::SharedPtr<paf::job::JobItem> item(
		new CmHostStorageCheckJob(execFn, doneFn, arg));
	paf::job::JobQueue::default_queue->Enqueue(item);
}

/* 0x81007296 */
static void cmInitGameDataPluginParam(paf::Plugin::InitParam *param)
{
	if (param == NULL)
		return;
	param->name = "gamedata_plugin";
	param->resource_file = "vs0:vsh/game/gamedata_plugin.rco";
	param->caller_name = "__main__";
	param->module_file = "vs0:vsh/game/gamedata_plugin.suprx";
	param->module_interface_version = 1;
	param->module_option = 1;
	if (g_cmGamedataPrivateHeapBase != NULL) {
		paf::memory::HeapAllocator *heap = new paf::memory::HeapAllocator(
			g_cmGamedataPrivateHeapBase, 0x500000u,
			"SceGameDataPluginPrivateHeap", NULL);
		g_cmGamedataPrivateHeap = heap;
		if (heap != NULL) {
			param->private_heap_size = 0;
			param->private_heap = heap;
		}
	}
}

/* 0x81007356 */
void cmLoadStorageManagerPlugin(int mgrType)
{
	paf::Plugin::InitParam param;
	cmInitGameDataPluginParam(&param);
	param.unload_callback = cmOnStorageMgrPluginUnloaded;
	param.arguments["mode"] = paf::Plugin::Argument(7);
	param.arguments["mcmgrtype"] = paf::Plugin::Argument(mgrType);
	paf::Plugin::LoadAsync(param, cmOnStorageMgrPluginLoaded, 0);
}

/* 0x81007bc4 */
void cmLoadGameDataPlugin(int mode)
{
	paf::Plugin::InitParam param;
	cmInitGameDataPluginParam(&param);
	param.unload_callback = cmOnGameDataPluginUnloaded;
	if (mode != 0) {
		param.arguments["mode"] = paf::Plugin::Argument(mode);
	} else {
		int argMode = (g_cmPendingAction == 1) ? 2 : 1;
		param.arguments["mode"] = paf::Plugin::Argument(argMode);
	}
	paf::Plugin::LoadAsync(param, cmOnGameDataPluginLoaded, 0);
}

/* 0x81007516..0x810077c8 helper */
static void cmOpenStorageCategoryManager(int saveCellIndex, int mgrType)
{
	if (g_cmCurrentPage == NULL)
		return;
	if (g_cmSizeManager != NULL)
		g_cmSizeManager->Cancel();
	if (g_cmStorageListOpen) {
		g_cmSaveScrollOnReturn = true;
		g_cmSavedStorageScrollY = cmGetStorageListScrollY();
		cmDestroyStorageList();
		cmFurlDestroy();
		cmHideBackButton(0.0f);
		g_cmStorageListOpen = false;
	}
	cmHideBackButton(0.0f);
	cmCloseCurrentPageCore(0);
	g_cmSelectedCategory = mgrType;
	cmLoadStorageManagerPlugin(mgrType);
	(void)saveCellIndex;
}

static void cmOnStorageCatApps(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmOpenStorageCategoryManager(1, 0);
}

static void cmOnStorageCatPsp(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmOpenStorageCategoryManager(2, 1);
}

static void cmOnStorageCatPs1(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmOpenStorageCategoryManager(3, 2);
}

static void cmOnStorageCatPsm(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmOpenStorageCategoryManager(4, 3);
}

static void cmOnStorageCatPspSave(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmOpenStorageCategoryManager(6, 4);
}

static void cmOnStorageCatPs1Save(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmOpenStorageCategoryManager(7, 5);
}

static void cmLaunchMediaDeleteUri(const char *scheme, int category)
{
	if (g_cmCurrentPage == NULL)
		return;
	g_cmSelectedCategory = category;
	char uri[0x40];
	sce_paf_memset(uri, 0, sizeof(uri));
	sce_paf_strncpy(uri, scheme, sizeof(uri) - 1);
	sce_paf_strncat(uri, "delete", (sizeof(uri) - 1) - sce_paf_strlen(uri));
	sceAppMgrLaunchAppByUri(0x20000, uri);
}

static void cmOnStorageCatVideo(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmLaunchMediaDeleteUri("video:", 6);
}

static void cmOnStorageCatMusic(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmLaunchMediaDeleteUri("music:", 7);
}

static void cmOnStorageCatPhoto(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	cmLaunchMediaDeleteUri("photo:", 8);
}

static void cmOnStorageCatEmail(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	if (g_cmCurrentPage == NULL)
		return;
	g_cmSelectedCategory = 9;
	sceAppMgrLaunchAppByName(0x60000, "NPXS10072", NULL);
}

static void cmOnStorageCatTheme(int32_t, paf::ui::Handler *, paf::ui::Event *, unsigned int)
{
	if (g_cmCurrentPage == NULL)
		return;
	g_cmSelectedCategory = 10;
	sceAppMgrLaunchAppByName(0x60000, "NPXS10016", "custom_themes");
}

/* 0x810cb2a4 */
const CmStorageClickEntry g_cmStorageClickTable[11] = {
	{ 1,  cmOnStorageCatApps },
	{ 2,  cmOnStorageCatPsp },
	{ 3,  cmOnStorageCatPs1 },
	{ 4,  cmOnStorageCatPsm },
	{ 6,  cmOnStorageCatPspSave },
	{ 7,  cmOnStorageCatPs1Save },
	{ 8,  cmOnStorageCatVideo },
	{ 9,  cmOnStorageCatMusic },
	{ 10, cmOnStorageCatPhoto },
	{ 11, cmOnStorageCatEmail },
	{ 12, cmOnStorageCatTheme },
};

/* 0x81006d40 */
static void cmOnBackButtonCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPageId.GetIDHash() == 0xE8F15A1Cu ||
	    g_cmCurrentPageId.GetIDHash() == 0x71902819u) {
		cmSwitchPage(paf::IDParam(0x5E5BC488u), 1);
		ScePafMisc_CAABF0B0(127, 200.0f);
		return;
	}
	if (g_cmCurrentPageId.GetIDHash() == 0xC9C8D9C4u) {
		if (g_cmSizeManager != NULL)
			g_cmSizeManager->Cancel();
		cmSwitchPage(paf::IDParam(0xC50D20F8u), 1);
		g_cmSelectedCategory = 0;
		if (g_cmStorageListOpen) {
			g_cmSaveScrollOnReturn = false;
			g_cmSavedStorageScrollY = 0.0f;
			cmDestroyStorageList();
			cmFurlDestroy();
			cmHideBackButton(0.0f);
			g_cmStorageListOpen = false;
		}
		g_cmAppState = CM_STATE_ENTER_ROOT_PAGE;
		return;
	}
	if (g_cmCurrentPageId.GetIDHash() == 0x5E5BC488u ||
	    g_cmCurrentPageId.GetIDHash() == 0x5BC245F4u) {
		cmHideBackButton(0.0f);
		cmSwitchPage(paf::IDParam(0xC50D20F8u), 1);
		g_cmAppState = CM_STATE_ENTER_ROOT_PAGE;
		return;
	}
	g_cmInfoDialogId = 0;
	paf::Framework::Instance()->RequestShutdown();
}

/* 0x81006f86 */
static void cmOnOpenStorageMgmtCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (!g_cmHostSelectLoading && g_cmCurrentPage != NULL) {
		g_cmStorageMgmtPending = true;
		g_cmStorageMgmtMode = 0;
		g_cmAppState = CM_STATE_ENTER_STORAGE_MGMT;
	}
}

/* 0x81007240 */
static void cmOnHostConnectCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (!g_cmHostSelectLoading && g_cmCurrentPage != NULL) {
		cmShowBusyIndicator(350.0f, 1.0f);
		cmHideFooterNotice();
		cmCloseCurrentPageCore(3);
		cmLoadHostSelectPlugin(0);
		g_cmAppState = CM_STATE_WAIT_HOST_SELECT;
		g_cmPendingAction = 0;
	}
}

/* 0x810081d0 */
static void cmOnSelectAppsCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage != NULL) {
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 4;
		cmEnqueueHostStorageCheck(cmHostStorageCheckExec, cmOnHostStorageCheckDone,
					  &g_cmPendingMediaApp);
	}
}

/* 0x81007b28 */
static void cmOnSelectVideoCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage != NULL) {
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 1;
		cmEnqueueHostStorageCheck(cmHostStorageCheckExec, cmOnHostStorageCheckDone,
					  &g_cmPendingMediaApp);
	}
}

/* 0x81007b5c */
static void cmOnSelectMusicCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage != NULL) {
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 2;
		cmEnqueueHostStorageCheck(cmHostStorageCheckExec, cmOnHostStorageCheckDone,
					  &g_cmPendingMediaApp);
	}
}

/* 0x81007b90 */
static void cmOnSelectPhotoCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage != NULL) {
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 3;
		cmEnqueueHostStorageCheck(cmHostStorageCheckExec, cmOnHostStorageCheckDone,
					  &g_cmPendingMediaApp);
	}
}

/* 0x81008136 */
static void cmOnPsPlusExportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage != NULL) {
		cmHideBackButton(0.0f);
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 6;
		g_cmPendingAction = 1;
		cmCloseCurrentPageCore(0);
		cmLoadGameDataPlugin(4);
	}
}

/* 0x810080ea */
static void cmOnPsPlusImportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage != NULL) {
		cmHideBackButton(0.0f);
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 6;
		g_cmPendingAction = 0;
		cmCloseCurrentPageCore(0);
		cmLoadGameDataPlugin(3);
	}
}

/* 0x81007db2 */
static void cmOnPsPlusAutoUploadCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage == NULL)
		return;
	bool autoEnable = false;
	bool saveDataEnable = false;
	int val = 0;
	if (sceRegMgrGetKeyInt("/CONFIG/NP2/AUTOUPDATE", "enable", &val) == 0)
		autoEnable = (val == 1);
	if (sceRegMgrGetKeyInt("/CONFIG/NP2/AUTOUPDATE", "save_data", &val) == 0)
		saveDataEnable = (val == 1);
	if (autoEnable && saveDataEnable) {
		cmHideBackButton(0.0f);
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 6;
		g_cmPendingAction = 2;
		cmCloseCurrentPageCore(0);
		cmLoadGameDataPlugin(6);
		return;
	}
	const wchar_t *msg = g_cmPlugin->GetString(paf::IDParam(0x721C5EFEu));
	paf::wstring ws;
	if (msg != NULL)
		ws.assign(msg, sce_paf_wcslen(msg));
	cmShowMessageDialog(ws);
}

/* 0x81007f1a */
static void cmOnPsPlusErrorHistoryCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPage != NULL) {
		cmHideBackButton(0.0f);
		cmShowWidgetHeld(g_cmCurrentPage);
		g_cmPendingMediaApp = 6;
		g_cmPendingAction = 3;
		cmCloseCurrentPageCore(0);
		cmLoadGameDataPlugin(5);
	}
}

/* 0x81007f66 */
static void cmShowAutoUploadHelp(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	const wchar_t *hStr = g_cmPlugin->GetString(paf::IDParam(0x54340D36u));
	paf::wstring heading;
	if (hStr != NULL)
		heading.assign(hStr, sce_paf_wcslen(hStr));
	const wchar_t *mStr = g_cmPlugin->GetString(paf::IDParam(0xA71D3EEDu));
	paf::wstring itemText;
	if (mStr != NULL)
		itemText.assign(mStr, sce_paf_wcslen(mStr));
	g_cmInfoDialogId = cmShowInfoListDialog(heading, itemText);
}

/* 0x81008182 */
static void cmOnBackupUtilityHostCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (!g_cmHostSelectLoading) {
		cmHideBackButton(0.0f);
		if (g_cmCurrentPage != NULL) {
			cmShowWidgetHeld(g_cmCurrentPage);
			cmCloseCurrentPageCore(3);
		}
		cmLoadHostSelectPlugin(2);
		g_cmAppState = CM_STATE_WAIT_HOST_SELECT;
		g_cmPendingAction = 5;
	}
}

/* 0x81008204 */
static void cmOnButtonExportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPageId.GetIDHash() == 0x5E5BC488u) {
		g_cmPendingAction = 1;
		cmSwitchPage(paf::IDParam(0xE8F15A1Cu), 0);
	}
}

/* 0x810082fa */
static void cmOnButtonImportCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	if (g_cmCurrentPageId.GetIDHash() == 0x5E5BC488u) {
		g_cmPendingAction = 0;
		cmSwitchPage(paf::IDParam(0xE8F15A1Cu), 0);
	}
}

/* 0x810083ee */
static void cmOnButtonBackupCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
#if FW_TYPE_TOOL
	cmShowTestKitDialog();
#else
	if (g_cmCurrentPageId.GetIDHash() == paf::IDParam(0x5E5BC488u).GetIDHash()) {
		g_cmPendingMediaApp = 5;
		g_cmPendingAction = 2;
		cmShowWidgetHeld(g_cmCurrentPage);
		cmEnqueueHostStorageCheck(cmHostStorageCheckExec, cmOnHostStorageCheckDone,
					  &g_cmPendingMediaApp);
	}
#endif
}

/* 0x810083f6 */
static void cmOnButtonRestoreCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
#if FW_TYPE_TOOL
	cmShowTestKitDialog();
#else
	if (g_cmCurrentPageId.GetIDHash() == paf::IDParam(0x5E5BC488u).GetIDHash()) {
		g_cmPendingMediaApp = 5;
		g_cmPendingAction = 3;
		cmShowWidgetHeld(g_cmCurrentPage);
		cmEnqueueHostStorageCheck(cmHostStorageCheckExec, cmOnHostStorageCheckDone,
					  &g_cmPendingMediaApp);
	}
#endif
}

/* 0x810083fe */
static void cmOnButtonDeleteBackupCB(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
#if FW_TYPE_TOOL
	cmShowTestKitDialog();
#else
	if (g_cmCurrentPageId.GetIDHash() == paf::IDParam(0x5E5BC488u).GetIDHash()) {
		g_cmPendingMediaApp = 5;
		g_cmPendingAction = 4;
		cmShowWidgetHeld(g_cmCurrentPage);
		cmEnqueueHostStorageCheck(cmHostStorageCheckExec, cmOnHostStorageCheckDone,
					  &g_cmPendingMediaApp);
	}
#endif
}

/* 0x81008406 */
static void cmShowBackupUtilityHelp(int32_t, paf::ui::Handler *, paf::ui::Event *, void *)
{
	const wchar_t *hStr = g_cmPlugin->GetString(paf::IDParam(0x43B96AE4u));
	paf::wstring heading;
	if (hStr != NULL)
		heading.assign(hStr, sce_paf_wcslen(hStr));
	const wchar_t *mStr = g_cmPlugin->GetString(paf::IDParam(0xAEC7C430u));
	paf::wstring itemText;
	if (mStr != NULL)
		itemText.assign(mStr, sce_paf_wcslen(mStr));
	g_cmInfoDialogId = cmShowInfoListDialog(heading, itemText);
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
	{ 0x00000000u, NULL },
};
