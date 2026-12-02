/*
 * SceAuthResetPlugin (vs0:vsh/shell/auth_reset_plugin.suprx):
 * Factory reset / authentication reset UI plugin for SceShell.
 */
#ifndef VSH_APP_SHELL_AUTH_RESET_PLUGIN_H
#define VSH_APP_SHELL_AUTH_RESET_PLUGIN_H

#include <scetypes.h>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <job/job.h>
#include <thread/thread.h>
#include <widget/core/handler.h>

/* Resource ID hashes in auth_reset_plugin.rco */
#define AUTH_RESET_PAGE_TOP		0xEBFD7CA1U
#define AUTH_RESET_BTN_CANCEL		0x22476AF5U
#define AUTH_RESET_BTN_DETAIL		0x66C5B888U
#define AUTH_RESET_PAGE_DETAIL		0x25D731E4U
#define AUTH_RESET_BTN_DETAIL_BACK	0xF542D489U
#define AUTH_RESET_BTN_CONFIRM		0x09364391U
#define AUTH_RESET_PAGE_PROGRESS	0xC1A0CA5CU
#define AUTH_RESET_WIDGET_DETAIL_PANEL	0x163DB2DFU

#define AUTH_RESET_STR_CONFIRM		0x03B30E8EU
#define AUTH_RESET_STR_COMPLETE		0x141C70C5U

#define AUTH_RESET_DIALOG_PRIORITY	27

/* SceShellUtil lock bitmasks */
#define AUTH_RESET_LOCK_MASK		0x0000071F
#define AUTH_RESET_UNLOCK_MASK		0x000007FF

/* Callback invoked when auth reset cancels (status=1) or errors (status=-1) */
typedef void (*AuthResetDoneCallback)(int status, void *userdata);

struct AuthResetPluginInterface {
	int (*open)(AuthResetDoneCallback doneCb, void *userdata);
};

class AuthResetJobQueue {
public:
	~AuthResetJobQueue();

	static AuthResetJobQueue *GetInstance();
	void Initialize();
	int Finalize();
	paf::job::JobQueue *GetQueue();

private:
	paf::common::SharedPtr<paf::job::JobQueue> m_queue;
};

class AuthResetController {
public:
	AuthResetController();
	~AuthResetController();

	void Init(paf::Plugin *plugin);
	void Start(paf::Plugin *plugin);
	void Stop(paf::Plugin *plugin);
	void Exit(paf::Plugin *plugin);

	int Open(AuthResetDoneCallback doneCb, void *userdata);
	void StartInitialize();

	void OnPageReady(int type, paf::ui::Handler *handler, paf::ui::Event *event, void *userdata);
	void OnPageCreate(int type, paf::ui::Handler *handler, paf::ui::Event *event, void *userdata);

	void ShowConfirmDialog();
	void CloseDetailPage();
	void ShowDetailPage();
	void CancelReset();

	static void OnButtonDecide(int type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userdata);
	static void OnCompleteTimer(int type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userdata);

	void InvokeDone(int status);

	AuthResetDoneCallback m_doneCb;
	void *m_doneArg;
};

/* Factory reset execution and registry error reporting (auth_reset_factory.cpp) */
int authResetDoFactoryReset(void);
void authResetPrepareFactoryReset(int powerLockResult);
int authResetNotifyRegMgrError(int error, int showRebootError);

extern "C" {
int sceKernelPowerLock(int type);
int sceKernelPowerUnlock(int type);
int scePowerCancelRequest(void);
int sceShellUtilLock(int type);
int sceShellUtilUnlock(int type);
typedef void (*SceShellUtilEventHandler)(int result, int event, int arg, void *userdata);
int sceShellUtilRegisterEventHandler(SceShellUtilEventHandler handler, void *userdata);
int SceShellUtil_636544FB(int param);
int SceShellUtil_BB54D049(int mode, uint32_t errorCode, int opt);
int sceSysmoduleLoadModule(uint16_t id);
int sceSysmoduleUnloadModule(uint16_t id);
int sceScreenShotEnable(void);
int sceScreenShotDisable(void);
}

#endif /* VSH_APP_SHELL_AUTH_RESET_PLUGIN_H */
