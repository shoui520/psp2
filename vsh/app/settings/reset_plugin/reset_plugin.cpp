/*
 * SceSettings reset_plugin (0x810b83a4..0x810bf972 CEX):
 * Clear Learning Dictionary, Format Memory Card, Restore Settings, Restore This System.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/modulemgr.h>
#include <libkernel/libkernel.h>
#include <libsysmodule.h>
#include <vshbridge.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <framework.h>
#include <plugin.h>
#include <common/main_thread_call_list.h>
#include <common/property_list.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <file/localfile.h>
#include <dir/dir.h>
#include <graphics/surface/surface.h>
#include <ime/ime.h>
#include <system/system.h>
#include <thread/thread.h>
#include <job/job.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_busyindicator.h>
#include <widget/w_check_box.h>
#include <widget/w_list_item.h>
#include <widget/w_list_view.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <ui_manager.h>
#include <data_accessor.h>
#include <telephony_internal.h>
#include <vsh/app/settings/telephony_settings_plugin/src/common/tel_settings_ipc_ext.h>
#include <vsh/app/common/src/format_util/format_partition.h>
#include <vsh/app/settings/common/storage_util.h>
#include <vsh/app/settings/common/livearea_util.h>
#include <vsh/lowlayer/src/shell_svc/shell_util.h>
#include "reset_plugin.h"

/* External declarations from system_settings_core & system libs */
void AuthPluginPreInit(paf::Plugin::InitParam2 *param);
void AuthPluginInit(paf::Plugin *plugin);
void AuthPluginStart(paf::Plugin *plugin);
void AuthPluginStop(paf::Plugin *plugin);
void AuthPluginTerm(paf::Plugin *plugin);
void showSystemError(int32_t err, int32_t flag);

struct SettingsDialogOpenParam {
	SettingsDialogOpenParam() : pageName(NULL), targetPlugin(NULL), animFlags(0) {}
	SettingsDialogOpenParam(const char *name, const paf::wstring &t,
				paf::Plugin *plugin, SceUInt32 flags)
		: pageName(name), title(t), targetPlugin(plugin), animFlags(flags) {}
	const char *pageName;
	paf::wstring title;
	paf::Plugin *targetPlugin;
	SceUInt32 animFlags;
};

struct SettingsDialogButtonParam {
	SettingsDialogButtonParam() : callback(NULL) {}
	SettingsDialogButtonParam(const paf::wstring &l, paf::ui::HandlerCB cb)
		: label(l), callback(cb) {}
	paf::wstring label;
	paf::ui::HandlerCB callback;
};

class SettingsDialogPage {
public:
	SettingsDialogPage()
		: m_scene(NULL), m_targetPlugin(NULL), m_mainPlugin(NULL),
		  m_animFlags(0), m_closing(0) {}
	SceInt32 open(const SettingsDialogOpenParam *param);
	void close(SceInt32 animFlags);
	paf::ui::Box *getContainerBox();
	paf::ui::Text *addText(const char *id, const paf::wstring &text, paf::ui::Widget *parent);
	SceInt32 setupButton(const SettingsDialogButtonParam &param, const char *buttonId,
			     paf::ui::Widget *parent, void *userData);

	paf::string m_pageName;
	paf::ui::Scene *m_scene;
	paf::Plugin *m_targetPlugin;
	paf::Plugin *m_mainPlugin;
	SceUInt32 m_animFlags;
	volatile SceInt32 m_closing;
};

struct AuthPluginInterface {
	SceInt32 (*startAuth)(SceInt16 type, SceInt16 mode,
			      void (*callback)(SceInt32 result, void *userData), void *userData);
	void (*cancelAuth)(void);
	SceInt32 (*isPasscodeSet)(SceInt16 type, bool *outHasPasscode);
};

extern "C" {
extern const char *s_okButtonId;
extern const char *s_cancelButtonId;

SceInt32 sceRegMgrSetKeyInt(const char *category, const char *name, SceInt32 value);
SceInt32 sceErrorHistoryClearError(SceInt32 flags);
SceInt32 SceNetCtl_2FB386D9(void);
SceInt32 scePowerCancelRequest(void);
SceInt32 sceKernelPowerLock(SceInt32 type);
SceInt32 sceKernelPowerUnlock(SceInt32 type);
SceInt32 sceKernelPowerTick(SceInt32 type);
SceInt32 sceScreenShotEnable(void);
SceInt32 sceScreenShotDisable(void);
SceInt32 sceNpDrmCheckActData(int *actType, int *versionFlag, SceUInt64 *accountId,
			      SceUInt64 *startTime, SceUInt64 *endTime);
SceInt32 sceNpDrmRemoveActData(SceUInt64 *accountId);
SceInt32 KdcGetActInfo(int *pActType, int *pVersion, SceUInt64 *pAccountId,
		       SceUInt64 *pStartTime, SceUInt64 *pEndTime);
SceInt32 mlndl_15B43EC9(SceInt32 *outStatus);
SceInt32 SceLibLocationPermission_94C110F2(void);
DataAccessor *SceSystemSettingsCore_51A8F9FA(void);
const char *SceSystemSettingsCore_0277BC7A(void);
#if FW_TYPE_TOOL
int vshRtcSetCurrentDebugNetworkTick(const void *tick);
#endif
}

#define RESET_SHELL_LOCK_BASIC	0x0017u
#define RESET_SHELL_LOCK_ALL	0x07FFu
#define RESET_VSH_MOUNT_UR0	0x600
#define RESET_VSH_MOUNT_UD0	0x700
#define RESET_VSH_MOUNT_UX0	0x800

#define FIND_CHILD_OF_TYPE(parent, hash, type)                                                     \
	(((parent)->FindChild(paf::IDParam((hash)), 0) != NULL &&                                  \
	  (parent)->FindChild(paf::IDParam((hash)), 0)->IsInherit(type::TypeName())) ?             \
		 static_cast<type *>((parent)->FindChild(paf::IDParam((hash)), 0)) :               \
		 NULL)

#define CREATE_WIDGET_OF_TYPE(plugin, parent, name, styleHash, type)                               \
	(((plugin)->CreateWidget((parent), type::TypeName(), paf::IDParam((name)),                 \
				 paf::IDParam((styleHash))) != NULL &&                             \
	  (plugin)->CreateWidget((parent), type::TypeName(), paf::IDParam((name)),                 \
				 paf::IDParam((styleHash)))->IsInherit(type::TypeName())) ?        \
		 static_cast<type *>((plugin)->CreateWidget((parent), type::TypeName(),            \
							    paf::IDParam((name)),                  \
							    paf::IDParam((styleHash)))) :          \
		 NULL)

/* ========================================================================= */
/* Globals                                                                   */
/* ========================================================================= */

static ResetSequenceBase *s_currentSequence = NULL;		/* 0x81295ff8 */
static ResetSequenceBase *s_subSequence = NULL;			/* 0x81295ffc */
static ResetDeactivateJob *s_deactivateJob = NULL;		/* 0x81296030 */
static bool s_needOverlayWallpaper = true;			/* 0x81296034 */

/* ========================================================================= */
/* Plugin Callbacks (0x810b83e8..0x810b95e0)                                 */
/* ========================================================================= */

static void onStartPageTransition(const char *pageId, SceInt32 type, paf::ui::Scene *page)
{
	(void)type;

	if (sce_paf_strcmp(pageId, "format_mc_for_promote") == 0) {
		paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
		if (mainPlugin != NULL) {
			SettingsBgPage *bgPage =
				UIManager::getBgPage(UIManager::getBgPageCount() - 1);
			paf::ui::Scene *bgRoot =
				mainPlugin->PageRoot(paf::IDParam(bgPage->m_bgPageId));
			bgRoot->FindChild(paf::IDParam(0xCB7CA879u), 0)
				->SetColor(paf::math::v4(0.0f, 0.0f, 0.0f, 1.0f),
					   NULL, 0x10001, 0, 0.0f, NULL, NULL);

			page->FindChild(paf::IDParam(0xBEBF0207u), 0)->Hide(0.0f, 0.0f);
		}
		UIManager::hideFooter();
	}
}

void ResetNoMcDialogListener::operator()(int dialogId, int buttonId)
{
	(void)buttonId;
	SceCommonGuiDialog_BC311DC0(dialogId);
	UIManager::backToPage(NULL, false);
}

static void onPageActivate(const char *pageId, SceInt32 type, paf::ui::Scene *page)
{
	paf::Plugin *plugin = paf::Plugin::Find("reset_plugin");
	if (plugin == NULL)
		return;

	if (sce_paf_strcmp(pageId, "reset") == 0 && type == 1) {
		if (s_currentSequence != NULL) {
			delete s_currentSequence;
			s_currentSequence = NULL;
		}
		if (s_subSequence != NULL) {
			delete s_subSequence;
			s_subSequence = NULL;
		}
	}

	if (sce_paf_strcmp(pageId, "clear_learning_dictionary") == 0) {
		if (s_currentSequence != NULL)
			delete s_currentSequence;
		ResetSequenceBase *seq = new ClearLearningDictSequence(page);
		s_currentSequence = seq;
		if (seq != NULL)
			seq->start();
	} else if (sce_paf_strcmp(pageId, "format_mc") == 0) {
		bool hasInt = (vshCheckMemoryCard(1) == 0);
		SceInt32 extRet = vshCheckMemoryCard(2);
		if (extRet != 0 && !hasInt) {
			CommonGuiMessageDialogParam errParam(extRet);
			errParam.resourcePlugin = plugin;
			errParam.message = plugin->GetString(paf::IDParam(0xDC27698Fu));
			errParam.buttonType = 0;
			errParam.handler = new ResetNoMcDialogListener();
			SceCommonGuiDialog_20B141F1(&errParam);
		} else {
			if (s_currentSequence != NULL)
				delete s_currentSequence;
			ResetSequenceBase *seq = new FormatMcSequence(page);
			s_currentSequence = seq;
			if (seq != NULL)
				seq->start();
		}
	} else if (sce_paf_strcmp(pageId, "format_mc_for_promote") == 0) {
		if (s_currentSequence != NULL)
			delete s_currentSequence;
		ResetSequenceBase *seq = new FormatMcForPromoteSequence(page);
		s_currentSequence = seq;
		if (seq != NULL)
			seq->openDoingPage();
	} else if (sce_paf_strcmp(pageId, "init_setting") == 0) {
		if (s_currentSequence != NULL)
			delete s_currentSequence;
		ResetSequenceBase *seq = new InitSettingSequence(page);
		s_currentSequence = seq;
		if (seq != NULL)
			seq->start();
	} else if (sce_paf_strcmp(pageId, "init_console") == 0) {
		if (s_currentSequence != NULL)
			delete s_currentSequence;
		ResetSequenceBase *seq = new InitConsoleSequence(page);
		s_currentSequence = seq;
		if (seq != NULL)
			seq->start();
	} else if (sce_paf_strcmp(pageId, "format_mc_from_init_console") == 0) {
		ResetSequenceBase *seq = new FormatMcFromInitConsoleSequence(page);
		s_subSequence = seq;
		if (seq != NULL)
			seq->start();
	}
}

static SceInt32 onCheckVisible(const char *elementId, bool *visible)
{
	if (elementId == NULL || visible == NULL)
		return (SceInt32)0x80100801u;

	if (sce_paf_strcmp(elementId, "format_mc_for_promote") == 0) {
		*visible = false;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "format_mc_from_init_console") == 0) {
		*visible = false;
		return 0;
	}
	if (paf::system::Model::GetType() == 1 &&
	    sce_paf_strcmp(elementId, "restore_start_screen") == 0) {
		*visible = false;
		return 0;
	}
	*visible = true;
	return 0;
}

static SceInt32 onPreCreate(const char *elementId, Element *element)
{
	if (elementId == NULL || element == NULL)
		return (SceInt32)0x80100801u;
	if (paf::Plugin::Find("reset_plugin") == NULL)
		return (SceInt32)0x801008A1u;
	return 0;
}

static SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801u;
	return 0;
}

static SceInt32 onPress(const char *elementId, const char *newValue, paf::ui::Widget *widget)
{
	(void)newValue;
	if (elementId == NULL || widget == NULL)
		return (SceInt32)0x80100801u;
	if (paf::Plugin::Find("reset_plugin") == NULL)
		return (SceInt32)0x801008A1u;
	return 0;
}

static AppSettingsInterfaceCallbacks s_resetPluginInterface = {
	onStartPageTransition,
	onPageActivate,
	NULL,
	onCheckVisible,
	onPreCreate,
	onPostCreate,
	onPress,
	NULL,
	NULL,
	NULL,
	NULL,
};

void resetPluginInit(paf::Plugin *plugin)
{
	plugin->SetInterface(1, &s_resetPluginInterface);
	s_currentSequence = NULL;
}

void resetPluginExit(paf::Plugin *plugin)
{
	(void)plugin;
	if (s_currentSequence != NULL) {
		delete s_currentSequence;
		s_currentSequence = NULL;
	}
}

/* ========================================================================= */
/* ResetSequenceBase (0x810b95e0..0x810bb272)                                */
/* ========================================================================= */

ResetSequenceBase::ResetSequenceBase(
	paf::ui::Scene *page,
	const paf::IDParam &titleId,
	const paf::IDParam &doingMsgId,
	const paf::IDParam &doneMsgId,
	const paf::IDParam &errorMsgId,
	const paf::IDParam &confirmMsgId)
	: m_titleId(titleId)
	, m_doingMsgId(doingMsgId)
	, m_doneMsgId(doneMsgId)
	, m_errorMsgId(errorMsgId)
	, m_confirmMsgId(confirmMsgId)
	, m_plugin(NULL)
	, m_page(page)
	, m_authPlugin(NULL)
	, m_jobQueue(NULL)
	, m_dialogPage(NULL)
	, m_needRestart(false)
	, m_appsClosed(false)
	, m_mutex(NULL)
	, m_cond(NULL)
	, m_shellUtilResult(-1)
{
	m_plugin = paf::Plugin::Find("reset_plugin");

	paf::job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	opt.stackSize = 0x4000;
	opt.numThreads = 1;
	m_jobQueue = new paf::job::JobQueue("SceSettingsResetJobQueue", &opt);

	m_mutex = new paf::thread::Mutex("SceSettingsResetWaitShellUtil", 0);
	m_cond = new paf::thread::Cond(*m_mutex, "SceSettingsResetWaitShellUtil", 0);
}

ResetSequenceBase::~ResetSequenceBase()
{
	if (m_cond != NULL)
		delete m_cond;
	if (m_mutex != NULL)
		delete m_mutex;
	if (m_authPlugin != NULL && !paf::Framework::Instance()->IsShutdownRequested())
		paf::Plugin::UnloadAsync(m_authPlugin, NULL, 0);
	if (m_jobQueue != NULL)
		delete m_jobQueue;
}

void ResetSequenceBase::onAuthPluginLoaded(paf::Plugin *plugin)
{
	if (plugin == NULL)
		return;
	ResetSequenceBase *self =
		reinterpret_cast<ResetSequenceBase *>((int32_t)plugin->GetArg("self", NULL));
	self->m_authPlugin = plugin;
}

SceInt32 ResetSequenceBase::start()
{
	if (needAuthOnStart() || needAuthOnConfirm()) {
		paf::Plugin *authPlugin = paf::Plugin::Find("auth_plugin");
		if (authPlugin != NULL) {
			m_authPlugin = authPlugin;
		} else {
			paf::Plugin::InitParam param;
			param.name = "auth_plugin";
			param.caller_name = "reset_plugin";
			param.set_param_func = AuthPluginPreInit;
			param.init_func = AuthPluginInit;
			param.start_func = AuthPluginStart;
			param.stop_func = AuthPluginStop;
			param.exit_func = AuthPluginTerm;
			param.resource_file = "vs0:vsh/common/auth_plugin.rco";
			param.arguments["self"] = paf::Plugin::Argument((int32_t)this);
			paf::Plugin::LoadAsync(param, onAuthPluginLoaded, 0);
		}
	}
	return 0;
}

void ResetSequenceBase::onButtonPress(SceInt32 type, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	paf::ui::Button *btn = NULL;
	if (handler != NULL &&
	    static_cast<paf::ui::Widget *>(handler)->IsInherit(paf::ui::Button::TypeName()))
		btn = static_cast<paf::ui::Button *>(handler);
	btn->Disable(false);
	if (sce_paf_strcmp(btn->m_name.GetID().c_str(), s_cancelButtonId) == 0) {
		self->onCancel();
		return;
	}
	if (self->checkDeactivateAndPrompt() == 1)
		return;
	if (self->confirmCloseAppsBeforeDeactivate() == 1)
		return;
	if (self->hasConfirmMsg()) {
		self->showFinalConfirmDialog();
	} else {
		self->m_dialogPage->close(-1);
		self->m_dialogPage = NULL;
		self->openDoingPage();
	}
}

void ResetSequenceBase::onCloseAppsBeforeDeactivateResult(SceInt32 dialogId, SceInt32 buttonId,
							  void *userData)
{
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonId == 4)
		self->showFinalConfirmDialog();
	else
		self->onCancel();
}

SceInt32 ResetSequenceBase::confirmCloseAppsBeforeDeactivate()
{
	if (!needCloseApps() || m_appsClosed)
		return 0;

	paf::Plugin *plugin = m_plugin;
	paf::IDParam msgId(0x38728B58u);
	paf::wstring msg(plugin->GetString(msgId));
	paf::wstring empty;
	SceCommonGuiDialog_6CE14F66(plugin, empty, msg, &SceCommonGuiDialog_6CD802FC,
				    onCloseAppsBeforeDeactivateResult, this);
	return 1;
}

void ResetSequenceBase::onDeactivateConfirmResult(SceInt32 dialogId, SceInt32 buttonId,
						  void *userData)
{
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonId == 4) {
		if (self->confirmCloseApps() == 1)
			self->m_appsClosed = true;
	} else {
		if (self->confirmCloseAppsBeforeDeactivate() != 1)
			self->showFinalConfirmDialog();
	}
}

SceInt32 ResetSequenceBase::checkDeactivateAndPrompt()
{
	if (!needCheckDeactivate())
		return 0;

	int actType = 0;
	int versionFlag = 0;
	SceUInt64 accountId = 0;
	SceUInt64 startTime = 0;
	SceUInt64 endTime = 0;
	bool isActivated = (sceNpDrmCheckActData(&actType, &versionFlag, &accountId,
						 &startTime, &endTime) != (SceInt32)0x80870006u);

	if (!isActivated) {
		int psmActType = 0;
		int psmVer = 0;
		SceUInt64 psmAcc = 0;
		SceUInt64 psmStart = 0;
		SceUInt64 psmEnd = 0;
		isActivated = (KdcGetActInfo(&psmActType, &psmVer, &psmAcc,
					     &psmStart, &psmEnd) != (SceInt32)0x808F0106u);
	}

	if (!isActivated) {
		SceInt32 status = 0;
		SceUID mod1 = sceKernelLoadStartModule("vs0:sys/external/libmarlin.suprx",
						       0, NULL, 0, NULL, &status);
		if (mod1 >= 0) {
			SceUID mod2 = sceKernelLoadStartModule(
				"vs0:sys/external/libmarlindownloader.suprx",
				0, NULL, 0, NULL, &status);
			if (mod2 >= 0) {
				SceInt32 mlStatus = 0;
				if (mlndl_15B43EC9(&mlStatus) >= 0 && mlStatus == 1)
					isActivated = true;
				sceKernelStopUnloadModule(mod2, 0, NULL, 0, NULL, NULL);
			}
			sceKernelStopUnloadModule(mod1, 0, NULL, 0, NULL, NULL);
		}
	}

	if (!isActivated)
		return 0;

	paf::Plugin *plugin = m_plugin;
	paf::IDParam msgId(0x36194D69u);
	paf::wstring msg(plugin->GetString(msgId));
	paf::wstring empty;
	SceCommonGuiDialog_6CE14F66(plugin, empty, msg, &SceCommonGuiDialog_6CD802FC,
				    onDeactivateConfirmResult, this);
	return 1;
}

void ResetSequenceBase::onCloseAppsConfirmResult(SceInt32 dialogId, SceInt32 buttonId,
						 void *userData)
{
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonId == 4) {
		paf::common::SharedPtr<paf::job::JobItem> job(new ResetDeactivateJob());
		self->m_jobQueue->Enqueue(job);
	} else {
		self->onCancel();
	}
}

SceInt32 ResetSequenceBase::confirmCloseApps()
{
	if (!needCloseApps())
		return 0;

	paf::Plugin *plugin = m_plugin;
	paf::IDParam msgId(0x38728B58u);
	paf::wstring msg(plugin->GetString(msgId));
	paf::wstring empty;
	SceCommonGuiDialog_6CE14F66(plugin, empty, msg, &SceCommonGuiDialog_6CD802FC,
				    onCloseAppsConfirmResult, this);
	return 1;
}

void ResetSequenceBase::onFirstAuthComplete(SceInt32 result, void *userData)
{
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	if (result == 0) {
		self->verifyPasscodeOrProceed();
		return;
	}
	self->m_dialogPage->close(0);
	self->backToMain();
}

void ResetSequenceBase::onSecondAuthComplete(SceInt32 result, void *userData)
{
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	if (result == 0) {
		self->m_dialogPage->close(0);
		self->m_dialogPage = NULL;
		self->openDoingPage();
	} else {
		self->m_dialogPage->close(0);
		self->backToMain();
	}
}

SceInt32 ResetSequenceBase::verifyPasscodeOrProceed()
{
	if (needAuthOnConfirm()) {
		if (m_authPlugin == NULL) {
			m_dialogPage->close(0);
			backToMain();
			return (SceInt32)0x80100845u;
		}
		bool hasPass = true;
		AuthPluginInterface *iface =
			static_cast<AuthPluginInterface *>(m_authPlugin->GetInterface(1));
		iface->isPasscodeSet(0, &hasPass);
		if (hasPass) {
			iface->startAuth(0, 2, onSecondAuthComplete, this);
			return 0;
		}
	}
	m_dialogPage->close(0);
	openDoingPage();
	return 0;
}

void ResetSequenceBase::onFinalConfirmResult(SceInt32 dialogId, SceInt32 buttonId, void *userData)
{
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (buttonId == 4) {
		if (self->needAuthOnStart()) {
			if (self->m_authPlugin == NULL) {
				self->m_dialogPage->close(0);
				self->backToMain();
				return;
			}
			bool hasPass = true;
			AuthPluginInterface *iface =
				static_cast<AuthPluginInterface *>(self->m_authPlugin->GetInterface(1));
			iface->isPasscodeSet(1, &hasPass);
			if (hasPass) {
				iface->startAuth(1, 2, onFirstAuthComplete, self);
				return;
			}
		}
		self->verifyPasscodeOrProceed();
	} else {
		self->onCancel();
	}
}

void ResetSequenceBase::showFinalConfirmDialog()
{
	paf::Plugin *plugin = m_plugin;
	paf::wstring msg(plugin->GetString(m_confirmMsgId));
	paf::wstring empty;
	SceCommonGuiDialog_6CE14F66(plugin, empty, msg, &SceCommonGuiDialog_6CD802FC,
				    onFinalConfirmResult, this);
}

SceInt32 ResetSequenceBase::openDoingPage()
{
	SceUInt32 animFlags = needAutoOkTimer() ? 9u : 0x60u;
	SettingsDialogOpenParam openParam(
		"page_now_doing", m_plugin->GetString(m_titleId), m_plugin, animFlags);

	m_dialogPage = new SettingsDialogPage();
	SceInt32 ret = m_dialogPage->open(&openParam);
	if (ret < 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&errParam);
		return ret;
	}

	paf::ui::Text *text = m_dialogPage->addText(
		"msg_doing", m_plugin->GetString(m_doingMsgId), NULL);

	paf::ui::BusyIndicator *busy = CREATE_WIDGET_OF_TYPE(
		m_plugin, text, "busy", 0xE211CE05u, paf::ui::BusyIndicator);
	busy->SetAnchor(1, busy->m_anchor_y, busy->m_anchor_z, NULL);
	busy->SetAnchor(busy->m_anchor_x, 2, busy->m_anchor_z, NULL);
	busy->SetAlign(0, busy->m_align_y, busy->m_align_z, NULL);
	busy->SetAlign(busy->m_align_x, 2, busy->m_align_z, NULL);
	busy->SetPos(paf::math::v4(-24.0f, 0.0f, 0.0f, 0.0f),
		     NULL, 0x10000, 0, 0.0f, NULL, NULL);
	busy->SetSize(paf::math::v4(32.0f, 32.0f, 0.0f, 0.0f),
		      NULL, 0x10004, 0, 0.0f, NULL, NULL);
	busy->SetTexture(m_plugin->GetTexture(paf::IDParam(0xBA195A37u)));
	busy->Start();

	paf::math::v4 textSz = *text->GetSize(0) - paf::math::v4(80.0f, 0.0f, 0.0f, 0.0f);
	text->SetSize(textSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	UIManager::hideFooter();

	if (needLockPowerOff())
		sceKernelPowerLock(0);

	paf::common::SharedPtr<paf::job::JobItem> job(new ResetExecuteJob(this, m_dialogPage));
	m_jobQueue->Enqueue(job);
	return 0;
}

void ResetSequenceBase::onCancel()
{
	if (m_dialogPage != NULL)
		m_dialogPage->close(4);
	backToMain();
}

void ResetSequenceBase::onExecuteDone(SceInt32 result)
{
	if (needUnlockAfterExec() && needPowerLock()) {
		scePowerCancelRequest();
		sceKernelPowerUnlock(0);
	}

	if (result == 0) {
		m_dialogPage->close(-1);
		m_dialogPage = NULL;
		openFinishedPage();
		return;
	}

	if (m_needRestart) {
		SceInt32 errType = getErrorDialogType();
		SceShellUtil_BB54D049(errType, result, 0);
	} else {
		CommonGuiMessageDialogParam errParam(result);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = m_errorMsgId.GetIDHash();
		SceCommonGuiDialog_20B141F1(&errParam);
	}

	if (m_shellUtilResult != 0) {
		if (needLockPowerOff()) {
			scePowerCancelRequest();
			sceKernelPowerUnlock(0);
		}
	} else if (!needUnlockAfterExec() && !needRebootAfterFinish()) {
		if (needPowerLock()) {
			scePowerCancelRequest();
			sceKernelPowerUnlock(0);
		}
		if (needUnlockOnError())
			sceShellUtilUnlock(RESET_SHELL_LOCK_ALL);
	}
}

void ResetSequenceBase::onFinishOkPress(SceInt32 type, paf::ui::Handler *handler,
					paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	ResetSequenceBase *self = static_cast<ResetSequenceBase *>(userData);
	paf::ui::Button *btn = NULL;
	if (handler != NULL &&
	    static_cast<paf::ui::Widget *>(handler)->IsInherit(paf::ui::Button::TypeName()))
		btn = static_cast<paf::ui::Button *>(handler);
	btn->Disable(false);
	btn->KillTimer(0x1000000);
	if (btn->m_user_data[0] != NULL)
		return;
	btn->m_user_data[0] = (void *)1;
	self->onFinishOk();
	if (self->needCancelPowerRequest()) {
		SceShellUtil_636544FB(0);
		scePowerCancelRequest();
		sceKernelPowerUnlock(0);
	} else {
		self->m_dialogPage->close(-1);
		self->m_dialogPage = NULL;
		self->backToMain();
	}
}

void ResetSequenceBase::openFinishedPage()
{
	SceUInt32 animFlags = needAutoOkTimer() ? 1u : 0x20u;
	SettingsDialogOpenParam openParam(
		"page_finished", m_plugin->GetString(m_titleId), m_plugin, animFlags);

	m_dialogPage = new SettingsDialogPage();

	SettingsDialogButtonParam okBtn(NULL, onFinishOkPress);
	okBtn.label = paf::Framework::Instance()->GetCommonString(paf::IDParam(0x805BECA6u));

	SceInt32 ret = m_dialogPage->open(&openParam);
	if (ret < 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&errParam);
		return;
	}

	if (needShowOkButton()) {
		m_dialogPage->setupButton(okBtn, s_okButtonId, m_page, this);
		UIManager::setFooterButtonStatus(0, s_cancelButtonId);
		UIManager::showFooter();
	}

	m_dialogPage->addText(NULL, m_plugin->GetString(m_doneMsgId), NULL);
	m_page->FindChild(paf::IDParam(s_okButtonId), 0)
		->SetTimerListener(0x1000000, 3000.0f,
				   new paf::ui::EventCBListener(onFinishOkPress, this));
}

void ResetSequenceBase::backToMain()
{
	UIManager::backToPage("reset", false);
}

/* ========================================================================= */
/* ResetExecuteJob & ResetErrorDialogListener (0x810bb0e6..0x810bb272)       */
/* ========================================================================= */

void ResetExecuteJob::shellUtilEventHandler(int result, int event, int param, void *userData)
{
	(void)param;
	if (event == 1) {
		ResetExecuteJob *job = static_cast<ResetExecuteJob *>(userData);
		job->m_seq->m_shellUtilResult = result;
		job->m_seq->m_cond->NotifyAll();
	}
}

int ResetExecuteJob::Run()
{
	SceUInt32 lockFlags = 0;
	if (m_seq->needLockBasic())
		lockFlags = RESET_SHELL_LOCK_BASIC;
	if (m_seq->needLockSystem())
		lockFlags |= 0x700u;
	if (m_seq->needLockAppLaunch())
		lockFlags |= 0x80u;
	if (m_seq->needLockMcEvents())
		lockFlags |= 0x60u;
	if (m_seq->needLockPowerOff())
		lockFlags |= 0x08u;

	if ((SceInt32)lockFlags > 0) {
		m_seq->m_mutex->Lock();
		sceShellUtilRegisterEventHandler(shellUtilEventHandler, this);
		sceShellUtilLock(lockFlags);
		m_seq->m_cond->Wait(0);
		sceShellUtilRegisterEventHandler(NULL, NULL);
		if (m_seq->m_shellUtilResult != 0) {
			m_seq->m_mutex->Unlock();
			return m_seq->m_shellUtilResult;
		}
		m_seq->m_mutex->Unlock();
	}

	if (m_seq->needDisableScreenShot()) {
		sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
		sceScreenShotDisable();
		sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
	}

	if (m_seq->needDisableWwan()) {
		int is3G = 0;
		sceTelephonyInternalIs3GModel(&is3G);
		if (is3G > 0) {
			int wwanEnabled;
			sceTelephonyInternalIsEnableWwan(&wwanEnabled);
			if (wwanEnabled != 0) {
				SceShellUtil_01141995(0);
				sceTelephonyInternalSetFlightMode(1);
			}
		}
	}

	SceInt32 execResult = m_seq->doExecute();

	if (m_seq->needUnlockAfterExec()) {
		sceShellUtilUnlock(lockFlags);
		if (m_seq->needDisableScreenShot()) {
			sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
			sceScreenShotEnable();
			sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
		}
	}

	return execResult;
}

void ResetErrorDialogListener::operator()(int dialogId, int buttonId)
{
	(void)buttonId;
	if (m_seq->needRebootAfterFinish()) {
		SceShellUtil_636544FB(0);
		scePowerCancelRequest();
		sceKernelPowerUnlock(0);
	} else {
		SceCommonGuiDialog_BC311DC0(dialogId);
		m_seq->onCancel();
	}
}

/* ========================================================================= */
/* ClearLearningDictSequence (0x810bb272..0x810bb70a)                        */
/* ========================================================================= */

SceInt32 ClearLearningDictSequence::start()
{
	SettingsDialogButtonParam okBtn(
		m_plugin->GetString(paf::IDParam(0xD33E7243u)),
		ResetSequenceBase::onButtonPress);

	SettingsDialogButtonParam cancelBtn(NULL, ResetSequenceBase::onButtonPress);
	cancelBtn.label = paf::Framework::Instance()->GetCommonString(paf::IDParam(0xADCD9ADFu));

	SettingsDialogOpenParam openParam(
		"page_clear_confirm",
		m_plugin->GetString(paf::IDParam(0xC3DD9E2Du)),
		m_plugin, 9);

	m_dialogPage = new SettingsDialogPage();
	SceInt32 ret = m_dialogPage->open(&openParam);
	if (ret < 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&errParam);
		return ret;
	}

	m_dialogPage->setupButton(okBtn, s_okButtonId, m_page, this);
	m_dialogPage->setupButton(cancelBtn, s_cancelButtonId, m_page, this);
	m_dialogPage->addText(NULL, m_plugin->GetString(paf::IDParam(0xD894E452u)), NULL);
	return 0;
}

SceInt32 ClearLearningDictSequence::doExecute()
{
	return ScePafLowlayer_8B6B2EA3();
}

/* ========================================================================= */
/* FormatMcSequence & Subclasses (0x810bb70c..0x810bd2be)                    */
/* ========================================================================= */

paf::wstring FormatMcSequence::formatCapacityString(SceOff bytes)
{
	if (bytes >= 0) {
		wchar_t buf[8];
		sce_paf_swprintf(buf, 8, L"%d GB", (unsigned int)(bytes / 1000000000LL));
		return paf::wstring(buf);
	}
	return paf::wstring(L"-");
}

SceInt32 FormatMcSequence::probeMemoryCards()
{
	if (vshCheckMemoryCard(1) == 0)
		m_hasInternalMc = true;
	SceInt32 ret = vshCheckMemoryCard(2);
	if (ret == 0)
		m_hasExternalMc = true;
	m_formatInternal = m_hasInternalMc;
	m_formatExternal = m_hasExternalMc;
	return ret;
}

void FormatMcSequence::onSelectNextPress(SceInt32 type, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	FormatMcSequence *self = static_cast<FormatMcSequence *>(userData);
	self->m_dialogPage->close(-1);
	self->m_dialogPage = NULL;
	self->openConfirmPage();
}

void FormatMcSequence::onConfirmBackPress(SceInt32 type, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)handler;
	(void)event;
	FormatMcSequence *self = static_cast<FormatMcSequence *>(userData);
	self->m_dialogPage->close(-1);
	self->m_dialogPage = NULL;
	self->m_backFromConfirm = true;
	self->start();
}

void FormatMcSequence::onCheckBoxPress(SceInt32 type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	FormatMcSequence *self = static_cast<FormatMcSequence *>(userData);
	paf::ui::CheckBox *cb = static_cast<paf::ui::CheckBox *>(handler);
	if (paf::IDParam("internal_memory_card_check").GetIDHash() == cb->m_name.GetIDHash())
		self->m_formatInternal = cb->m_is_checked;
	else
		self->m_formatExternal = cb->m_is_checked;

	paf::ui::Button *okBtn = static_cast<paf::ui::Button *>(
		self->m_page->FindChild(paf::IDParam(s_okButtonId), 0));
	if (okBtn != NULL) {
		if (self->m_formatInternal)
			okBtn->Enable(false);
		else if (self->m_hasExternalMc && !self->m_formatExternal)
			okBtn->Disable(false);
		else if (!self->m_hasExternalMc)
			okBtn->Disable(false);
		else
			okBtn->Enable(false);
	}
}

SceInt32 FormatMcSequence::openConfirmPage()
{
	SceUInt32 animFlags = m_hasInternalMc ? 1u : 5u;
	SettingsDialogOpenParam openParam(
		"page_format_confirm",
		m_plugin->GetString(paf::IDParam(0xAF10EBF4u)),
		m_plugin, animFlags);

	m_dialogPage = new SettingsDialogPage();
	SceInt32 ret = m_dialogPage->open(&openParam);
	if (ret < 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&errParam);
		return ret;
	}

	UIManager::showFooter();

	SettingsDialogButtonParam okBtn(
		m_plugin->GetString(paf::IDParam(0x7C91B1AAu)),
		ResetSequenceBase::onButtonPress);
	m_dialogPage->setupButton(okBtn, s_okButtonId, m_page, this);

	if (m_hasInternalMc) {
		SettingsDialogButtonParam backBtn(
			m_plugin->GetString(paf::IDParam(0xAA2C6D2Au)),
			onConfirmBackPress);
		m_dialogPage->setupButton(backBtn, s_cancelButtonId, m_page, this);
	} else {
		SettingsDialogButtonParam cancelBtn(NULL, ResetSequenceBase::onButtonPress);
		cancelBtn.label = paf::Framework::Instance()->GetCommonString(
			paf::IDParam(0xADCD9ADFu));
		m_dialogPage->setupButton(cancelBtn, s_cancelButtonId, m_page, this);
	}

	m_dialogPage->addText(NULL, m_plugin->GetString(paf::IDParam(0x5246DD9Eu)), NULL);

	SceIoStat stat;
	if (sceIoGetstat("ux0:", &stat) == 0) {
		m_ux0Mounted = true;
		m_errorMsgId.SetIDHash(0xD74FBAA8u);
	}
	return 0;
}

SceInt32 FormatMcSequence::start()
{
	if (!m_hasInternalMc)
		return openConfirmPage();

	bool initInt = true;
	bool initExt = true;
	SceUInt32 animFlags = 9;
	if (m_backFromConfirm) {
		initInt = m_formatInternal;
		animFlags = 24;
		m_backFromConfirm = false;
		initExt = m_formatExternal;
	}

	SettingsDialogButtonParam okBtn(
		m_plugin->GetString(paf::IDParam(0x1EFC6CBEu)),
		onSelectNextPress);

	SettingsDialogButtonParam cancelBtn(NULL, ResetSequenceBase::onButtonPress);
	cancelBtn.label = paf::Framework::Instance()->GetCommonString(paf::IDParam(0xADCD9ADFu));

	SettingsDialogOpenParam openParam(
		"page_format_select",
		m_plugin->GetString(paf::IDParam(0xAF10EBF4u)),
		m_plugin, animFlags);

	m_dialogPage = new SettingsDialogPage();
	SceInt32 ret = m_dialogPage->open(&openParam);
	if (ret < 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&errParam);
		return ret;
	}

	m_dialogPage->setupButton(okBtn, s_okButtonId, m_page, this);
	m_dialogPage->setupButton(cancelBtn, s_cancelButtonId, m_page, this);

	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");

	/* Internal memory card row */
	mainPlugin->TemplateOpen(m_dialogPage->m_scene, paf::IDParam(0x6386D9A1u),
				 paf::Plugin::TemplateOpenParam());
	paf::ui::Widget *intRow = m_dialogPage->m_scene->FindChild(paf::IDParam(0x224390D9u), 0);
	intRow->SetAlign(intRow->m_align_x, 2, intRow->m_align_z, NULL);
	intRow->SetAnchor(intRow->m_anchor_x, 2, intRow->m_anchor_z, NULL);
	intRow->SetPos(paf::math::v4(0.0f, -96.0f, 0.0f, 0.0f),
		       NULL, 0x10000, 0, 0.0f, NULL, NULL);
	intRow->m_name.SetID("internal_memory_card_base");
	intRow->SetTexture(mainPlugin->GetTexture(paf::IDParam(0x29B91F26u)));

	paf::ui::Widget *intTitle = intRow->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
	intTitle->SetString(m_plugin->GetString(paf::IDParam(0x454868BEu)));

	mainPlugin->TemplateOpen(intTitle, paf::IDParam(0x90F4176Au),
				 paf::Plugin::TemplateOpenParam());
	paf::ui::CheckBox *intCb = static_cast<paf::ui::CheckBox *>(
		intTitle->FindChild(paf::IDParam(0x86D6DE69u), 0));
	intCb->SetPos(paf::math::v4(-28.0f, 0.0f, 0.0f, 0.0f),
		      NULL, 0x10000, 0, 0.0f, NULL, NULL);
	intCb->m_name.SetID("internal_memory_card_check");
	intCb->SetCheck(initInt, -0.1f);
	intCb->AddEventListener(paf::ui::Button::CB_BTN_DECIDE,
				new paf::ui::EventCBListener(onCheckBoxPress, this),
				true);
	paf::math::v4 intCenter =
		intCb->GetPosCenter(0, intRow, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	intCb->SetHitBox(3, paf::math::v4(-intCenter.extract_x(), 0.0f, 0.0f, 0.0f),
			 paf::math::v4(960.0f, 80.0f, 0.0f, 0.0f));
	intCb->m_focus_in_group = false;

	paf::wstring intCap = formatCapacityString(
		vshGetStorageDeviceSize("sdstor0:int-lp-ign-userext"));
	intRow->FindChild(paf::IDParam(0x4C5DFE96u), 0)->SetString(intCap);
	intRow->FindChild(paf::IDParam(0xDD31503Bu), 0)->DestroyWidget();

	/* Removable memory card row */
	if (m_hasExternalMc) {
		mainPlugin->TemplateOpen(m_dialogPage->m_scene, paf::IDParam(0x6386D9A1u),
					 paf::Plugin::TemplateOpenParam());
		paf::ui::Widget *extRow =
			m_dialogPage->m_scene->FindChild(paf::IDParam(0x224390D9u), 0);
		extRow->SetAlign(extRow->m_align_x, 2, extRow->m_align_z, NULL);
		extRow->SetAnchor(extRow->m_anchor_x, 2, extRow->m_anchor_z, NULL);
		extRow->SetPos(paf::math::v4(0.0f, -176.0f, 0.0f, 0.0f),
			       NULL, 0x10000, 0, 0.0f, NULL, NULL);
		extRow->m_name.SetID("external_memory_card_base");

		paf::ui::Widget *extTitle = extRow->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
		extTitle->SetString(m_plugin->GetString(paf::IDParam(0x796596DBu)));

		mainPlugin->TemplateOpen(extTitle, paf::IDParam(0x90F4176Au),
					 paf::Plugin::TemplateOpenParam());
		paf::ui::CheckBox *extCb = static_cast<paf::ui::CheckBox *>(
			extTitle->FindChild(paf::IDParam(0x86D6DE69u), 0));
		extCb->SetPos(paf::math::v4(-28.0f, 0.0f, 0.0f, 0.0f),
			      NULL, 0x10000, 0, 0.0f, NULL, NULL);
		extCb->m_name.SetID("external_memory_card_check");
		extCb->SetCheck(initExt, -0.1f);
		extCb->AddEventListener(paf::ui::Button::CB_BTN_DECIDE,
					new paf::ui::EventCBListener(onCheckBoxPress, this),
					true);
		paf::math::v4 extCenter =
			extCb->GetPosCenter(0, extRow, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		extCb->SetHitBox(3, paf::math::v4(-extCenter.extract_x(), 0.0f, 0.0f, 0.0f),
				 paf::math::v4(960.0f, 80.0f, 0.0f, 0.0f));
		extCb->m_focus_in_group = false;

		paf::wstring extCap = formatCapacityString(
			vshGetStorageDeviceSize("sdstor0:xmc-lp-ign-entire"));
		extRow->FindChild(paf::IDParam(0x4C5DFE96u), 0)->SetString(extCap);
		extRow->FindChild(paf::IDParam(0xDD31503Bu), 0)->DestroyWidget();
	}

	m_page->FindChild(paf::IDParam(s_okButtonId), 0)->m_focus_in_group = true;
	m_page->FindChild(paf::IDParam(s_okButtonId), 0)->SetFocus(false);
	return 0;
}

SceInt32 FormatMcSequence::doExecute()
{
	SceInt32 ret = vshIoUmount(RESET_VSH_MOUNT_UX0, 1, 0, 0);

	if (isPromoteMode()) {
		ret = vshFormatPartition(8, 0);
		if (ret != 0)
			return ret;
	} else {
		if (m_formatExternal) {
			ret = vshFormatPartition(8, 2);
			if (ret != 0)
				return ret;
		}
		if (m_formatInternal) {
			ret = vshFormatPartition(8, 1);
			if (ret != 0)
				return ret;
		}
	}

	if (canFormatInternal() && sceSysmoduleLoadModule(SCE_SYSMODULE_LIVEAREA) >= 0) {
		paf::string empty("");
		updateWelcomeParkLiveArea(false, empty);
		sceSysmoduleUnloadModule(SCE_SYSMODULE_LIVEAREA);
	}
	return ret;
}

void FormatMcSequence::onExecuteDone(SceInt32 result)
{
	if (!needRebootOnFormatError())
		m_errorMsgId.SetIDHash(0x6682B9DAu);
	ResetSequenceBase::onExecuteDone(result);
}

void FormatMcForPromoteSequence::backToMain()
{
	UIManager::closeAllPages();
}

void FormatMcFromInitConsoleSequence::onCancel()
{
	if (m_dialogPage != NULL) {
		m_dialogPage->close(-1);
		m_dialogPage = NULL;
	}
	m_doneMsgId.SetIDHash(0x3AAFD64Fu);
	openFinishedPage();
}

/* ========================================================================= */
/* InitSettingSequence & ListItemFactory (0x810bd2be..0x810be416)            */
/* ========================================================================= */

void InitSettingSequence::onInfoTextLayout(SceInt32 type, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	(void)userData;
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	uint32_t lineCount;
	text->GetLineCount(lineCount);
	if (lineCount > 1) {
		float linePitch;
		text->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, linePitch);
		float extraH = linePitch * (float)(lineCount - 1);
		paf::math::v4 delta(0.0f, extraH, 0.0f, 0.0f);
		paf::math::v4 newTextSz = *text->GetSize(0) + delta;
		text->SetSize(newTextSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);

		paf::ui::ListView *listView =
			FIND_CHILD_OF_TYPE(text->m_scene, 0x9FEA87EEu, paf::ui::ListView);
		paf::math::v4 newListSz = *listView->GetSize(0) - delta;
		listView->SetSize(newListSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);

		paf::ui::Widget *box = text->m_scene->FindChild(paf::IDParam(0x8D33F3E5u), 0);
		paf::math::v4 newBoxSz = *box->GetSize(0) - delta;
		box->SetSize(newBoxSz, NULL, 0x10004, 0, 0.0f, NULL, NULL);

		listView->SetViewFocus(paf::math::v2(0.0f, 0.0f), NULL, true, true);
	}
}

void InitSettingSequence::onListItemTextResize(SceInt32 type, paf::ui::Handler *handler,
					       paf::ui::Event *event, void *userData)
{
	(void)type;
	(void)event;
	paf::ui::ListItem *item = static_cast<paf::ui::ListItem *>(userData);
	paf::ui::Text *text = static_cast<paf::ui::Text *>(handler);
	uint32_t lineCount;
	text->GetLineCount(lineCount);
	if (lineCount > 1) {
		float linePitch;
		text->GetLayoutAttribute(paf::graph::TextLayoutAttribute_LinePitch, linePitch);
		paf::ui::ListView *lv = item->GetListView();
		SceInt32 seg = item->GetSegmentIndex();
		SceInt32 cell = item->GetCellIndex();
		paf::math::v4 sz = *item->GetSize(0) +
				   paf::math::v4(0.0f, linePitch * (float)(lineCount - 1), 0.0f, 0.0f);
		lv->SetCellSize(seg, cell, sz);
	}
}

paf::ui::ListItem *InitSettingListItemFactory::Create(
	paf::ui::listview::ItemFactory::CreateParam &param)
{
	paf::Plugin *plugin = paf::Plugin::Find("reset_plugin");
	plugin->TemplateOpen(param.m_parent, paf::IDParam(0x17A1FFCBu),
			     paf::Plugin::TemplateOpenParam());

	paf::ui::ListItem *item = FIND_CHILD_OF_TYPE(param.m_parent, 0x42D318E6u, paf::ui::ListItem);
	item->m_name.SetID(paf::s_empty_name);
	item->SetSize(paf::math::v4(780.0f, 40.0f, 0.0f, 0.0f),
		      NULL, 0x10004, 0, 0.0f, NULL, NULL);

	paf::ui::Text *text = FIND_CHILD_OF_TYPE(item, 0x99FC01DEu, paf::ui::Text);
	text->m_name.SetID(paf::s_empty_name);

	static const char *s_instanceKey = "instance";
	InitSettingSequence *seq = reinterpret_cast<InitSettingSequence *>(
		param.m_list_view->m_property_list.GetValue(paf::IDParam(s_instanceKey)).m_int);

	text->SetString(plugin->GetString(seq->m_items[param.m_cell]));
	text->AddEventListener(0x00100004,
			       new paf::ui::EventCBListener(
				       InitSettingSequence::onListItemTextResize, item),
			       false);
	return item;
}

SceInt32 InitSettingSequence::start()
{
	SettingsDialogButtonParam okBtn(
		m_plugin->GetString(paf::IDParam(0xC87291EEu)),
		ResetSequenceBase::onButtonPress);

	SettingsDialogButtonParam cancelBtn(NULL, ResetSequenceBase::onButtonPress);
	cancelBtn.label = paf::Framework::Instance()->GetCommonString(paf::IDParam(0xADCD9ADFu));

	SettingsDialogOpenParam openParam(
		"restore_settings_conf",
		m_plugin->GetString(paf::IDParam(0xE7E11348u)),
		m_plugin, 9);

	m_dialogPage = new SettingsDialogPage();
	SceInt32 ret = m_dialogPage->open(&openParam);
	if (ret < 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&errParam);
		return ret;
	}

	m_dialogPage->setupButton(okBtn, s_okButtonId, m_page, this);
	m_dialogPage->setupButton(cancelBtn, s_cancelButtonId, m_page, this);

	paf::ui::Text *infoWidget = m_dialogPage->addText(
		NULL, m_plugin->GetString(paf::IDParam(0x758DBD23u)), m_dialogPage->m_scene);
	if (infoWidget != NULL) {
		infoWidget->SetPos(paf::math::v4(0.0f, 144.0f, 0.0f, 0.0f),
				   NULL, 0x10000, 0, 0.0f, NULL, NULL);
		infoWidget->SetAlign(infoWidget->m_align_x, 4, infoWidget->m_align_z, NULL);
		infoWidget->AddEventListener(0x00100004,
					     new paf::ui::EventCBListener(onInfoTextLayout, this),
					     false);
	}

	static const paf::IDParam kCategoryIds[15] = {
		paf::IDParam(0x5D9993A2u), /* msg_network */
		paf::IDParam(0x30F360F5u), /* msg_accessories */
		paf::IDParam(0xFC857382u), /* msg_notifications */
		paf::IDParam(0xE5AE58B8u), /* msg_sound_display */
		paf::IDParam(0x05996BC8u), /* msg_theme_background */
		paf::IDParam(0x403AFC51u), /* msg_location_data */
		paf::IDParam(0xAE5236D0u), /* msg_pc_security */
		paf::IDParam(0x8655C932u), /* msg_date_time */
		paf::IDParam(0x3B761AF1u), /* msg_language */
		paf::IDParam(0xB2F3FEE8u), /* msg_accessibility */
		paf::IDParam(0x6445D9D7u), /* msg_system */
		paf::IDParam(0xDB96A164u), /* msg_power_saving_settings */
		paf::IDParam(0x672AAF09u), /* msg_parental_controls */
		paf::IDParam(0xBC1B74E9u), /* msg_start_screen */
		paf::IDParam(0x4A6E7467u), /* msg_home_screen */
	};

	for (SceSize i = 0; i < 15; ++i) {
		if (paf::system::Model::GetType() == 1 &&
		    (kCategoryIds[i].m_idhash == paf::IDParam(0x403AFC51u).m_idhash ||
		     kCategoryIds[i].m_idhash == paf::IDParam(0xBC1B74E9u).m_idhash))
			continue;
		m_items.push_back(kCategoryIds[i]);
	}

	m_plugin->TemplateOpen(m_dialogPage->m_scene, paf::IDParam(0x7033E35Fu),
			       paf::Plugin::TemplateOpenParam());
	paf::ui::Widget *bg = m_dialogPage->m_scene->FindChild(paf::IDParam(0x8D33F3E5u), 0);
	bg->SetAlign(bg->m_align_x, 1, bg->m_align_z, NULL);
	bg->SetPos(paf::math::v4(0.0f, -178.0f, 0.0f, 0.0f),
		   NULL, 0x10000, 0, 0.0f, NULL, NULL);
	bg->SetSize(paf::math::v4(830.0f, 288.0f, 0.0f, 0.0f),
		    NULL, 0x10004, 0, 0.0f, NULL, NULL);

	paf::ui::ListView *listView =
		FIND_CHILD_OF_TYPE(m_dialogPage->m_scene, 0x9FEA87EEu, paf::ui::ListView);
	listView->SetAlign(listView->m_align_x, bg->m_align_y, listView->m_align_z, NULL);
	listView->SetPos(bg->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f)) -
				 paf::math::v4(0.0f, -3.0f, 0.0f, 0.0f),
			 NULL, 0x10000, 0, 0.0f, NULL, NULL);
	listView->SetSize(*bg->GetSize(0) - paf::math::v4(0.0f, 6.0f, 0.0f, 0.0f),
			  NULL, 0x10004, 0, 0.0f, NULL, NULL);
	listView->m_clip_mode = 1;

	paf::common::property_list::PropertyValue val;
	val.m_int = reinterpret_cast<int32_t>(this);
	listView->m_property_list.SetValue(paf::IDParam("instance"), val);
	listView->SetScrollType(paf::ui::ListView::SCROLL_TYPE_VERTICAL);
	listView->SetGenerateMargin(paf::math::v2(780.0f, 1000.0f));
	listView->SetItemFactory(new InitSettingListItemFactory());
	listView->InsertSegment(0, 1);
	listView->SetSegmentLayoutType(0, paf::ui::ListView::LAYOUT_TYPE_LIST_VARIABLE);
	listView->SetCellSizeDefault(0, paf::math::v4(780.0f, 40.0f, 0.0f, 0.0f));
	listView->InsertCell(0, 0, m_items.size());
	static_cast<paf::ui::Widget *>(listView)->SetFocus(false);

	ResetSequenceBase::start();
	return 0;
}

SceInt32 InitSettingSequence::doExecute()
{
	DataAccessor *da = SceSystemSettingsCore_51A8F9FA();
	SceInt32 ret = da->setInt("/CONFIG/SYSTEM/init_settings", 32);
	m_needRestart = true;

	sceIoRemove("ur0:shell/trigger_table.bin");

	SceInt32 status;
	SceUID mod = sceKernelLoadStartModule("vs0:vsh/shell/liblocation_permission.suprx",
					      0, NULL, 0, NULL, &status);
	if (mod < 0) {
		if (ret == 0)
			ret = mod;
	} else {
		SceInt32 locRet = SceLibLocationPermission_94C110F2();
		sceKernelStopUnloadModule(mod, 0, NULL, 0, NULL, NULL);
		if (locRet != 0 && ret == 0)
			ret = locRet;
	}

	const char *kThemeKeys[4];
	kThemeKeys[0] = "/CONFIG/THEME/wallpaper";
	kThemeKeys[1] = "/CONFIG/THEME/wallpaper_tex_w";
	kThemeKeys[2] = "/CONFIG/THEME/wallpaper_tex_h";
	kThemeKeys[3] = NULL;
	const char *kLockFiles[5];
	kLockFiles[0] = "ur0:shell/wallpaper/lock.dds.tmp";
	kLockFiles[1] = "ur0:shell/wallpaper/lock.dds";
	kLockFiles[2] = "ur0:shell/wallpaper/lock.png.tmp";
	kLockFiles[3] = "ur0:shell/wallpaper/lock.png";
	kLockFiles[4] = NULL;

	SceInt32 wpErr = 0;
	for (int i = 0; kThemeKeys[i] != NULL; ++i) {
		DataAccessor *accessor = SceSystemSettingsCore_51A8F9FA();
		SceInt32 r = accessor->remove(kThemeKeys[i]);
		if (r != 0 && wpErr == 0)
			wpErr = r;
	}
	for (int i = 0; kLockFiles[i] != NULL; ++i) {
		SceInt32 r = paf::LocalFile::RemoveFile(kLockFiles[i]);
		if (r != (SceInt32)0x80AF5022u && r != 0 && wpErr == 0)
			wpErr = r;
	}
	if (wpErr != 0 && ret == 0)
		ret = wpErr;

	SceInt32 imeRet = 0;
	for (SceInt32 i = 0; i < 50; ++i) {
		imeRet = ScePafLowlayer_7982DC0B();
		if (imeRet != (SceInt32)0x801007B2u)
			break;
		paf::thread::Sleep(100);
	}
	if (imeRet != 0 && ret == 0)
		ret = imeRet;

	return ret;
}

/* ========================================================================= */
/* InitConsoleSequence (0x810be416..0x810becb4)                              */
/* ========================================================================= */

static __attribute__((noinline)) SceInt32 initConsoleWorker()
{
	SceInt32 err = 0;

	SceInt32 r = sceRegMgrSetKeyInt("/CONFIG/SYSTEM", "init_settings", 16);
	if (r != 0) {
		showSystemError(r, 1);
		err = r;
	}

	if (vshIoUmount(RESET_VSH_MOUNT_UR0, 0, 0, 0) != 0)
		vshIoUmount(RESET_VSH_MOUNT_UR0, 1, 0, 0);
	r = vshFormatPartition(7, 0);
	if (r != 0 && err == 0)
		err = r;

	if (vshIoUmount(RESET_VSH_MOUNT_UD0, 0, 0, 0) != 0)
		vshIoUmount(RESET_VSH_MOUNT_UD0, 1, 0, 0);
	r = vshFormatPartition(11, 0);
	if (r != 0 && err == 0)
		err = r;

	r = sceErrorHistoryClearError(0);
	if (r != 0 && err == 0)
		err = r;

	r = SceNetCtl_2FB386D9();
	if (r != 0 && err == 0)
		err = r;

	r = paf::Dir::RemoveRecursive("tm0:drm/magicgate/");
	if (r != 0 && err == 0)
		err = r;

	SceUInt64 accountId = 0;
	sceNpDrmRemoveActData(&accountId);

#if FW_TYPE_TOOL
	vshRtcSetCurrentDebugNetworkTick(NULL);
#endif

	return err;
}

void InitConsoleSequence::powerTickCallback(void *userData)
{
	(void)userData;
	sceKernelPowerTick(0x5);
}

SceInt32 InitConsoleSequence::start()
{
	SettingsDialogButtonParam okBtn(
		m_plugin->GetString(paf::IDParam(0xC87291EEu)),
		ResetSequenceBase::onButtonPress);

	SettingsDialogButtonParam cancelBtn(NULL, ResetSequenceBase::onButtonPress);
	cancelBtn.label = paf::Framework::Instance()->GetCommonString(paf::IDParam(0xADCD9ADFu));

	SettingsDialogOpenParam openParam(
		"restore_system",
		m_plugin->GetString(paf::IDParam(0x8FEC3B0Du)),
		m_plugin, 9);

	m_dialogPage = new SettingsDialogPage();
	SceInt32 ret = m_dialogPage->open(&openParam);
	if (ret < 0) {
		CommonGuiMessageDialogParam errParam(ret);
		errParam.resourcePlugin = m_plugin;
		errParam.handler = new ResetErrorDialogListener(this);
		errParam.messageId = 0xC51AA4A4u;
		SceCommonGuiDialog_20B141F1(&errParam);
		return ret;
	}

	m_dialogPage->setupButton(okBtn, s_okButtonId, m_page, this);
	m_dialogPage->setupButton(cancelBtn, s_cancelButtonId, m_page, this);
	m_dialogPage->addText(NULL, m_plugin->GetString(paf::IDParam(0xF84A5CC3u)), NULL);
	ResetSequenceBase::start();
	return 0;
}

void InitConsoleSequence::onFormatMcPromptResult(SceInt32 dialogId, SceInt32 buttonId,
						 void *userData)
{
	InitConsoleSequence *self = static_cast<InitConsoleSequence *>(userData);
	SceCommonGuiDialog_BC311DC0(dialogId);
	self->m_fmtAnswer = buttonId;
	self->m_fmtCond->NotifyAll();
}

SceInt32 InitConsoleSequence::promptFormatMcMainThread(void *userData)
{
	InitConsoleSequence *self = static_cast<InitConsoleSequence *>(userData);
	paf::Plugin *plugin = self->m_plugin;
	paf::IDParam msgId(0x635CAC6Fu);
	paf::wstring msg(plugin->GetString(msgId));
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(plugin, empty, msg, &SceCommonGuiDialog_6CD802FC,
					   onFormatMcPromptResult, self);
}

SceInt32 InitConsoleSequence::promptFormatMc()
{
	m_fmtMutex = new paf::thread::Mutex("SceSettingsResetConfirmFormat", 0);
	m_fmtCond = new paf::thread::Cond(*m_fmtMutex, "SceSettingsResetConfirmFormat", 0);

	m_fmtMutex->Lock();
	SceInt32 ret = paf::thread::SyncCall::main_thread_synccall.Call(
		promptFormatMcMainThread, this);
	if (ret < 0) {
		m_fmtAnswer = ret;
	} else {
		paf::common::MainThreadCallList::Register(powerTickCallback, NULL);
		m_fmtCond->Wait(0);
	}
	m_fmtMutex->Unlock();

	delete m_fmtCond;
	delete m_fmtMutex;
	m_fmtMutex = NULL;
	m_fmtCond = NULL;
	return m_fmtAnswer;
}

SceInt32 InitConsoleSequence::doExecute()
{
	m_needRestart = true;
	SceInt32 ret = initConsoleWorker();
	if (ret == 0 && vshCheckMemoryCard(0) == 0) {
		if (promptFormatMc() == 4)
			return 1;
		m_doneMsgId.SetIDHash(0x3AAFD64Fu);
		return 0;
	}
	return ret;
}

void InitConsoleSequence::onExecuteDone(SceInt32 result)
{
	if (result == 1) {
		m_dialogPage->close(8);
		UIManager::open("reset.xml", "format_mc_from_init_console", 0);
		sceShellUtilUnlock(0x80);
		return;
	}
	ResetSequenceBase::onExecuteDone(result);
}

/* ========================================================================= */
/* ResetDeactivateJob & ResetDeactivateCallback (0x810becb4..0x810bf972)     */
/* ========================================================================= */

void ResetDeactivateCallback::onFinish(SceInt32 result)
{
	s_deactivateJob->m_cond.NotifyAll();
	s_deactivateJob->m_deactivateResult = result;
}

ResetDeactivateJob::ResetDeactivateJob()
	: paf::job::JobItem("DeactivateJob", NULL)
	, m_waitDialogId(-1)
	, m_mutex("SceSettingsResetWaitDeactivate", 0)
	, m_cond(m_mutex, "SceSettingsResetWaitDeactivate", 0)
	, m_deactivateResult(0)
{
	s_deactivateJob = this;
}

ResetDeactivateJob::~ResetDeactivateJob()
{
	s_deactivateJob = NULL;
}

void ResetDeactivateJob::onPsnPluginLoaded(paf::Plugin *plugin)
{
	(void)plugin;
	s_deactivateJob->m_cond.NotifyAll();
}

void ResetDeactivateJob::watchOverlayWallpaper(void *userData)
{
	(void)userData;
	if (s_needOverlayWallpaper) {
		paf::Plugin *ncPlugin = paf::Plugin::Find("NetCheckDialog");
		if (ncPlugin != NULL) {
			paf::ui::Scene *ncBg = ncPlugin->PageRoot(paf::IDParam("page_background"));
			if (ncBg != NULL) {
				paf::Plugin *resetPlugin = paf::Plugin::Find("reset_plugin");
				paf::Plugin::PageOpenParam pageParam;
				pageParam.option = 1;
				pageParam.overwrite_draw_priority = 140;
				paf::ui::Scene *overlay = resetPlugin->PageOpen(
					paf::IDParam("overlay_wallpaper"), pageParam);

				paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
				mainPlugin->TemplateOpen(overlay, paf::IDParam(0xF32068FAu),
							 paf::Plugin::TemplateOpenParam());

				paf::ui::Widget *bg = overlay->FindChild(paf::IDParam(0xCB7CA879u), 0);
				bg->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
				bg->SetTexture(mainPlugin->GetTexture(paf::IDParam(0xA67CB5DFu)));
				bg->SetMetaAlpha(1.0f, new paf::Timer(200.0f), 0x10003, 0, 0.0f,
						 NULL, NULL);
				s_needOverlayWallpaper = false;
			}
		}
	} else if (paf::Plugin::Find("NetCheckDialog") == NULL) {
		paf::Plugin *resetPlugin = paf::Plugin::Find("reset_plugin");
		paf::Plugin::PageCloseParam closeParam;
		closeParam.fade = true;
		closeParam.fade_time_ms =
			ScePafCommon_DE5322EB(paf::common::transition::Type_FadeinSlow);
		resetPlugin->PageClose(paf::IDParam("overlay_wallpaper"), closeParam);
		s_needOverlayWallpaper = true;
		paf::common::MainThreadCallList::Unregister(watchOverlayWallpaper, NULL);
	}
}

SceInt32 ResetDeactivateJob::openWaitDialog(void *userData)
{
	ResetDeactivateJob *job = static_cast<ResetDeactivateJob *>(userData);
	CommonGuiLayoutDialogParam param;
	paf::Plugin *plugin = paf::Plugin::Find("reset_plugin");
	param.resourcePlugin = plugin;
	param.text = plugin->GetString(paf::IDParam(0x632B6733u));
	param.layout = SceCommonGuiDialog_2A68B4A4;
	param.priority = 149;

	SceInt32 id = SceCommonGuiDialog_CCFCD9A6(&param);
	job->m_waitDialogId = id;
	if (id < 0)
		return id;
	return 0;
}

int ResetDeactivateJob::Run()
{
	paf::Plugin *mainPlugin = paf::Plugin::Find("system_settings_main");
	if (mainPlugin == NULL)
		return -1;

	paf::thread::SyncCall::main_thread_synccall.Call(openWaitDialog, this);

	SystemSettingsMainInterface *mainIface =
		static_cast<SystemSettingsMainInterface *>(mainPlugin->GetInterface(1));
	if (mainIface == NULL)
		return -1;

	m_mutex.Lock();
	mainIface->loadPlugin("psn_settings_plugin", "reset_plugin", onPsnPluginLoaded);
	m_cond.Wait(0);

	paf::Plugin *psnPlugin = paf::Plugin::Find("psn_settings_plugin");
	if (psnPlugin == NULL)
		return -1;

	void **psnIface = static_cast<void **>(psnPlugin->GetInterface(1));
	if (psnIface == NULL)
		return -1;

	typedef void (*DeactivateAllFn)(ResetDeactivateCallback *);
	reinterpret_cast<DeactivateAllFn>(psnIface[12])(new ResetDeactivateCallback());
	paf::common::MainThreadCallList::Register(watchOverlayWallpaper, NULL);
	m_cond.Wait(0);
	m_mutex.Unlock();
	return m_deactivateResult;
}

void ResetDeactivateJob::Finish(int result)
{
	SceCommonGuiDialog_BC311DC0(m_waitDialogId);
	paf::Plugin::UnloadAsync("psn_settings_plugin", NULL, 0);
	paf::common::MainThreadCallList::Unregister(watchOverlayWallpaper, NULL);

	paf::Plugin *plugin = paf::Plugin::Find("reset_plugin");
	paf::ui::Scene *curPage = plugin->PageRoot(paf::IDParam(SceSystemSettingsCore_0277BC7A()));
	paf::ui::Button *okBtn = NULL;
	if (curPage->FindChild(paf::IDParam(s_okButtonId), 0) != NULL) {
		paf::ui::Widget *w = curPage->FindChild(paf::IDParam(s_okButtonId), 0);
		if (w->IsInherit(paf::ui::Button::TypeName()))
			okBtn = static_cast<paf::ui::Button *>(
				curPage->FindChild(paf::IDParam(s_okButtonId), 0));
	}
	okBtn->Enable(false);

	if (result < 0) {
		CommonGuiMessageDialogParam errParam(result);
		errParam.resourcePlugin = plugin;
		SceCommonGuiDialog_20B141F1(&errParam);
	} else if (result == 0) {
		CommonGuiLayoutDialogParam param;
		param.resourcePlugin = plugin;
		param.text = plugin->GetString(paf::IDParam(0xE42FC6C5u));
		param.layout = SceCommonGuiDialog_AF75CA6D;
		param.handler = new ResetDeactivateDoneDialogListener();
		SceCommonGuiDialog_CCFCD9A6(&param);
	}
}
