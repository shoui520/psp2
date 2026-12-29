/*
 * account_bind_plugin.h: ContentManager account_bind_plugin lifecycle, interface,
 * and shared account-bind result / wizard declarations.
 * Sony paths:
 *   vsh/app/host_collabo/content_manager/src/account_bind_plugin/account_bind_plugin.cpp
 *   vsh/app/host_collabo/content_manager/src/account_bind_plugin/account_bind.cpp
 */
#ifndef CONTENT_MANAGER_ACCOUNT_BIND_PLUGIN_H
#define CONTENT_MANAGER_ACCOUNT_BIND_PLUGIN_H

#include <scetypes.h>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <std/string>
#include <widget/core/widget.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>

#include "page_wizard.h"
#include "page_toolbar.h"

struct AccountLinkCheckResult;
void mtpStartAccountLinkCheck(void (*callback)(const AccountLinkCheckResult *, void *),
			      void *userData);
void mtpJobQueueInit(paf::job::JobQueue::Option *option);
void mtpJobQueueFini(void);
void mtpJobQueueCancelAll(void);

#if FW_TYPE_CEX
#define CM_BUILD_ID "J01509657"
#else
#define CM_BUILD_ID "J01509658"
#endif

#define CM_BASENAME(p) \
	(sce_paf_strrchr((p), '/') ? sce_paf_strrchr((p), '/') + 1 : \
	 (sce_paf_strrchr((p), '\\') ? sce_paf_strrchr((p), '\\') + 1 : (p)))

struct AccountBindResult {
	int status;
	int errorCode;
	int hostKind;
	int bindState;
};

typedef void (*AccountBindCallback)(const AccountBindResult *result, void *userData);

struct AccountBindPluginInterface {
	void (*start)(AccountBindCallback callback, void *userData);
	void (*stop)(void);
};

struct AccountBindWizardResult {
	int status;
	int errorCode;
};

typedef void (*AccountBindWizardCallback)(const AccountBindWizardResult *result, void *userData);

struct AccountBindHostAccount {
	bool hasAccount;
	bool isOnlineUser;
	SceUInt8 pad[6];
	SceUInt64 accountId;
	char signInId[65];
	char countryCode[3];
	char langCode[6];
	SceUInt8 midPad[2];
	int birthYear;
	int birthMonth;
	int birthDay;
};

struct AccountBindJobParam {
	int mode;
	int pad;
	SceUInt64 accountId;
	char signInId[65];
	char password[31];
	char countryCode[3];
	char langCode[6];
	SceUInt8 tailPad[3];
	int birthYear;
	int birthMonth;
	int birthDay;
};

struct AccountBindJobResult {
	AccountBindJobResult();
	static inline __attribute__((always_inline)) void *operator new(size_t, void *where)
	{
		return where;
	}

	int status;
	int errorCode;
};

typedef void (*AccountBindJobCallback)(const AccountBindJobResult *result, void *userData);

class AccountBindWizardBase : public PageObserver {
public:
	AccountBindWizardBase();
	virtual ~AccountBindWizardBase();

	virtual void OnPageNotify(PageObservable *sender, int32_t eventCode,
				  const paf::IDParam &pageId);
	virtual void Start();
	virtual void Finish();
	virtual void OnPageShown(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarNext(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarCancel(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnBindJobDone(int result);

	void SetCallback(AccountBindWizardCallback callback, void *userData);

protected:
	class DialogHandler : public CommonGuiDialogHandler {
	public:
		explicit DialogHandler(AccountBindWizardBase *owner) : m_owner(owner) {}
		virtual void operator()(SceInt32 dialogId, SceInt32 button);

	private:
		AccountBindWizardBase *m_owner;
	};

	void InitWizardAndToolbar();
	void DestroyWizardAndToolbar();
	void InitializeWizard();
	void FinalizeWizard();
	void RegisterPage(const paf::IDParam &pageId);
	void UnregisterPage(const paf::IDParam &pageId);
	void StartBusyIndicator(const paf::IDParam &pageId);
	void StopBusyIndicator(const paf::IDParam &pageId);
	void ShowMessageDialog(const paf::IDParam &msgId, const wchar_t *suffix);
	void ShowErrorDialog(const paf::IDParam &msgId, int errorCode);
	void NotifyResult(int status, int errorCode);

	PageWizard *m_wizard;
	PageToolbar *m_toolbar;
	int m_dialogId;
	AccountBindWizardCallback m_callback;
	void *m_userData;

private:
	static void BusyTimerCallback(int32_t eventCode, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userData);
};

class AccountBindPcSignIn : public AccountBindWizardBase {
public:
	AccountBindPcSignIn();
	virtual ~AccountBindPcSignIn();

	virtual void Start();
	virtual void Finish();
	virtual void OnPageShown(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarNext(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarCancel(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnBindJobDone(int result);

private:
	void UpdateNextButton();
	void ProcessCompletion();

	static void OnJobDoneCallback(const AccountBindJobResult *result, void *userData);
	static void OnTextBoxEvent(int32_t eventCode, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);

	paf::string m_signInId;
	paf::string m_password;
	bool m_jobDone;
	bool m_timerDone;
	AccountBindJobResult m_jobResult;
};

class AccountBindPs3SignIn : public AccountBindWizardBase {
public:
	explicit AccountBindPs3SignIn(const AccountBindHostAccount &hostAccount);
	virtual ~AccountBindPs3SignIn();

	virtual void Start();
	virtual void Finish();
	virtual void OnPageShown(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarNext(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarCancel(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnBindJobDone(int result);

private:
	void ProcessCompletion();
	void UpdatePasswordFromText(const paf::wstring &text);

	static void OnJobDoneCallback(const AccountBindJobResult *result, void *userData);
	static void OnTextBoxEvent(int32_t eventCode, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);

	AccountBindHostAccount m_hostAccount;
	paf::string m_password;
	bool m_jobDone;
	bool m_timerDone;
	AccountBindJobResult m_jobResult;
};

class AccountBindPcSignUp : public AccountBindWizardBase {
public:
	AccountBindPcSignUp();
	virtual ~AccountBindPcSignUp();

	virtual void Start();
	virtual void Finish();
	virtual void OnPageShown(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarNext(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarCancel(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnBindJobDone(int result);

private:
	paf::string m_signInId;
	paf::string m_password;
	bool m_jobDone;
	bool m_timerDone;
	AccountBindJobResult m_jobResult;
};

class AccountBindPs3SignUp : public AccountBindWizardBase {
public:
	explicit AccountBindPs3SignUp(const AccountBindHostAccount &hostAccount);
	virtual ~AccountBindPs3SignUp();

	virtual void Start();
	virtual void Finish();
	virtual void OnPageShown(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarNext(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnToolbarCancel(const paf::IDParam &pageId, paf::ui::Widget *root);
	virtual void OnBindJobDone(int result);

private:
	AccountBindHostAccount m_hostAccount;
	bool m_jobDone;
	bool m_timerDone;
	AccountBindJobResult m_jobResult;
};

class AccountBind {
public:
	explicit AccountBind(paf::Plugin *plugin);
	~AccountBind();

	void Start(AccountBindCallback callback, void *userData);
	void Stop();

private:
	struct LocalAccountSummary {
		bool isBound;
		SceUInt8 pad[7];
		SceUInt64 accountId;
		char signInId[65];
		SceUInt8 tailPad[7];
	};

	struct LinkCheckResult {
		int status;
		int errorCode;
		int hostKind;
		int interfaceKind;
		LocalAccountSummary localAccount;
		AccountBindHostAccount hostAccount;
	};

	class DialogHandler : public CommonGuiDialogHandler {
	public:
		explicit DialogHandler(AccountBind *owner) : m_owner(owner) {}
		virtual void operator()(SceInt32 dialogId, SceInt32 button);

	private:
		AccountBind *m_owner;
	};

	void ShowWaitDialog();
	void ShowMessageDialog(const paf::IDParam &msgId, const wchar_t *suffix);
	void ShowErrorDialog(const paf::IDParam &msgId, int errorCode);
	void ShowMismatchDialog(const paf::string &localSignInId);
	void HandleLinkCheckResult(const LinkCheckResult *result);
	void HandleWizardResult(const AccountBindWizardResult *result);
	void NotifyAndCleanup();

	static void OnLinkCheckDone(const void *result, void *userData);
	static void OnWizardDone(const AccountBindWizardResult *result, void *userData);
	static void OnNotifyCallback(void *userData);
	static void OnMismatchLabelLayout(int32_t eventCode, paf::ui::Handler *handler,
					  paf::ui::Event *event, void *userData);

	AccountBindCallback m_callback;
	void *m_userData;
	paf::Plugin *m_plugin;
	AccountBindWizardBase *m_wizardUi;
	int m_dialogId;
	AccountBindResult m_result;
};

void AccountBindLoadPlugin(paf::Plugin::LoadFinishCallback callback);
void AccountBindStartBindJob(const AccountBindJobParam *param, AccountBindJobCallback callback,
			     void *userData);
void AccountBindJobParamReset(AccountBindJobParam *param, int mode);
void AccountBindJobParamSetHostAccount(AccountBindJobParam *param,
				       const AccountBindHostAccount *hostAccount,
				       const char *password);
void AccountBindJobParamSetCredentials(AccountBindJobParam *param, const char *signInId,
				       const char *password);

#endif
