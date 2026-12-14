/*
 * SceLocationPlugin dialog state machine, PAF dialog templates, button handlers, and
 * Settings (NPXS10016) launch callback.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <libkernel/libkernel.h>
#include <std/new>
#include <std/stdio.h>
#include <std/string.h>
#include <common/main_thread_call_list.h>
#include <inputdevice/inputdevice.h>
#include <system/system.h>
#include <thread/thread.h>
#include <widget/w_button.h>
#include <widget/w_dialog.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "../livespace_db/lsdb_keys.h"
#include "location_dialog_plugin.h"

struct SceAppMgrLaunchAppOptParam {
	SceSize size;
	SceUInt32 flags;
	SceUInt32 reserved;
	SceUID callbackId;
	SceInt32 paramCallbackId;
	SceUID callerAppId;
	SceUInt32 reservedTail[10];
};

extern "C" {
int sceAppMgrGetAppIdByAppId(SceUID appId);
int sceAppMgrLaunchAppByName2(const char *name, const char *param,
			      const SceAppMgrLaunchAppOptParam *optParam);
int sceAppMgrDestroyAppByName(const char *name);
}

using namespace paf;

namespace {

enum {
	LOCATION_ERR_INVALID_PARAM = (int)0x801012FF,
	LOCATION_INPUT_OWNERSHIP_MASK = 111,

	LOCATION_STEP_MODEL_DENY = 1,
	LOCATION_STEP_INITIAL_PROMPT = 2,
	LOCATION_STEP_GLOBAL_OFF = 3,
	LOCATION_STEP_APP_OFF = 4,
	LOCATION_STEP_PARENTAL_DENY = 5,
	LOCATION_STEP_APP_PROMPT_INIT = 6,
	LOCATION_STEP_SETTINGS_PROMPT = 7,
	LOCATION_STEP_APP_PROMPT_DENY = 8,
	LOCATION_STEP_SHOWING = 9,
	LOCATION_STEP_LAUNCHING_SETTINGS = 10,
	LOCATION_STEP_DONE = 11,

	RES_TEMPLATE_BASE = 0x3A918C2C,
	RES_WIDGET_DIALOG = 0x438C7285,
	RES_TEMPLATE_MSG_1BTN = 0xD3AA1490,
	RES_WIDGET_MSG_TEXT = 0xD0791765,
	RES_WIDGET_MSG_OK_BTN = 0x8C0077B1,

	RES_TEMPLATE_SETTINGS_2BTN = 0x72F4CDB2,
	RES_WIDGET_SETTINGS_CANCEL_BTN = 0x8CAC6653,
	RES_WIDGET_SETTINGS_OK_BTN = 0xBAE3A99C,

	RES_TEMPLATE_PERM_2BTN = 0xFF30EEED,
	RES_WIDGET_PERM_SCROLL = 0xE9C61C2C,
	RES_WIDGET_PERM_TEXT = 0xE2EFCEAC,
	RES_WIDGET_PERM_DENY_BTN = 0x8113B761,
	RES_WIDGET_PERM_ALLOW_BTN = 0xD24084BE,

	RES_MSG_PERM_HEADER = 0x914564A1,
	RES_MSG_PERM_FOOTER = 0xDF706CAA,

	RES_MSG_STEP1 = 0x0D3148F7,
	RES_MSG_STEP2 = 0x01350D58,
	RES_MSG_STEP3 = 0x5AAF0082,
	RES_MSG_STEP4 = 0x10601D30,
	RES_MSG_STEP5 = 0xE1FE3C09
};

#define FIND_CHILD_TYPED(parent, type, hash) \
	(((parent)->FindChild(IDParam((uint32_t)(hash)), 0) != NULL && \
	  (parent)->FindChild(IDParam((uint32_t)(hash)), 0)->IsInherit(type::TypeName())) \
		 ? static_cast<type *>((parent)->FindChild(IDParam((uint32_t)(hash)), 0)) \
		 : NULL)

Plugin *g_plugin = NULL;
int8_t g_active = -1;
ui::Widget *g_dialogWidget = NULL;
LocationDialogDoneFn g_doneCb = NULL;
LocationDialogEntry *g_entry = NULL;
uint8_t g_pendingShow = 0;
int g_mutexErr = -1;
uint8_t g_appMgrCancelPending = 0;
SceUID g_callbackId = -1;
SceKernelLwMutexWork g_mutex;

class LocationDialogScrollBarController : public ui::ScrollViewScrollBarController {
public:
	explicit LocationDialogScrollBarController(ui::ScrollViewBase *scrollView)
		: m_scrollView(scrollView), m_lastHeight(0.0f)
	{
	}

	virtual ~LocationDialogScrollBarController()
	{
	}

	virtual void UpdateRange(const ui::ScrollViewBarRange &range);

private:
	ui::ScrollViewBase *m_scrollView;
	float m_lastHeight;
};

void LocationDialogScrollBarController::UpdateRange(const ui::ScrollViewBarRange &range)
{
	ui::ScrollViewScrollBarController::UpdateRange(range);

	ui::ScrollView *sv = NULL;
	if (m_scrollView != NULL && m_scrollView->IsInherit(ui::ScrollView::TypeName()))
		sv = static_cast<ui::ScrollView *>(m_scrollView);

	if (sv != NULL) {
		ui::Widget *child = sv->GetInternalWidget()->GetChild(0);
		if (child == NULL || child->m_state != 0)
			return;
	}

	math::v4 sz = *m_scrollView->GetSize(0);
	if (sv != NULL && m_lastHeight != sz.extract_y()) {
		math::v2 focus(0.0f, sz.extract_y() * -0.5f);
		m_scrollView->SetViewFocus(focus, NULL, true, true);
		m_lastHeight = sz.extract_y();
	}

	if (m_scrollView->GetMovableDirection(false) != 0) {
		m_scrollView->m_clip_children = true;
		m_scrollView->SetSnapTime(-1.0f);
	} else {
		m_scrollView->m_clip_children = false;
		m_scrollView->SetSnapTime(0.0f);
	}
}

void onDialogClose(void *userdata)
{
	(void)userdata;
	g_plugin->PageCloseAll();
}

int onSettingsAppCallback(int notifyId, int notifyCount, int notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	(void)common;

	int err = 0;
	if (g_appMgrCancelPending != 0) {
		g_appMgrCancelPending = 0;
		err = g_mutexErr;
		if (err != 0) {
			g_doneCb(err, g_entry);
		} else {
			int lockErr = sceKernelLockLwMutex(&g_mutex, 1, NULL);
			if (lockErr != 0) {
				err = lockErr;
				g_doneCb(lockErr, g_entry);
			} else {
				err = sceAppMgrDestroyAppByName("NPXS10016");
				g_entry->result = SCE_LOCATION_DIALOG_RESULT_NONE;
				g_entry->step = LOCATION_STEP_DONE;
				g_entry->status = SCE_LOCATION_DIALOG_STATUS_IDLE;
				lockErr = sceKernelUnlockLwMutex(&g_mutex, 1);
				if (lockErr != 0) {
					err = lockErr;
					g_doneCb(lockErr, g_entry);
				} else {
					g_doneCb(2, g_entry);
				}
			}
		}
	}
	return err;
}

void onInitialPromptOk(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	if (g_dialogWidget != NULL) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	}
	if (g_plugin != NULL)
		g_plugin->PageCloseAll();

	if (g_mutexErr != 0) {
		if (g_doneCb != NULL)
			g_doneCb(g_mutexErr, g_entry);
		return;
	}

	if (sceKernelLockLwMutex(&g_mutex, 1, NULL) == 0) {
		g_entry->skipInitialPrompt = true;
		if (g_entry->globalPerm == 0)
			g_entry->step = LOCATION_STEP_GLOBAL_OFF;
		else if (g_entry->appPerm == 0)
			g_entry->step = LOCATION_STEP_APP_OFF;
		else if (g_entry->permInfo.parentalstatus == SCE_LOCATION_PERMISSION_DENY)
			g_entry->step = LOCATION_STEP_PARENTAL_DENY;
		else
			g_entry->step = LOCATION_STEP_APP_PROMPT_INIT;
		sceKernelUnlockLwMutex(&g_mutex, 1);
	}
}

void onErrorDialogOk(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	if (g_dialogWidget != NULL) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	}
	if (g_plugin != NULL)
		g_plugin->PageCloseAll();

	if (g_mutexErr != 0) {
		if (g_doneCb != NULL)
			g_doneCb(g_mutexErr, g_entry);
		return;
	}

	int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
	if (err == 0) {
		g_entry->result = SCE_LOCATION_DIALOG_RESULT_DISABLE;
		g_entry->step = LOCATION_STEP_DONE;
		g_entry->status = SCE_LOCATION_DIALOG_STATUS_FINISHED;
		g_entry->dialogType = (system::Model::GetType() == 0) ? 5 : 8;
		err = sceKernelUnlockLwMutex(&g_mutex, 1);
	}
	if (g_doneCb != NULL)
		g_doneCb(err, g_entry);
}

void onAppPermOffOk(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	if (g_dialogWidget != NULL) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	}
	if (g_plugin != NULL)
		g_plugin->PageCloseAll();

	if (g_mutexErr != 0) {
		if (g_doneCb != NULL)
			g_doneCb(g_mutexErr, g_entry);
		return;
	}

	int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
	if (err == 0) {
		g_entry->result = SCE_LOCATION_DIALOG_RESULT_DISABLE;
		g_entry->step = LOCATION_STEP_DONE;
		g_entry->status = SCE_LOCATION_DIALOG_STATUS_FINISHED;
		g_entry->dialogType = 6;
		err = sceKernelUnlockLwMutex(&g_mutex, 1);
	}
	if (g_doneCb != NULL)
		g_doneCb(err, g_entry);
}

void onParentalDenyOk(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	if (g_dialogWidget != NULL) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	}
	if (g_plugin != NULL)
		g_plugin->PageCloseAll();

	if (g_mutexErr != 0) {
		if (g_doneCb != NULL)
			g_doneCb(g_mutexErr, g_entry);
		return;
	}

	int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
	if (err == 0) {
		g_entry->result = SCE_LOCATION_DIALOG_RESULT_DISABLE;
		g_entry->step = LOCATION_STEP_DONE;
		g_entry->status = SCE_LOCATION_DIALOG_STATUS_FINISHED;
		g_entry->dialogType = 1;
		err = sceKernelUnlockLwMutex(&g_mutex, 1);
	}
	if (g_doneCb != NULL)
		g_doneCb(err, g_entry);
}

void onSettingsOpen(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	if (g_dialogWidget != NULL) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	}
	if (g_plugin != NULL)
		g_plugin->PageCloseAll();

	if (g_mutexErr != 0) {
		if (g_doneCb != NULL)
			g_doneCb(g_mutexErr, g_entry);
		return;
	}

	int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
	if (err != 0) {
		if (g_doneCb != NULL)
			g_doneCb(err, g_entry);
		return;
	}
	g_entry->step = LOCATION_STEP_LAUNCHING_SETTINGS;
	g_entry->dialogType = 3;
	err = sceKernelUnlockLwMutex(&g_mutex, 1);
	if (err != 0) {
		if (g_doneCb != NULL)
			g_doneCb(err, g_entry);
		return;
	}

	SceUID callerAppId = sceAppMgrGetAppIdByAppId(-6);
	SceAppMgrLaunchAppOptParam optParam;
	sce_paf_memset(&optParam, 0, sizeof(optParam));
	optParam.size = sizeof(optParam);
	optParam.callerAppId = callerAppId;

	SceUID cbId = sceKernelCreateCallback("SceLocationDialog", 0, onSettingsAppCallback, NULL);
	if (cbId <= 0) {
		if (g_doneCb != NULL)
			g_doneCb(cbId, g_entry);
		return;
	}

	optParam.callbackId = cbId;
	g_callbackId = cbId;
	optParam.paramCallbackId = -1;
	optParam.flags = 0x70000;

	int launchErr = sceAppMgrLaunchAppByName2("NPXS10016", "location", &optParam);
	if (launchErr != 0) {
		sceKernelDeleteCallback(g_callbackId);
		g_callbackId = -1;
		if (g_doneCb != NULL)
			g_doneCb(launchErr, g_entry);
	}
}

void onSettingsCancel(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	if (g_dialogWidget != NULL) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	}
	if (g_plugin != NULL)
		g_plugin->PageCloseAll();

	if (g_mutexErr != 0) {
		if (g_doneCb != NULL)
			g_doneCb(g_mutexErr, g_entry);
		return;
	}

	int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
	if (err == 0) {
		g_entry->result = SCE_LOCATION_DIALOG_RESULT_DISABLE;
		g_entry->step = LOCATION_STEP_DONE;
		g_entry->status = SCE_LOCATION_DIALOG_STATUS_FINISHED;
		g_entry->dialogType = 3;
		err = sceKernelUnlockLwMutex(&g_mutex, 1);
	}
	if (g_doneCb != NULL)
		g_doneCb(err, g_entry);
}

void onPermissionAllow(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	SceLocationHandle handle = g_entry->handle;
	if (g_entry->shownPrompt) {
		if (g_entry->permInfo.mainstatus != SCE_LOCATION_PERMISSION_DENY) {
			if (g_dialogWidget != NULL) {
				ScePafWidget_A1193AAB(g_dialogWidget, false, false);
				inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
			}
			if (g_plugin != NULL)
				g_plugin->PageCloseAll();

			if (g_mutexErr != 0) {
				if (g_doneCb != NULL)
					g_doneCb(g_mutexErr, g_entry);
				return;
			}

			int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
			if (err == 0) {
				g_entry->result = SCE_LOCATION_DIALOG_STATUS_ENABLE;
				g_entry->step = LOCATION_STEP_DONE;
				g_entry->status = SCE_LOCATION_DIALOG_STATUS_FINISHED;
				g_entry->dialogType = 4;
				err = sceKernelUnlockLwMutex(&g_mutex, 1);
			}
			if (g_doneCb != NULL)
				g_doneCb(err, g_entry);
		} else {
			if (g_dialogWidget != NULL) {
				ScePafWidget_A1193AAB(g_dialogWidget, false, false);
				inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
			}
			if (g_plugin != NULL)
				g_plugin->PageCloseAll();

			if (g_mutexErr != 0) {
				if (g_doneCb != NULL)
					g_doneCb(g_mutexErr, g_entry);
				return;
			}

			int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
			if (err != 0) {
				if (g_doneCb != NULL)
					g_doneCb(err, g_entry);
				return;
			}
			g_entry->dialogType = 4;
			g_entry->notifyFn(g_entry->appId, handle, 4, 2, 1);
			g_entry->step = LOCATION_STEP_SETTINGS_PROMPT;
			err = sceKernelUnlockLwMutex(&g_mutex, 1);
			if (err != 0 && g_doneCb != NULL)
				g_doneCb(err, g_entry);
		}
	} else {
		if (g_dialogWidget != NULL) {
			ScePafWidget_A1193AAB(g_dialogWidget, false, false);
			inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
		}
		if (g_plugin != NULL)
			g_plugin->PageCloseAll();

		if (g_mutexErr != 0) {
			if (g_doneCb != NULL)
				g_doneCb(g_mutexErr, g_entry);
			return;
		}

		int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
		if (err == 0) {
			g_entry->result = SCE_LOCATION_DIALOG_STATUS_ENABLE;
			g_entry->step = LOCATION_STEP_DONE;
			g_entry->status = SCE_LOCATION_DIALOG_STATUS_FINISHED;
			g_entry->dialogType = 4;
			err = sceKernelUnlockLwMutex(&g_mutex, 1);
		}
		if (g_doneCb != NULL)
			g_doneCb(err, g_entry);
	}
}

void onPermissionDeny(int32_t type, ui::Handler *self, ui::Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userdata;

	if (g_entry == NULL)
		return;

	if (g_dialogWidget != NULL) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	}
	if (g_plugin != NULL)
		g_plugin->PageCloseAll();

	if (g_mutexErr != 0) {
		if (g_doneCb != NULL)
			g_doneCb(g_mutexErr, g_entry);
		return;
	}

	int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
	if (err == 0) {
		g_entry->result = SCE_LOCATION_DIALOG_RESULT_DISABLE;
		g_entry->step = LOCATION_STEP_DONE;
		g_entry->status = SCE_LOCATION_DIALOG_STATUS_FINISHED;
		g_entry->dialogType = g_entry->shownPrompt ? 2 : 4;
		err = sceKernelUnlockLwMutex(&g_mutex, 1);
	}
	if (g_doneCb != NULL)
		g_doneCb(err, g_entry);
}

__attribute__((noinline)) int openMessageDialog(const IDParam &msgId, ui::HandlerCB okCb)
{
	if (g_entry->status != SCE_LOCATION_DIALOG_STATUS_RUNNING)
		return -1;

	char pageName[16];
	sce_paf_snprintf(pageName, sizeof(pageName), "dp0");

	Plugin::PageOpenParam pageParam;
	pageParam.overwrite_draw_priority = 35;
	pageParam.option = 1;

	ui::Scene *page = g_plugin->PageOpen(IDParam(pageName), pageParam);
	if (page == NULL)
		return -1;

	ui::Plane *bgPlane = new ui::Plane(page, NULL);
	if (bgPlane == NULL)
		return -1;

	math::rect vp(page->m_screen->vp);
	math::v4 bgSize(vp.width(), vp.height(), 0.0f, 0.0f);
	bgPlane->SetSize(bgSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	math::v4 bgColor(0.0f, 0.0f, 0.0f, 0.85f);
	bgPlane->SetColor(bgColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	if (g_plugin->TemplateOpen(bgPlane, IDParam((uint32_t)RES_TEMPLATE_BASE),
				   Plugin::TemplateOpenParam()) != 0)
		return -1;

	g_dialogWidget = page->FindChild(IDParam((uint32_t)RES_WIDGET_DIALOG), 0);
	if (g_plugin->TemplateOpen(g_dialogWidget, IDParam((uint32_t)RES_TEMPLATE_MSG_1BTN),
				   Plugin::TemplateOpenParam()) != 0)
		return -1;

	ui::Text *msgText = FIND_CHILD_TYPED(g_dialogWidget, ui::Text, RES_WIDGET_MSG_TEXT);
	if (msgText == NULL)
		return -1;

	const wchar_t *str = g_plugin->GetString(msgId);
	msgText->SetString(wstring(str));

	ui::Button *okBtn = FIND_CHILD_TYPED(g_dialogWidget, ui::Button, RES_WIDGET_MSG_OK_BTN);
	if (okBtn == NULL)
		return -1;

	okBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE, new ui::EventCBListener(okCb, NULL),
				false);
	ScePafWidget_A1193AAB(g_dialogWidget, true, false);
	inputdevice::GetOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	return 0;
}

__attribute__((noinline)) int openSettingsDialog()
{
	if (g_entry->status != SCE_LOCATION_DIALOG_STATUS_RUNNING)
		return -1;

	char pageName[16];
	sce_paf_snprintf(pageName, sizeof(pageName), "dp0");

	Plugin::PageOpenParam pageParam;
	pageParam.overwrite_draw_priority = 35;
	pageParam.option = 1;

	ui::Scene *page = g_plugin->PageOpen(IDParam(pageName), pageParam);
	if (page == NULL)
		return -1;

	ui::Plane *bgPlane = new ui::Plane(page, NULL);
	if (bgPlane == NULL)
		return -1;

	math::rect vp(page->m_screen->vp);
	math::v4 bgSize(vp.width(), vp.height(), 0.0f, 0.0f);
	bgPlane->SetSize(bgSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	math::v4 bgColor(0.0f, 0.0f, 0.0f, 0.85f);
	bgPlane->SetColor(bgColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	if (g_plugin->TemplateOpen(bgPlane, IDParam((uint32_t)RES_TEMPLATE_BASE),
				   Plugin::TemplateOpenParam()) != 0)
		return -1;

	g_dialogWidget = page->FindChild(IDParam((uint32_t)RES_WIDGET_DIALOG), 0);
	if (g_plugin->TemplateOpen(g_dialogWidget, IDParam((uint32_t)RES_TEMPLATE_SETTINGS_2BTN),
				   Plugin::TemplateOpenParam()) != 0)
		return -1;

	ui::Button *cancelBtn =
		FIND_CHILD_TYPED(g_dialogWidget, ui::Button, RES_WIDGET_SETTINGS_CANCEL_BTN);
	if (cancelBtn == NULL)
		return -1;

	cancelBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				    new ui::EventCBListener(onSettingsCancel, NULL), false);

	ui::Button *okBtn =
		FIND_CHILD_TYPED(g_dialogWidget, ui::Button, RES_WIDGET_SETTINGS_OK_BTN);
	if (okBtn == NULL)
		return -1;

	okBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				new ui::EventCBListener(onSettingsOpen, NULL), false);
	ScePafWidget_A1193AAB(g_dialogWidget, true, false);
	inputdevice::GetOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	return 0;
}

__attribute__((noinline)) int openPermissionDialog(uint32_t mode, const wchar_t *appMsg)
{
	wchar_t newline = L'\n';
	wchar_t textBuf[1024];
	sce_paf_memset(textBuf, 0, sizeof(textBuf));

	if (g_entry->status != SCE_LOCATION_DIALOG_STATUS_RUNNING)
		return -1;

	char pageName[16];
	sce_paf_snprintf(pageName, sizeof(pageName), "dp0");

	Plugin::PageOpenParam pageParam;
	pageParam.overwrite_draw_priority = 35;
	pageParam.option = 1;

	ui::Scene *page = g_plugin->PageOpen(IDParam(pageName), pageParam);
	if (page == NULL)
		return -1;

	ui::Plane *bgPlane = new ui::Plane(page, NULL);
	if (bgPlane == NULL)
		return -1;

	math::rect vp(page->m_screen->vp);
	math::v4 bgSize(vp.width(), vp.height(), 0.0f, 0.0f);
	bgPlane->SetSize(bgSize, NULL, ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	math::v4 bgColor(0.0f, 0.0f, 0.0f, 0.85f);
	bgPlane->SetColor(bgColor, NULL, ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	if (g_plugin->TemplateOpen(bgPlane, IDParam((uint32_t)RES_TEMPLATE_BASE),
				   Plugin::TemplateOpenParam()) != 0)
		return -1;

	g_dialogWidget = page->FindChild(IDParam((uint32_t)RES_WIDGET_DIALOG), 0);
	if (g_plugin->TemplateOpen(g_dialogWidget, IDParam((uint32_t)RES_TEMPLATE_PERM_2BTN),
				   Plugin::TemplateOpenParam()) != 0)
		return -1;

	ui::Dialog *dialog = NULL;
	if (g_dialogWidget != NULL && g_dialogWidget->IsInherit(ui::Dialog::TypeName()))
		dialog = static_cast<ui::Dialog *>(g_dialogWidget);

	ui::Widget *scrollChild =
		dialog->FindChild(IDParam((uint32_t)RES_WIDGET_PERM_SCROLL), 0);
	if (scrollChild == NULL || !scrollChild->IsInherit(ui::ScrollViewBase::TypeName()))
		return -1;

	ui::ScrollViewBase *scrollView = static_cast<ui::ScrollViewBase *>(scrollChild);
	scrollView->SetScrollBarController(new LocationDialogScrollBarController(scrollView));

	ui::Text *permText = FIND_CHILD_TYPED(g_dialogWidget, ui::Text, RES_WIDGET_PERM_TEXT);
	if (permText == NULL)
		return -1;

	switch (mode) {
	case 0: {
		size_t hdrLen = sce_paf_wcsnlen(
			g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_HEADER)), 1023);
		size_t ftrLen = sce_paf_wcsnlen(
			g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_FOOTER)),
			1021 - hdrLen);
		sce_paf_wcsncpy(
			textBuf, g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_HEADER)),
			hdrLen);
		sce_paf_wcsncat(textBuf, &newline, 1);
		sce_paf_wcsncat(textBuf, &newline, 1);
		sce_paf_wcsncat(
			textBuf, g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_FOOTER)),
			ftrLen);
		permText->SetString(wstring(textBuf));
		break;
	}
	case 1: {
		size_t appLen = sce_paf_wcsnlen(appMsg, 1023);
		size_t ftrLen = sce_paf_wcsnlen(
			g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_FOOTER)),
			1021 - appLen);
		if (appLen + ftrLen + 2 >= 1023) {
			sce_paf_wcsncpy(textBuf, appMsg, appLen);
		} else {
			sce_paf_wcsncpy(textBuf, appMsg, appLen);
			sce_paf_wcsncat(textBuf, &newline, 1);
			sce_paf_wcsncat(textBuf, &newline, 1);
			sce_paf_wcsncat(
				textBuf,
				g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_FOOTER)),
				ftrLen);
		}
		permText->SetString(wstring(textBuf));
		break;
	}
	case 2: {
		size_t hdrLen = sce_paf_wcsnlen(
			g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_HEADER)), 1023);
		size_t appLen = sce_paf_wcsnlen(appMsg, 1021 - hdrLen);
		sce_paf_wcsncpy(
			textBuf, g_plugin->GetString(IDParam((uint32_t)RES_MSG_PERM_HEADER)),
			hdrLen);
		sce_paf_wcsncat(textBuf, &newline, 1);
		sce_paf_wcsncat(textBuf, &newline, 1);
		sce_paf_wcsncat(textBuf, appMsg, appLen);
		permText->SetString(wstring(textBuf));
		break;
	}
	case 3:
		permText->SetString(wstring(appMsg));
		break;
	default:
		break;
	}

	ui::Button *denyBtn =
		FIND_CHILD_TYPED(g_dialogWidget, ui::Button, RES_WIDGET_PERM_DENY_BTN);
	if (denyBtn == NULL)
		return -1;

	denyBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				  new ui::EventCBListener(onPermissionDeny, NULL), false);

	ui::Button *allowBtn =
		FIND_CHILD_TYPED(g_dialogWidget, ui::Button, RES_WIDGET_PERM_ALLOW_BTN);
	if (allowBtn == NULL)
		return -1;

	allowBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
				   new ui::EventCBListener(onPermissionAllow, NULL), false);
	ScePafWidget_A1193AAB(g_dialogWidget, true, false);
	inputdevice::GetOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
	return 0;
}

void onMainThreadTick(void *userdata)
{
	(void)userdata;

	if (g_entry == NULL || g_pendingShow == 0 || g_entry->paused != 0)
		return;

	if (g_mutexErr != 0) {
		g_doneCb(g_mutexErr, g_entry);
		return;
	}

	int err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
	if (err == 0) {
		switch (g_entry->step) {
		case LOCATION_STEP_MODEL_DENY:
			if (openMessageDialog(IDParam((uint32_t)RES_MSG_STEP1), onErrorDialogOk) ==
			    0)
				g_entry->step = LOCATION_STEP_SHOWING;
			break;
		case LOCATION_STEP_INITIAL_PROMPT:
			if (openMessageDialog(IDParam((uint32_t)RES_MSG_STEP2),
					      onInitialPromptOk) == 0)
				g_entry->step = LOCATION_STEP_SHOWING;
			break;
		case LOCATION_STEP_GLOBAL_OFF:
			if (openMessageDialog(IDParam((uint32_t)RES_MSG_STEP3), onErrorDialogOk) ==
			    0)
				g_entry->step = LOCATION_STEP_SHOWING;
			break;
		case LOCATION_STEP_APP_OFF:
			if (openMessageDialog(IDParam((uint32_t)RES_MSG_STEP4), onAppPermOffOk) ==
			    0)
				g_entry->step = LOCATION_STEP_SHOWING;
			break;
		case LOCATION_STEP_PARENTAL_DENY:
			if (openMessageDialog(IDParam((uint32_t)RES_MSG_STEP5),
					      onParentalDenyOk) == 0)
				g_entry->step = LOCATION_STEP_SHOWING;
			break;
		case LOCATION_STEP_APP_PROMPT_INIT:
		case LOCATION_STEP_APP_PROMPT_DENY:
			if (openPermissionDialog(g_entry->dataArg, g_entry->data) == 0)
				g_entry->step = LOCATION_STEP_SHOWING;
			break;
		case LOCATION_STEP_SETTINGS_PROMPT:
			if (openSettingsDialog() == 0)
				g_entry->step = LOCATION_STEP_SHOWING;
			break;
		default:
			break;
		}
		err = sceKernelUnlockLwMutex(&g_mutex, 1);
	}

	if (err != 0) {
		if (g_entry->step == LOCATION_STEP_SHOWING) {
			if (g_dialogWidget != NULL) {
				ScePafWidget_A1193AAB(g_dialogWidget, false, false);
				inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
			}
			if (g_plugin != NULL)
				g_plugin->PageCloseAll();
		}
		g_doneCb(err, g_entry);
	}
}

} /* namespace */

LocationDialogController::LocationDialogController()
{
}

LocationDialogController::~LocationDialogController()
{
}

int LocationDialogController::Open(LocationDialogDoneFn doneCb, LocationDialogEntry *entry)
{
	int err = LOCATION_ERR_INVALID_PARAM;
	(void)(int)g_plugin->GetArg("userdata", NULL);
	g_doneCb = doneCb;
	g_entry = entry;
	g_active = 1;

	if (entry != NULL) {
		err = g_mutexErr;
		if (err == 0) {
			int lockErr = sceKernelLockLwMutex(&g_mutex, 1, NULL);
			if (lockErr != 0) {
				err = lockErr;
			} else {
				if (g_entry->abortFlag) {
					g_pendingShow = 0;
					g_entry->abortFlag = false;
					g_entry->status = SCE_LOCATION_DIALOG_STATUS_IDLE;
					g_appMgrCancelPending = 0;
				} else {
					g_pendingShow = 1;
					g_entry->status = SCE_LOCATION_DIALOG_STATUS_RUNNING;
				}
				err = sceKernelUnlockLwMutex(&g_mutex, 1);
			}
		}
	}
	return err;
}

int LocationDialogController::Show(LocationDialogDoneFn doneCb, LocationDialogEntry *entry)
{
	int err = LOCATION_ERR_INVALID_PARAM;
	(void)(int)g_plugin->GetArg("userdata", NULL);
	g_doneCb = doneCb;
	g_entry = entry;
	g_active = 1;

	if (entry != NULL) {
		err = g_mutexErr;
		if (err == 0) {
			int lockErr = sceKernelLockLwMutex(&g_mutex, 1, NULL);
			if (lockErr != 0) {
				err = lockErr;
			} else {
				if (g_entry->abortFlag) {
					g_pendingShow = 0;
					g_entry->abortFlag = false;
					g_entry->status = SCE_LOCATION_DIALOG_STATUS_IDLE;
					g_appMgrCancelPending = 0;
				} else {
					g_pendingShow = 1;
					g_entry->status = SCE_LOCATION_DIALOG_STATUS_RUNNING;
				}
				err = sceKernelUnlockLwMutex(&g_mutex, 1);
			}
		}
	}
	return err;
}

int LocationDialogController::GetResult()
{
	return g_entry->result;
}

int LocationDialogController::GetStatus()
{
	return g_entry->status;
}

int LocationDialogController::Abort()
{
	int err = 0;
	if (g_entry != NULL && g_active == 1 &&
	    g_entry->status == SCE_LOCATION_DIALOG_STATUS_RUNNING) {
		if (g_entry->step == LOCATION_STEP_SHOWING) {
			ScePafWidget_A1193AAB(g_dialogWidget, false, false);
			inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
			thread::CallQueue::main_thread_callqueue.Enqueue(
				"DialogClose", onDialogClose, NULL);
		}
		bool abortFlag = g_entry->abortFlag;
		g_pendingShow = 0;
		if (abortFlag)
			g_appMgrCancelPending = 1;
		if (g_callbackId == -1) {
			if (g_mutexErr == 0) {
				int lockErr = sceKernelLockLwMutex(&g_mutex, 1, NULL);
				if (lockErr == 0) {
					g_entry->result = SCE_LOCATION_DIALOG_RESULT_NONE;
					g_entry->step = LOCATION_STEP_DONE;
					g_entry->status = SCE_LOCATION_DIALOG_STATUS_IDLE;
					lockErr = sceKernelUnlockLwMutex(&g_mutex, 1);
					if (lockErr == 0) {
						g_doneCb(2, g_entry);
					} else {
						err = lockErr;
						g_doneCb(lockErr, g_entry);
					}
				} else {
					err = lockErr;
					g_doneCb(lockErr, g_entry);
				}
			} else {
				err = g_mutexErr;
				g_doneCb(err, g_entry);
			}
		}
	}
	return err;
}

int LocationDialogController::Cancel()
{
	if (g_entry != NULL && g_active == 1 &&
	    g_entry->status == SCE_LOCATION_DIALOG_STATUS_RUNNING &&
	    g_entry->step == LOCATION_STEP_SHOWING) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
		g_plugin->PageCloseAll();
	}
	g_doneCb(2, g_entry);
	return 0;
}

int LocationDialogController::Suspend()
{
	if (g_entry->step == LOCATION_STEP_SHOWING) {
		ScePafWidget_A1193AAB(g_dialogWidget, false, false);
		inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
		g_plugin->PageCloseAll();
	}
	g_doneCb(3, g_entry);
	return 0;
}

int LocationDialogController::Close()
{
	if (g_entry != NULL && g_active == 1 &&
	    g_entry->status == SCE_LOCATION_DIALOG_STATUS_RUNNING) {
		if (g_entry->step == LOCATION_STEP_SHOWING) {
			ScePafWidget_A1193AAB(g_dialogWidget, false, false);
			inputdevice::ReleaseOwnership(LOCATION_INPUT_OWNERSHIP_MASK);
			thread::CallQueue::main_thread_callqueue.Enqueue(
				"DialogClose", onDialogClose, NULL);
		}
		int err = g_mutexErr;
		if (err == 0) {
			err = sceKernelLockLwMutex(&g_mutex, 1, NULL);
			if (err == 0) {
				g_entry->result = SCE_LOCATION_DIALOG_RESULT_NONE;
				g_entry->step = LOCATION_STEP_DONE;
				g_entry->status = SCE_LOCATION_DIALOG_STATUS_IDLE;
				err = sceKernelUnlockLwMutex(&g_mutex, 1);
			}
		}
		g_doneCb(err, g_entry);
	}
	return 0;
}

int LocationDialogController::Start(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Register(onMainThreadTick, NULL);
	g_mutexErr = sceKernelCreateLwMutex(&g_mutex, "SceLocationDialogInfo", 2, 0, NULL);
	return g_mutexErr;
}

void LocationDialogController::SetPlugin(Plugin *plugin)
{
	g_plugin = plugin;
}

void LocationDialogController::Stop(Plugin *plugin)
{
	(void)plugin;
	common::MainThreadCallList::Unregister(onMainThreadTick, NULL);
	if (g_mutexErr == 0) {
		sceKernelDeleteLwMutex(&g_mutex);
		g_mutexErr = -1;
	}
	if (g_callbackId > 0)
		sceKernelDeleteCallback(g_callbackId);
	g_callbackId = -1;
}

void LocationDialogController::Exit(Plugin *plugin)
{
	(void)plugin;
	g_plugin = NULL;
}
