/*
 * nc_signin_internal.h: internal classes, helpers, and NP/privacy job
 * declarations for the embedded signin_plugin inside libcdlg_netcheck.suprx
 * (0x810097E0..0x8100A0DF, 0x8100ADA0..0x81011897, 0x8101665A..0x81017887).
 */
#ifndef NETCHECK_DIALOG_NC_SIGNIN_INTERNAL_H
#define NETCHECK_DIALOG_NC_SIGNIN_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/using_vectormath/v4.h>
#include <common/shared_ptr.h>
#include <common/encoded_string.h>
#include <common/main_thread_call_list.h>
#include <job/job.h>
#include <thread/thread.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_button.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <popup_list.h>
#include <sysupchk.h>
#include "signin_ext_internal.h"
#include "nc_common.h"

namespace nc_dlg {

/* signin_plugin RCO resource hashes */
#define SIGNIN_PAGE_PASSWORD_ONLY   0x94BD448CU
#define SIGNIN_PAGE_ID_AND_PASSWORD 0x7B1F0719U
#define SIGNIN_PAGE_PRIVACY         0x80592EF9U
#define SIGNIN_PAGE_WAITING         0xC3440204U

#define SIGNIN_WIDGET_ID_BOX        0x9F4810C7U
#define SIGNIN_WIDGET_ID_TEXT       0x296161A4U
#define SIGNIN_WIDGET_PW_BOX        0xB11F3B75U
#define SIGNIN_WIDGET_SIGNIN_BTN    0xF69F5A90U
#define SIGNIN_WIDGET_CANCEL_BTN    0x0F2E5672U
#define SIGNIN_WIDGET_FORGOT_BTN    0x5BE19AAFU
#define SIGNIN_WIDGET_PRIV_FRIEND   0x46A7E2B4U
#define SIGNIN_WIDGET_PRIV_ACTIVITY 0x0C0DF16DU
#define SIGNIN_WIDGET_PRIV_OK_BTN   0x6E44C4CCU
#define SIGNIN_WIDGET_PRIV_CANCEL   0xF3731547U
#define SIGNIN_WIDGET_WAIT_VIEW     0x3F07FBACU

#define SIGNIN_MSG_ID_PLACEHOLDER   0xB459CB1FU
#define SIGNIN_MSG_WAIT_DIALOG      0xE788934EU
#define SIGNIN_MSG_PRIV_FRIEND_HDR  0x8BD5C915U
#define SIGNIN_MSG_PRIV_ACT_HDR     0x42D4AD0EU

#define SIGNIN_PRIV_OPT_ANYONE      0xF040449EU /* 99 */
#define SIGNIN_PRIV_OPT_FOF         0x48E362B4U /* 20 */
#define SIGNIN_PRIV_OPT_FRIENDS     0x73F2AF03U /* 10 */
#define SIGNIN_PRIV_OPT_NOONE       0xAEE0B551U /* 1 */

#define SIGNIN_TIMER_ID             0x01000001

typedef void (*SigninJobCb)(int result, void *arg);
typedef void (*SigninDoneCb)(int result, void *arg);
typedef void (*SigninDoneWithPwCb)(int result, const char *password, void *arg);

/* Value-passed credential structs matching SceNpLoginId / SceNpPassword */
struct SigninLoginId {
	char data[68];
};

struct SigninPassword {
	char data[36];
};

/* Plugin & dialog helpers (nc_signin_plugin.cpp: 0x81009ED0..0x8100A0DF) */
void setSigninPlugin(paf::Plugin *plugin);
void clearSigninPlugin();
paf::Plugin *getSigninPlugin();
const wchar_t *getSigninString(const paf::IDParam &id);
void closeSigninGuiDialog(int dialogId);
int openSigninWaitDialog(const paf::IDParam &msgId, CommonGuiDialogFunction fn, void *arg);
int openSigninErrorDialog(int errorCode, CommonGuiDialogHandler *handler,
			  CommonGuiMessageDialogOpenHandler *openHandler);

/* Thin SceNpManager wrappers (nc_signin_jobs.cpp: 0x8101665A..0x810166ED) */
int signinNpGetAccountInfo(void *loginId, void *password);
int signinNpCreateRequest();
int signinNpDeleteRequest(int reqHandle);
int signinNpAbortRequest(int reqHandle, int flags);
int signinNpGetTicket(int reqHandle, int flags, int *outRes);
int signinNpIsTicketAvailable();
int signinNpValidateCredential(int reqHandle, const char *loginId, const char *password);
int signinNpIsSignedIn();
int signinNpSignOut();
int signinNpGetPrivacyFlags(int *outFlags);
int signinNpSetPrivacyFlags(int flags);
int signinNpGetOnlineState(int *outState);
int signinNpClockInit();
int signinNpClockTerm();
int signinNpClockCreateRequest(int *outHandle, int flags);
int signinNpClockPollStatus(int reqHandle);
int signinNpClockAbortRequest(int reqHandle);
int signinNpClockGetResult(int reqHandle, int *outStatus);

/* Forward declarations */
class SigninUi;
class SigninData;
class SigninPrivacyModel;
class SigninNpManager;
class SigninSubPluginMgr;

/* =========================================================================
 * SigninData (28 bytes, nc_signin_ctrl.cpp: 0x8100DD24..0x8100DDEB)
 * ========================================================================= */
class SigninData {
public:
	SigninData();
	~SigninData();

	void SetLoginId(const paf::wstring &id);
	void ClearLoginId();
	paf::wstring GetLoginId() const;

	void SetPassword(const paf::wstring &pw);
	void ClearPassword();
	paf::wstring GetPassword() const;

	paf::wstring m_loginId;
	paf::wstring m_password;
	int m_isPasswordOnly;
};

/* =========================================================================
 * SigninJobQueueMgr (16 bytes, nc_signin_ctrl.cpp: 0x8100DDEE..0x8100DF8F)
 * ========================================================================= */
class SigninJobQueueMgr {
public:
	virtual ~SigninJobQueueMgr();

	static int Create();
	static void Destroy();
	static SigninJobQueueMgr *Instance();

	paf::job::JobQueue *GetQueue(int idx);
	void Init();

private:
	__attribute__((always_inline)) SigninJobQueueMgr()
	{
		m_queues[0] = NULL;
		m_queues[1] = NULL;
		m_queues[2] = NULL;
	}

	paf::job::JobQueue *m_queues[3];
	static SigninJobQueueMgr *s_instance;
};

/* =========================================================================
 * NP & Privacy Jobs (nc_signin_jobs.cpp: 0x810166F2..0x810170CF)
 * ========================================================================= */
class NpGetTicketJob : public paf::job::JobItem {
public:
	NpGetTicketJob(SigninJobCb cb, void *arg);
	virtual ~NpGetTicketJob();

	virtual void Cancel();
	int Init();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	int m_reqHandle;        /* +28 */
	SigninJobCb m_cb;       /* +32 */
	bool m_canceled;        /* +36 */
	void *m_arg;            /* +40 */
};

class NpValidateCredentialJob : public paf::job::JobItem {
public:
	NpValidateCredentialJob(SigninJobCb cb, SigninLoginId loginId,
				SigninPassword password, void *arg);
	virtual ~NpValidateCredentialJob();

	virtual void Cancel();
	int Init();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	int m_reqHandle;            /* +28 */
	SigninLoginId m_loginId;    /* +32..+99 */
	SigninPassword m_password;  /* +100..+135 */
	SigninJobCb m_cb;           /* +136 */
	bool m_canceled;            /* +140 */
	void *m_arg;                /* +144 */
};

class NpUpdateSecureClockJob : public paf::job::JobItem {
public:
	NpUpdateSecureClockJob(SigninJobCb cb, void *arg);
	virtual ~NpUpdateSecureClockJob();

	virtual void Cancel();
	int Init();
	virtual int32_t Run();
	virtual void Finish(int32_t result);

private:
	SigninJobCb m_cb;       /* +28 */
	int m_reqHandle;        /* +32 */
	void *m_arg;            /* +36 */
};

class FriendListPrivacyJobBase : public paf::job::JobItem {
public:
	virtual ~FriendListPrivacyJobBase()
	{
		if (m_cb != NULL)
			m_cb = NULL;
		if (m_arg != NULL)
			m_arg = NULL;
	}

	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual int32_t Execute() { return 0; }

protected:
	FriendListPrivacyJobBase(const char *name, SigninJobCb cb, void *arg)
		: paf::job::JobItem(name, NULL),
		  m_ctxId(-1),
		  m_cb(cb),
		  m_canceled(false),
		  m_arg(arg)
	{
	}

	int m_ctxId;            /* +28 */
	SigninJobCb m_cb;       /* +32 */
	bool m_canceled;        /* +36 */
	void *m_arg;            /* +40 */
};

class GetFriendListPrivacyJob : public FriendListPrivacyJobBase {
public:
	GetFriendListPrivacyJob(SigninJobCb cb, void *arg);
	virtual ~GetFriendListPrivacyJob();

	virtual void Finish(int32_t result);
	virtual int32_t Execute();

private:
	int m_level;            /* +44 */
};

class SetFriendListPrivacyJob : public FriendListPrivacyJobBase {
public:
	SetFriendListPrivacyJob(int level, SigninJobCb cb, void *arg);
	virtual ~SetFriendListPrivacyJob();

	virtual int32_t Execute();

private:
	int m_level;            /* +44 */
};

class ActivityPrivacyJobBase : public paf::job::JobItem {
public:
	virtual ~ActivityPrivacyJobBase()
	{
		if (m_cb != NULL)
			m_cb = NULL;
		if (m_arg != NULL)
			m_arg = NULL;
	}

	virtual void Cancel();
	virtual int32_t Run();
	virtual void Finish(int32_t result);
	virtual int32_t Execute() { return 0; }

protected:
	ActivityPrivacyJobBase(const char *name, SigninJobCb cb, void *arg)
		: paf::job::JobItem(name, NULL),
		  m_ctxId(0),
		  m_cb(cb),
		  m_arg(arg),
		  m_started(false),
		  m_canceled(false)
	{
	}

	int m_ctxId;            /* +28 */
	SigninJobCb m_cb;       /* +32 */
	void *m_arg;            /* +36 */
	bool m_started;         /* +40 */
	bool m_canceled;        /* +41 */
};

class GetActivityPrivacyJob : public ActivityPrivacyJobBase {
public:
	GetActivityPrivacyJob(SigninJobCb cb, void *arg);
	virtual ~GetActivityPrivacyJob();

	virtual void Finish(int32_t result);
	virtual int32_t Execute();

private:
	int m_level;            /* +44 */
};

class SetActivityPrivacyJob : public ActivityPrivacyJobBase {
public:
	SetActivityPrivacyJob(int level, SigninJobCb cb, void *arg);
	virtual ~SetActivityPrivacyJob();

	virtual int32_t Execute();

private:
	int m_level;            /* +44 */
};

/* =========================================================================
 * SigninSubPluginMgr (220 bytes, nc_signin_jobs.cpp: 0x810170D0..0x81017803)
 * ========================================================================= */
class SigninSubPluginMgr {
public:
	SigninSubPluginMgr();
	~SigninSubPluginMgr();

	void LaunchSigninExt(int extMode);
	void LaunchSysUpChk(int reqMode, bool isPreCheck);
	int StartSubPlugin(int reqMode, SceInt16 cleared1, bool isPreCheck,
			   const paf::wstring &loginId, const paf::wstring &password,
			   SigninJobCb cb, void *arg);
	void UnloadCurrent();
	int AbortSysUpChk();
	int GetCurrentState();

	const wchar_t *GetReturnedLoginId() const { return m_loginIdBuf; }
	const wchar_t *GetReturnedPassword() const { return m_passwordBuf; }

private:
	static void OnSigninExtNotify(int result, void *arg);
	static void OnSysUpChkLoaded(paf::Plugin *plugin);
	static void OnSigninExtLoaded(paf::Plugin *plugin);
	static void OnSubPluginUnloaded(void *arg);
	static void OnSysUpChkNotify(int result, void *arg);
	static void OnSysUpChkPreCheckNotify(int result, void *arg);

	int m_reqMode;              /* +0 */
	int m_result;               /* +4 */
	int m_signinExtState;       /* +8 */
	int m_sysUpChkState;        /* +12 */
	SceInt16 m_cleared1;        /* +16 */
	bool m_isPreCheck;          /* +18 */
	wchar_t m_loginIdBuf[64];   /* +20..+147 */
	wchar_t m_passwordBuf[32];  /* +148..+211 */
	SigninJobCb m_cb;           /* +212 */
	void *m_arg;                /* +216 */
};

/* =========================================================================
 * SigninPrivacyModel (16 bytes, nc_signin_jobs.cpp: 0x81017804..0x81017887)
 * ========================================================================= */
class SigninPrivacyModel {
public:
	SigninPrivacyModel();
	~SigninPrivacyModel();

	int LoadSavedFlags();
	void SetFriendPrivacyLevel(int lvl);
	int GetFriendPrivacyLevel() const;
	void UpdateFriendPrivacyLevel(int lvl);
	void SetActivityPrivacyLevel(int lvl);
	int GetActivityPrivacyLevel() const;
	void UpdateActivityPrivacyLevel(int lvl);
	bool IsConfigured() const;
	int MarkConfigured();

	bool IsFriendDirty() const { return m_friendDirty; }
	bool IsActivityDirty() const { return m_activityDirty; }

private:
	int m_friendLevel;      /* +0 */
	int m_activityLevel;    /* +4 */
	bool m_friendDirty;     /* +8 */
	bool m_activityDirty;   /* +9 */
	int m_savedFlags;       /* +12 */
};

/* =========================================================================
 * SigninNpManager (120 bytes, nc_signin_ctrl.cpp: 0x8100DF90..0x8100EBD3)
 * ========================================================================= */
class SigninNpManager {
public:
	SigninNpManager();
	~SigninNpManager();

	int Init();
	void StopPollSigninState();
	void CancelAll();
	int GetAccountInfo(void *loginId, void *password);
	int IsSignedIn();

	int StartGetTicket(SigninJobCb cb, void *arg);
	int StartValidateCredential(SigninJobCb cb, SigninLoginId loginId,
				    SigninPassword password, void *arg);
	int StartUpdateSecureClock(SigninJobCb cb, void *arg);
	int StartSetActivityPrivacy(int level, SigninJobCb cb, void *arg);
	int StartSetFriendPrivacy(int level, SigninJobCb cb, void *arg);
	int StartGetActivityPrivacy(SigninJobCb cb, void *arg);
	int StartGetFriendPrivacy(SigninJobCb cb, void *arg);

	void StartPollSigninState(SigninJobCb cb, void *arg);
	int CheckOnlineStatus();
	bool IsOnlineReady();

private:
	static int OnTicketJobDone(int result, void *arg);
	static int OnCredentialJobDone(int result, void *arg);
	static int OnClockJobDone(int result, void *arg);
	static int OnSetActivityJobDone(int result, void *arg);
	static int OnSetFriendJobDone(int result, void *arg);
	static int OnGetActivityJobDone(int result, void *arg);
	static int OnGetFriendJobDone(int result, void *arg);
	static void OnPollSigninState(void *arg);

	NpGetTicketJob *m_ticketJob;                /* +0 */
	NpValidateCredentialJob *m_credJob;         /* +4 */
	NpUpdateSecureClockJob *m_clockJob;         /* +8 */
	SigninJobCb m_ticketCb;                     /* +12 */
	SigninJobCb m_credCb;                       /* +16 */
	SigninJobCb m_clockCb;                      /* +20 */
	void *m_ticketArg;                          /* +24 */
	void *m_credArg;                            /* +28 */
	void *m_clockArg;                           /* +32 */
	int m_ticketDone;                           /* +36 */
	int m_credDone;                             /* +40 */
	int m_clockDone;                            /* +44 */
	SetActivityPrivacyJob *m_setActivityJob;    /* +48 */
	SetFriendListPrivacyJob *m_setFriendJob;    /* +52 */
	SigninJobCb m_setActivityCb;                /* +56 */
	SigninJobCb m_setFriendCb;                  /* +60 */
	void *m_setActivityArg;                     /* +64 */
	void *m_setFriendArg;                       /* +68 */
	int m_setActivityDone;                      /* +72 */
	int m_setFriendDone;                        /* +76 */
	GetActivityPrivacyJob *m_getActivityJob;    /* +80 */
	GetFriendListPrivacyJob *m_getFriendJob;    /* +84 */
	SigninJobCb m_getActivityCb;                /* +88 */
	SigninJobCb m_getFriendCb;                  /* +92 */
	SigninJobCb m_pollCb;                       /* +96 */
	void *m_getActivityArg;                     /* +100 */
	void *m_getFriendArg;                       /* +104 */
	void *m_pollArg;                            /* +108 */
	int m_getActivityDone;                      /* +112 */
	int m_getFriendDone;                        /* +116 */
};

/* =========================================================================
 * SigninUi (68 bytes, nc_signin_ui.cpp: 0x8100EBD4..0x81011897)
 * ========================================================================= */
class SigninUi {
public:
	typedef void (*ActionCallback)(int action, void *arg);

	SigninUi(SigninData *data, SigninPrivacyModel *privacy);
	~SigninUi();

	void SetButtonEnabled(bool enabled, paf::ui::Button *btn);
	void UpdateSigninButtonState();
	void OpenSigninPage();
	void CloseSigninPage();
	void OpenPrivacyPage();
	void ClosePrivacyPage();
	void OpenWaitDialog();
	void CloseWaitDialog();
	void OpenPrivacyPopup(int kind);
	void NotifyBusy();
	void NotifyReady();
	void OpenErrorDialog(int errorCode);
	void CloseErrorDialog();
	void OpenWaitingPage();
	void CloseWaitingPage();
	paf::ui::Widget *GetTimerWidget();
	void SetActionCallback(ActionCallback cb, void *arg);
	void SyncLoginIdBox();
	void SyncPasswordBox();

	/* 12 RCO widget-init handlers (0x810102FE..0x81011059) */
	void OnInitPageRoot(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitSigninButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitCancelButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitForgotButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitLoginIdBox(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitLoginIdText(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitPasswordBox(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitPrivacyPage(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitPrivacyOkButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitPrivacyCancelButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitFriendPrivacyField(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void OnInitActivityPrivacyField(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);

	void ReadLoginIdBox(paf::wstring *outStr);
	void ReadPasswordBox(paf::wstring *outStr);
	void EndAnyBoxEdit();

private:
	class ErrorDialogHandler : public CommonGuiDialogHandler {
	public:
		explicit ErrorDialogHandler(SigninUi *owner) : m_owner(owner) {}
		virtual ~ErrorDialogHandler() {}
		virtual void operator()(SceInt32 value, SceInt32 button);
	private:
		SigninUi *m_owner;
	};

	void HandleLoginIdChanged(int eventId, paf::ui::Widget *widget);
	void HandleLoginIdDecided(int eventId, paf::ui::Widget *widget);
	void FocusPasswordBox();
	void HandlePasswordDecided(int eventId, paf::ui::Widget *widget);
	void HandleFriendPopupClosed(int index);
	void HandleActivityPopupClosed(int index);

	static void OnSigninButtonPressed(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnCancelButtonPressed(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnForgotButtonPressed(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnLoginIdChangedThunk(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnPasswordChangedThunk(int32_t eventId, paf::ui::Handler *handler,
					   paf::ui::Event *ev, void *userData);
	static void OnLoginIdDecidedThunk(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnLoginIdEnterThunk(int32_t eventId, paf::ui::Handler *handler,
					paf::ui::Event *ev, void *userData);
	static void OnPasswordDecidedThunk(int32_t eventId, paf::ui::Handler *handler,
					   paf::ui::Event *ev, void *userData);
	static void OnPasswordEnterThunk(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *ev, void *userData);
	static void OnPrivacyOkPressed(int32_t eventId, paf::ui::Handler *handler,
				       paf::ui::Event *ev, void *userData);
	static void OnPrivacyCancelPressed(int32_t eventId, paf::ui::Handler *handler,
					   paf::ui::Event *ev, void *userData);
	static void OnFriendPrivacyTapped(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnActivityPrivacyTapped(int32_t eventId, paf::ui::Handler *handler,
					    paf::ui::Event *ev, void *userData);
	static void OnFriendPopupClosedThunk(int index, void *userData);
	static void OnActivityPopupClosedThunk(int index, void *userData);
	static void OnWaitDialogButton(SceInt32 value, SceInt32 button, void *userData);

	ActionCallback m_actionCb;          /* +0 */
	SigninData *m_data;                 /* +4 */
	SigninPrivacyModel *m_privacy;      /* +8 */
	void *m_actionArg;                  /* +12 */
	int m_reservedDialogState;          /* +16 */
	int m_reservedLayoutState;          /* +20 */
	int m_errDialogId;                  /* +24 */
	int m_waitDialogId;                 /* +28 */
	int m_selectedActivity;             /* +32 */
	int m_selectedFriend;               /* +36 */
	paf::ui::Widget *m_pageRoot;        /* +40 */
	paf::ui::Text *m_friendField;       /* +44 */
	paf::ui::Text *m_activityField;     /* +48 */
	paf::ui::Button *m_signinBtn;       /* +52 */
	paf::ui::Widget *m_timerWidget;     /* +56 */
	paf::ui::TextBox *m_idBox;          /* +60 */
	paf::ui::TextBox *m_pwBox;          /* +64 */
};

/* =========================================================================
 * SigninController (88 bytes, nc_signin_ctrl.cpp: 0x8100ADA0..0x8100DD23)
 * ========================================================================= */
class SigninController {
public:
	SigninController();
	~SigninController();

	void InitJobQueues();
	void OnStart();
	void CloseAllUiAndJobs();
	void OnStop();
	int Cleanup();

	int Start(SigninStartParam param, SigninDoneCb cb, void *arg);
	int StartPasswordOnly(SigninDoneWithPwCb cb, void *arg);
	void Abort();
	void HandleExternalEvent(int eventId);

	/* 12 RCO init-event forwarders (0x8100C740..0x8100C817) */
	void HandleInitPageRoot(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitLoginIdBox(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitLoginIdText(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitPasswordBox(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitForgotButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitSigninButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitCancelButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitPrivacyPage(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitFriendPrivacyField(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitActivityPrivacyField(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitPrivacyOkButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);
	void HandleInitPrivacyCancelButton(int eventId, paf::ui::Handler *handler, paf::ui::Event *ev);

private:
	void LaunchPreCheckSysUpChk();
	int LoadAccountCredentials();
	void KillDelayTimer();
	void LaunchSysUpChk();
	int StartDelayTimer(int kind, float delayMs);
	int StepGetPrivacy();
	int StepSetPrivacy();
	void StartCredentialValidation();
	void ReadInputCredentials();
	void HandleUiAction(int action);

	void HandleForgotPasswordDone(int result);
	void HandleAccountRecoveryDone(int result);
	void HandleSysUpChkDone(int result);
	void HandlePreCheckSysUpChkDone(int result);
	int IsAccountActionRequiredError(int errorCode);
	void HandleGetTicketDone(int result);
	void HandleValidateCredentialDone(int result);
	void HandleSetActivityPrivacyDone(int result);
	void HandleSetFriendPrivacyDone(int result);
	void HandleGetActivityPrivacyDone(int result);
	void HandleGetFriendPrivacyDone(int result);
	void HandleSysUpChkTimerElapsed();
	void HandlePollSigninStateDone(int status);

	void NotifyCompletion();

	static void OnUiActionThunk(int action, void *arg);
	static void OnForgotPasswordDoneThunk(int result, void *arg);
	static void OnAccountRecoveryDoneThunk(int result, void *arg);
	static void OnAccountActionDoneThunk(int result, void *arg);
	static void OnSysUpChkDoneThunk(int result, void *arg);
	static void OnPreCheckSysUpChkDoneThunk(int result, void *arg);
	static void OnEulaDoneThunk(int result, void *arg);
	static void OnGetTicketDoneThunk(int result, void *arg);
	static void OnValidateCredentialDoneThunk(int result, void *arg);
	static void OnUpdateClockDoneThunk(int result, void *arg);
	static void OnSetActivityPrivacyDoneThunk(int result, void *arg);
	static void OnSetFriendPrivacyDoneThunk(int result, void *arg);
	static void OnGetActivityPrivacyDoneThunk(int result, void *arg);
	static void OnGetFriendPrivacyDoneThunk(int result, void *arg);
	static void OnSysUpChkTimerThunk(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *ev, void *userData);
	static void OnGetTicketTimerThunk(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnValidateCredTimerThunk(int32_t eventId, paf::ui::Handler *handler,
					     paf::ui::Event *ev, void *userData);
	static void OnSetActivityTimerThunk(int32_t eventId, paf::ui::Handler *handler,
					    paf::ui::Event *ev, void *userData);
	static void OnSetFriendTimerThunk(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnGetActivityTimerThunk(int32_t eventId, paf::ui::Handler *handler,
					    paf::ui::Event *ev, void *userData);
	static void OnGetFriendTimerThunk(int32_t eventId, paf::ui::Handler *handler,
					  paf::ui::Event *ev, void *userData);
	static void OnPollSigninStateDoneThunk(int status, void *arg);

	SigninUi *m_ui;                     /* +0 */
	SigninData *m_data;                 /* +4 */
	SigninPrivacyModel *m_privacy;      /* +8 */
	SigninNpManager *m_npMgr;           /* +12 */
	SigninSubPluginMgr *m_subPlugin;    /* +16 */
	SigninDoneCb m_doneCb;              /* +20 */
	SigninDoneWithPwCb m_doneWithPwCb;  /* +24 */
	void *m_userArg;                    /* +28 */
	int m_state;                        /* +32 */
	int m_result;                       /* +36 */
	int m_setPrivacyMask;               /* +40 */
	int m_getPrivacyMask;               /* +44 */
	SceInt16 m_paramEnabled0;           /* +48 */
	SceInt16 m_sysUpChkMode;            /* +50 */
	SceInt16 m_paramCleared1;           /* +52 */
	SceInt16 m_paramEnabled1;           /* +54 */
	SceInt16 m_paramNpEnvSupported;     /* +56 */
	SceInt16 m_paramMode;               /* +58 */
	SceInt16 m_clockState;              /* +60 */
	SceInt16 m_padState;                /* +62 */
	paf::math::v4 m_bgColor;            /* +64..+79 */
	bool m_opDone;                      /* +80 */
	bool m_closed;                      /* +81 */
};

} /* namespace nc_dlg */

#endif /* NETCHECK_DIALOG_NC_SIGNIN_INTERNAL_H */
