/*
 * SceSettings console_info_plugin — PlayStation Mobile Runtime settings
 * (0x8102c8ec..0x8102eee4, 0x810339c0..0x81034a64, 0x81037476..0x81037abc CEX).
 */
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <common/encoded_string.h>
#include <file/localfile.h>
#include <datetime/datetime.h>
#include <job/job.h>
#include <thread/thread.h>
#include <timer/timer.h>
#include <widget/w_scene.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_corner_button.h>
#include <widget/core/handler.h>
#include <widget/core/event.h>
#include <kernel/modulemgr.h>
#include <ui_manager/ui_manager.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/common/src/locale_format/locale_format.h>
#include <vsh/app/shell/popup_list.h>
#include <vsh/app/shell/sysupchk.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
#include <vsh/app/shell/src/patch_chk_plugin/game_update.h>
#include "../common/bgdl_client.h"
#include "../idu_settings_plugin/idu_download_job.h"
#include "console_info_plugin.h"

using namespace paf;

extern "C" {
SceInt32 sceShellUtilRegisterEventHandler(void (*handler)(int, int, int, void *), void *userData);
SceInt32 sceShellUtilLock(SceUInt32 type);
SceInt32 sceShellUtilUnlock(SceUInt32 type);
SceInt32 scePromoterUtilityInit(void);
SceInt32 scePromoterUtilityDeletePkg(const char *titleId);
SceInt32 scePromoterUtilityExit(void);
}

static const char *s_psmTitleId = "PCSI00011";
PsMobileInfo *PsMobileInfo::s_instance = NULL;

/* ==========================================================================
 * RegistBgdlAnim (0x810339c0..0x81034a64) — fly-to-notification animation
 * ========================================================================== */

namespace {

class RegistBgdlAnim {
public:
	explicit RegistBgdlAnim(const math::v4 &dimmerColor);

	void start();
	void playFlyAnim();
	void playIndicatorAnim();

	static void onPhase1Done(SceInt32 eventId, ui::Handler *handler,
				 ui::Event *event, void *userData);
	static void onPhase2Done(SceInt32 eventId, ui::Handler *handler,
				 ui::Event *event, void *userData);

	Plugin *m_plugin;
	math::v4 m_dimmerColor;
	ui::Scene *m_page;
	ui::Plane *m_dimmerPlane;
	ui::Plane *m_iconPlane;
	ui::Plane *m_indicatorPlane;
};

/* 0x810339c0 */
RegistBgdlAnim::RegistBgdlAnim(const math::v4 &dimmerColor)
	: m_plugin(NULL),
	  m_dimmerColor(dimmerColor),
	  m_page(NULL),
	  m_dimmerPlane(NULL),
	  m_iconPlane(NULL),
	  m_indicatorPlane(NULL)
{
	m_plugin = Plugin::Find("console_info_plugin");
}

/* 0x81034a04 */
void RegistBgdlAnim::onPhase1Done(SceInt32 eventId, ui::Handler *handler,
				  ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	((RegistBgdlAnim *)userData)->playIndicatorAnim();
}

/* 0x81034a10 */
void RegistBgdlAnim::onPhase2Done(SceInt32 eventId, ui::Handler *handler,
				  ui::Event *event, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)event;
	RegistBgdlAnim *self = (RegistBgdlAnim *)userData;
	Plugin::PageCloseParam closeParam;
	self->m_plugin->PageClose(self->m_page->m_name, closeParam);
	delete self;
}

/* 0x810339f0 */
void RegistBgdlAnim::playFlyAnim()
{
	float curveY[2] = { 0.2f, -0.2f };

	m_iconPlane->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);

	Timer2D *posTimer = new Timer2D(600.0f, 0, 59, 0, -1, NULL, curveY);
	m_iconPlane->SetPos(math::v4(380.0f, 128.0f, 0.0f, 0.0f), posTimer,
			    0x10000, 2, 450.0f, NULL, NULL);

	m_iconPlane->SetSize(math::v4(200.0f, 200.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	Timer *sizeTimer = new Timer(600.0f, 0, 0, -1, NULL);
	m_iconPlane->SetSize(math::v4(70.0f, 70.0f, 0.0f, 0.0f), sizeTimer,
			     0x10004, 2, 450.0f, NULL, NULL);

	m_iconPlane->Hide(0xff, NULL, NULL, 0.0f);
	m_iconPlane->Show(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);

	Timer *alphaTimer = new Timer(180.0f, 7, 0, -1, NULL);
	m_iconPlane->SetMetaAlpha(0.0f, alphaTimer, 0x10003, 2, 870.0f, NULL, NULL);

	m_indicatorPlane->SetPos(math::v4(10.0f, -27.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	m_indicatorPlane->SetScale(math::v4(0.95f, 0.95f, 0.0f, 0.0f), NULL, 0x10005, 0, 0.0f, NULL, NULL);

	m_indicatorPlane->Hide(0xff, NULL, NULL, 0.0f);
	m_indicatorPlane->Show(0xff, new Timer(200.0f, 0, 0, -1, NULL), NULL, 0.0f);

	float scaleParam[4] = { 6.0f, 0.0f, 0.0f, 0.0f };
	Timer *scaleTimer1 = new Timer(800.0f, 68, 0, 0, scaleParam);
	m_indicatorPlane->SetScale(math::v4(1.1f, 1.1f, 0.0f, 0.0f), scaleTimer1,
				   0x10005, 2, 0.0f, NULL, NULL);

	Timer *scaleTimer2 = new Timer(200.0f, 32, 0, -1, NULL);
	m_indicatorPlane->SetScale(math::v4(1.4f, 1.4f, 0.0f, 0.0f), scaleTimer2,
				   0x10005, 0, 0.0f, NULL, NULL);

	m_page->SetTimerListener(0x01000000, 1050.0f,
				 new ui::EventCBListener(onPhase1Done, this));
}

/* 0x81034000 */
void RegistBgdlAnim::start()
{
	Plugin::PageOpenParam openParam;
	openParam.option = 1;
	m_page = m_plugin->PageOpen(IDParam("regist_bgdl_anim"), openParam);
	ScePafWidget_42C5A4D4(m_page, 0, 0);

	ui::Widget *w = m_plugin->CreateWidget(m_page, ui::Plane::TypeName(),
					       IDParam("plane_download_confirm_dimmer"),
					       IDParam("", 0x75FE59F6u));
	m_dimmerPlane = (w != NULL && w->IsInherit(ui::Plane::TypeName())) ? (ui::Plane *)w : NULL;
	m_dimmerPlane->SetAdjust(1, 1, 1);
	m_dimmerPlane->SetColor(m_dimmerColor, NULL, 0x10001, 0, 0.0f, NULL, NULL);

	w = m_plugin->CreateWidget(m_page, ui::Plane::TypeName(),
				   IDParam("plane_download_confirm_icon"),
				   IDParam("", 0x75FE59F6u));
	m_iconPlane = (w != NULL && w->IsInherit(ui::Plane::TypeName())) ? (ui::Plane *)w : NULL;
	{
		intrusive_ptr<graph::Surface> tex = m_plugin->GetTexture(IDParam("", 0xDA24FC63u));
		m_iconPlane->SetTexture(tex);
	}

	w = m_plugin->CreateWidget(m_page, ui::Plane::TypeName(),
				   IDParam("plane_new_indicator"),
				   IDParam("", 0x75FE59F6u));
	m_indicatorPlane = (w != NULL && w->IsInherit(ui::Plane::TypeName())) ? (ui::Plane *)w : NULL;

	intrusive_ptr<graph::Surface> indTex = m_plugin->GetTexture(IDParam("", 0xCD43B04Fu));
	if (indTex.get() != NULL) {
		math::v4 sz((float)indTex->GetWidth(), (float)indTex->GetHeight(), 0.0f, 0.0f);
		m_indicatorPlane->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		m_indicatorPlane->SetTexture(indTex);
		m_indicatorPlane->SetAlign(2, 2, 0, NULL);
		m_indicatorPlane->SetAnchor(2, 2, 0, NULL);
	}

	playFlyAnim();
}

/* 0x810345ae */
void RegistBgdlAnim::playIndicatorAnim()
{
	m_dimmerPlane->Hide(0xff, new Timer(800.0f, 0, 0, -1, NULL), NULL, 700.0f);

	m_iconPlane->SetParent(m_indicatorPlane, NULL, 0);
	m_iconPlane->SetPos(math::v4(2.0f, 2.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	m_iconPlane->SetMetaAlpha(0.2f, NULL, 0x10003, 0, 0.0f, NULL, NULL);

	Timer *alphaTimer = new Timer(200.0f, 21, 0, -1, NULL);
	m_iconPlane->SetMetaAlpha(0.8f, alphaTimer, 0x10004, 2, 0.0f, NULL, NULL);

	m_iconPlane->SetSize(math::v4(20.0f, 20.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	Timer *sizeTimer = new Timer(200.0f, 32, 0, -1, NULL);
	m_iconPlane->SetSize(math::v4(57.0f, 57.0f, 0.0f, 0.0f), sizeTimer, 0x10004, 2, 0.0f, NULL, NULL);

	Timer *scaleTimer = new Timer(200.0f, 7, 0, -1, NULL);
	m_indicatorPlane->SetScale(math::v4(0.6f, 0.6f, 0.0f, 0.0f), scaleTimer,
				   0x10005, 0, 500.0f, NULL, NULL);

	m_indicatorPlane->Hide(0xff, new Timer(140.0f, 0, 0, -1, NULL), NULL, 800.0f);

	m_page->SetTimerListener(0x01000001, 1500.0f,
				 new ui::EventCBListener(onPhase2Done, this));
}

/* ==========================================================================
 * Dialog handlers & background jobs
 * ========================================================================== */

/* 0x8127fb50 */
class NoMemoryCardDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~NoMemoryCardDialogHandler() {}

	/* 0x811a0794 */
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
		UIManager::backToPage(NULL, false);
	}
};

/* 0x8127fbcc */
class CloseDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~CloseDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)button;
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* 0x8127fb80 */
class PsmDownloadJob : public IduDownloadJob {
public:
	PsmDownloadJob()
		: IduDownloadJob(NULL, 0, "console_info_plugin")
	{
		m_cancelable = false;
	}

	virtual ~PsmDownloadJob() {}

	/* 0x8102ed78 */
	virtual SceInt32 Run()
	{
		thread::SyncCall::main_thread_synccall.Call(IduDownloadJob::ShowPreparingDialog, this);
		BgdlConnectParam connParam;
		sce_paf_memset(&connParam, 0, sizeof(connParam));
		connParam.budgetMode = 2;
		SceInt32 err = bgdlClientInit(&connParam);
		if (err == 0) {
			SceUInt8 reqBuf[0x40];
			SceUInt8 infoBuf[0x28];
			sce_paf_memset(reqBuf, 0, sizeof(reqBuf));
			sce_paf_memset(infoBuf, 0, sizeof(infoBuf));
			err = bgdlClientCheckTitle(reqBuf, infoBuf);
			bgdlClientTerm();
			if (IsCanceled())
				err = 1;
		}
		return err;
	}

	/* 0x8102ee00 */
	virtual void Finish(SceInt32 result)
	{
		math::v4 dimmerColor(0.0f, 0.0f, 0.0f, 0.0f);
		if (result == 0) {
			ui::Widget *dimmer = SceCommonGuiDialog_8947FC23(m_dialogId, 3);
			if (dimmer != NULL) {
				SceUInt32 c = dimmer->m_color;
				dimmerColor = math::v4(
					(float)(c & 0xFFu) / 255.0f,
					(float)((c >> 8) & 0xFFu) / 255.0f,
					(float)((c >> 16) & 0xFFu) / 255.0f,
					dimmer->m_color_alpha);
				dimmer->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
			}
		}
		IduDownloadJob::Finish(result);
		if (result == 0) {
			RegistBgdlAnim *anim = new RegistBgdlAnim(dimmerColor);
			anim->start();
		}
	}

	/* 0x8102eec6 */
	virtual const char *GetIconPath()
	{
		return "vs0:vsh/game/psm/runtime_icon.png";
	}
};

/* 0x8127fbb8 */
class UpdateAvailableDialogHandler : public CommonGuiDialogHandler {
public:
	virtual ~UpdateAvailableDialogHandler() {}

	/* 0x811a088c */
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 2) {
			common::SharedPtr<job::JobItem> item(new PsmDownloadJob());
			job::JobQueue::default_queue->Enqueue(item);
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

/* 0x8127fba4 */
class CheckUpdateCancelHandler : public CommonGuiDialogHandler {
public:
	explicit CheckUpdateCancelHandler(job::JobItem *job)
		: m_job(job)
	{
	}

	virtual ~CheckUpdateCancelHandler() {}

	/* 0x811a0824 */
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (button == 3) {
			m_job->Cancel();
			sceGameUpdateAbort(&PsMobileInfo::getInstance()->m_updateCtx);
			SceCommonGuiDialog_BC311DC0(dialogId);
		}
	}

	job::JobItem *m_job;
};

static inline void showPsmErrorDialog(SceInt32 err)
{
	CommonGuiMessageDialogParam param(err);
	Plugin *plugin = Plugin::Find("console_info_plugin");
	param.resourcePlugin = plugin;
	param.title.format = plugin->GetString(IDParam("", 0xC51AA4A4u));
	SceCommonGuiDialog_20B141F1(&param);
}

static inline void showPsmInfoDialog(SceUInt32 msgId)
{
	CommonGuiLayoutDialogParam param;
	Plugin *plugin = Plugin::Find("console_info_plugin");
	param.resourcePlugin = plugin;
	param.text = plugin->GetString(IDParam("", msgId));
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new CloseDialogHandler();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

static void onSysupchkDone(int result, void *arg)
{
	(void)result;
	(void)arg;
}

/* 0x8127fb64 */
class SceSettingsCheckUpdateJob : public job::JobItem {
public:
	SceSettingsCheckUpdateJob()
		: job::JobItem("SceSettingsCheckUpdateJob", NULL),
		  m_dialogId(-1)
	{
	}

	virtual ~SceSettingsCheckUpdateJob() {}

	/* 0x8102eb9c */
	static SceInt32 showWaitDialog(void *arg)
	{
		SceSettingsCheckUpdateJob *self = (SceSettingsCheckUpdateJob *)arg;
		CommonGuiLayoutDialogParam param;
		Plugin *plugin = Plugin::Find("console_info_plugin");
		param.resourcePlugin = plugin;
		param.text = plugin->GetString(IDParam("", 0x632B6733u));
		param.layout = SceCommonGuiDialog_F8B2D7E1;
		param.handler = new CheckUpdateCancelHandler(self);
		param.waitTransition = true;
		SceInt32 id = SceCommonGuiDialog_CCFCD9A6(&param);
		self->m_dialogId = id;
		return (id >= 0) ? 0 : id;
	}

	/* 0x8102dbee */
	virtual SceInt32 Run()
	{
		thread::SyncCall::main_thread_synccall.Call(showWaitDialog, this);
		return PsMobileInfo::getInstance()->checkUpdate();
	}

	/* 0x8102dc50 */
	virtual void Finish(SceInt32 result)
	{
		sce_paf_printf_dummy();
		SceCommonGuiDialog_BC311DC0(m_dialogId);

		if (result == SCE_GAMEUPDATE_STATUS_AVAILABLE) {
			CommonGuiLayoutDialogParam param;
			Plugin *plugin = Plugin::Find("console_info_plugin");
			param.resourcePlugin = plugin;
			param.text = plugin->GetString(IDParam("", 0x4E499760u));
			param.layout = SceCommonGuiDialog_92752DE2;
			param.handler = new UpdateAvailableDialogHandler();
			SceInt32 dlgId = SceCommonGuiDialog_CCFCD9A6(&param);
			ui::Widget *textWidget = SceCommonGuiDialog_8947FC23(dlgId, 1);
			if (textWidget != NULL) {
				const wchar_t *fmt = param.resourcePlugin->GetString(IDParam("", 0xEC28B1FEu));
				string verCopy = PsMobileInfo::getInstance()->m_latestVersion;
				string ver(verCopy.c_str());
				if (!ver.empty() && ver[0] == '0')
					ver.erase(0, 1);
				common::EncodedString enc;
				ScePafMisc_09BAD2FF(&enc, ver, 1);
				wstring formatted = vshFormatMessage(fmt, ScePafMisc_53948F03(&enc));
				ScePafMisc_B45A7521(&enc);

				ui::Widget *w = param.resourcePlugin->CreateWidget(
					textWidget->m_parent, ui::Text::TypeName(),
					IDParam("dialog_text_version"),
					IDParam("", 0x67F05A01u));
				ui::Text *verText = (w != NULL && w->IsInherit(ui::Text::TypeName()))
					? (ui::Text *)w : NULL;
				verText->SetAdjust(2, 2, 0);
				verText->SetString(formatted);

				ui::AdjustParam *adjust = new ui::AdjustParam();
				*adjust = verText->m_adjust_param != NULL
					? *verText->m_adjust_param : ScePafWidget_BE1CEA2E;
				adjust->m_ref_count = 0;
				adjust->m_top_margin += 12.0f;
				ScePafWidget_55D83675(verText, adjust);
			}
		} else if (result == SCE_GAMEUPDATE_STATUS_UP_TO_DATE) {
			showPsmInfoDialog(0x86A9B626u);
		} else if (result == SCE_GAMEUPDATE_STATUS_DOWNLOADING) {
			showPsmInfoDialog(0x71577CCCu);
		} else {
			switch (result) {
			case SCE_GAMEUPDATE_STATUS_READY_TO_INSTALL:
				showPsmInfoDialog(0x6E21B39Du);
				break;
			case SCE_GAMEUPDATE_STATUS_DISCONTINUED:
				showPsmInfoDialog(0xCFA85A67u);
				break;
			case SCE_GAMEUPDATE_STATUS_SYSUPDATE_NEEDED: {
				ShellSysupchkParam sysParam;
				sysParam.caller = "console_info_plugin";
				sysParam.callback = onSysupchkDone;
				sysParam.checkMode = 1;
				sysParam.dialogMode = 3;
				sysParam.launchMode = 1;
				sysParam.requiredVersion = 0;
				ShellSysupchkInitParam initParam;
				SceInt32 err = initParam.SetParam(sysParam);
				if (err >= 0)
					initParam.Load(NULL, 0);
				else
					showPsmErrorDialog(err);
				break;
			}
			case SCE_GAMEUPDATE_ERROR_ABORTED:
				break;
			default:
				showPsmErrorDialog(result);
				break;
			}
		}
	}

	SceInt32 m_dialogId;
};

/* 0x8127fdec */
class SceSettingsDeleteRuntimeJob : public job::JobItem {
public:
	SceSettingsDeleteRuntimeJob()
		: job::JobItem("SceSettingsDeleteRuntimeJob", NULL),
		  m_dialogId(-1),
		  m_shellMutex(NULL),
		  m_shellCond(NULL),
		  m_shellResult(-1),
		  m_confirmMutex(NULL),
		  m_confirmCond(NULL),
		  m_confirmResult(-1),
		  m_confirmMsgId("", 0)
	{
	}

	virtual ~SceSettingsDeleteRuntimeJob() {}

	static void onShellUtilCloseAppEvent(int result, int event, int param, void *userData)
	{
		(void)param;
		if (event == 1) {
			SceSettingsDeleteRuntimeJob *self = (SceSettingsDeleteRuntimeJob *)userData;
			self->m_shellResult = result;
			self->m_shellCond->NotifyAll();
		}
	}

	/* 0x81037534 */
	static void onConfirmResult(SceInt32 dialogId, SceInt32 button, void *userData)
	{
		SceSettingsDeleteRuntimeJob *self = (SceSettingsDeleteRuntimeJob *)userData;
		SceCommonGuiDialog_BC311DC0(dialogId);
		self->m_confirmResult = button;
		self->m_confirmCond->NotifyAll();
	}

	/* 0x81037476 */
	static SceInt32 showConfirmDialog(void *arg)
	{
		SceSettingsDeleteRuntimeJob *self = (SceSettingsDeleteRuntimeJob *)arg;
		Plugin *plugin = Plugin::Find("console_info_plugin");
		wstring msg(plugin->GetString(self->m_confirmMsgId));
		wstring title;
		return SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_6CD802FC,
						   onConfirmResult, self);
	}

	/* 0x810378fe */
	static SceInt32 showWaitDialog(void *arg)
	{
		SceSettingsDeleteRuntimeJob *self = (SceSettingsDeleteRuntimeJob *)arg;
		CommonGuiLayoutDialogParam param;
		Plugin *plugin = Plugin::Find("console_info_plugin");
		param.resourcePlugin = plugin;
		param.text = plugin->GetString(IDParam("", 0x632B6733u));
		param.layout = SceCommonGuiDialog_2A68B4A4;
		param.waitTransition = true;
		SceInt32 id = SceCommonGuiDialog_CCFCD9A6(&param);
		self->m_dialogId = id;
		return (id >= 0) ? 0 : id;
	}

	/* 0x81037548 */
	virtual SceInt32 Run()
	{
		m_confirmMutex = new thread::Mutex("SceSettingsResetWaitConfirm", 0);
		m_confirmCond = new thread::Cond(*m_confirmMutex, "SceSettingsResetWaitConfirm", 0);

		m_confirmMutex->Lock();
		m_confirmMsgId.m_idhash = 0xF818699Au;
		thread::SyncCall::main_thread_synccall.Call(showConfirmDialog, this);
		m_confirmCond->Wait(0);
		SceInt32 res1 = m_confirmResult;
		m_confirmMutex->Unlock();

		if (res1 != 4) {
			delete m_confirmCond;
			delete m_confirmMutex;
			return 0;
		}

		m_confirmMutex->Lock();
		m_confirmMsgId.m_idhash = 0x38728B58u;
		thread::SyncCall::main_thread_synccall.Call(showConfirmDialog, this);
		m_confirmCond->Wait(0);
		SceInt32 res2 = m_confirmResult;
		m_confirmMutex->Unlock();

		delete m_confirmCond;
		delete m_confirmMutex;

		if (res2 != 4)
			return 0;

		thread::SyncCall::main_thread_synccall.Call(showWaitDialog, this);

		m_shellMutex = new thread::Mutex("SceSettingsResetWaitShellUtil", 0);
		m_shellCond = new thread::Cond(*m_shellMutex, "SceSettingsResetWaitShellUtil", 0);
		m_shellMutex->Lock();
		sceShellUtilRegisterEventHandler(onShellUtilCloseAppEvent, this);
		sceShellUtilLock(0x701);
		m_shellCond->Wait(0);
		sceShellUtilRegisterEventHandler(NULL, NULL);

		int status = 0;
		SceUID modId = sceKernelLoadStartModule("vs0:sys/external/libScePromoterUtil.suprx",
							0, NULL, 0, NULL, &status);
		SceInt32 err;
		if (modId >= 0) {
			err = scePromoterUtilityInit();
			if (err == 0) {
				err = scePromoterUtilityDeletePkg(s_psmTitleId);
				scePromoterUtilityExit();
			}
		} else {
			err = modId;
		}
		int unloadStatus = 0;
		sceKernelStopUnloadModule(modId, 0, NULL, 0, NULL, &unloadStatus);
		sceShellUtilUnlock(1);

		delete m_shellCond;
		delete m_shellMutex;
		return err;
	}

	/* 0x8103775e */
	virtual void Finish(SceInt32 result)
	{
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		if (result != 0)
			showPsmErrorDialog(result);
		PsMobileInfo::getInstance()->refresh();
		UIManager::reloadElement("id_psmobile_version", false);
	}

	SceInt32 m_dialogId;
	thread::Mutex *m_shellMutex;
	thread::Cond *m_shellCond;
	SceInt32 m_shellResult;
	thread::Mutex *m_confirmMutex;
	thread::Cond *m_confirmCond;
	SceInt32 m_confirmResult;
	IDParam m_confirmMsgId;
};

/* 0x8102cf6a */
static void onOptionPopupClose(int index, void *userContext)
{
	(void)userContext;
	common::SharedPtr<job::JobItem> item;
	if (index == 0)
		item = common::SharedPtr<job::JobItem>(new SceSettingsCheckUpdateJob());
	else if (index == 1)
		item = common::SharedPtr<job::JobItem>(new SceSettingsDeleteRuntimeJob());
	else
		return;
	job::JobQueue::default_queue->Enqueue(item);
}

/* 0x8102cc0c */
static void onOptionButtonPress(SceInt32 eventId, ui::Handler *handler,
				ui::Event *event, void *userData)
{
	(void)eventId;
	(void)event;
	(void)userData;

	Plugin *plugin = Plugin::Find("console_info_plugin");
	ShellPopupListParam param(3, plugin);
	param.minSize[0] = 200.0f;
	param.minSize[1] = 60.0f;
	param.maxSize[0] = 760.0f;
	param.maxSize[1] = 434.0f;
	param.anchor = (ui::Widget *)handler;
	param.anchorOffset[0] = 60.0f;
	param.SetCloseCallback(onOptionPopupClose, NULL);

	if (PsMobileInfo::getInstance()->isInstalled()) {
		param.texts.resize(2);
		param.texts[0] = plugin->GetString(IDParam("", 0xC7A9EF77u));
		param.texts[1] = plugin->GetString(IDParam("", 0xF1811D32u));
	} else {
		param.texts.resize(1);
		param.texts[0] = plugin->GetString(IDParam("", 0xC7A9EF77u));
	}

	shellPopupListOpen(&param, 0, 0);
}

} /* namespace */

/* ==========================================================================
 * PsMobileInfo (0x8102d4a8..0x8102da46)
 * ========================================================================== */

/* 0x8102d97e */
PsMobileInfo *PsMobileInfo::getInstance()
{
	if (s_instance == NULL) {
		PsMobileInfo *info = new PsMobileInfo();
		info->refresh();
		s_instance = info;
	}
	return s_instance;
}

/* 0x8102d4a8 */
SceInt32 PsMobileInfo::refresh()
{
	AppInfoSClientG client;
	LsdbValue val;
	SceInt32 err = client.Initialize();
	if (err != 0) {
		showPsmErrorDialog(err);
		return err;
	}

	val.SetText("");
	string titleId(s_psmTitleId);
	if (client.GetAppInfoValue(&titleId, 0xBCD7161Eu, &val) != 0) {
		m_version = "";
	} else {
		m_version = (val.type == LSDB_VALUE_TEXT && val.text != NULL)
			? val.text->c_str() : "";

		val.SetText("");
		string tid2(s_psmTitleId);
		client.GetAppInfoValue(&tid2, 0x4D6FEFCAu, &val);
		m_contentId = (val.type == LSDB_VALUE_TEXT && val.text != NULL)
			? val.text->c_str() : "";

		val.SetText("");
		string tid3(s_psmTitleId);
		client.GetAppInfoValue(&tid3, 0x924BC88Du, &val);
		m_patchTitleId = (val.type == LSDB_VALUE_TEXT && val.text != NULL)
			? val.text->c_str() : "";
	}

	client.Terminate();
	return 0;
}

/* 0x8102d9c6 */
bool PsMobileInfo::isInstalled() const
{
	return m_version != "";
}

/* 0x8102d9e8 */
string PsMobileInfo::getDisplayVersion() const
{
	if (m_version != "")
		return m_version;
	return string("-");
}

/* 0x8102da46 */
SceInt32 PsMobileInfo::checkUpdate()
{
	sce_paf_memset(&m_updateCtx, 0, sizeof(m_updateCtx.core));

	SceGameUpdateInitParam initParam;
	sce_paf_memset(&initParam, 0, sizeof(initParam));

	SceKernelSystemSwVersion swVer;
	sce_paf_memset(&swVer, 0, sizeof(swVer));
	swVer.size = sizeof(swVer);

	SceInt32 err = sceKernelGetSystemSwVersion(&swVer);
	if (err != 0)
		return err;

	initParam.allocFunc = sce_paf_malloc;
	initParam.freeFunc = sce_paf_free;
	initParam.targetPlatform = SCE_GAMEUPDATE_PLATFORM_PSP2;
	initParam.currentPsp2SysVer = swVer.version;
	sce_paf_strncpy(initParam.titleId, s_psmTitleId, 13);

	if (m_version != "") {
		sce_paf_strncpy(initParam.currentAppVer, m_version.c_str(), 6);
		sce_paf_strncpy(initParam.contentId, m_contentId.c_str(), 48);
		sce_paf_strncpy(initParam.patchTitleId, m_patchTitleId.c_str(), 13);
	} else {
		sce_paf_strncpy(initParam.currentAppVer, "01.00", 6);
		sce_paf_strncpy(initParam.contentId, "IP9100-PCSI00011_00-PSMRUNTIME000000", 48);
		sce_paf_strncpy(initParam.patchTitleId, "", 13);
	}

	err = sceGameUpdateInit(&m_updateCtx, 0, &initParam);
	if (err != 0)
		return err;

	SceGameUpdateResult res;
	SceGameUpdateInfo info;
	sce_paf_memset(&res, 0, sizeof(res));
	sce_paf_memset(&info, 0, sizeof(info));
	res.size = sizeof(res);

	err = sceGameUpdateRun(&m_updateCtx, &res, &info);
	if (err != 0)
		return err;

	if (res.status == SCE_GAMEUPDATE_STATUS_AVAILABLE) {
		if ((info.flags & SCE_GAMEUPDATE_INFO_FLAG_DEBUG_MOCK) != 0) {
			res.status = SCE_GAMEUPDATE_STATUS_UP_TO_DATE;
		} else {
			m_latestVersion = res.latestVersion;
		}
	}

	if (res.status == SCE_GAMEUPDATE_STATUS_UP_TO_DATE && m_version == "") {
		res.status = SCE_GAMEUPDATE_STATUS_AVAILABLE;
		m_latestVersion = "01.00";
	}

	sceGameUpdateTerm(&m_updateCtx);
	return res.status;
}

/* ==========================================================================
 * Page lifecycle helpers (0x8102c8ec, 0x8102d284)
 * ========================================================================== */

/* 0x8102c8ec */
void psmRuntimeCreateOptionButton(ui::Scene *page)
{
	Plugin *plugin = Plugin::Find("console_info_plugin");
	ui::Widget *w = plugin->CreateWidget(page, ui::CornerButton::TypeName(),
					     IDParam("option"),
					     IDParam("", 0xD7220C5Cu));
	ui::CornerButton *btn = (w != NULL && w->IsInherit(ui::CornerButton::TypeName()))
		? (ui::CornerButton *)w : NULL;

	graph::DrawObj *drawObj = btn->GetDrawObj(0);
	math::v4 color(0.0f, 0.82352942f, 0.039215688f, 0.94999999f);
	drawObj->SetColor(color);

	ScePafWidget_44B22ACA(btn, (common::transition::Type)0xff, 0.0f, NULL, NULL);
	btn->AddEventListener(0x10000008, new ui::EventCBListener(onOptionButtonPress, NULL), true);
	btn->SetFocus((ui::Widget::SetFocusInfo *)NULL);
	btn->SetFocusDirection(2, IDParam("", 0x4810335Bu));

	ui::Widget *backBtn = page->FindChild(IDParam("", 0x4810335Bu), 0);
	if (backBtn != NULL)
		backBtn->SetFocusDirection(3, IDParam("option"));
}

/* 0x8102d284 */
void psmRuntimeCheckMemoryCard()
{
	LocalFileStat st;
	if (LocalFile::Getstat("ux0:", &st) != 0) {
		Plugin *plugin = Plugin::Find("console_info_plugin");
		CommonGuiMessageDialogParam param(0);
		param.resourcePlugin = plugin;
		param.title.format = plugin->GetString(IDParam("", 0xDC27698Fu));
		param.defaultButton = 0;
		param.cancelButton = 0;
		param.handler = new NoMemoryCardDialogHandler();
		SceCommonGuiDialog_20B141F1(&param);
	}
}
