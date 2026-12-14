/*
 * SceAuthResetPlugin: UI controller, CommonGuiDialog handlers,
 * background factory-reset job, and singleton job queue.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/new>
#include <plugin.h>
#include <job/job.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "auth_reset_plugin.h"

using namespace paf;

#define SCE_SYSMODULE_SCREEN_SHOT	0x001D
#define AUTH_RESET_CB_BTN_DECIDE	0x10000008

namespace {

class ConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	ConfirmDialogHandler()
	{
	}

	virtual ~ConfirmDialogHandler()
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		switch (button) {
		case 4: {
			Plugin *plugin = Plugin::Find("auth_reset_plugin");
			Plugin::PageOpenParam openParam;
			ui::Widget *page = plugin->PageOpen(IDParam(AUTH_RESET_PAGE_PROGRESS), openParam);
			if (page == NULL)
				return;
			break;
		}
		case 3:
		default:
			break;
		}
		SceCommonGuiDialog_BC311DC0(dialogId);
	}
};

class CompleteDialogHandler : public CommonGuiDialogHandler {
public:
	explicit CompleteDialogHandler(AuthResetController *controller)
		: m_controller(controller)
	{
	}

	virtual ~CompleteDialogHandler()
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)dialogId;
		if (button == 2) {
			scePowerCancelRequest();
			sceKernelPowerUnlock(0);
			sceShellUtilUnlock(AUTH_RESET_UNLOCK_MASK);
			SceShellUtil_636544FB(0);
		}
	}

private:
	AuthResetController *m_controller;
};

class ErrorDialogHandler : public CommonGuiDialogHandler {
public:
	explicit ErrorDialogHandler(AuthResetController *controller)
		: m_controller(controller)
	{
	}

	virtual ~ErrorDialogHandler()
	{
	}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		(void)dialogId;
		(void)button;
		scePowerCancelRequest();
		sceKernelPowerUnlock(0);
		sceShellUtilUnlock(AUTH_RESET_UNLOCK_MASK);
		sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
		sceScreenShotEnable();
		sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);

		Plugin *plugin = Plugin::Find("auth_reset_plugin");
		plugin->PageCloseAll();
		m_controller->InvokeDone(-1);
	}

private:
	AuthResetController *m_controller;
};

class AuthResetInitializeJob : public job::JobItem {
public:
	explicit AuthResetInitializeJob(AuthResetController *controller)
		: job::JobItem("SceAuthResetInitializeThread", NULL),
		  m_controller(controller),
		  m_mutex("SceAuthResetShellUtilMutex", 0),
		  m_cond(m_mutex, "SceAuthResetShellUtilCond", 0),
		  m_lockResult(0)
	{
	}

	virtual ~AuthResetInitializeJob()
	{
	}

	virtual int Run()
	{
		m_mutex.Lock();
		sceShellUtilRegisterEventHandler(OnShellUtilEvent, this);
		sceShellUtilLock(AUTH_RESET_LOCK_MASK);
		m_cond.Wait(0);
		sceShellUtilRegisterEventHandler(NULL, NULL);
		if (m_lockResult != 0) {
			m_mutex.Unlock();
			return m_lockResult;
		}
		m_mutex.Unlock();

		sceSysmoduleLoadModule(SCE_SYSMODULE_SCREEN_SHOT);
		sceScreenShotDisable();
		sceSysmoduleUnloadModule(SCE_SYSMODULE_SCREEN_SHOT);
		return authResetDoFactoryReset();
	}

	virtual void Finish(int result)
	{
		if (IsCanceled())
			return;

		if (result == 0) {
			Plugin *plugin = Plugin::Find("auth_reset_plugin");
			if (plugin != NULL) {
				CommonGuiLayoutDialogParam param;
				param.resourcePlugin = plugin;
				param.text = plugin->GetString(IDParam(AUTH_RESET_STR_COMPLETE));
				param.layout = SceCommonGuiDialog_AF75CA6D;
				param.priority = AUTH_RESET_DIALOG_PRIORITY;
				param.handler = new CompleteDialogHandler(m_controller);
				SceCommonGuiDialog_CCFCD9A6(&param);

				ui::Widget *root = plugin->PageRoot(IDParam(AUTH_RESET_PAGE_PROGRESS));
				ui::EventListener *listener =
					new ui::EventCBListener(AuthResetController::OnCompleteTimer, m_controller);
				root->SetTimerListener(0x01000000, 3000.0f, listener);
			}
		} else if (m_lockResult != 0) {
			CommonGuiMessageDialogParam param;
			param.type = result;
			param.resourcePlugin = Plugin::Find("auth_reset_plugin");
			param.handler = new ErrorDialogHandler(m_controller);
			param.priority = AUTH_RESET_DIALOG_PRIORITY;
			SceCommonGuiDialog_20B141F1(&param);
		} else {
			Plugin *plugin = Plugin::Find("auth_reset_plugin");
			plugin->PageCloseAll();
			sceShellUtilRegisterEventHandler(OnShellUtilEvent, this);
			sceShellUtilUnlock(AUTH_RESET_UNLOCK_MASK);
			scePowerCancelRequest();
			sceKernelPowerUnlock(0);
		}
	}

	static void OnShellUtilEvent(int result, int event, int arg, void *userdata)
	{
		(void)arg;
		AuthResetInitializeJob *self = static_cast<AuthResetInitializeJob *>(userdata);
		if (self == NULL)
			return;
		if (event == 1) {
			self->m_mutex.Lock();
			self->m_lockResult = result;
			self->m_cond.NotifyAll();
			self->m_mutex.Unlock();
		} else if (event == 2) {
			SceShellUtil_BB54D049(5, 0, 0);
		}
	}

private:
	AuthResetController *m_controller;
	thread::Mutex m_mutex;
	thread::Cond m_cond;
	SceInt32 m_lockResult;
};

} /* namespace */

AuthResetController::AuthResetController()
	: m_doneCb(NULL), m_doneArg(NULL)
{
}

AuthResetController::~AuthResetController()
{
}

void AuthResetController::Init(Plugin *plugin)
{
	(void)plugin;
	AuthResetJobQueue::GetInstance()->Initialize();
}

void AuthResetController::Start(Plugin *plugin)
{
	(void)plugin;
}

void AuthResetController::Stop(Plugin *plugin)
{
	(void)plugin;
}

void AuthResetController::Exit(Plugin *plugin)
{
	(void)plugin;
	AuthResetJobQueue::GetInstance()->Finalize();
}

int AuthResetController::Open(AuthResetDoneCallback doneCb, void *userdata)
{
	m_doneCb = doneCb;
	m_doneArg = userdata;

	Plugin *plugin = Plugin::Find("auth_reset_plugin");
	Plugin::PageOpenParam openParam;
	ui::Widget *page = plugin->PageOpen(IDParam(AUTH_RESET_PAGE_TOP), openParam);
	return (page != NULL) ? 0 : -1;
}

void AuthResetController::StartInitialize()
{
	int lockRet = sceKernelPowerLock(0);
	authResetPrepareFactoryReset(lockRet);

	common::SharedPtr<job::JobItem> jobItem(new AuthResetInitializeJob(this));
	AuthResetJobQueue::GetInstance()->GetQueue()->Enqueue(jobItem);
}

void AuthResetController::OnPageReady(int type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)event;
	(void)userdata;
	ui::Widget *widget = static_cast<ui::Widget *>(handler);
	if (widget->m_name.GetIDHash() == AUTH_RESET_PAGE_PROGRESS)
		StartInitialize();
}

void AuthResetController::OnPageCreate(int type, ui::Handler *handler, ui::Event *event, void *userdata)
{
	(void)type;
	(void)event;
	(void)userdata;
	ui::Widget *widget = static_cast<ui::Widget *>(handler);
	uint32_t idHash = widget->m_name.GetIDHash();

	switch (idHash) {
	case AUTH_RESET_BTN_DETAIL_BACK:
		widget->AddEventListener(AUTH_RESET_CB_BTN_DECIDE,
					 new ui::EventCBListener(OnButtonDecide, this), false);
		break;
	case AUTH_RESET_BTN_DETAIL:
		widget->AddEventListener(AUTH_RESET_CB_BTN_DECIDE,
					 new ui::EventCBListener(OnButtonDecide, this), false);
		break;
	case AUTH_RESET_BTN_CANCEL:
		widget->AddEventListener(AUTH_RESET_CB_BTN_DECIDE,
					 new ui::EventCBListener(OnButtonDecide, this), false);
		break;
	case AUTH_RESET_BTN_CONFIRM:
		widget->AddEventListener(AUTH_RESET_CB_BTN_DECIDE,
					 new ui::EventCBListener(OnButtonDecide, this), false);
		break;
	default:
		break;
	}
}

void AuthResetController::ShowConfirmDialog()
{
	Plugin *plugin = Plugin::Find("auth_reset_plugin");
	CommonGuiLayoutDialogParam param;

	param.resourcePlugin = plugin;
	param.text = plugin->GetString(IDParam(AUTH_RESET_STR_CONFIRM));
	param.layout = SceCommonGuiDialog_6CD802FC;
	param.priority = AUTH_RESET_DIALOG_PRIORITY;
	param.handler = new ConfirmDialogHandler();
	SceCommonGuiDialog_CCFCD9A6(&param);
}

void AuthResetController::CloseDetailPage()
{
	Plugin *plugin = Plugin::Find("auth_reset_plugin");

	plugin->PageClose(IDParam(AUTH_RESET_PAGE_DETAIL), Plugin::PageCloseParam());
}

void AuthResetController::ShowDetailPage()
{
	Plugin *plugin = Plugin::Find("auth_reset_plugin");
	Plugin::PageOpenParam openParam;
	ui::Widget *page = plugin->PageOpen(IDParam(AUTH_RESET_PAGE_DETAIL), openParam);

	if (page != NULL) {
		ui::Widget *panel = page->FindChild(IDParam(AUTH_RESET_WIDGET_DETAIL_PANEL), 0);
		if (panel != NULL)
			ScePafWidget_42C5A4D4(panel, 0, 0);
	}
}

void AuthResetController::CancelReset()
{
	Plugin *plugin = Plugin::Find("auth_reset_plugin");

	plugin->PageClose(IDParam(AUTH_RESET_PAGE_TOP), Plugin::PageCloseParam());
	InvokeDone(1);
}

void AuthResetController::InvokeDone(int status)
{
	if (m_doneCb != NULL) {
		m_doneCb(status, m_doneArg);
		m_doneCb = NULL;
		m_doneArg = NULL;
	}
}

void AuthResetController::OnButtonDecide(int type, ui::Handler *handler,
					 ui::Event *event, void *userdata)
{
	(void)type;
	(void)event;
	AuthResetController *self = static_cast<AuthResetController *>(userdata);
	ui::Widget *widget = static_cast<ui::Widget *>(handler);

	switch (widget->m_name.GetIDHash()) {
	case AUTH_RESET_BTN_CONFIRM:
		self->ShowConfirmDialog();
		break;
	case AUTH_RESET_BTN_CANCEL:
		self->CancelReset();
		break;
	case AUTH_RESET_BTN_DETAIL:
		self->ShowDetailPage();
		break;
	case AUTH_RESET_BTN_DETAIL_BACK:
		self->CloseDetailPage();
		break;
	default:
		break;
	}
}

void AuthResetController::OnCompleteTimer(int type, ui::Handler *handler,
					  ui::Event *event, void *userdata)
{
	(void)type;
	(void)handler;
	(void)event;
	if (userdata != NULL) {
		scePowerCancelRequest();
		sceKernelPowerUnlock(0);
		sceShellUtilUnlock(AUTH_RESET_UNLOCK_MASK);
		SceShellUtil_636544FB(0);
	}
}
