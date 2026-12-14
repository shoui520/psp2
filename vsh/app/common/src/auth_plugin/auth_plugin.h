/*
 * SceAuthPlugin (vs0:vsh/common/auth_plugin.suprx): parental control and screen
 * lock 4-digit passcode authentication UI plugin. No Sony record names these
 * classes or files; the names are ours.
 */
#ifndef AUTH_PLUGIN_H
#define AUTH_PLUGIN_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/core/handler.h>
#include <widget/w_text_box.h>

extern void shellRegMgrLogError(int errorCode, int showErrorDialog);
extern const int32_t kAuthViewReopenResult;

typedef void (*AuthResultCallback)(int32_t result, void *userData);

/* the passcode StartAuth and IsPasscodeSet take, and what StartAuth's dialog does with it
   (names ours) */
#define AUTH_TYPE_PARENTAL	0
#define AUTH_TYPE_SCREEN_LOCK	1
#define AUTH_MODE_SET		0
#define AUTH_MODE_CHANGE	1
#define AUTH_MODE_VERIFY	2

/* the plugin's interface 1 */
struct AuthPluginInterface {
	int32_t (*startAuth)(int16_t type, int16_t mode, AuthResultCallback cb, void *userData);
	void (*cancelAuth)(void);
	int32_t (*isPasscodeSet)(int16_t type, bool *out);
};

class AuthController;
class AuthView;
class PasscodeModel;

class AuthPluginListener {
public:
	virtual ~AuthPluginListener()
	{
	}

	virtual void OnAuthComplete(int32_t result) = 0;
};

class AuthViewListener {
public:
	virtual ~AuthViewListener()
	{
	}

	virtual void OnViewResult(int32_t event, const paf::string &input) = 0;
	virtual void OnViewClosed(int32_t result) = 0;
};

class AuthPlugin : public AuthPluginListener {
public:
	AuthPlugin();
	virtual ~AuthPlugin();

	void Init(paf::Plugin *plugin);
	void Start(paf::Plugin *plugin);
	void Stop(paf::Plugin *plugin);
	void Term(paf::Plugin *plugin);

	int32_t CreateController(int16_t mode, AuthView *view, PasscodeModel *model,
				 AuthController **out, int32_t priority);
	int32_t CreateView(int16_t type, AuthView **out, float timeout);
	int32_t StartLockScreen(int16_t type, int16_t mode, AuthResultCallback cb, void *userData);
	int32_t StartDialog(int16_t type, int16_t mode, AuthResultCallback cb, void *userData);
	int32_t StartAuth(int16_t type, int16_t mode, AuthResultCallback cb, void *userData);
	void CancelAuth();
	int32_t IsPasscodeSet(int16_t type, bool *out);

	virtual void OnAuthComplete(int32_t result);

private:
	AuthController *m_controller;
	AuthView *m_view;
	AuthResultCallback m_callback;
	void *m_userData;
};

class AuthController : public AuthViewListener {
public:
	AuthController(AuthView *view, PasscodeModel *model, AuthPluginListener *listener,
		       int32_t priority);
	virtual ~AuthController() = 0;

	int32_t Start();
	void Finish(int32_t result);

	virtual void OnViewResult(int32_t event, const paf::string &input);
	virtual void OnViewClosed(int32_t result);
	virtual void OnErrorDismissed(int32_t dialogId) = 0;
	virtual int32_t CheckPrecondition() = 0;
	virtual const wchar_t *GetPrompt() = 0;
	virtual void OnSubmit(const paf::string &input) = 0;

	void ShowErrorDialog(const paf::IDParam &msgId, const wchar_t *arg);
	void CloseErrorDialog(int32_t dialogId);

protected:
	AuthView *m_view;
	PasscodeModel *m_model;
	AuthPluginListener *m_listener;
	paf::vector<void *> m_reservedList;
	int32_t m_reservedState;
	int32_t m_dialogId;
	int32_t m_priority;
};

class ChangePasscodeController : public AuthController {
public:
	ChangePasscodeController(AuthView *view, PasscodeModel *model, AuthPluginListener *listener,
				 int32_t priority);
	virtual ~ChangePasscodeController();

	virtual void OnErrorDismissed(int32_t dialogId);
	virtual int32_t CheckPrecondition();
	virtual const wchar_t *GetPrompt();
	virtual void OnSubmit(const paf::string &input);

private:
	int32_t m_step;
	paf::string m_newPasscode;
};

class VerifyPasscodeController : public AuthController {
public:
	VerifyPasscodeController(AuthView *view, PasscodeModel *model, AuthPluginListener *listener,
				 int32_t priority);
	virtual ~VerifyPasscodeController();

	void EnableLockoutTracking();

	virtual void OnErrorDismissed(int32_t dialogId);
	virtual int32_t CheckPrecondition();
	virtual const wchar_t *GetPrompt();
	virtual void OnSubmit(const paf::string &input);

private:
	bool m_trackLockout;
};

class SetPasscodeController : public AuthController {
public:
	SetPasscodeController(AuthView *view, PasscodeModel *model, AuthPluginListener *listener,
			      int32_t priority);
	virtual ~SetPasscodeController();

	virtual void OnErrorDismissed(int32_t dialogId);
	virtual int32_t CheckPrecondition();
	virtual const wchar_t *GetPrompt();
	virtual void OnSubmit(const paf::string &input);

private:
	int32_t m_step;
	paf::string m_newPasscode;
};

class PasscodeModel {
public:
	PasscodeModel();
	virtual ~PasscodeModel() = 0;

	virtual int32_t Load();
	virtual int32_t Save(const paf::string &passcode);
	virtual int32_t Verify(const paf::string &passcode);
	virtual bool IsSet();
	virtual int32_t ResetAttempts() = 0;
	virtual int32_t GetTimesLeft() = 0;
	virtual int32_t DecrementTimesLeft() = 0;
	virtual bool IsLockedOut() = 0;
	virtual int32_t SetLockout() = 0;
	virtual const wchar_t *GetVerifyPrompt();
	virtual const wchar_t *GetSetPrompt();
	virtual const wchar_t *GetConfirmSetPrompt();
	virtual const wchar_t *GetCurrentPasscodePrompt();
	virtual const wchar_t *GetNewPasscodePrompt();
	virtual const wchar_t *GetConfirmNewPrompt();
	virtual int32_t ReadFromRegMgr(const paf::string &path, paf::string *out);
	virtual int32_t WriteToRegMgr(const paf::string &path, const paf::string &value);
	virtual SceSize GetBufSize() = 0;
	virtual paf::string GetRegPath() = 0;

protected:
	paf::string m_passcode;
};

class ParentalPasscodeModel : public PasscodeModel {
public:
	static ParentalPasscodeModel *Instance();
	static void Destroy();

	virtual ~ParentalPasscodeModel();

	virtual int32_t ResetAttempts();
	virtual int32_t GetTimesLeft();
	virtual int32_t DecrementTimesLeft();
	virtual bool IsLockedOut();
	virtual int32_t SetLockout();
	virtual const wchar_t *GetVerifyPrompt();
	virtual const wchar_t *GetSetPrompt();
	virtual int32_t ReadFromRegMgr(const paf::string &path, paf::string *out);
	virtual SceSize GetBufSize();
	virtual paf::string GetRegPath();

private:
	static ParentalPasscodeModel *s_instance;
};

class ScreenLockPasscodeModel : public PasscodeModel {
public:
	static ScreenLockPasscodeModel *Instance();
	static void Destroy();

	virtual ~ScreenLockPasscodeModel();

	virtual int32_t Load();
	virtual int32_t ResetAttempts();
	virtual int32_t GetTimesLeft();
	virtual int32_t DecrementTimesLeft();
	virtual bool IsLockedOut();
	virtual int32_t SetLockout();
	virtual const wchar_t *GetVerifyPrompt();
	virtual const wchar_t *GetSetPrompt();
	virtual SceSize GetBufSize();
	virtual paf::string GetRegPath();

private:
	int32_t m_timesLeft;
	uint32_t m_lockTime;

	static ScreenLockPasscodeModel *s_instance;
};

class AuthView {
public:
	AuthView(float timeout);
	virtual ~AuthView() = 0;

	void SetListener(AuthViewListener *listener);
	uint32_t GetMaxLength();
	void StartTimer(paf::ui::Handler *handler);
	void StopTimer(paf::ui::Handler *handler);

	virtual int32_t Open(const paf::wstring &prompt) = 0;
	virtual int32_t SetPrompt(const paf::wstring &prompt) = 0;
	virtual void Close(int32_t result) = 0;
	virtual void OnTimeout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e) = 0;

	static void OnTimerCallback(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *data);

	AuthViewListener *m_listener;
protected:
	paf::vector<paf::ui::Widget *> m_dots;
	float m_timeout;
};

class DialogAuthView : public AuthView {
public:
	DialogAuthView(float timeout);
	virtual ~DialogAuthView();

	void OpenDialog(const paf::wstring &prompt);

	virtual int32_t Open(const paf::wstring &prompt);
	virtual int32_t SetPrompt(const paf::wstring &prompt);
	virtual void Close(int32_t result);
	virtual void OnTimeout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	void OnTextChange(int32_t type, paf::ui::Handler *self);
	void OnEditEnd(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	static void OnTextChangeCallback(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
					 void *data);
	static void OnEditEndCallback(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *data);

	int32_t m_dialogId;
};

class PageAuthView : public AuthView {
public:
	PageAuthView(float timeout);
	virtual ~PageAuthView();

	virtual int32_t Open(const paf::wstring &prompt);
	virtual int32_t SetPrompt(const paf::wstring &prompt);
	virtual void Close(int32_t result);
	virtual void OnTimeout(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	void OnEditEnd(paf::ui::Handler *self);
	void OnFadeOutFinished(paf::ui::Handler *self);

	static void OnTextBoxCallback(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *data);
	static void OnFadeOutCallback(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *data);
};

#define AUTH_WIDGET_CAST(type, w) \
	((w) != NULL && (w)->IsInherit(type::TypeName()) ? static_cast<type *>(w) : NULL)

#ifdef AUTH_PLUGIN_LINKED_IN
/* the PAF plugin lifecycle callbacks (module.cpp): app_settings loads the plugin with them */
void AuthPluginPreInit(paf::Plugin::InitParam2 *param);
void AuthPluginInit(paf::Plugin *plugin);
void AuthPluginStart(paf::Plugin *plugin);
void AuthPluginStop(paf::Plugin *plugin);
void AuthPluginTerm(paf::Plugin *plugin);
#endif

#endif
