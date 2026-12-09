/*
 * nc_signin_plugin.cpp: embedded signin_plugin lifecycle, 12 RCO widget-init
 * event thunks, 4 SigninPluginInterface entries, plugin/dialog helpers
 * (0x810097E0..0x8100A0DF), and SigninExtPlugin glue for the 13 signin_ext
 * donor TUs (0x8101EC7C..0x8101EE44).
 */
#include "nc_signin_internal.h"

using namespace paf;
using namespace paf::thread;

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
 * Embedded signin_plugin entry points & helpers (0x810097E0..0x8100A0DF)
 * ========================================================================= */

namespace nc_dlg {

static SigninController *s_signinCtrl = NULL;
static Plugin *s_signinPlugin = NULL;

/* 12 RCO widget-init event thunks (0x81009C8A..0x81009E21) */
static void onInitPageRootThunk(SceInt32 eventId, ui::Handler *handler,
				ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitPageRoot(eventId, handler, ev);
}

static void onInitLoginIdBoxThunk(SceInt32 eventId, ui::Handler *handler,
				  ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitLoginIdBox(eventId, handler, ev);
}

static void onInitLoginIdTextThunk(SceInt32 eventId, ui::Handler *handler,
				   ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitLoginIdText(eventId, handler, ev);
}

static void onInitPasswordBoxThunk(SceInt32 eventId, ui::Handler *handler,
				   ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitPasswordBox(eventId, handler, ev);
}

static void onInitSigninButtonThunk(SceInt32 eventId, ui::Handler *handler,
				    ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitSigninButton(eventId, handler, ev);
}

static void onInitCancelButtonThunk(SceInt32 eventId, ui::Handler *handler,
				    ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitCancelButton(eventId, handler, ev);
}

static void onInitForgotButtonThunk(SceInt32 eventId, ui::Handler *handler,
				    ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitForgotButton(eventId, handler, ev);
}

static void onInitPrivacyPageThunk(SceInt32 eventId, ui::Handler *handler,
				   ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitPrivacyPage(eventId, handler, ev);
}

static void onInitFriendPrivacyFieldThunk(SceInt32 eventId, ui::Handler *handler,
					  ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitFriendPrivacyField(eventId, handler, ev);
}

static void onInitActivityPrivacyFieldThunk(SceInt32 eventId, ui::Handler *handler,
					    ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitActivityPrivacyField(eventId, handler, ev);
}

static void onInitPrivacyOkButtonThunk(SceInt32 eventId, ui::Handler *handler,
				       ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitPrivacyOkButton(eventId, handler, ev);
}

static void onInitPrivacyCancelButtonThunk(SceInt32 eventId, ui::Handler *handler,
					   ui::Event *ev, void *userData)
{
	(void)userData;
	if (s_signinCtrl != NULL)
		s_signinCtrl->HandleInitPrivacyCancelButton(eventId, handler, ev);
}

/* 4 SigninPluginInterface entries (0x81009E22..0x81009E9B) */
static int signinStartEntry(SigninStartParam param, SigninDoneCb cb, void *arg)
{
	return s_signinCtrl->Start(param, cb, arg);
}

static int signinStartPasswordOnlyEntry(SigninDoneWithPwCb cb, void *arg)
{
	return s_signinCtrl->StartPasswordOnly(cb, arg);
}

static void signinAbortEntry()
{
	s_signinCtrl->Abort();
}

static void signinHandleEventEntry(int eventId)
{
	s_signinCtrl->HandleExternalEvent(eventId);
}

static SigninPluginInterface s_signinIface = {
	signinStartEntry,
	signinStartPasswordOnlyEntry,
	signinAbortEntry,
	signinHandleEventEntry
};

void SigninPluginSetParam(Plugin::InitParam2 *param)
{
	param->draw_priority = 80;
	param->surface_pool_size = 512000;
	param->graphics_flag = 6;
}

void SigninPluginInit(Plugin *plugin)
{
	setSigninPlugin(plugin);
	if (s_signinCtrl == NULL)
		s_signinCtrl = new SigninController();
	s_signinCtrl->InitJobQueues();
	plugin->SetInterface(1, &s_signinIface);

	static const InitEventFunctionEntry s_initHandlers[] = {
		{ IDParam("", SIGNIN_PAGE_ID_AND_PASSWORD), onInitPageRootThunk },
		{ IDParam("", SIGNIN_WIDGET_ID_BOX),        onInitLoginIdBoxThunk },
		{ IDParam("", SIGNIN_WIDGET_ID_TEXT),       onInitLoginIdTextThunk },
		{ IDParam("", SIGNIN_WIDGET_PW_BOX),        onInitPasswordBoxThunk },
		{ IDParam("", SIGNIN_WIDGET_SIGNIN_BTN),    onInitSigninButtonThunk },
		{ IDParam("", SIGNIN_WIDGET_CANCEL_BTN),    onInitCancelButtonThunk },
		{ IDParam("", SIGNIN_WIDGET_FORGOT_BTN),    onInitForgotButtonThunk },
		{ IDParam("", SIGNIN_PAGE_PRIVACY),         onInitPrivacyPageThunk },
		{ IDParam("", SIGNIN_WIDGET_PRIV_FRIEND),   onInitFriendPrivacyFieldThunk },
		{ IDParam("", SIGNIN_WIDGET_PRIV_ACTIVITY), onInitActivityPrivacyFieldThunk },
		{ IDParam("", SIGNIN_WIDGET_PRIV_OK_BTN),   onInitPrivacyOkButtonThunk },
		{ IDParam("", SIGNIN_WIDGET_PRIV_CANCEL),   onInitPrivacyCancelButtonThunk },
		{ IDParam("", 0u), NULL }
	};
	plugin->SetInitEventHandler(s_initHandlers);
}

void SigninPluginStart(Plugin *plugin)
{
	(void)plugin;
	s_signinCtrl->OnStart();
}

void SigninPluginStop(Plugin *plugin)
{
	(void)plugin;
	s_signinCtrl->OnStop();
}

void SigninPluginExit(Plugin *plugin)
{
	(void)plugin;
	if (s_signinCtrl != NULL) {
		s_signinCtrl->Cleanup();
		delete s_signinCtrl;
		s_signinCtrl = NULL;
	}
	clearSigninPlugin();
}

/* Plugin & dialog helpers (0x81009ED0..0x8100A0DF) */
void setSigninPlugin(Plugin *plugin)
{
	s_signinPlugin = plugin;
}

void clearSigninPlugin()
{
	s_signinPlugin = NULL;
}

Plugin *getSigninPlugin()
{
	return s_signinPlugin;
}

const wchar_t *getSigninString(const IDParam &id)
{
	return s_signinPlugin->GetString(id);
}

void closeSigninGuiDialog(int dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
}

int openSigninWaitDialog(const IDParam &msgId, CommonGuiDialogFunction fn, void *arg)
{
	const wchar_t *str = s_signinPlugin->GetString(msgId);
	paf::wstring text(str);
	paf::wstring empty;
	return SceCommonGuiDialog_6CE14F66(s_signinPlugin, empty, text,
					   &SceCommonGuiDialog_EF7F04DD, fn, arg);
}

int openSigninErrorDialog(int errorCode, CommonGuiDialogHandler *handler,
			  CommonGuiMessageDialogOpenHandler *openHandler)
{
	CommonGuiMessageDialogParam param(errorCode);
	return SceCommonGuiDialog_A6422883(s_signinPlugin, &param, handler, openHandler);
}

} /* namespace nc_dlg */
