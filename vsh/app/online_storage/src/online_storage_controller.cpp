/*
 * online_storage_controller.cpp: OnlineStorageController (0x81000998..0x810078EC).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string.h>
#include <power.h>
#include <appmgr.h>
#include <kernel/processmgr.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <graphics/text/text_layout.h>
#include <graphics/drawobj/text_obj.h>
#include <widget/w_button_base.h>
#include <widget/w_image_button.h>
#include <widget/w_text.h>
#include <widget/core/handler.h>
#include <src/livespace_db/livespace_db.h>
#include <src/livespace_db/lsdb_keys.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "plugins.h"

#include "online_storage_controller.h"
#include "plus_savedata_exec.h"

#define ONLINE_STORAGE_ERR_CANCELED		((int)0x80108104)
#define ONLINE_STORAGE_ERR_LOW_BATTERY		((int)0x80108105)
#define ONLINE_STORAGE_ERR_MOBILE_LIMIT		((int)0x80108109)
#define ONLINE_STORAGE_ERR_NO_BATTERY_NET	((int)0x8010810A)
#define PLUS_ERR_NO_SERVER_DATA			((int)0x801048CA)
#define PLUS_ERR_SERVER_CORRUPT			((int)0x801048CB)
#define PLUS_ERR_LOCAL_CORRUPT			((int)0x801048CC)
#define PLUS_ERR_NOT_SUPPORTED			((int)0x801048CD)
#define PLUS_ERR_LOCAL_NO_SPACE			((int)0x801048CE)
#define PLUS_ERR_SERVER_NO_SPACE		((int)0x801048CF)
#define PLUS_ERR_NO_DATA_ALT			((int)0x801048D0)
#define PLUS_ERR_SERVER_COUNT_LIMIT		((int)0x801048D3)
#define PLUS_ERR_NEED_RELOAD			((int)0x801048D4)
#define PLUS_ERR_NO_DATA_ALT2			((int)0x801048D9)
#define PLUS_ERR_GAME_CARD_REMOVED		((int)0x801048DA)
#define PLUS_ERR_MEM_CARD_REMOVED		((int)0x801048DB)
#define NP_ERR_NOT_PLUS_MEMBER			((int)0x8055050B)
#define POSIX_ERR_ENODEV			((int)0x80010013)

void shellSizeText(paf::wstring *text, SceUInt64 size);

extern "C" {
int scePowerIsPowerOnline(void);
int scePowerGetBatteryLifePercent(void);
int SceNetCtl_C33D7374(int code, void *info);
int sceRegMgrGetKeyInt(const char *category, const char *name, int *buf);
int sceRegMgrSetKeyInt(const char *category, const char *name, int buf);
int sceAppMgrGetAppIdByAppId(SceUID appId);
int SceNpManager_BF8921C8(int *outState);
int SceShell_548A3111(int eventId, int (*cb)(int, int, int, void *), void *userData);
int SceShell_F197032C(int eventId, int (*cb)(int, int, int, void *));
int SceShell_6A6123E3(void);
}

OnlineStorageController *g_onlineStorageController = NULL;

struct HelpListEntry {
	SceUInt32 stringId;
	SceInt32 plain;
};

static const HelpListEntry s_helpListEntries[6] = {
	{ 0xAA1E51B1u, 1 },
	{ 0x78B7633Fu, 1 },
	{ 0x156DD93Au, 0 },
	{ 0x2F2CEEC7u, 0 },
	{ 0x3AEA820Au, 0 },
	{ 0u, 1 }
};

struct CtrlAppStatusBuf {
	SceUInt8 header[0x30];
	SceUID appId;
	SceUInt8 tail[0x4C];
};

class TransferDoneHandler : public CommonGuiDialogHandler {
public:
	TransferDoneHandler(OnlineStorageController *ctrl, bool closeAfter)
		: m_ctrl(ctrl), m_closeAfter(closeAfter) {}
	virtual ~TransferDoneHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL) {
			if (m_closeAfter)
				m_ctrl->CloseMainPage();
		}
	}
private:
	OnlineStorageController *m_ctrl;
	bool m_closeAfter;
};

class UploadDoneHandler : public CommonGuiDialogHandler {
public:
	UploadDoneHandler(bool canAskAutoUpload, OnlineStorageController *ctrl)
		: m_canAskAutoUpload(canAskAutoUpload), m_ctrl(ctrl) {}
	virtual ~UploadDoneHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL) {
			if (m_canAskAutoUpload && !m_ctrl->GetLocalItem().autoUpload)
				m_ctrl->OnAutoUploadSwitchChanged();
			else
				m_ctrl->SetInputEnabled(true);
		}
	}
private:
	bool m_canAskAutoUpload;
	OnlineStorageController *m_ctrl;
};

class FatalErrorDialogHandler : public CommonGuiDialogHandler {
public:
	explicit FatalErrorDialogHandler(OnlineStorageController *ctrl)
		: m_ctrl(ctrl) {}
	virtual ~FatalErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL)
			onlineStorageRequestUnload();
	}
private:
	OnlineStorageController *m_ctrl;
};

class TransferErrorDialogHandler : public CommonGuiDialogHandler {
public:
	TransferErrorDialogHandler(OnlineStorageController *ctrl, bool closeAfter, int errorCode)
		: m_ctrl(ctrl), m_closeAfter(closeAfter), m_errorCode(errorCode) {}
	virtual ~TransferErrorDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL) {
			if (m_errorCode != 0 && m_errorCode != (int)0x80108104) {
				paf::string title = m_ctrl->GetLocalItem().titleName;
				(void)title;
				m_ctrl->ShowTransferErrorDialog(m_errorCode);
			} else if (m_closeAfter) {
				m_ctrl->CloseMainPage();
			} else {
				m_ctrl->SetInputEnabled(true);
			}
		}
	}
private:
	OnlineStorageController *m_ctrl;
	bool m_closeAfter;
	int m_errorCode;
};

class ProgressCancelHandler : public CommonGuiDialogHandler {
public:
	explicit ProgressCancelHandler(OnlineStorageController *ctrl)
		: m_ctrl(ctrl) {}
	virtual ~ProgressCancelHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_ctrl != NULL) {
			SceCommonGuiDialog_BC311DC0(value);
			if (button == 3)
				m_ctrl->CloseMainPage();
		}
	}
private:
	OnlineStorageController *m_ctrl;
};

class TermProcessDialogHandler : public CommonGuiDialogHandler {
public:
	explicit TermProcessDialogHandler(OnlineStorageController *ctrl)
		: m_ctrl(ctrl) {}
	virtual ~TermProcessDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		if (m_ctrl != NULL && (button == 1 || button == 4))
			m_ctrl->StartTermProcessJob();
	}
private:
	OnlineStorageController *m_ctrl;
};

class UnloadDialogHandler : public CommonGuiDialogHandler {
public:
	explicit UnloadDialogHandler(OnlineStorageController *ctrl)
		: m_ctrl(ctrl) {}
	virtual ~UnloadDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL)
			onlineStorageRequestUnload();
	}
private:
	OnlineStorageController *m_ctrl;
};

/* 0x810047A2 */
static __attribute__((noinline)) void onPlusSignupDialogResult(int32_t value, int button, void *userdata);

class PlusSignupDialogHandler : public CommonGuiDialogHandler {
public:
	explicit PlusSignupDialogHandler(OnlineStorageController *ctrl)
		: m_ctrl(ctrl) {}
	virtual ~PlusSignupDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		onPlusSignupDialogResult(value, button, m_ctrl);
	}
private:
	OnlineStorageController *m_ctrl;
};

class SignInDialogHandler : public CommonGuiDialogHandler {
public:
	explicit SignInDialogHandler(OnlineStorageController *ctrl)
		: m_ctrl(ctrl) {}
	virtual ~SignInDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL)
			m_ctrl->StartSignUpCheck();
	}
private:
	OnlineStorageController *m_ctrl;
};

class SaveErrorDetailDialogHandler : public CommonGuiDialogHandler {
public:
	SaveErrorDetailDialogHandler(OnlineStorageController *ctrl, int errorCode, bool isLocal, bool closeAfter)
		: m_ctrl(ctrl), m_errorCode(errorCode), m_isLocal(isLocal), m_closeAfter(closeAfter) {}
	virtual ~SaveErrorDetailDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL) {
			if (m_isLocal) {
				paf::string title = m_ctrl->GetLocalItem().titleName;
				(void)title;
				m_ctrl->ShowTransferErrorDialog(m_errorCode);
			} else {
				paf::string title = m_ctrl->GetServerItem().titleName;
				(void)title;
				m_ctrl->ShowTransferErrorDialog(m_errorCode);
			}
		}
	}
private:
	OnlineStorageController *m_ctrl;
	int m_errorCode;
	bool m_isLocal;
	bool m_closeAfter;
};

class OverwriteDialogHandler : public CommonGuiDialogHandler {
public:
	OverwriteDialogHandler(OnlineStorageController *ctrl, bool isUpload)
		: m_ctrl(ctrl), m_isUpload(isUpload) {}
	virtual ~OverwriteDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL) {
			if (button == 1 || button == 4) {
				if (m_isUpload)
					m_ctrl->StartUploadJob();
				else
					m_ctrl->CheckRunningAppsForDownload();
			}
		}
	}
private:
	OnlineStorageController *m_ctrl;
	bool m_isUpload;
};

class NetOrBatteryDialogHandler : public CommonGuiDialogHandler {
public:
	NetOrBatteryDialogHandler(OnlineStorageController *ctrl, bool isUpload, bool flag)
		: m_ctrl(ctrl), m_isUpload(isUpload), m_flag(flag) {}
	virtual ~NetOrBatteryDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl != NULL) {
			(void)m_flag;
			if (m_isUpload)
				m_ctrl->ShowUploadOverwriteDialog();
			else
				m_ctrl->ShowDownloadOverwriteDialog();
		}
	}
private:
	OnlineStorageController *m_ctrl;
	bool m_isUpload;
	bool m_flag;
};

class TelephonyConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	TelephonyConfirmDialogHandler(OnlineStorageController *ctrl, bool isUpload, bool flag)
		: m_ctrl(ctrl), m_isUpload(isUpload), m_flag(flag) {}
	virtual ~TelephonyConfirmDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(value);
		if (m_ctrl == NULL)
			return;

		SceUInt64 needBytes = m_isUpload ? (SceUInt64)m_ctrl->GetLocalItem().fileSize
						 : (SceUInt64)m_ctrl->GetServerItem().fileSize;
		bool proceed = false;
		plusLoadTelephonyUtil();
		SceUInt32 netInfo[64];
		sce_paf_memset(netInfo, 0, sizeof(netInfo));
		int ret = SceNetCtl_C33D7374(2, netInfo);
		if (ret != 0) {
			m_ctrl->ShowNetOrBatteryErrorDialog(ret);
		} else if (netInfo[0] == 2) {
			SceUInt64 limit = 0;
			plusGetTelephonyDataUsage(&limit);
			if (limit >= needBytes) {
				if (plusResetTelephonyDataUsage() != 0)
					proceed = true;
				else
					m_ctrl->ShowMobileDataConfirmUpload();
			} else {
				m_ctrl->ShowNetOrBatteryErrorDialog(ONLINE_STORAGE_ERR_NO_BATTERY_NET);
			}
		} else {
			proceed = true;
		}
		plusUnloadTelephonyUtil();
		if (proceed) {
			if (m_isUpload)
				m_ctrl->ShowUploadOverwriteDialog();
			else
				m_ctrl->ShowDownloadOverwriteDialog();
		}
	}
private:
	OnlineStorageController *m_ctrl;
	bool m_isUpload;
	bool m_flag;
};

class JobCancelDialogHandler : public CommonGuiDialogHandler {
public:
	explicit JobCancelDialogHandler(OnlineStorageController *ctrl)
		: m_ctrl(ctrl) {}
	virtual ~JobCancelDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		(void)value;
		(void)button;
		if (m_ctrl != NULL)
			m_ctrl->CancelActiveJob();
	}
private:
	OnlineStorageController *m_ctrl;
};

class CallbackDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (*Callback)(int32_t value, int32_t button, bool flag, void *userData);
	CallbackDialogHandler(Callback cb, void *userData, bool flag)
		: m_callback(cb), m_userData(userData), m_flag(flag) {}
	virtual ~CallbackDialogHandler() {}
	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		SceCommonGuiDialog_BC311DC0(value);
		if (m_callback != NULL)
			m_callback(value, button, m_flag, m_userData);
	}
private:
	Callback m_callback;
	void *m_userData;
	bool m_flag;
};

/* 0x81003F2C */
static void onPowerTickTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND |
			   SCE_KERNEL_POWER_TICK_DISABLE_OLED_OFF);
}

/* 0x81003F64 */
static void onMainPageClosed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	(void)userdata;
	if (self != NULL)
		self->DeleteEventCallback(0x00100002, NULL, NULL);
	OnlineStorageFurlManager::Destroy();
	if (g_onlineStorageController != NULL) {
		paf::Plugin *plugin = paf::Plugin::Find("topmenu_plugin");
		if (plugin != NULL) {
			void *iface = plugin->GetInterface(1);
			(void)iface;
		}
	}
	onlineStorageRequestUnload();
}

/* 0x81002FA6 */
static void onMainPageBackPressed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	OnlineStorageController *ctrl = (OnlineStorageController *)userdata;
	if (ctrl != NULL)
		ctrl->OpenConfirmDialog();
}

/* 0x81003424 */
static void onAutoUploadTogglePressed(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	OnlineStorageController *ctrl = (OnlineStorageController *)userdata;
	if (ctrl != NULL && self != NULL) {
		ctrl->OnAutoUploadSwitchChanged();
		((paf::ui::ButtonBase *)self)->Enable(false);
	}
}

/* 0x8100416C */
static __attribute__((noinline)) void onMainPageCloseFinished(int32_t type, int button, bool ok, void *userdata)
{
	(void)type;
	OnlineStorageController *ctrl = (OnlineStorageController *)userdata;
	if (ctrl != NULL) {
		if (button == 4)
			ctrl->CloseMainPage();
		else if (ok)
			ctrl->CloseMainPage();
		else
			ctrl->SetInputEnabled(true);
	}
}

/* 0x810047A2 */
static void onPlusSignupDialogResult(int32_t value, int button, void *userdata)
{
	SceCommonGuiDialog_BC311DC0(value);
	OnlineStorageController *ctrl = (OnlineStorageController *)userdata;
	if (ctrl != NULL) {
		if (button == 7) {
			Job_PlusMemberCheck *job = new Job_PlusMemberCheck(
				OnlineStorageController::OnPlusMemberCheckFinished,
				ctrl->GetTitleId(), ctrl);
			paf::common::SharedPtr<paf::job::JobItem> item(job);
			ctrl->EnqueueJob(item);
		} else {
			onlineStorageRequestUnload();
		}
	}
}

/* 0x810049A8 */
static __attribute__((noinline)) float updateRefreshProgress(OnlineStorageController *ctrl)
{
	if (ctrl == NULL || ctrl->GetPlugin() == NULL)
		return 0.0f;
	paf::Plugin *plugin = ctrl->GetPlugin();
	CommonGuiLayoutDialogParam waitParam;
	waitParam.resourcePlugin = plugin;
	paf::IDParam waitId(0x632B6733u);
	const wchar_t *waitMsg = plugin->GetString(waitId);
	waitParam.text = (waitMsg != NULL) ? waitMsg : L"";
	waitParam.layout = SceCommonGuiDialog_2A68B4A4;
	waitParam.priority = 33;
	int waitDlg = SceCommonGuiDialog_CCFCD9A6(&waitParam);

	paf::IDParam rootId(0x8E7551ECu);
	paf::ui::Widget *page = plugin->PageRoot(rootId);
	if (page != NULL) {
		paf::IDParam emptyId(0x12CA1B18u);
		paf::ui::Widget *emptyW = page->FindChild(emptyId, 0);
		if (emptyW != NULL) {
			paf::IDParam cardId(0x45CEF25Cu);
			const wchar_t *msg = plugin->GetString(cardId);
			paf::wstring wmsg((msg != NULL) ? msg : L"");
			emptyW->SetString(wmsg);
			ScePafCommon_6CF3A3C8(0.0f, emptyW, paf::common::transition::Type_Reset, false, false);
		}

		paf::IDParam titleId(0x2C43CD7Fu);
		paf::ui::Widget *titleW = page->FindChild(titleId, 0);
		if (titleW != NULL) {
			titleW->Hide(0.0f, 0.0f);
			paf::wstring blank(L"");
			titleW->SetString(blank);
		}

		paf::IDParam infoId(0x2C8F2D5Du);
		paf::ui::Widget *infoW = page->FindChild(infoId, 0);
		if (infoW != NULL) {
			infoW->Hide(0.0f, 0.0f);
			paf::wstring blank(L"");
			infoW->SetString(blank);
		}

		paf::IDParam detId(0x1AA8DA28u);
		paf::ui::Widget *detW = page->FindChild(detId, 0);
		if (detW != NULL)
			detW->Hide(0.0f, 0.0f);

		paf::IDParam upId(0x53CF2F9Fu);
		paf::ui::Widget *upBtn = page->FindChild(upId, 0);
		if (upBtn != NULL)
			((paf::ui::ButtonBase *)upBtn)->Disable(false);

		paf::IDParam dlId(0x48C25C7Cu);
		paf::ui::Widget *dlBtn = page->FindChild(dlId, 0);
		if (dlBtn != NULL)
			((paf::ui::ButtonBase *)dlBtn)->Disable(false);

		paf::IDParam swId(0x517B522Eu);
		paf::ui::Widget *swBtn = page->FindChild(swId, 0);
		if (swBtn != NULL)
			((paf::ui::ButtonBase *)swBtn)->Disable(false);
	}

	if (waitDlg >= 0)
		SceCommonGuiDialog_BC311DC0(waitDlg);
	return 0.0f;
}

/* 0x810050BE */
static __attribute__((noinline)) void onMainPageRefreshTimer(int32_t type, paf::ui::Handler *self, paf::ui::Event *e, void *userdata)
{
	(void)type;
	(void)e;
	if (self == NULL)
		return;
	float remain = 0.0f;
	if (userdata != NULL)
		remain = updateRefreshProgress((OnlineStorageController *)userdata);
	if (remain > 0.0f) {
		self->SetTimerListener(0x010000C9u, remain,
				       new paf::ui::EventCBListener(onMainPageRefreshTimer, userdata));
	} else {
		self->KillTimer(0x010000C9u);
	}
}

/* 0x81000998 */
OnlineStorageController::OnlineStorageController(paf::Plugin *plugin, const char *titleId)
	: m_jobQueue(NULL),
	  m_plugin(plugin),
	  m_mainScene(NULL),
	  m_mainPage(NULL),
	  m_dialogId(-1),
	  m_titleId((titleId != NULL) ? titleId : ""),
	  m_detailPage(NULL),
	  m_confirmDialog(NULL),
	  m_state(0),
	  m_pendingOp(0),
	  m_waitDialogId(-1),
	  m_isProcessing(false),
	  m_autoUploadChecked(false),
	  m_helpShown(false),
	  m_firstLaunchHelp(false),
	  m_closing(false),
	  m_localItem(),
	  m_serverItem(),
	  m_runningApps()
{
	m_localItem.fileSize = 0;
	m_localItem.storageType = 0;
	m_localItem.autoUpload = false;
	m_localItem.hasLocalData = false;
	m_localItem.hasServerData = false;
	m_localItem.isGameCard = false;
	m_localItem.isDownloadable = false;
	m_localItem.isUploadable = false;
	m_serverItem.storageType = 0;
	m_serverItem.fileSize = 0;
	m_serverItem.exists = false;
}

/* 0x8100769E / 0x81007868 */
OnlineStorageController::~OnlineStorageController()
{
}

/* 0x81000A8C */
OnlineStorageController *OnlineStorageController::Create(paf::Plugin *plugin, const char *titleId)
{
	if (g_onlineStorageController == NULL)
		g_onlineStorageController = new OnlineStorageController(plugin, titleId);
	return g_onlineStorageController;
}

/* 0x81000AC4 */
void OnlineStorageController::Stop(void)
{
	if (g_onlineStorageController == NULL)
		return;

	SceShell_F197032C(10, OnShellEvent);
	if (g_onlineStorageController->m_detailPage != NULL) {
		g_onlineStorageController->m_detailPage->Close();
		delete g_onlineStorageController->m_detailPage;
		g_onlineStorageController->m_detailPage = NULL;
		if (OnlineStorageFurlManager::Instance() != NULL)
			OnlineStorageFurlManager::Instance()->PopWidget();
	}
	if (g_onlineStorageController->m_jobQueue != NULL) {
		g_onlineStorageController->m_jobQueue->CancelAllItems();
		g_onlineStorageController->m_jobQueue = NULL;
	}
	g_onlineStorageController->m_plugin = NULL;
	if (g_onlineStorageController->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(g_onlineStorageController->m_dialogId);
		g_onlineStorageController->m_dialogId = -1;
	}
}

/* 0x81000B76 */
void OnlineStorageController::Destroy(void)
{
	if (g_onlineStorageController != NULL) {
		delete g_onlineStorageController;
		g_onlineStorageController = NULL;
	}
	OnlineStorageFurlManager::Destroy();
}

/* 0x81000B9C */
void OnlineStorageController::StartSignUpCheck(void)
{
	Job_SignUpCheckAndSetting *job = new Job_SignUpCheckAndSetting(OnSignUpFinished, m_titleId, this);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x81000C9E */
void OnlineStorageController::OpenHelpListDialog(void)
{
	CommonGuiListDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam titleId(0x667DD236u);
	const wchar_t *title = m_plugin->GetString(titleId);
	param.heading = (title != NULL) ? title : L"";

	for (SceUInt32 i = 0; i < 6; ++i) {
		if (s_helpListEntries[i].stringId != 0) {
			paf::IDParam itemId(s_helpListEntries[i].stringId);
			const wchar_t *str = m_plugin->GetString(itemId);
			paf::wstring wtext((str != NULL) ? str : L"");
			SceCommonGuiDialog_D44D1EFB(&param, i, s_helpListEntries[i].plain, wtext);
		}
	}
	param.priority = 33;
	param.handler = new SignInDialogHandler(this);
	m_dialogId = SceCommonGuiDialog_BACBA7F2(&param);
}

/* 0x81000E62 */
void OnlineStorageController::Start(void)
{
	m_helpShown = false;
	int helpFlag = 0;
	sceRegMgrGetKeyInt("/CONFIG/SHELL", "livearea_plus_help", &helpFlag);
	if (helpFlag != 0) {
		StartSignUpCheck();
	} else {
		m_firstLaunchHelp = true;
		OpenHelpListDialog();
	}
}

/* 0x81000EBC */
void OnlineStorageController::ShowErrorDialog(int errCode, bool useGenericTitle)
{
	if (m_plugin == NULL)
		return;

	CommonGuiMessageDialogParam param;
	param.resourcePlugin = m_plugin;
	param.type = errCode;
	param.defaultButton = 1;
	param.cancelButton = 0;
	if (useGenericTitle) {
		paf::IDParam id(0xA56B2FDBu);
		const wchar_t *msg = m_plugin->GetString(id);
		param.message = (msg != NULL) ? msg : L"";
	}
	param.priority = 33;
	param.handler = new FatalErrorDialogHandler(this);
	m_dialogId = SceCommonGuiDialog_20B141F1(&param);
}

/* 0x810010A2 */
void OnlineStorageController::ShowSimpleNoticeDialog(void *handlerArg)
{
	(void)handlerArg;
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam id(0xF022D7C1u);
	const wchar_t *msg = m_plugin->GetString(id);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = 33;
	param.handler = new UnloadDialogHandler(this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8100122E */
void OnlineStorageController::StartInitPrepare(bool checkNet, int mode)
{
	if (SceShell_548A3111(10, OnShellEvent, this) < 0) {
		ShowSimpleNoticeDialog(this);
		return;
	}
	bool offline = (SceShell_6A6123E3() == 0);
	CommonGuiLayoutDialogParam waitParam;
	waitParam.resourcePlugin = m_plugin;
	paf::IDParam waitId(0xB9650C36u);
	const wchar_t *waitMsg = m_plugin->GetString(waitId);
	waitParam.text = (waitMsg != NULL) ? waitMsg : L"";
	waitParam.layout = SceCommonGuiDialog_2A68B4A4;
	waitParam.priority = 33;
	waitParam.handler = new JobCancelDialogHandler(this);
	m_waitDialogId = SceCommonGuiDialog_CCFCD9A6(&waitParam);

	Job_InitPrepare *job = new Job_InitPrepare(m_plugin, m_titleId.c_str(),
						   OnInitPrepareFinished, this, mode, checkNet && !offline);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x8100152E */
void OnlineStorageController::CloseMainPage(void)
{
	if (m_jobQueue != NULL) {
		m_jobQueue->CancelAllItems();
		m_jobQueue = NULL;
	}
	if (m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	if (m_mainPage != NULL) {
		paf::ui::Widget *page = m_mainPage;
		m_mainPage = NULL;
		onlineStorageNotifyTopmenuEnd(m_titleId.c_str());
		page->KillTimer(0x010000C9);
		page->AddEventListener(0x00100002, new paf::ui::EventCBListener(onMainPageClosed, NULL), true);
		ScePafCommon_B48C9BDC(0.0f, page, (paf::common::transition::Type)15, true, false);
	}
	if (m_mainScene != NULL) {
		paf::ui::Scene *scene = m_mainScene;
		m_mainScene = NULL;
		ScePafCommon_B48C9BDC(0.0f, scene, (paf::common::transition::Type)15, true, false);
	}
}

/* 0x8100161E */
void OnlineStorageController::StartSignInCheck(void)
{
	Job_SignInCheckAndSetting *job = new Job_SignInCheckAndSetting(OnSignInFinished, this);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x810016DE */
void OnlineStorageController::SetupAutoUploadSwitch(paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	paf::IDParam ulId(0x53CF2F9Fu);
	paf::ui::Widget *ulBtn = page->FindChild(ulId, 0);
	if (ulBtn != NULL) {
		if (m_localItem.hasLocalData)
			((paf::ui::ButtonBase *)ulBtn)->Enable(false);
		else
			((paf::ui::ButtonBase *)ulBtn)->Disable(false);
	}

	paf::IDParam dlId(0x48C25C7Cu);
	paf::ui::Widget *dlBtn = page->FindChild(dlId, 0);
	if (dlBtn != NULL) {
		if (m_serverItem.exists && (m_localItem.storageType != 0 || !m_localItem.isGameCard))
			((paf::ui::ButtonBase *)dlBtn)->Enable(false);
		else
			((paf::ui::ButtonBase *)dlBtn)->Disable(false);
	}

	paf::IDParam swId(0x517B522Eu);
	paf::ui::Widget *sw = page->FindChild(swId, 0);
	if (sw != NULL) {
		if (m_localItem.hasLocalData) {
			m_autoUploadChecked = m_localItem.autoUpload;
			if (m_localItem.isDownloadable && m_localItem.isUploadable) {
				sw->AddEventListener(0x10000008,
						     new paf::ui::EventCBListener(onAutoUploadTogglePressed, this), true);
				((paf::ui::ButtonBase *)sw)->Enable(false);
			} else {
				((paf::ui::ButtonBase *)sw)->Disable(false);
			}
		} else {
			m_autoUploadChecked = false;
			((paf::ui::ButtonBase *)sw)->Disable(false);
		}
	}
}

/* 0x81001A36 (paired as SetupActionButtons) */
void OnlineStorageController::SetupActionButtons(paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	bool showLocal = m_localItem.hasLocalData;
	if (m_localItem.storageType == 0 && m_localItem.isGameCard)
		showLocal = false;

	paf::IDParam titleId(0x2C43CD7Fu);
	paf::ui::Widget *titleW = page->FindChild(titleId, 0);
	if (titleW != NULL) {
		if (showLocal) {
			paf::string title = m_localItem.titleName;
			onlineStorageReplaceNewlines(title);
			paf::wstring wtitle;
			paf::common::Utf8ToUtf16(title, &wtitle, 8);
			titleW->SetString(wtitle);
			ScePafCommon_6CF3A3C8(0.0f, titleW, paf::common::transition::Type_Reset, false, false);
		} else {
			titleW->Hide(0.0f, 0.0f);
		}
	}

	paf::IDParam infoId(0x2C8F2D5Du);
	paf::ui::Widget *infoW = page->FindChild(infoId, 0);
	if (infoW != NULL) {
		if (showLocal) {
			paf::wstring winfo = onlineStorageFormatTitleWithSize(m_localItem.shortTitle,
									      m_localItem.fileSize, false);
			infoW->SetString(winfo);
			ScePafCommon_6CF3A3C8(0.0f, infoW, paf::common::transition::Type_Reset, false, false);
		} else {
			infoW->Hide(0.0f, 0.0f);
		}
	}

	paf::IDParam detId(0x1AA8DA28u);
	paf::ui::Widget *detW = page->FindChild(detId, 0);
	if (detW != NULL) {
		if (showLocal)
			ScePafCommon_6CF3A3C8(0.0f, detW, paf::common::transition::Type_Reset, false, false);
		else
			detW->Hide(0.0f, 0.0f);
	}

	paf::IDParam emptyId(0x12CA1B18u);
	paf::ui::Widget *emptyW = page->FindChild(emptyId, 0);
	if (emptyW != NULL) {
		if (showLocal) {
			emptyW->Hide(0.0f, 0.0f);
		} else {
			if (m_localItem.isGameCard) {
				paf::IDParam cardId(0x45CEF25Cu);
				const wchar_t *msg = m_plugin->GetString(cardId);
				paf::wstring wmsg((msg != NULL) ? msg : L"");
				emptyW->SetString(wmsg);
			} else {
				paf::wstring dash(L"-");
				emptyW->SetString(dash);
			}
			ScePafCommon_6CF3A3C8(0.0f, emptyW, paf::common::transition::Type_Reset, false, false);
		}
	}
}

/* 0x81001FC6 */
void OnlineStorageController::UpdateServerItemWidgets(paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	paf::IDParam titleId(0xABFC805Fu);
	paf::ui::Widget *titleW = page->FindChild(titleId, 0);
	if (titleW != NULL) {
		if (m_serverItem.exists) {
			paf::string title = m_serverItem.titleName;
			onlineStorageReplaceNewlines(title);
			paf::wstring wtitle;
			paf::common::Utf8ToUtf16(title, &wtitle, 8);
			titleW->SetString(wtitle);
			ScePafCommon_6CF3A3C8(0.0f, titleW, paf::common::transition::Type_Reset, false, false);
		} else {
			titleW->Hide(0.0f, 0.0f);
		}
	}

	paf::IDParam infoId(0x7209E8F8u);
	paf::ui::Widget *infoW = page->FindChild(infoId, 0);
	if (infoW != NULL) {
		if (m_serverItem.exists) {
			paf::wstring winfo = onlineStorageFormatTitleWithSize(m_serverItem.subTitle,
									      m_serverItem.fileSize, false);
			infoW->SetString(winfo);
			ScePafCommon_6CF3A3C8(0.0f, infoW, paf::common::transition::Type_Reset, false, false);
		} else {
			infoW->Hide(0.0f, 0.0f);
		}
	}

	paf::IDParam detId(0x7549C5EDu);
	paf::ui::Widget *detW = page->FindChild(detId, 0);
	if (detW != NULL) {
		if (m_serverItem.exists)
			ScePafCommon_6CF3A3C8(0.0f, detW, paf::common::transition::Type_Reset, false, false);
		else
			detW->Hide(0.0f, 0.0f);
	}

	paf::IDParam emptyId(0xDB0304CEu);
	paf::ui::Widget *emptyW = page->FindChild(emptyId, 0);
	if (emptyW != NULL) {
		if (m_serverItem.exists) {
			emptyW->Hide(0.0f, 0.0f);
		} else {
			paf::wstring dash(L"-");
			emptyW->SetString(dash);
			ScePafCommon_6CF3A3C8(0.0f, emptyW, paf::common::transition::Type_Reset, false, false);
		}
	}
}

/* 0x8100248C (paired as UpdateLocalItemWidgets) */
void OnlineStorageController::UpdateLocalItemWidgets(paf::ui::Widget *page)
{
	static const struct {
		SceUInt32 hash;
		void (*cb)(int32_t, paf::ui::Handler *, paf::ui::Event *, void *);
	} kButtons[4] = {
		{ 0x1AA8DA28u, OnLocalDetailClicked },
		{ 0x7549C5EDu, OnServerDetailClicked },
		{ 0x22233024u, OpenHelpDialogFromButton },
		{ 0x53CF2F9Fu, onMainPageBackPressed }
	};

	paf::ui::Widget *root = page;
	if (root == NULL && m_plugin != NULL) {
		paf::IDParam rootId(0x8E7551ECu);
		root = m_plugin->PageRoot(rootId);
	}
	if (root == NULL)
		return;

	for (int i = 0; i < 4; ++i) {
		paf::IDParam id(kButtons[i].hash);
		paf::ui::Widget *w = root->FindChild(id, 0);
		if (w != NULL)
			w->AddEventListener(0x10000008, new paf::ui::EventCBListener(kButtons[i].cb, this), true);
	}
}

/* 0x8100261E */
void OnlineStorageController::PopulateMainPage(paf::ui::Widget *page)
{
	if (page == NULL)
		return;

	UpdateLocalItemWidgets(page);
	UpdateServerItemWidgets(page);
	SetupActionButtons(page);
	SetupAutoUploadSwitch(page);

	paf::IDParam helpId(0x22233024u);
	paf::ui::Widget *helpW = page->FindChild(helpId, 0);
	if (helpW != NULL && m_plugin != NULL) {
		paf::IDParam strId(0x54340D36u);
		const wchar_t *str = m_plugin->GetString(strId);
		paf::wstring wtext((str != NULL) ? str : L"");
		paf::math::v4 *wsize = helpW->GetSize(0);
		float fontSize = 26.0f;
		paf::graph::TextObj *textObj = (paf::graph::TextObj *)helpW->GetDrawObj(0);
		if (textObj != NULL)
			textObj->GetStyleAttribute((paf::graph::TextStyleAttribute)1, 0, fontSize);

		paf::graph::TextLayout *layout = new paf::graph::TextLayout(NULL, 0);
		if (layout != NULL) {
			layout->SetString(wtext);
			layout->SetStyleAttribute((paf::graph::TextStyleAttribute)1, 0, 0, fontSize);
			layout->Update(0, 0, 0);
			paf::math::v2 bounds;
			layout->GetBounds(bounds);
			if (bounds.extract_x() >= wsize->extract_x()) {
				fontSize = 20.0f;
				layout->SetStyleAttribute((paf::graph::TextStyleAttribute)1, 0, 0, fontSize);
				layout->Update(0, 0, 0);
				layout->GetBounds(bounds);
				paf::graph::TextObj *updatedTextObj = (paf::graph::TextObj *)helpW->GetDrawObj(0);
				if (updatedTextObj != NULL) {
					updatedTextObj->SetStyleAttribute((paf::graph::TextStyleAttribute)1,
									  0, 0, fontSize);
					if (bounds.extract_x() >= wsize->extract_x()) {
						((paf::ui::Text *)helpW)->SetLayoutAttribute(
							(paf::graph::TextLayoutAttribute)13, (int32_t)1);
						((paf::ui::Text *)helpW)->SetLayoutAttribute(
							(paf::graph::TextLayoutAttribute)9, (int32_t)0);
					}
				}
			}
			delete layout;
		}
	}

	OnlineStorageFurlManager::Create(m_plugin, page);
	OnlineStorageFurlManager::Instance()->PushWidget(page);
	m_isProcessing = true;
}

/* 0x8100290A */
void OnlineStorageController::OpenMainPage(void)
{
	onlineStorageNotifyTopmenuStart(m_titleId.c_str());

	paf::Plugin::PageOpenParam openParam;
	openParam.draw_layer = 40;
	paf::IDParam bgPageId(0x9573096Eu);
	m_mainScene = m_plugin->PageOpen(bgPageId, openParam);
	if (m_mainScene != NULL) {
		ScePafCommon_6CF3A3C8(0.0f, m_mainScene, (paf::common::transition::Type)15, false, false);
		paf::IDParam planeId(0x80F87C88u);
		paf::ui::Widget *plane = m_mainScene->FindChild(planeId, 0);
		if (plane != NULL) {
			paf::math::v4 col(0.0f, 0.21568628f, 0.36078432f, 1.0f);
			plane->SetColor(col, NULL, 0, 0, 0.0f, NULL, NULL);
		}
	}

	paf::Plugin::PageOpenParam mainParam;
	mainParam.draw_layer = 40;
	paf::IDParam mainPageId(0x8E7551ECu);
	m_mainPage = m_plugin->PageOpen(mainPageId, mainParam);
	if (m_mainPage != NULL) {
		ScePafCommon_6CF3A3C8(0.0f, m_mainPage, (paf::common::transition::Type)15, false, false);
		PopulateMainPage(m_mainPage);
	}
}

/* 0x81002B28 */
void OnlineStorageController::OnAutoUploadSwitchChanged(void)
{
	m_autoUploadChecked = !m_autoUploadChecked;
	Job_AutoUploadSetting *job = new Job_AutoUploadSetting(m_localItem, m_autoUploadChecked,
							       OnAutoUploadSettingFinished, this);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x81002C6C */
void OnlineStorageController::OnServerDetailClicked(int32_t type, paf::ui::Handler *self,
						    paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	OnlineStorageController *ctrl = (OnlineStorageController *)userData;
	if (ctrl == NULL)
		return;
	ctrl->m_detailPage = new OnlineStorageDetailPage(ctrl->m_plugin, OnDetailPageClosed, ctrl);
	ctrl->m_detailPage->SetServerItem(ctrl->m_serverItem);
	ctrl->m_detailPage->Open();
}

/* 0x81002CA2 */
void OnlineStorageController::OnLocalDetailClicked(int32_t type, paf::ui::Handler *self,
						   paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	OnlineStorageController *ctrl = (OnlineStorageController *)userData;
	if (ctrl == NULL)
		return;
	ctrl->m_detailPage = new OnlineStorageDetailPage(ctrl->m_plugin, OnDetailPageClosed, ctrl);
	ctrl->m_detailPage->SetLocalItem(ctrl->m_localItem);
	ctrl->m_detailPage->Open();
}

/* 0x81002CD8 */
void OnlineStorageController::StartNetConnect(bool isUpload, bool flag)
{
	CommonGuiLayoutDialogParam waitParam;
	waitParam.resourcePlugin = m_plugin;
	paf::IDParam waitId(0x632B6733u);
	const wchar_t *msg = m_plugin->GetString(waitId);
	waitParam.text = (msg != NULL) ? msg : L"";
	waitParam.layout = SceCommonGuiDialog_2A68B4A4;
	waitParam.priority = 33;
	waitParam.handler = new JobCancelDialogHandler(this);
	m_waitDialogId = SceCommonGuiDialog_CCFCD9A6(&waitParam);

	Job_SyncNetConnect *job = new Job_SyncNetConnect(isUpload, flag, OnNetConnectFinished, this);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x81002FC0 */
static __attribute__((noinline)) void collectSiblingTitles(const OnlineStorageItemInfo &localItem,
							   const paf::vector<RelatedAppEntry> &relatedApps,
							   paf::vector<paf::string> *outNames,
							   bool *outHasSibling, bool *outHasParent)
{
	paf::string saveDir = localItem.saveDataDirName;
	paf::string titleId = localItem.titleId;
	for (size_t i = 0; i < relatedApps.size(); ++i) {
		const RelatedAppEntry &e = relatedApps[i];
		if (!saveDir.empty() && !e.parentId.empty()) {
			if (sce_paf_strncmp(saveDir.c_str(), e.parentId.c_str(), 15) == 0 &&
			    sce_paf_strncmp(titleId.c_str(), e.titleId.c_str(), 15) != 0) {
				if (outNames != NULL)
					outNames->push_back(e.titleName);
				if (outHasSibling != NULL)
					*outHasSibling = true;
			}
			if (sce_paf_strncmp(e.titleId.c_str(), saveDir.c_str(), 15) == 0 &&
			    outHasParent != NULL) {
				*outHasParent = true;
			}
		}
	}
}

/* 0x8100311A */
void OnlineStorageController::OpenConfirmDialog(void)
{
	m_isProcessing = false;
	paf::vector<paf::string> detailLines;
	bool hasSibling = false;
	bool hasParent = false;
	collectSiblingTitles(m_localItem, m_relatedApps, &detailLines, &hasSibling, &hasParent);
	if (detailLines.empty()) {
		detailLines.push_back(m_serverItem.titleName);
		detailLines.push_back(m_serverItem.subTitle);
		detailLines.push_back(m_serverItem.detail);
	}

	if (m_confirmDialog != NULL) {
		delete m_confirmDialog;
		m_confirmDialog = NULL;
	}
	m_confirmDialog = new OnlineStorageConfirmDialog(m_plugin, OnConfirmDialogResult, this);
	if (m_confirmDialog != NULL) {
		m_confirmDialog->SetIconSurface(m_serverItem.iconSurface);
		for (size_t i = 0; i < detailLines.size(); ++i)
			m_confirmDialog->AddDetailLine(detailLines[i]);
		if (m_confirmDialog->Open() < 0) {
			m_confirmDialog->Close();
			delete m_confirmDialog;
			m_confirmDialog = NULL;
		}
	}
}

/* 0x81003270 */
void OnlineStorageController::OpenHelpDialogFromButton(int32_t type, paf::ui::Handler *self,
						       paf::ui::Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	OnlineStorageController *ctrl = (OnlineStorageController *)userData;
	if (ctrl == NULL)
		return;
	CommonGuiListDialogParam param;
	param.resourcePlugin = ctrl->m_plugin;
	paf::IDParam titleId(0x54340D36u);
	const wchar_t *title = ctrl->m_plugin->GetString(titleId);
	param.heading = (title != NULL) ? title : L"";
	paf::IDParam itemId(0xA71D3EEDu);
	const wchar_t *str = ctrl->m_plugin->GetString(itemId);
	paf::wstring wtext((str != NULL) ? str : L"");
	SceCommonGuiDialog_D44D1EFB(&param, 0, 1, wtext);
	param.priority = 33;
	ctrl->m_dialogId = SceCommonGuiDialog_BACBA7F2(&param);
}

/* 0x81003454 */
void OnlineStorageController::ShowUploadCompleteDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam id(0xEC1A6BD0u);
	const wchar_t *msg = m_plugin->GetString(id);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = 33;
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x810035EA */
void OnlineStorageController::ShowTransferErrorDialog(int errCode)
{
	paf::string titleCopy = m_localItem.titleName;
	onlineStorageReplaceNewlines(titleCopy);
	paf::wstring wtitle;
	paf::common::Utf8ToUtf16(titleCopy, &wtitle, 0);

	OnlineStorageJoinParam param;
	param.base.resourcePlugin = m_plugin;
	param.heading = wtitle;

	bool useGeneric = true;
	SceUInt32 msgHash = 0;
	switch (errCode) {
	case PLUS_ERR_NO_SERVER_DATA:
	case PLUS_ERR_NO_DATA_ALT:
	case PLUS_ERR_NO_DATA_ALT2:
		msgHash = 0xC8FAD0B6u;
		useGeneric = false;
		break;
	case PLUS_ERR_SERVER_CORRUPT:
		msgHash = 0x707820D3u;
		useGeneric = false;
		break;
	case PLUS_ERR_LOCAL_CORRUPT:
		msgHash = 0x534A58C1u;
		useGeneric = false;
		break;
	case PLUS_ERR_NOT_SUPPORTED:
		msgHash = 0x939814FAu;
		useGeneric = false;
		break;
	case PLUS_ERR_LOCAL_NO_SPACE: {
		paf::wstring sizeStr;
		shellSizeText(&sizeStr, plusGetLastRequiredSpace());
		paf::IDParam id(0xE4F4362Fu);
		const wchar_t *fmt = m_plugin->GetString(id);
		param.subText = shellFormatText(fmt, sizeStr.c_str());
		useGeneric = false;
		break;
	}
	case PLUS_ERR_SERVER_NO_SPACE: {
		paf::wstring sizeStr;
		shellSizeText(&sizeStr, plusGetLastRequiredSpace());
		paf::IDParam id(0x3BABF33Cu);
		const wchar_t *fmt = m_plugin->GetString(id);
		param.subText = shellFormatText(fmt, sizeStr.c_str());
		useGeneric = false;
		break;
	}
	case PLUS_ERR_SERVER_COUNT_LIMIT:
		msgHash = 0x0F5F3AC8u;
		useGeneric = false;
		break;
	case PLUS_ERR_NEED_RELOAD:
		break;
	case PLUS_ERR_GAME_CARD_REMOVED:
		msgHash = 0x98F0A155u;
		useGeneric = false;
		break;
	case PLUS_ERR_MEM_CARD_REMOVED:
		msgHash = 0xD468FF24u;
		useGeneric = false;
		break;
	default:
		break;
	}

	if (msgHash != 0) {
		paf::IDParam id(msgHash);
		const wchar_t *str = m_plugin->GetString(id);
		param.subText = (str != NULL) ? str : L"";
	}

	paf::IDParam hdrId(0xDA61CA71u);
	const wchar_t *hdrStr = m_plugin->GetString(hdrId);
	param.message = (hdrStr != NULL) ? hdrStr : L"";

	if (useGeneric) {
		CommonGuiMessageDialogParam errParam;
		errParam.type = errCode;
		paf::wstring line1;
		paf::wstring line2;
		SceCommonGuiDialog_6FF8219B(&errParam, &line1, &line2);
		line1.append(L"\n");
		line1.append(line2);
		param.subText = line1;
	}

	if (m_localItem.iconSurface.get() != NULL) {
		param.icon = m_localItem.iconSurface;
	} else {
		paf::IDParam texId(0x264C5084u);
		param.icon = m_plugin->GetTexture(texId);
	}
	param.handler = new TransferErrorDialogHandler(this, false, errCode);
	if (errCode == PLUS_ERR_SERVER_CORRUPT)
		param.handler = new SaveErrorDetailDialogHandler(this, errCode, false, false);
	else if (errCode == PLUS_ERR_LOCAL_CORRUPT)
		param.handler = new CallbackDialogHandler(onMainPageCloseFinished, this, false);
	m_dialogId = onlineStorageOpenJoinDialog(&param);
}

/* 0x81003FBC */
void OnlineStorageController::StartPowerTickTimer(void)
{
	if (m_plugin == NULL)
		return;
	paf::IDParam rootId(0x8E7551ECu);
	paf::ui::Widget *root = m_plugin->PageRoot(rootId);
	if (root != NULL) {
		root->SetTimerListener(0x02000001, 10000.0f,
				       new paf::ui::EventCBListener(onPowerTickTimer, this));
	}
}

/* 0x81004098 */
void OnlineStorageController::StartUploadJob(void)
{
	StartPowerTickTimer();
	Job_UploadExec *job = new Job_UploadExec(m_plugin, m_localItem, m_autoUploadChecked,
						 false, OnUploadFinished, this);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x81004190 */
void OnlineStorageController::StartDownloadJob(void)
{
	StartPowerTickTimer();
	Job_DownloadExec *job = new Job_DownloadExec(m_plugin, m_localItem, false,
						     m_autoUploadChecked, OnDownloadFinished, this);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x81004266 */
void OnlineStorageController::CheckRunningAppsForDownload(void)
{
	bool running = false;
	for (size_t i = 0; i < m_runningApps.size(); ++i) {
		CtrlAppStatusBuf st;
		sce_paf_memset(&st, 0, sizeof(st));
		if (sceAppMgrGetStatusByName(m_runningApps[i].titleId.c_str(), &st) == 0
		    && sceAppMgrGetAppIdByAppId(st.appId) != -1) {
			running = true;
			break;
		}
	}
	if (!running) {
		StartDownloadJob();
		return;
	}

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam msgId(0xFB153C13u);
	const wchar_t *msg = m_plugin->GetString(msgId);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.priority = 33;
	param.handler = new TermProcessDialogHandler(this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x8100448A */
void OnlineStorageController::StartTermProcessJob(void)
{
	paf::vector<OnlineStorageTermProcessItem> targets;
	for (size_t i = 0; i < m_runningApps.size(); ++i) {
		CtrlAppStatusBuf st;
		sce_paf_memset(&st, 0, sizeof(st));
		if (sceAppMgrGetStatusByName(m_runningApps[i].titleId.c_str(), &st) == 0
		    && sceAppMgrGetAppIdByAppId(st.appId) != -1) {
			OnlineStorageTermProcessItem item;
			item.titleId = m_runningApps[i].titleId;
			item.appId = st.appId;
			item.status = 0;
			targets.push_back(item);
		}
	}
	if (targets.empty())
		return;

	CommonGuiLayoutDialogParam waitParam;
	waitParam.resourcePlugin = m_plugin;
	paf::IDParam waitId(0x632B6733u);
	const wchar_t *waitMsg = m_plugin->GetString(waitId);
	waitParam.text = (waitMsg != NULL) ? waitMsg : L"";
	waitParam.layout = SceCommonGuiDialog_2A68B4A4;
	waitParam.priority = 33;
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&waitParam);

	Job_TermProcess *job = new Job_TermProcess(OnTermProcessFinished, this);
	job->SetTargetList(targets);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (m_jobQueue != NULL)
		m_jobQueue->Enqueue(item);
}

/* 0x81005538 */
void OnlineStorageController::ShowDownloadCompleteDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam id(0x7DB2ECABu);
	const wchar_t *msg = m_plugin->GetString(id);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = 33;
	param.handler = new UploadDoneHandler(true, this);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81005C40 */
void OnlineStorageController::ShowAutoUploadUpdatedDialog(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam id(0x54749B26u);
	const wchar_t *msg = m_plugin->GetString(id);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = 33;
	param.handler = new TransferDoneHandler(this, false);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81006148 */
void OnlineStorageController::ShowNetOrBatteryErrorDialog(int errCode)
{
	paf::wstring msgText;
	switch (errCode) {
	case NP_ERR_NOT_PLUS_MEMBER: {
		paf::IDParam id(0x42D4C19Bu);
		const wchar_t *s = m_plugin->GetString(id);
		msgText = (s != NULL) ? s : L"";
		break;
	}
	case ONLINE_STORAGE_ERR_NO_BATTERY_NET: {
		paf::wstring sizeStr;
		shellSizeText(&sizeStr, 0);
		paf::IDParam id(0x2CA92B34u);
		const wchar_t *fmt = m_plugin->GetString(id);
		msgText = shellFormatText(fmt, sizeStr.c_str());
		break;
	}
	case ONLINE_STORAGE_ERR_MOBILE_LIMIT: {
		paf::IDParam id(0x0F5F3AC8u);
		const wchar_t *s = m_plugin->GetString(id);
		msgText = (s != NULL) ? s : L"";
		break;
	}
	case ONLINE_STORAGE_ERR_LOW_BATTERY: {
		paf::IDParam id(0xEC1A6BD0u);
		const wchar_t *s = m_plugin->GetString(id);
		msgText = (s != NULL) ? s : L"";
		break;
	}
	default: {
		CommonGuiMessageDialogParam errParam;
		errParam.type = errCode;
		paf::wstring line1;
		paf::wstring line2;
		SceCommonGuiDialog_6FF8219B(&errParam, &line1, &line2);
		line1.append(L"\n");
		line1.append(line2);
		msgText = line1;
		break;
	}
	}

	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	param.text = msgText;
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.priority = 33;
	param.handler = new NetOrBatteryDialogHandler(this, false, false);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81006668 */
void OnlineStorageController::ShowDownloadOverwriteDialog(void)
{
	OnlineStorageOverwriteParam param;
	param.base.resourcePlugin = m_plugin;
	param.handler = new OverwriteDialogHandler(this, false);
	param.headerIcon = m_serverItem.iconSurface;

	paf::string titleCopy = m_serverItem.titleName;
	onlineStorageReplaceNewlines(titleCopy);
	paf::common::Utf8ToUtf16(titleCopy, &param.heading, 8);

	SceUInt32 msgHash = m_localItem.hasLocalData ? 0xBE40B4E8u : 0xC4E4056Au;
	paf::IDParam msgId(msgHash);
	const wchar_t *msgStr = m_plugin->GetString(msgId);
	param.message = (msgStr != NULL) ? msgStr : L"";

	paf::IDParam srvTexId(0x51EDD479u);
	param.srcIcon = m_plugin->GetTexture(srvTexId);
	paf::IDParam srvTitleId(0x7DC5822Fu);
	const wchar_t *srvStr = m_plugin->GetString(srvTitleId);
	param.srcTitle = (srvStr != NULL) ? srvStr : L"";
	if (m_serverItem.exists)
		param.srcDetail = onlineStorageFormatTitleWithSize(m_serverItem.subTitle,
								   m_serverItem.fileSize, true);
	else
		param.srcDetail = L"-";

	paf::IDParam locTexId(0x2E22BD54u);
	param.dstIcon = m_plugin->GetTexture(locTexId);
	paf::IDParam locTitleId(0xC9B3DAC0u);
	const wchar_t *locStr = m_plugin->GetString(locTitleId);
	param.dstTitle = (locStr != NULL) ? locStr : L"";
	if (m_localItem.hasLocalData)
		param.dstDetail = onlineStorageFormatTitleWithSize(m_localItem.shortTitle,
								   m_localItem.fileSize, true);
	else
		param.dstDetail = L"-";

	m_dialogId = onlineStorageOpenOverwriteDialog(&param);
}

/* 0x81006B70 */
void OnlineStorageController::ShowMobileDataConfirmUpload(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam id(0xEAC623C8u);
	const wchar_t *msg = m_plugin->GetString(id);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.priority = 33;
	param.handler = new TelephonyConfirmDialogHandler(this, true, false);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81006D12 */
void OnlineStorageController::ShowMobileDataConfirmDownload(void)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = m_plugin;
	paf::IDParam id(0x164188BFu);
	const wchar_t *msg = m_plugin->GetString(id);
	param.text = (msg != NULL) ? msg : L"";
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.priority = 33;
	param.handler = new TelephonyConfirmDialogHandler(this, false, false);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

/* 0x81006EB6 */
void OnlineStorageController::CheckPowerAndNetForDownload(void)
{
	if (scePowerIsPowerOnline() <= 0 && scePowerGetBatteryLifePercent() <= 35) {
		ShowMobileDataConfirmDownload();
		return;
	}

	bool proceed = false;
	SceUInt64 transferSize = (SceUInt64)m_serverItem.fileSize;
	plusLoadTelephonyUtil();
	SceUInt32 netInfo[64];
	sce_paf_memset(netInfo, 0, sizeof(netInfo));
	int ret = SceNetCtl_C33D7374(2, netInfo);
	if (ret != 0) {
		ShowNetOrBatteryErrorDialog(ret);
	} else if (netInfo[0] == 2) {
		SceUInt64 dataLimit = 0;
		plusGetTelephonyDataUsage(&dataLimit);
		if (dataLimit >= transferSize) {
			if (plusResetTelephonyDataUsage() != 0)
				proceed = true;
			else
				ShowMobileDataConfirmUpload();
		} else {
			ShowNetOrBatteryErrorDialog(ONLINE_STORAGE_ERR_NO_BATTERY_NET);
		}
	} else {
		proceed = true;
	}
	plusUnloadTelephonyUtil();
	if (proceed)
		ShowDownloadOverwriteDialog();
}

/* 0x81006FA8 */
void OnlineStorageController::ShowUploadOverwriteDialog(void)
{
	if (!m_serverItem.exists && m_serverItem.storageType >= 1000) {
		ShowNetOrBatteryErrorDialog(ONLINE_STORAGE_ERR_MOBILE_LIMIT);
		return;
	}

	OnlineStorageOverwriteParam param;
	param.base.resourcePlugin = m_plugin;
	param.handler = new OverwriteDialogHandler(this, true);
	param.headerIcon = m_localItem.iconSurface;

	paf::string titleCopy = m_localItem.titleName;
	onlineStorageReplaceNewlines(titleCopy);
	paf::common::Utf8ToUtf16(titleCopy, &param.heading, 8);

	SceUInt32 msgHash = 0xC4E4056Au;
	if (m_serverItem.exists)
		msgHash = m_localItem.hasServerData ? 0xA73DD8A2u : 0xBE40B4E8u;
	paf::IDParam msgId(msgHash);
	const wchar_t *msgStr = m_plugin->GetString(msgId);
	param.message = (msgStr != NULL) ? msgStr : L"";

	paf::IDParam locTexId(0x2E22BD54u);
	param.srcIcon = m_plugin->GetTexture(locTexId);
	paf::IDParam locTitleId(0xC9B3DAC0u);
	const wchar_t *locStr = m_plugin->GetString(locTitleId);
	param.srcTitle = (locStr != NULL) ? locStr : L"";
	if (m_localItem.hasLocalData)
		param.srcDetail = onlineStorageFormatTitleWithSize(m_localItem.shortTitle,
								   m_localItem.fileSize, true);
	else
		param.srcDetail = L"-";

	paf::IDParam srvTexId(0x51EDD479u);
	param.dstIcon = m_plugin->GetTexture(srvTexId);
	paf::IDParam srvTitleId(0x7DC5822Fu);
	const wchar_t *srvStr = m_plugin->GetString(srvTitleId);
	param.dstTitle = (srvStr != NULL) ? srvStr : L"";
	if (m_serverItem.exists)
		param.dstDetail = onlineStorageFormatTitleWithSize(m_serverItem.subTitle,
								   m_serverItem.fileSize, true);
	else
		param.dstDetail = L"-";

	m_dialogId = onlineStorageOpenOverwriteDialog(&param);
}

/* 0x810074EA */
void OnlineStorageController::CheckPowerAndNetForUpload(void)
{
	if (scePowerIsPowerOnline() <= 0 && scePowerGetBatteryLifePercent() <= 35) {
		ShowMobileDataConfirmDownload();
		return;
	}

	bool proceed = false;
	SceUInt64 transferSize = (SceUInt64)m_localItem.fileSize;
	plusLoadTelephonyUtil();
	SceUInt32 netInfo[64];
	sce_paf_memset(netInfo, 0, sizeof(netInfo));
	int ret = SceNetCtl_C33D7374(2, netInfo);
	if (ret != 0) {
		ShowNetOrBatteryErrorDialog(ret);
	} else if (netInfo[0] == 2) {
		SceUInt64 dataLimit = 0;
		plusGetTelephonyDataUsage(&dataLimit);
		if (dataLimit >= transferSize) {
			if (plusResetTelephonyDataUsage() != 0)
				proceed = true;
			else
				ShowMobileDataConfirmUpload();
		} else {
			ShowNetOrBatteryErrorDialog(ONLINE_STORAGE_ERR_NO_BATTERY_NET);
		}
	} else {
		proceed = true;
	}
	plusUnloadTelephonyUtil();
	if (proceed)
		ShowUploadOverwriteDialog();
}

/* 0x8100496C */
void OnlineStorageController::OnSignUpFinished(int result, SceInt32 signedUp, void *userData)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (result >= 0 && signedUp != 0)
		self->StartSignInCheck();
	else
		onlineStorageRequestUnload();
}

/* 0x810048C8 */
void OnlineStorageController::OnSignInFinished(int result, bool signedIn, void *userData)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (result < 0 || !signedIn) {
		onlineStorageRequestUnload();
		return;
	}
	int isPlus = 0;
	if (SceNpManager_BF8921C8(&isPlus) == 0 && isPlus != 0) {
		self->StartInitPrepare(true, 7);
	} else {
		CommonGuiPlusDialogParam param;
		param.resourcePlugin = self->m_plugin;
		param.handler = new PlusSignupDialogHandler(self);
		self->m_dialogId = SceCommonGuiDialog_D6B6809B(&param);
	}
}

/* 0x81004980 */
void OnlineStorageController::OnPlusMemberCheckFinished(int result, SceInt32 isMember, void *userData)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (result >= 0 && isMember != 0)
		self->StartInitPrepare(true, 7);
	else
		onlineStorageRequestUnload();
}

/* 0x8100514E */
void OnlineStorageController::OnInitPrepareFinished(int result, const OnlineStorageItemInfo &localItem,
						    const OnlineStorageServerItemInfo &serverItem,
						    const paf::vector<RelatedAppEntry> &relatedApps,
						    bool needRefresh, int mode, void *userData)
{
	(void)needRefresh;
	(void)mode;
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self->m_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_waitDialogId);
		self->m_waitDialogId = -1;
	}
	if (result < 0) {
		if (result == ONLINE_STORAGE_ERR_CANCELED)
			onlineStorageRequestUnload();
		else
			self->ShowErrorDialog(result, false);
		return;
	}
	self->m_localItem = localItem;
	self->m_serverItem = serverItem;
	paf::vector<RelatedAppEntry> copyApps(relatedApps);
	self->m_relatedApps.clear();
	for (size_t i = 0; i < copyApps.size(); ++i)
		self->m_relatedApps.push_back(copyApps[i]);
	self->m_autoUploadChecked = localItem.autoUpload;
	self->OpenMainPage();
}

/* 0x81005360 */
void OnlineStorageController::OnRefreshInitFinished(int result, const OnlineStorageItemInfo &localItem,
						    const OnlineStorageServerItemInfo &serverItem,
						    const paf::vector<RelatedAppEntry> &relatedApps,
						    bool needRefresh, int mode, void *userData)
{
	(void)relatedApps;
	(void)needRefresh;
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self == NULL)
		return;
	self->m_activeJob.reset();
	if (self->m_waitDialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_waitDialogId);
		self->m_waitDialogId = -1;
	}
	if (result < 0) {
		self->ShowErrorDialog(result, false);
		return;
	}
	if ((mode & 2) != 0)
		self->m_serverItem = serverItem;
	if ((mode & 4) != 0)
		self->m_localItem = localItem;
	if (self->m_mainPage != NULL) {
		self->UpdateServerItemWidgets(self->m_mainPage);
		self->UpdateLocalItemWidgets(self->m_mainPage);
		self->SetupActionButtons(self->m_mainPage);
		self->m_isProcessing = true;
		self->m_mainPage->SetTimerListener(0x010000C9u, 1.0f,
						   new paf::ui::EventCBListener(onMainPageRefreshTimer, self));
	}
}

/* 0x810056E4 */
void OnlineStorageController::OnUploadFinished(int result, bool flag, void *userData)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self == NULL)
		return;

	paf::IDParam rootId(0x8E7551ECu);
	paf::ui::Widget *root = self->m_plugin->PageRoot(rootId);
	if (root != NULL)
		root->KillTimer(0x02000001);

	if (flag) {
		if (result != 0) {
			self->ShowUploadCompleteDialog();
			return;
		}
		if (self->m_closing) {
			self->CloseMainPage();
			return;
		}
		CommonGuiLayoutDialogParam waitParam;
		waitParam.resourcePlugin = self->m_plugin;
		paf::IDParam waitId(0x632B6733u);
		const wchar_t *msg = self->m_plugin->GetString(waitId);
		waitParam.text = (msg != NULL) ? msg : L"";
		waitParam.layout = SceCommonGuiDialog_2A68B4A4;
		waitParam.priority = 33;
		self->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&waitParam);

		Job_InitPrepare *job = new Job_InitPrepare(self->m_plugin, self->m_titleId.c_str(),
							   OnInitPrepareFinished, self, 7,
							   self->m_firstLaunchHelp);
		paf::common::SharedPtr<paf::job::JobItem> item(job);
		if (self->m_jobQueue != NULL)
			self->m_jobQueue->Enqueue(item);
		return;
	}

	if (result < 0 && result != ONLINE_STORAGE_ERR_CANCELED) {
		self->ShowTransferErrorDialog(result);
		return;
	}
	if (result != 0) {
		self->m_isProcessing = true;
		return;
	}

	CommonGuiLayoutDialogParam waitParam;
	waitParam.resourcePlugin = self->m_plugin;
	paf::IDParam waitId(0x632B6733u);
	const wchar_t *msg = self->m_plugin->GetString(waitId);
	waitParam.text = (msg != NULL) ? msg : L"";
	waitParam.layout = SceCommonGuiDialog_2A68B4A4;
	waitParam.priority = 33;
	waitParam.handler = new ProgressCancelHandler(self);
	self->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&waitParam);

	Job_InitPrepare *job = new Job_InitPrepare(self->m_plugin, self->m_titleId.c_str(),
						   OnRefreshInitFinished, self, 3,
						   self->m_firstLaunchHelp);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (self->m_jobQueue != NULL)
		self->m_jobQueue->Enqueue(item);
}

/* 0x81005DDA */
void OnlineStorageController::OnDownloadFinished(int result, bool flag, void *userData)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self == NULL)
		return;

	paf::IDParam rootId(0x8E7551ECu);
	paf::ui::Widget *root = self->m_plugin->PageRoot(rootId);
	if (root != NULL)
		root->KillTimer(0x02000001);

	if (result < 0) {
		if (result == ONLINE_STORAGE_ERR_CANCELED)
			self->m_isProcessing = true;
		else
			self->ShowDownloadCompleteDialog();
		return;
	}
	if (flag) {
		self->ShowAutoUploadUpdatedDialog();
		return;
	}

	CommonGuiLayoutDialogParam waitParam;
	waitParam.resourcePlugin = self->m_plugin;
	paf::IDParam waitId(0x632B6733u);
	const wchar_t *msg = self->m_plugin->GetString(waitId);
	waitParam.text = (msg != NULL) ? msg : L"";
	waitParam.layout = SceCommonGuiDialog_2A68B4A4;
	waitParam.priority = 33;
	waitParam.handler = new ProgressCancelHandler(self);
	self->m_dialogId = SceCommonGuiDialog_CCFCD9A6(&waitParam);

	Job_InitPrepare *job = new Job_InitPrepare(self->m_plugin, self->m_titleId.c_str(),
						   OnInitPrepareFinished, self, 5,
						   self->m_firstLaunchHelp);
	paf::common::SharedPtr<paf::job::JobItem> item(job);
	if (self->m_jobQueue != NULL)
		self->m_jobQueue->Enqueue(item);
}

/* 0x810060E6 */
void OnlineStorageController::OnAutoUploadSettingFinished(int result, bool corrupted,
							  const OnlineStorageItemInfo &item, void *userData)
{
	(void)corrupted;
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self == NULL)
		return;
	if (result >= 0) {
		self->m_localItem = item;
		self->ShowAutoUploadUpdatedDialog();
	} else {
		self->ShowErrorDialog(result, false);
	}
}

/* 0x81006600 */
void OnlineStorageController::OnTermProcessFinished(int result, void *userData,
						    paf::vector<OnlineStorageTermProcessItem> items)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self == NULL)
		return;
	SceCommonGuiDialog_BC311DC0(self->m_dialogId);
	if (result >= 0) {
		for (size_t i = 0; i < items.size(); ++i) {
			if (items[i].status != 0) {
				self->ShowNetOrBatteryErrorDialog(-1);
				return;
			}
		}
		self->StartDownloadJob();
	} else {
		self->ShowNetOrBatteryErrorDialog(result);
	}
}

/* 0x810075FC */
void OnlineStorageController::OnNetConnectFinished(int result, bool isUpload, bool flag, void *userData)
{
	(void)flag;
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self == NULL)
		return;
	if (self->m_dialogId >= 0) {
		SceCommonGuiDialog_BC311DC0(self->m_dialogId);
		self->m_dialogId = -1;
	}
	self->m_activeJob.reset();
	if (result < 0) {
		if (result != ONLINE_STORAGE_ERR_CANCELED)
			self->ShowNetOrBatteryErrorDialog(result);
		return;
	}
	if (isUpload)
		self->CheckPowerAndNetForUpload();
	else
		self->CheckPowerAndNetForDownload();
}

/* 0x81003F36 */
void OnlineStorageController::OnDetailPageClosed(int button, void *userData)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self != NULL && button == 0) {
		if (self->m_detailPage != NULL) {
			self->m_detailPage->Close();
			delete self->m_detailPage;
			self->m_detailPage = NULL;
		}
		if (OnlineStorageFurlManager::Instance() != NULL)
			OnlineStorageFurlManager::Instance()->PopWidget();
	}
}

/* 0x81004454 */
void OnlineStorageController::OnConfirmDialogResult(int button, void *userData)
{
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self == NULL)
		return;
	if (self->m_confirmDialog != NULL) {
		delete self->m_confirmDialog;
		self->m_confirmDialog = NULL;
	}
	if (button == 1)
		self->StartNetConnect(false, false);
	else
		self->m_isProcessing = true;
}

/* 0x8100499C */
int OnlineStorageController::OnShellEvent(int eventId, int eventArg, int eventFlags, void *userData)
{
	(void)eventId;
	(void)eventArg;
	(void)eventFlags;
	OnlineStorageController *self = (OnlineStorageController *)userData;
	if (self != NULL)
		self->CloseMainPage();
	return 0;
}
