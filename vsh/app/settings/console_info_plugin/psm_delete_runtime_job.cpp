/*
 * SceSettings console_info_plugin — PlayStation Mobile Runtime delete job
 * (0x81037476..0x81037b2c CEX).
 */
#include <scetypes.h>
#include <plugin.h>
#include <std/string>
#include <job/job.h>
#include <thread/thread.h>
#include <kernel/modulemgr.h>
#include <ui_manager/ui_manager.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <vsh/app/shell/src/livespace_db/appinfo_sclient_g.h>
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

static inline void showPsmErrorDialog(SceInt32 err)
{
	CommonGuiMessageDialogParam param(err);
	Plugin *plugin = Plugin::Find("console_info_plugin");
	param.resourcePlugin = plugin;
	param.title.format = plugin->GetString(IDParam("", 0xC51AA4A4u));
	SceCommonGuiDialog_20B141F1(&param);
}

SceSettingsDeleteRuntimeJob::~SceSettingsDeleteRuntimeJob()
{
}

void SceSettingsDeleteRuntimeJob::onShellUtilCloseAppEvent(int result, int event, int param, void *userData)
{
	(void)param;
	if (event == 1) {
		SceSettingsDeleteRuntimeJob *self = (SceSettingsDeleteRuntimeJob *)userData;
		self->m_shellResult = result;
		self->m_shellCond->NotifyAll();
	}
}

/* 0x81037534 */
void SceSettingsDeleteRuntimeJob::onConfirmResult(SceInt32 dialogId, SceInt32 button, void *userData)
{
	SceSettingsDeleteRuntimeJob *self = (SceSettingsDeleteRuntimeJob *)userData;
	SceCommonGuiDialog_BC311DC0(dialogId);
	self->m_confirmResult = button;
	self->m_confirmCond->NotifyAll();
}

/* 0x81037476 */
SceInt32 SceSettingsDeleteRuntimeJob::showConfirmDialog(void *arg)
{
	SceSettingsDeleteRuntimeJob *self = (SceSettingsDeleteRuntimeJob *)arg;
	Plugin *plugin = Plugin::Find("console_info_plugin");
	wstring msg(plugin->GetString(self->m_confirmMsgId));
	wstring title;
	return SceCommonGuiDialog_6CE14F66(plugin, title, msg, &SceCommonGuiDialog_6CD802FC,
					   onConfirmResult, self);
}

/* 0x810378fe */
SceInt32 SceSettingsDeleteRuntimeJob::showWaitDialog(void *arg)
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
SceInt32 SceSettingsDeleteRuntimeJob::Run()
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
void SceSettingsDeleteRuntimeJob::Finish(SceInt32 result)
{
	SceCommonGuiDialog_BC311DC0(m_dialogId);
	if (result != 0)
		showPsmErrorDialog(result);
	PsMobileInfo::getInstance()->refresh();
	UIManager::reloadElement("id_psmobile_version", false);
}
