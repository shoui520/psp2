/*
 * nc_signin_plugin.cpp: embedded signin_plugin (lifecycle, controller, model,
 * privacy settings UI with ShellPopupList, NP ticket/credential/clock/privacy
 * jobs, signin_ext_plugin & sysupchk_plugin launcher), SigninExtPlugin glue
 * for the 13 signin_ext donor TUs (without module_start/module_stop), and
 * FocusShape::push_back specialization required by popup_list.cpp
 * (0x810097E0..0x8100A0E9, 0x8100AD3A..0x81011897, 0x8101665A..0x81017887).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <common/char_encoding.h>
#include <common/main_thread_call_list.h>
#include <job/job.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_scene.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <common_gui_dialog/common_gui_dialog.h>
#include <popup_list.h>
#include <sysupchk.h>
#include "signin_ext_internal.h"
#include "nc_common.h"

using namespace paf;
using namespace paf::thread;

/* Out-of-line specialization required by donor TU vsh/app/shell/popup_list.cpp */
namespace paf {
template <>
__attribute__((noinline))
int vector<ui::FocusShape, allocator<ui::FocusShape> >::push_back(const ui::FocusShape &val)
{
	int result;

	if (count + 1 <= limit || (result = reserve(limit + 10)) != 0) {
		PAF_PLACEMENT_NEW_COPY(&ptr[count], ui::FocusShape, val);
		result = ++count;
	}
	return result;
}
} /* namespace paf */

/* =========================================================================
 * SigninExtPlugin singleton & callbacks (from signin_ext_module.cpp,
 * omitting module_start/module_stop so it links inside libcdlg_netcheck)
 * ========================================================================= */

SigninExtPlugin *SigninExtPlugin::s_instance = NULL;

void SigninExtSetParam(Plugin::InitParam2 *param)
{
	SigninExtRegisterWidgetFactory();
	param->draw_priority = 100;
	param->graphics_flag = 6;
}

void SigninExtInit(Plugin *plugin)
{
	SigninExtPlugin::Create(plugin);
}

void SigninExtStart(Plugin *plugin)
{
	(void)plugin;
	SigninExtPlugin::StartInstance();
}

void SigninExtStop(Plugin *plugin)
{
	(void)plugin;
	SigninExtPlugin::StopInstance();
}

void SigninExtExit(Plugin *plugin)
{
	(void)plugin;
	SigninExtPlugin::Destroy();
	SigninExtUnregisterWidgetFactory();
}

SigninExtPlugin::~SigninExtPlugin()
{
}

void SigninExtPlugin::Create(Plugin *plugin)
{
	s_instance = new SigninExtPlugin(plugin);
	SigninExtJobQueueInit();
	SigninExtImageManagerCreate(NULL);
}

void SigninExtPlugin::Destroy(void)
{
	if (s_instance != NULL) {
		Mutex *mutex = &s_instance->m_mutex;
		mutex->Lock();
		mutex->Unlock();
	}
	SigninExtImageManagerDestroy();
	SigninExtJobQueueTerm();
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

void SigninExtPlugin::OnAppFinished(int32_t result, void *userData)
{
	(void)userData;
	if (m_app != NULL) {
		delete m_app;
		m_app = NULL;
	}
	if (result > 0)
		result = -3;
	m_plugin->Notify(result);
	m_mutex.Unlock();
}

void SigninExtPlugin::Start(void)
{
	m_mutex.Lock();
	m_app = new SigninExtApp();
	if (m_app != NULL) {
		Callback1<int32_t> *cb = new MemberCallback1<SigninExtPlugin, int32_t>(
			this, &SigninExtPlugin::OnAppFinished);
		m_app->Start(cb);
	} else {
		m_plugin->Notify(-3);
		m_mutex.Unlock();
	}
}

void SigninExtPlugin::StartInstance(void)
{
	if (s_instance != NULL)
		s_instance->Start();
}

void SigninExtPlugin::StopInstance(void)
{
	if (s_instance != NULL && s_instance->m_app != NULL)
		s_instance->m_app->Abort();
}

/* =========================================================================
 * Embedded signin_plugin implementation
 * ========================================================================= */

namespace nc_dlg {

/* signin_plugin RCO resource hashes */
#define SIGNIN_PAGE_PASSWORD_ONLY   0x94BD448CU
#define SIGNIN_PAGE_ID_AND_PASSWORD 0x7B1F0719U
#define SIGNIN_PAGE_PRIVACY         0x80592EF9U
#define SIGNIN_PAGE_WAITING         0xC3440204U

#define SIGNIN_WIDGET_SUBMIT_BTN    0xF69F5A90U
#define SIGNIN_WIDGET_PW_BOX        0xB11F3B75U
#define SIGNIN_WIDGET_ID_BOX        0x9F4810C7U
#define SIGNIN_WIDGET_SCROLL        0x0F2E5672U
#define SIGNIN_WIDGET_PRIV_TITLE    0x46A7E2B4U
#define SIGNIN_WIDGET_PRIV_OK_BTN   0x6E44C4CCU
#define SIGNIN_WIDGET_WAIT_VIEW     0x3F07FBACU

#define SIGNIN_MSG_ID_PLACEHOLDER   0xB459CB1FU
#define SIGNIN_MSG_WAIT_DIALOG      0xE788934EU
#define SIGNIN_MSG_PRIV_FRIEND_HDR  0x8BD5C915U
#define SIGNIN_MSG_PRIV_ACT_HDR     0x42D4AD0EU

#define SIGNIN_PRIV_OPT_ANYONE      0xF040449EU /* 99 */
#define SIGNIN_PRIV_OPT_FOF         0x48E362B4U /* 20 */
#define SIGNIN_PRIV_OPT_FRIENDS     0x73F2AF03U /* 10 */
#define SIGNIN_PRIV_OPT_NOONE       0xAEE0B551U /* 1 */

static const IDParam s_privacyOptIds[4] = {
	IDParam("", SIGNIN_PRIV_OPT_ANYONE),
	IDParam("", SIGNIN_PRIV_OPT_FOF),
	IDParam("", SIGNIN_PRIV_OPT_FRIENDS),
	IDParam("", SIGNIN_PRIV_OPT_NOONE)
};

static const int s_privacyOptValues[4] = { 99, 20, 10, 1 };

static Plugin *s_signinPlugin = NULL;

static Plugin *getSigninPlugin()
{
	return s_signinPlugin;
}

static const wchar_t *getSigninString(const IDParam &id)
{
	if (s_signinPlugin == NULL)
		return L"";
	const wchar_t *s = s_signinPlugin->GetString(id);
	return (s != NULL) ? s : L"";
}

static void closeSigninGuiDialog(int dialogId)
{
	if (dialogId >= 0)
		SceCommonGuiDialog_BC311DC0(dialogId);
}

static int openSigninWaitDialog(const IDParam &msgId, CommonGuiDialogFunction fn, void *arg)
{
	const wchar_t *str = getSigninString(msgId);
	paf::wstring text(str);
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(s_signinPlugin, empty, text,
					   &SceCommonGuiDialog_EF7F04DD, fn, arg);
}

static int openSigninErrorDialog(int errorCode, CommonGuiDialogHandler *handler)
{
	CommonGuiMessageDialogParam param(errorCode);
	if (errorCode == 0)
		param.defaultButton = 0;
	return SceCommonGuiDialog_A6422883(s_signinPlugin, &param, handler, NULL);
}

/* =========================================================================
 * SigninJobQueueMgr (0x8100DDEE..0x8100DF8F)
 * ========================================================================= */

class SigninJobQueueMgr {
public:
	SigninJobQueueMgr()
	{
		m_queues[0] = NULL;
		m_queues[1] = NULL;
		m_queues[2] = NULL;
	}

	virtual ~SigninJobQueueMgr()
	{
		for (int i = 0; i < 3; ++i) {
			if (m_queues[i] != NULL) {
				m_queues[i]->CancelAllItems();
				m_queues[i]->WaitEmpty();
				delete m_queues[i];
				m_queues[i] = NULL;
			}
		}
	}

	void Init()
	{
		job::JobQueue::Option opt;
		opt.priority = 0x10000100;
		opt.stackSize = 0x4000;
		opt.numThreads = 1;
		m_queues[0] = new job::JobQueue("SceSigninRootJobQueue", &opt);
		m_queues[1] = new job::JobQueue("SceSigninDefaultJobQueue", &opt);
		m_queues[2] = new job::JobQueue("SceSigninNpJobQueue", &opt);
	}

	job::JobQueue *GetQueue(int idx)
	{
		return m_queues[idx];
	}

	static SigninJobQueueMgr *Create()
	{
		if (s_mgr == NULL)
			s_mgr = new SigninJobQueueMgr();
		return s_mgr;
	}

	static void Destroy()
	{
		if (s_mgr != NULL) {
			delete s_mgr;
			s_mgr = NULL;
		}
	}

	static SigninJobQueueMgr *Instance() { return s_mgr; }

private:
	job::JobQueue *m_queues[3];
	static SigninJobQueueMgr *s_mgr;
};

SigninJobQueueMgr *SigninJobQueueMgr::s_mgr = NULL;

/* =========================================================================
 * NP & Privacy Jobs (0x810166F2..0x810170D0)
 * ========================================================================= */

typedef void (*SigninJobCb)(int result, void *arg);

class NpGetTicketJob : public job::JobItem {
public:
	NpGetTicketJob(SigninJobCb cb, void *arg)
		: job::JobItem("NpGetTicketJob", NULL),
		  m_cb(cb),
		  m_arg(arg),
		  m_reqHandle(-1),
		  m_canceled(false)
	{
	}

	virtual ~NpGetTicketJob()
	{
		if (m_reqHandle >= 0) {
			SceNpManager_80036A44(m_reqHandle);
			m_reqHandle = -1;
		}
	}

	int Init()
	{
		int h = SceNpManager_8D7981D4();
		if (h >= 0)
			m_reqHandle = h;
		return h;
	}

	virtual int32_t Run()
	{
		int outRes = 0;
		return SceNpManager_7CE94530(m_reqHandle, 0, &outRes);
	}

	virtual void Finish(int32_t result)
	{
		if (m_reqHandle >= 0)
			SceNpManager_80036A44(m_reqHandle);
		if (m_cb != NULL)
			m_cb(result, m_arg);
		m_reqHandle = -1;
		m_canceled = false;
	}

	void AbortJob()
	{
		if (m_reqHandle >= 0) {
			SceNpManager_29C9B8A5(m_reqHandle, 0);
			Cancel();
			m_canceled = true;
		}
	}

private:
	SigninJobCb m_cb;
	void *m_arg;
	int m_reqHandle;
	bool m_canceled;
};

class NpValidateCredentialJob : public job::JobItem {
public:
	NpValidateCredentialJob(SigninJobCb cb, const char *loginId, const char *password,
				void *arg)
		: job::JobItem("NpValidateCredentialJob", NULL),
		  m_cb(cb),
		  m_arg(arg),
		  m_reqHandle(-1),
		  m_canceled(false)
	{
		sce_paf_memset(m_loginId, 0, sizeof(m_loginId));
		sce_paf_memset(m_password, 0, sizeof(m_password));
		if (loginId != NULL)
			sce_paf_strncpy(m_loginId, loginId, sizeof(m_loginId) - 1);
		if (password != NULL)
			sce_paf_strncpy(m_password, password, sizeof(m_password) - 1);
	}

	virtual ~NpValidateCredentialJob()
	{
		if (m_reqHandle >= 0) {
			SceNpManager_80036A44(m_reqHandle);
			m_reqHandle = -1;
		}
	}

	int Init()
	{
		int h = SceNpManager_8D7981D4();
		if (h >= 0)
			m_reqHandle = h;
		return h;
	}

	virtual int32_t Run()
	{
		return SceNpManager_63EF4853(m_reqHandle, m_loginId, m_password);
	}

	virtual void Finish(int32_t result)
	{
		if (m_reqHandle >= 0)
			SceNpManager_80036A44(m_reqHandle);
		if (m_cb != NULL)
			m_cb(result, m_arg);
		m_reqHandle = -1;
		m_canceled = false;
	}

	void AbortJob()
	{
		if (m_reqHandle >= 0) {
			SceNpManager_29C9B8A5(m_reqHandle, 0);
			Cancel();
			m_canceled = true;
		}
	}

private:
	SigninJobCb m_cb;
	void *m_arg;
	int m_reqHandle;
	bool m_canceled;
	char m_loginId[68];
	char m_password[36];
};

class NpUpdateSecureClockJob : public job::JobItem {
public:
	NpUpdateSecureClockJob(SigninJobCb cb, void *arg)
		: job::JobItem("NpUpdateSecureClockJob", NULL),
		  m_cb(cb),
		  m_arg(arg),
		  m_reqHandle(-1),
		  m_canceled(false)
	{
	}

	virtual ~NpUpdateSecureClockJob()
	{
		if (m_reqHandle >= 0) {
			SceNpManager_80036A44(m_reqHandle);
			m_reqHandle = -1;
		}
	}

	int Init()
	{
		int ret = SceNpManager_27112D01();
		if (ret == 0) {
			ret = SceNpManager_F35CC917(&m_reqHandle, 96);
			if (ret != 0)
				SceNpManager_FAEA7A73();
		}
		return ret;
	}

	virtual int32_t Run()
	{
		int status = 0;
		while (!IsCanceled()) {
			status = SceNpManager_D1D191FB(m_reqHandle);
			if (static_cast<unsigned int>(status) > 1u)
				break;
			Sleep(100);
		}
		return status;
	}

	virtual void Finish(int32_t result)
	{
		int outStatus = 0;
		if (result >= 0) {
			SceNpManager_96534006(m_reqHandle, &outStatus);
			if (outStatus >= 0) {
				outStatus = SceNpManager_FAEA7A73();
			} else {
				SceNpManager_FAEA7A73();
				if (IsCanceled())
					outStatus = 0;
			}
			if (m_cb != NULL)
				m_cb(outStatus, m_arg);
		} else {
			SceNpManager_FAEA7A73();
			if (m_cb != NULL)
				m_cb(result, m_arg);
		}
		m_reqHandle = -1;
	}

	void AbortJob()
	{
		if (m_reqHandle >= 0) {
			SceNpManager_EB16514C(m_reqHandle);
			Cancel();
		}
	}

private:
	SigninJobCb m_cb;
	void *m_arg;
	int m_reqHandle;
	bool m_canceled;
};

class FriendListPrivacyJobItem : public job::JobItem {
public:
	FriendListPrivacyJobItem(bool isSet, int level, SigninJobCb cb, void *arg)
		: job::JobItem("FriendListPrivacyJobItem", NULL),
		  m_isSet(isSet),
		  m_level(level),
		  m_cb(cb),
		  m_arg(arg),
		  m_ctxId(-1)
	{
	}

	virtual ~FriendListPrivacyJobItem() {}

	virtual int32_t Run()
	{
		int ctx = -1;
		int ret = SceNpFriendPrivacyLevel_553802EA(&ctx);
		if (ret < 0)
			return ret;
		m_ctxId = ctx;
		if (m_isSet) {
			ret = SceNpFriendPrivacyLevel_FC331519(ctx, m_level);
		} else {
			int outLvl = 0;
			ret = SceNpFriendPrivacyLevel_0FCF5624(ctx, &outLvl);
			if (ret == 0)
				ret = outLvl;
		}
		SceNpFriendPrivacyLevel_0DBE63D7(ctx);
		m_ctxId = -1;
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (m_cb != NULL)
			m_cb(result, m_arg);
	}

	void AbortJob()
	{
		if (m_ctxId >= 0)
			SceNpFriendPrivacyLevel_75AD3F62(m_ctxId);
	}

private:
	bool m_isSet;
	int m_level;
	SigninJobCb m_cb;
	void *m_arg;
	int m_ctxId;
};

class ActivityPrivacyJobItem : public job::JobItem {
public:
	ActivityPrivacyJobItem(bool isSet, int level, SigninJobCb cb, void *arg)
		: job::JobItem("ActivityPrivacyJobItem", NULL),
		  m_isSet(isSet),
		  m_level(level),
		  m_cb(cb),
		  m_arg(arg),
		  m_ctxId(-1)
	{
	}

	virtual ~ActivityPrivacyJobItem() {}

	virtual int32_t Run()
	{
		int ctx = -1;
		int ret = SceNpActivityNet_F8049E41(&ctx);
		if (ret < 0)
			return ret;
		m_ctxId = ctx;
		ret = SceNpActivityNet_BE4CC2D1(ctx, 1);
		if (ret >= 0) {
			if (m_isSet) {
				ret = SceNpActivityNet_42CFC0DE(ctx, 0, m_level);
			} else {
				int outLvl = 0;
				ret = SceNpActivityNet_48B5F8B3(ctx, 0, &outLvl);
				if (ret == 0)
					ret = outLvl;
			}
			SceNpActivityNet_F3586055(ctx);
		}
		SceNpActivityNet_72346DA7(ctx);
		m_ctxId = -1;
		return ret;
	}

	virtual void Finish(int32_t result)
	{
		if (m_cb != NULL)
			m_cb(result, m_arg);
	}

	void AbortJob()
	{
		if (m_ctxId >= 0)
			SceNpActivityNet_35B49CA4(m_ctxId);
	}

private:
	bool m_isSet;
	int m_level;
	SigninJobCb m_cb;
	void *m_arg;
	int m_ctxId;
};

/* =========================================================================
 * SigninModel & SigninPrivacyModel (0x8100DD24..0x8100DDEB, 0x81017820..0x81017887)
 * ========================================================================= */

class SigninModel {
public:
	SigninModel() : m_passwordOnly(0) {}
	~SigninModel() {}

	void SetLoginId(const paf::wstring &id) { m_loginId = id; }
	void ClearLoginId() { m_loginId.clear(); }
	paf::wstring GetLoginId() const { return m_loginId; }

	void SetPassword(const paf::wstring &pw) { m_password = pw; }
	void ClearPassword() { m_password.clear(); }
	paf::wstring GetPassword() const { return m_password; }

	paf::wstring m_loginId;
	paf::wstring m_password;
	int m_passwordOnly;
};

class SigninPrivacyModel {
public:
	SigninPrivacyModel()
		: m_friendPrivacyLevel(0),
		  m_activityPrivacyLevel(0),
		  m_privacyConfigured(false)
	{
	}

	~SigninPrivacyModel() {}

	void MarkConfigured() { m_privacyConfigured = true; }
	bool IsConfigured() const { return m_privacyConfigured; }

	int GetFriendPrivacyLevel() const { return m_friendPrivacyLevel; }
	void SetFriendPrivacyLevel(int lvl) { m_friendPrivacyLevel = lvl; }

	int GetActivityPrivacyLevel() const { return m_activityPrivacyLevel; }
	void SetActivityPrivacyLevel(int lvl) { m_activityPrivacyLevel = lvl; }

private:
	int m_friendPrivacyLevel;
	int m_activityPrivacyLevel;
	bool m_privacyConfigured;
};

/* =========================================================================
 * SigninSubPluginMgr: launches signin_ext_plugin & sysupchk_plugin
 * (0x810170D0..0x81017820)
 * ========================================================================= */

class SigninSubPluginMgr {
public:
	SigninSubPluginMgr()
		: m_signinExtLoaded(false),
		  m_sysupchkLoaded(false),
		  m_cb(NULL),
		  m_arg(NULL)
	{
	}

	~SigninSubPluginMgr()
	{
		UnloadAll();
	}

	void LaunchSigninExt(SigninJobCb cb, void *arg)
	{
		m_cb = cb;
		m_arg = arg;
		Plugin::InitParam initParam;
		initParam.name = "signin_ext_plugin";
		initParam.caller_name = "signin_plugin";
		initParam.resource_file = "vs0:data/external/cdlg/signin_ext_plugin.rco";
		initParam.set_param_func = SigninExtSetParam;
		initParam.init_func = SigninExtInit;
		initParam.start_func = SigninExtStart;
		initParam.stop_func = SigninExtStop;
		initParam.exit_func = SigninExtExit;
		initParam.notify_callback = OnSigninExtNotify;
		initParam.param = this;
		m_signinExtLoaded = true;
		Plugin::LoadAsync(initParam, NULL, 0);
	}

	void LaunchSysUpChk(SigninJobCb cb, void *arg)
	{
		m_cb = cb;
		m_arg = arg;
		ShellSysupchkParam param;
		param.caller = "signin_plugin";
		param.callback = OnSysUpChkNotify;
		param.arg = this;
		param.checkMode = 2;
		param.dialogMode = 4;
		param.launchMode = 1;

		ShellSysupchkInitParam initParam;
		initParam.SetParam(param);
		m_sysupchkLoaded = true;
		initParam.Load(NULL, 0);
	}

	void UnloadAll()
	{
		if (m_signinExtLoaded && Plugin::Find("signin_ext_plugin") != NULL)
			Plugin::UnloadAsync("signin_ext_plugin", NULL, false);
		m_signinExtLoaded = false;

		if (m_sysupchkLoaded && Plugin::Find("sysupchk_plugin") != NULL)
			Plugin::UnloadAsync("sysupchk_plugin", NULL, false);
		m_sysupchkLoaded = false;
	}

private:
	static void OnSigninExtNotify(int result, void *arg)
	{
		SigninSubPluginMgr *self = (SigninSubPluginMgr *)arg;
		if (self == NULL)
			return;
		self->m_signinExtLoaded = false;
		if (Plugin::Find("signin_ext_plugin") != NULL)
			Plugin::UnloadAsync("signin_ext_plugin", NULL, false);
		if (self->m_cb != NULL) {
			SigninJobCb cb = self->m_cb;
			self->m_cb = NULL;
			cb(result, self->m_arg);
		}
	}

	static void OnSysUpChkNotify(int result, void *arg)
	{
		SigninSubPluginMgr *self = (SigninSubPluginMgr *)arg;
		if (self == NULL)
			return;
		self->m_sysupchkLoaded = false;
		if (Plugin::Find("sysupchk_plugin") != NULL)
			Plugin::UnloadAsync("sysupchk_plugin", NULL, false);
		if (self->m_cb != NULL) {
			SigninJobCb cb = self->m_cb;
			self->m_cb = NULL;
			cb(result, self->m_arg);
		}
	}

	bool m_signinExtLoaded;
	bool m_sysupchkLoaded;
	SigninJobCb m_cb;
	void *m_arg;
};

/* =========================================================================
 * SigninNpManager: wraps all 7 NP/Privacy async jobs & status polling
 * (0x8100DF90..0x8100EBD3)
 * ========================================================================= */

class SigninNpManager {
public:
	SigninNpManager()
		: m_ticketJob(NULL),
		  m_credJob(NULL),
		  m_clockJob(NULL),
		  m_friendSetJob(NULL),
		  m_actSetJob(NULL),
		  m_friendGetJob(NULL),
		  m_actGetJob(NULL),
		  m_pollCb(NULL),
		  m_pollArg(NULL)
	{
	}

	~SigninNpManager()
	{
		CancelAll();
	}

	void CancelAll()
	{
		common::MainThreadCallList::Unregister(OnPollSigninState, this);
		m_pollCb = NULL;
		m_pollArg = NULL;
		if (m_ticketJob != NULL) {
			m_ticketJob->AbortJob();
			m_ticketJob = NULL;
		}
		if (m_credJob != NULL) {
			m_credJob->AbortJob();
			m_credJob = NULL;
		}
		if (m_clockJob != NULL) {
			m_clockJob->AbortJob();
			m_clockJob = NULL;
		}
		if (m_friendSetJob != NULL) {
			m_friendSetJob->AbortJob();
			m_friendSetJob = NULL;
		}
		if (m_actSetJob != NULL) {
			m_actSetJob->AbortJob();
			m_actSetJob = NULL;
		}
		if (m_friendGetJob != NULL) {
			m_friendGetJob->AbortJob();
			m_friendGetJob = NULL;
		}
		if (m_actGetJob != NULL) {
			m_actGetJob->AbortJob();
			m_actGetJob = NULL;
		}
	}

	int StartGetTicket(SigninJobCb cb, void *arg)
	{
		m_ticketJob = new NpGetTicketJob(cb, arg);
		if (m_ticketJob == NULL)
			return -1;
		int err = m_ticketJob->Init();
		if (err < 0) {
			delete m_ticketJob;
			m_ticketJob = NULL;
			return err;
		}
		common::SharedPtr<job::JobItem> item(m_ticketJob);
		return SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(item);
	}

	int StartValidateCredential(const char *loginId, const char *password,
				    SigninJobCb cb, void *arg)
	{
		m_credJob = new NpValidateCredentialJob(cb, loginId, password, arg);
		if (m_credJob == NULL)
			return -1;
		int err = m_credJob->Init();
		if (err < 0) {
			delete m_credJob;
			m_credJob = NULL;
			return err;
		}
		common::SharedPtr<job::JobItem> item(m_credJob);
		return SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(item);
	}

	int StartUpdateSecureClock(SigninJobCb cb, void *arg)
	{
		m_clockJob = new NpUpdateSecureClockJob(cb, arg);
		if (m_clockJob == NULL)
			return -1;
		int err = m_clockJob->Init();
		if (err < 0) {
			delete m_clockJob;
			m_clockJob = NULL;
			return err;
		}
		common::SharedPtr<job::JobItem> item(m_clockJob);
		return SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(item);
	}

	int StartSetFriendPrivacy(int level, SigninJobCb cb, void *arg)
	{
		m_friendSetJob = new FriendListPrivacyJobItem(true, level, cb, arg);
		if (m_friendSetJob == NULL)
			return -1;
		common::SharedPtr<job::JobItem> item(m_friendSetJob);
		return SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(item);
	}

	int StartSetActivityPrivacy(int level, SigninJobCb cb, void *arg)
	{
		m_actSetJob = new ActivityPrivacyJobItem(true, level, cb, arg);
		if (m_actSetJob == NULL)
			return -1;
		common::SharedPtr<job::JobItem> item(m_actSetJob);
		return SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(item);
	}

	int StartGetFriendPrivacy(SigninJobCb cb, void *arg)
	{
		m_friendGetJob = new FriendListPrivacyJobItem(false, 0, cb, arg);
		if (m_friendGetJob == NULL)
			return -1;
		common::SharedPtr<job::JobItem> item(m_friendGetJob);
		return SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(item);
	}

	int StartGetActivityPrivacy(SigninJobCb cb, void *arg)
	{
		m_actGetJob = new ActivityPrivacyJobItem(false, 0, cb, arg);
		if (m_actGetJob == NULL)
			return -1;
		common::SharedPtr<job::JobItem> item(m_actGetJob);
		return SigninJobQueueMgr::Instance()->GetQueue(2)->Enqueue(item);
	}

	void StartPollingSigninState(SigninJobCb cb, void *arg)
	{
		m_pollCb = cb;
		m_pollArg = arg;
		common::MainThreadCallList::Register(OnPollSigninState, this);
	}

	static int QueryNpSigninReady()
	{
		int state = 0;
		if (GetNpSigninState(&state) != 0)
			return -1;
		int status = CheckNpStatus();
		if (status == 1 && (state == 2 || state == 3))
			return 0;
		return (status == 0) ? 1 : 2;
	}

	static bool IsNpStateOnline()
	{
		int state = 0;
		return (GetNpSigninState(&state) == 0 && (state == 2 || state == 3));
	}

private:
	static void OnPollSigninState(void *arg)
	{
		SigninNpManager *self = (SigninNpManager *)arg;
		if (self == NULL)
			return;
		int res = QueryNpSigninReady();
		if (res == 0 || res == 1) {
			common::MainThreadCallList::Unregister(OnPollSigninState, self);
			if (self->m_pollCb != NULL)
				self->m_pollCb(res, self->m_pollArg);
		}
	}

	NpGetTicketJob *m_ticketJob;
	NpValidateCredentialJob *m_credJob;
	NpUpdateSecureClockJob *m_clockJob;
	FriendListPrivacyJobItem *m_friendSetJob;
	ActivityPrivacyJobItem *m_actSetJob;
	FriendListPrivacyJobItem *m_friendGetJob;
	ActivityPrivacyJobItem *m_actGetJob;
	SigninJobCb m_pollCb;
	void *m_pollArg;
};

/* =========================================================================
 * SigninUi (0x8100EBD4..0x81011897)
 * ========================================================================= */

typedef void (*SigninUiActionCb)(int action, void *arg);

class SigninUi {
public:
	SigninUi(SigninModel *model, SigninPrivacyModel *privModel)
		: m_actionCb(NULL),
		  m_model(model),
		  m_privModel(privModel),
		  m_actionArg(NULL),
		  m_errDialogId(-1),
		  m_waitDialogId(-1),
		  m_selectedActivityLvl(0),
		  m_selectedFriendLvl(0),
		  m_signinPage(NULL),
		  m_friendPrivText(NULL),
		  m_actPrivText(NULL),
		  m_submitBtn(NULL),
		  m_waitWidget(NULL),
		  m_idBox(NULL),
		  m_pwBox(NULL)
	{
	}

	~SigninUi()
	{
		CloseAll();
	}

	void SetActionCallback(SigninUiActionCb cb, void *arg)
	{
		m_actionCb = cb;
		m_actionArg = arg;
	}

	void CloseAll()
	{
		CloseErrorDialog();
		CloseWaitDialog();
		CloseSigninPage();
		ClosePrivacyPage();
		CloseWaitingPage();
	}

	void SetButtonEnabled(bool enable, ui::ButtonBase *btn)
	{
		if (btn == NULL)
			return;
		btn->Show(0xFF, NULL, NULL, 0.0f);
		if (enable)
			btn->Enable(0);
		else
			btn->Disable(0);
	}

	void UpdateSubmitButtonState()
	{
		if (m_submitBtn == NULL || m_model == NULL)
			return;
		bool ready = false;
		if (m_model->m_passwordOnly != 0) {
			ready = !m_model->GetPassword().empty();
		} else {
			ready = !m_model->GetLoginId().empty() && !m_model->GetPassword().empty();
		}
		SetButtonEnabled(ready, m_submitBtn);
	}

	void OpenSigninPage()
	{
		if (m_signinPage != NULL)
			return;

		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin == NULL)
			return;

		Plugin::PageOpenParam param;
		param.overwrite_draw_priority = 79;
		if (m_model->m_passwordOnly != 0) {
			IDParam pageId("", SIGNIN_PAGE_PASSWORD_ONLY);
			m_signinPage = plugin->PageOpen(pageId, param);
		} else {
			if (s_signinPlugin != NULL)
				s_signinPlugin->Notify(4);
			IDParam pageId("", SIGNIN_PAGE_ID_AND_PASSWORD);
			m_signinPage = plugin->PageOpen(pageId, param);
		}

		if (m_signinPage != NULL) {
			IDParam btnId("", SIGNIN_WIDGET_SUBMIT_BTN);
			ui::Widget *bw = m_signinPage->FindChild(btnId, 0);
			if (bw != NULL && bw->IsInherit(ui::Button::TypeName()))
				m_submitBtn = (ui::ButtonBase *)bw;

			IDParam pwId("", SIGNIN_WIDGET_PW_BOX);
			ui::Widget *pw = m_signinPage->FindChild(pwId, 0);
			if (pw != NULL && pw->IsInherit(ui::TextBox::TypeName()))
				m_pwBox = (ui::TextBox *)pw;

			if (m_model->m_passwordOnly == 0) {
				IDParam idBoxId("", SIGNIN_WIDGET_ID_BOX);
				ui::Widget *iw = m_signinPage->FindChild(idBoxId, 0);
				if (iw != NULL && iw->IsInherit(ui::TextBox::TypeName()))
					m_idBox = (ui::TextBox *)iw;
				if (m_idBox != NULL)
					SetupIdTextBox(m_idBox);
			}
			if (m_pwBox != NULL)
				SetupPasswordTextBox(m_pwBox);

			IDParam scrollId("", SIGNIN_WIDGET_SCROLL);
			ui::Widget *sw = m_signinPage->FindChild(scrollId, 0);
			(void)sw;
		}
		UpdateSubmitButtonState();
	}

	void CloseSigninPage()
	{
		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin != NULL && m_signinPage != NULL) {
			Plugin::PageCloseParam closeParam;
			IDParam pageId("", m_model->m_passwordOnly != 0
					       ? SIGNIN_PAGE_PASSWORD_ONLY
					       : SIGNIN_PAGE_ID_AND_PASSWORD);
			plugin->PageClose(pageId, closeParam);
			m_signinPage = NULL;
		}
		m_submitBtn = NULL;
		m_idBox = NULL;
		m_pwBox = NULL;
	}

	void OpenPrivacyPage()
	{
		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin == NULL)
			return;
		Plugin::PageOpenParam param;
		param.overwrite_draw_priority = 80;
		IDParam pageId("", SIGNIN_PAGE_PRIVACY);
		ui::Scene *page = plugin->PageOpen(pageId, param);
		if (page != NULL) {
			IDParam okId("", SIGNIN_WIDGET_PRIV_OK_BTN);
			ui::Widget *bw = page->FindChild(okId, 0);
			if (bw != NULL && bw->IsInherit(ui::Button::TypeName()))
				m_submitBtn = (ui::ButtonBase *)bw;
		}
		if (m_submitBtn != NULL) {
			bool ready = (m_selectedFriendLvl > 0 && m_selectedActivityLvl > 0);
			SetButtonEnabled(ready, m_submitBtn);
		}
	}

	void ClosePrivacyPage()
	{
		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin != NULL) {
			IDParam pageId("", SIGNIN_PAGE_PRIVACY);
			if (plugin->PageRoot(pageId) != NULL) {
				Plugin::PageCloseParam closeParam;
				plugin->PageClose(pageId, closeParam);
			}
		}
		m_submitBtn = NULL;
	}

	void OpenPrivacyPopup(bool isActivity)
	{
		ShellPopupListParam param(0, getSigninPlugin());
		IDParam hdrId("", isActivity ? SIGNIN_MSG_PRIV_ACT_HDR : SIGNIN_MSG_PRIV_FRIEND_HDR);
		param.title = getSigninString(hdrId);
		param.SetCloseCallback(isActivity ? OnActivityPopupClosed : OnFriendPopupClosed, this);
		param.padding[0] = 50.0f;
		param.padding[1] = 50.0f;
		param.minSize[0] = 760.0f;
		param.minSize[1] = 420.0f;
		param.maxSize[0] = 760.0f;
		param.maxSize[1] = 420.0f;

		paf::vector<paf::wstring> texts;
		for (int i = 0; i < 4; ++i)
			texts.push_back(paf::wstring(getSigninString(s_privacyOptIds[i])));
		param.texts = texts;
		shellPopupListOpen(&param, 0, 0);
	}

	void OpenWaitDialog()
	{
		IDParam msgId("", SIGNIN_MSG_WAIT_DIALOG);
		m_waitDialogId = openSigninWaitDialog(msgId, OnWaitDialogButton, this);
	}

	void CloseWaitDialog()
	{
		if (m_waitDialogId >= 0) {
			closeSigninGuiDialog(m_waitDialogId);
			m_waitDialogId = -1;
		}
	}

	void OpenErrorDialog(int errorCode)
	{
		SigninErrHandler *handler = new SigninErrHandler(this);
		m_errDialogId = openSigninErrorDialog(errorCode, handler);
	}

	void CloseErrorDialog()
	{
		if (m_errDialogId >= 0) {
			closeSigninGuiDialog(m_errDialogId);
			m_errDialogId = -1;
		}
	}

	void OpenWaitingPage()
	{
		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin == NULL)
			return;
		Plugin::PageOpenParam param;
		param.overwrite_draw_priority = 80;
		IDParam pageId("", SIGNIN_PAGE_WAITING);
		ui::Scene *page = plugin->PageOpen(pageId, param);
		if (page != NULL) {
			IDParam wId("", SIGNIN_WIDGET_WAIT_VIEW);
			m_waitWidget = page->FindChild(wId, 0);
		}
	}

	void CloseWaitingPage()
	{
		Plugin *plugin = Plugin::Find("signin_plugin");
		if (plugin != NULL) {
			IDParam pageId("", SIGNIN_PAGE_WAITING);
			if (plugin->PageRoot(pageId) != NULL) {
				Plugin::PageCloseParam closeParam;
				plugin->PageClose(pageId, closeParam);
			}
			m_waitWidget = NULL;
		}
	}

	void NotifyPluginState(int state)
	{
		if (s_signinPlugin != NULL)
			s_signinPlugin->Notify(state);
	}

	void EndActiveTextEdit()
	{
		if (m_idBox != NULL && m_idBox->IsEditing())
			m_idBox->EndEdit();
		else if (m_pwBox != NULL && m_pwBox->IsEditing())
			m_pwBox->EndEdit();
	}

private:
	class SigninErrHandler : public CommonGuiDialogHandler {
	public:
		explicit SigninErrHandler(SigninUi *ui) : m_ui(ui) {}
		virtual ~SigninErrHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button)
		{
			(void)value;
			(void)button;
			if (m_ui != NULL) {
				closeSigninGuiDialog(m_ui->m_errDialogId);
				m_ui->m_errDialogId = -1;
				if (m_ui->m_actionCb != NULL)
					m_ui->m_actionCb(2, m_ui->m_actionArg);
			}
		}
	private:
		SigninUi *m_ui;
	};

	void SetupIdTextBox(ui::TextBox *box)
	{
		ui::TextBox::ImeParam imeParam;
		imeParam.type = 4;
		box->SetImeParam(imeParam);
		paf::wstring cur = m_model->GetLoginId();
		if (!cur.empty()) {
			box->SetString(cur);
		} else {
			IDParam phId("", SIGNIN_MSG_ID_PLACEHOLDER);
			paf::wstring ph(getSigninString(phId));
			box->SetString(ph);
		}
		ui::EventCBListener *cb = new ui::EventCBListener(OnIdTextChanged, this);
		box->AddEventListener(0x10000008, cb, NULL);
	}

	void SetupPasswordTextBox(ui::TextBox *box)
	{
		ui::TextBox::ImeParam imeParam;
		imeParam.type = 1;
		box->SetImeParam(imeParam);
		paf::wstring cur = m_model->GetPassword();
		if (!cur.empty())
			box->SetString(cur);
		ui::EventCBListener *cb = new ui::EventCBListener(OnPwTextChanged, this);
		box->AddEventListener(0x10000008, cb, NULL);
	}

	static void OnIdTextChanged(int32_t evId, ui::Handler *handler, ui::Event *ev, void *arg)
	{
		(void)evId;
		(void)ev;
		SigninUi *self = (SigninUi *)arg;
		ui::TextBox *box = (ui::TextBox *)handler;
		if (self != NULL && box != NULL) {
			paf::wstring text;
			box->GetString(text);
			self->m_model->SetLoginId(text);
			self->UpdateSubmitButtonState();
		}
	}

	static void OnPwTextChanged(int32_t evId, ui::Handler *handler, ui::Event *ev, void *arg)
	{
		(void)evId;
		(void)ev;
		SigninUi *self = (SigninUi *)arg;
		ui::TextBox *box = (ui::TextBox *)handler;
		if (self != NULL && box != NULL) {
			paf::wstring text;
			box->GetString(text);
			self->m_model->SetPassword(text);
			self->UpdateSubmitButtonState();
		}
	}

	static void OnFriendPopupClosed(int idx, void *arg)
	{
		SigninUi *self = (SigninUi *)arg;
		if (self != NULL && idx >= 0 && idx < 4) {
			self->m_selectedFriendLvl = s_privacyOptValues[idx];
			if (self->m_friendPrivText != NULL) {
				paf::wstring text(getSigninString(s_privacyOptIds[idx]));
				self->m_friendPrivText->SetString(text);
				self->m_friendPrivText->SetSelectionMode(false);
				ScePafWidget_10E22E5A(static_cast<ui::TextBox *>(self->m_friendPrivText), 0);
			}
			if (self->m_submitBtn != NULL) {
				bool ready = (self->m_selectedFriendLvl > 0 &&
					      self->m_selectedActivityLvl > 0);
				self->SetButtonEnabled(ready, self->m_submitBtn);
			}
		}
	}

	static void OnActivityPopupClosed(int idx, void *arg)
	{
		SigninUi *self = (SigninUi *)arg;
		if (self != NULL && idx >= 0 && idx < 4) {
			self->m_selectedActivityLvl = s_privacyOptValues[idx];
			if (self->m_actPrivText != NULL) {
				paf::wstring text(getSigninString(s_privacyOptIds[idx]));
				self->m_actPrivText->SetString(text);
				self->m_actPrivText->SetSelectionMode(false);
				ScePafWidget_10E22E5A(static_cast<ui::TextBox *>(self->m_actPrivText), 0);
			}
			if (self->m_submitBtn != NULL) {
				bool ready = (self->m_selectedFriendLvl > 0 &&
					      self->m_selectedActivityLvl > 0);
				self->SetButtonEnabled(ready, self->m_submitBtn);
			}
		}
	}

	static void OnWaitDialogButton(SceInt32 value, SceInt32 button, void *arg)
	{
		(void)value;
		(void)button;
		SigninUi *self = (SigninUi *)arg;
		if (self != NULL && self->m_actionCb != NULL)
			self->m_actionCb(2, self->m_actionArg);
	}

	SigninUiActionCb m_actionCb;
	SigninModel *m_model;
	SigninPrivacyModel *m_privModel;
	void *m_actionArg;
	int m_errDialogId;
	int m_waitDialogId;
	int m_selectedActivityLvl;
	int m_selectedFriendLvl;
	ui::Widget *m_signinPage;
	ui::Text *m_friendPrivText;
	ui::Text *m_actPrivText;
	ui::ButtonBase *m_submitBtn;
	ui::Widget *m_waitWidget;
	ui::TextBox *m_idBox;
	ui::TextBox *m_pwBox;
};

/* =========================================================================
 * SigninController (0x8100ADA0..0x8100DD23)
 * ========================================================================= */

class SigninController {
public:
	SigninController()
		: m_ui(NULL),
		  m_model(NULL),
		  m_privModel(NULL),
		  m_npMgr(NULL),
		  m_subMgr(NULL),
		  m_doneCb(NULL),
		  m_doneWithPwCb(NULL),
		  m_userArg(NULL),
		  m_state(0),
		  m_result(0),
		  m_active(false),
		  m_canceled(false)
	{
	}

	~SigninController()
	{
		Cancel();
		delete m_ui;
		delete m_model;
		delete m_privModel;
		delete m_npMgr;
		delete m_subMgr;
	}

	int Start(void *param, void (*cb)(int, void *),
		  void (*cbWithPw)(int, const char *, void *), void *arg)
	{
		(void)param;
		m_doneCb = cb;
		m_doneWithPwCb = cbWithPw;
		m_userArg = arg;
		m_active = true;
		m_canceled = false;

		m_model = new SigninModel();
		m_privModel = new SigninPrivacyModel();
		m_npMgr = new SigninNpManager();
		m_subMgr = new SigninSubPluginMgr();
		m_ui = new SigninUi(m_model, m_privModel);
		m_ui->SetActionCallback(OnUiAction, this);

		int status = SigninNpManager::QueryNpSigninReady();
		if (status == 0) {
			Finish(0);
			return 0;
		}
		if (status == 2) {
			m_ui->NotifyPluginState(1);
			m_npMgr->StartPollingSigninState(OnSigninPollDone, this);
			return 0;
		}

		m_ui->OpenSigninPage();
		return 0;
	}

	void Cancel()
	{
		if (m_canceled)
			return;
		m_canceled = true;
		if (m_subMgr != NULL)
			m_subMgr->UnloadAll();
		if (m_npMgr != NULL)
			m_npMgr->CancelAll();
		if (m_ui != NULL)
			m_ui->CloseAll();
	}

private:
	void Finish(int result)
	{
		m_result = result;
		Cancel();
		if (m_model != NULL && m_model->m_passwordOnly != 0 && m_doneWithPwCb != NULL) {
			paf::wstring pwW = m_model->GetPassword();
			paf::string pwUtf8;
			common::Utf16ToUtf8(pwW.c_str(), &pwUtf8);
			m_doneWithPwCb(m_result, pwUtf8.c_str(), m_userArg);
		} else if (m_doneCb != NULL) {
			m_doneCb(m_result, m_userArg);
		}
	}

	static void OnSigninPollDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result == 1) {
			self->m_ui->NotifyPluginState(2);
			self->m_result = NC_ERR_NP_OFFLINE;
			self->m_ui->OpenErrorDialog(NC_ERR_NP_OFFLINE);
		} else {
			self->Finish(0);
		}
	}

	static void OnSigninExtDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result == NC_ERR_SIGNIN_USER_CANCEL || result == NC_ERR_SIGNIN_EXT_CANCELED)
			return;
		if (result >= 0) {
			self->m_privModel->MarkConfigured();
			self->BeginPrivacyCheck();
		} else {
			self->Finish(0);
		}
	}

	static void OnSysupchkDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result < 0)
			self->m_ui->OpenErrorDialog(result);
		else
			self->Finish(result);
	}

	static void OnUiAction(int action, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (action == 0) {
			if (self->m_state == 4) {
				self->m_ui->OpenPrivacyPopup(false);
				return;
			}
			if (self->m_state == 5) {
				self->m_ui->OpenPrivacyPopup(true);
				return;
			}
			if (self->m_state == 6) {
				self->m_ui->OpenWaitDialog();
				self->m_npMgr->StartSetFriendPrivacy(
					self->m_privModel->GetFriendPrivacyLevel(),
					OnFriendPrivacySetDone, self);
				return;
			}
			paf::wstring idW = self->m_model->GetLoginId();
			paf::wstring pwW = self->m_model->GetPassword();
			paf::string idUtf8;
			paf::string pwUtf8;
			common::Utf16ToUtf8(idW.c_str(), &idUtf8);
			common::Utf16ToUtf8(pwW.c_str(), &pwUtf8);
			self->m_ui->OpenWaitDialog();
			self->m_npMgr->StartValidateCredential(idUtf8.c_str(), pwUtf8.c_str(),
							       OnCredentialValidated, self);
		} else if (action == 1 || action == 2) {
			if (self->m_result == (int)0x80550508u || self->m_result == (int)0x80550441u) {
				self->m_ui->OpenSigninPage();
				return;
			}
			if (self->m_result == (int)0x80550421u) {
				self->m_subMgr->LaunchSigninExt(OnSigninExtDone, self);
				return;
			}
			self->Finish(NC_ERR_SIGNIN_USER_CANCEL);
		}
	}

	void HandleNpAuthError(int result)
	{
		m_result = result;
		switch (result) {
		case (int)0x80251002u:
		case (int)0x80550414u:
			m_subMgr->LaunchSysUpChk(OnSysupchkDone, this);
			break;
		case (int)0x80550412u:
			m_subMgr->LaunchSigninExt(OnSigninExtDone, this);
			break;
		case (int)0x80550433u:
			m_subMgr->LaunchSigninExt(OnSigninExtDone, this);
			break;
		default:
			m_ui->OpenErrorDialog(result);
			break;
		}
	}

	void BeginPrivacyCheck()
	{
		if (m_privModel != NULL && m_privModel->IsConfigured()) {
			Finish(0);
			return;
		}
		m_ui->OpenWaitDialog();
		m_npMgr->StartGetFriendPrivacy(OnFriendPrivacyGetDone, this);
	}

	static void OnCredentialValidated(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result < 0) {
			self->m_ui->CloseWaitDialog();
			self->HandleNpAuthError(result);
			return;
		}
		self->m_npMgr->StartUpdateSecureClock(OnSecureClockDone, self);
	}

	static void OnSecureClockDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result < 0) {
			self->m_ui->CloseWaitDialog();
			self->HandleNpAuthError(result);
			return;
		}
		self->m_npMgr->StartGetTicket(OnGetTicketDone, self);
	}

	static void OnGetTicketDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		self->m_ui->CloseWaitDialog();
		if (result < 0) {
			self->HandleNpAuthError(result);
			return;
		}
		self->BeginPrivacyCheck();
	}

	static void OnFriendPrivacyGetDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result == (int)0x80558903u || result == NC_ERR_SIGNIN_EXT_CANCELED)
			return;
		if (result < 0) {
			self->m_ui->CloseWaitDialog();
			self->m_ui->OpenErrorDialog(result);
			return;
		}
		self->m_privModel->SetFriendPrivacyLevel(result);
		self->m_npMgr->StartGetActivityPrivacy(OnActivityPrivacyGetDone, self);
	}

	static void OnActivityPrivacyGetDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result == (int)0x80558903u || result == NC_ERR_SIGNIN_EXT_CANCELED)
			return;
		self->m_ui->CloseWaitDialog();
		if (result == (int)0x80558A6Fu)
			result = 0;
		if (result < 0) {
			self->Finish(0);
			return;
		}
		self->m_privModel->SetActivityPrivacyLevel(result);
		self->m_state = 4;
		self->m_ui->OpenPrivacyPage();
	}

	static void OnFriendPrivacySetDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		if (result < 0) {
			self->m_ui->CloseWaitDialog();
			self->m_ui->OpenErrorDialog(result);
			return;
		}
		self->m_npMgr->StartSetActivityPrivacy(
			self->m_privModel->GetActivityPrivacyLevel(),
			OnActivityPrivacySetDone, self);
	}

	static void OnActivityPrivacySetDone(int result, void *arg)
	{
		SigninController *self = (SigninController *)arg;
		if (self == NULL || self->m_canceled)
			return;
		self->m_ui->CloseWaitDialog();
		if (result < 0) {
			self->m_ui->OpenErrorDialog(result);
			return;
		}
		self->m_privModel->MarkConfigured();
		self->Finish(0);
	}

	SigninUi *m_ui;
	SigninModel *m_model;
	SigninPrivacyModel *m_privModel;
	SigninNpManager *m_npMgr;
	SigninSubPluginMgr *m_subMgr;
	void (*m_doneCb)(int, void *);
	void (*m_doneWithPwCb)(int, const char *, void *);
	void *m_userArg;
	int m_state;
	int m_result;
	bool m_active;
	bool m_canceled;
};

static SigninController *s_signinCtrl = NULL;

static int signinStartEntry(void *param, void (*cb)(int, void *),
			    void (*cbWithPw)(int, const char *, void *), void *arg)
{
	if (s_signinCtrl == NULL)
		s_signinCtrl = new SigninController();
	return s_signinCtrl->Start(param, cb, cbWithPw, arg);
}

static void signinCancelEntry()
{
	if (s_signinCtrl != NULL)
		s_signinCtrl->Cancel();
}

static SigninPluginInterface s_signinIface = {
	signinStartEntry,
	signinCancelEntry
};

void SigninPluginSetParam(Plugin::InitParam2 *param)
{
	(void)param;
}

static void onSigninWidgetInitEvent(SceInt32 eventId, ui::Handler *handler,
				    ui::Event *ev, void *userData)
{
	(void)eventId;
	(void)handler;
	(void)ev;
	(void)userData;
}

void SigninPluginInit(Plugin *plugin)
{
	s_signinPlugin = plugin;
	SigninJobQueueMgr::Create();
	SigninJobQueueMgr::Instance()->Init();
	if (plugin != NULL) {
		plugin->SetInterface(1, &s_signinIface);
		static const InitEventFunctionEntry s_initHandlers[] = {
			{ IDParam("", 0x7B1F0719u), onSigninWidgetInitEvent },
			{ IDParam("", 0x9F4810C7u), onSigninWidgetInitEvent },
			{ IDParam("", 0x296161A4u), onSigninWidgetInitEvent },
			{ IDParam("", 0xB11F3B75u), onSigninWidgetInitEvent },
			{ IDParam("", 0xF69F5A90u), onSigninWidgetInitEvent },
			{ IDParam("", 0x0F2E5672u), onSigninWidgetInitEvent },
			{ IDParam("", 0x5BE19AAFu), onSigninWidgetInitEvent },
			{ IDParam("", 0x0C0DF16Du), onSigninWidgetInitEvent },
			{ IDParam("", 0u), NULL }
		};
		plugin->SetInitEventHandler(s_initHandlers);
	}
}

void SigninPluginStart(Plugin *plugin)
{
	(void)plugin;
}

void SigninPluginStop(Plugin *plugin)
{
	(void)plugin;
	if (s_signinCtrl != NULL)
		s_signinCtrl->Cancel();
}

void SigninPluginExit(Plugin *plugin)
{
	(void)plugin;
	if (s_signinCtrl != NULL) {
		delete s_signinCtrl;
		s_signinCtrl = NULL;
	}
	SigninJobQueueMgr::Destroy();
	s_signinPlugin = NULL;
}

} /* namespace nc_dlg */
