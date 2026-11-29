/*
 * SceWebUIPlugin: PopupListPage, GuiDialog hierarchy, EventDispatcher,
 * DialogPage, WebUiManagerBase, and AuthDialog builder.
 */
#include "web_ui_plugin_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::math;
using namespace paf::ui;

/* ========================================================================= */
/* EventListener & EventDispatcher                                           */
/* ========================================================================= */

#define WEB_EVENT_DISPATCHER_FRAME_MS	16.666666f

WebEventListener::~WebEventListener()
{
}

WebEventDispatcher::WebEventDispatcher() : m_registered(false)
{
}

__attribute__((noinline)) void WebEventDispatcher::ClearTimers()
{
	while (m_timers.size() != 0) {
		operator delete(m_timers.front().arg);
		m_timers.pop_front();
	}
}

WebEventDispatcher::~WebEventDispatcher()
{
	if (m_registered) {
		m_registered = false;
		ClearTimers();
	}
}

void WebEventDispatcher::AddListener(WebEventListener *listener)
{
	m_listeners.push_back(listener);
}

void WebEventDispatcher::RemoveListener(WebEventListener *listener)
{
	list<WebEventListener *>::iterator it;

	for (it = m_listeners.begin(); it != m_listeners.end(); ++it) {
		if (*it == listener) {
			m_listeners.erase(it);
			return;
		}
	}
}

void WebEventDispatcher::Notify(int32_t event, void *arg)
{
	list<WebEventListener *> listeners(m_listeners);
	list<WebEventListener *>::iterator it;

	for (it = listeners.begin(); it != listeners.end(); it++)
		(*it)->OnEvent(this, event, arg);
}

void WebEventDispatcher::UpdateTimers()
{
	list<TimerEntry>::iterator it = m_timers.begin();

	while (it != m_timers.end()) {
		list<TimerEntry>::iterator next = it;

		++next;
		it->remaining -= WEB_EVENT_DISPATCHER_FRAME_MS;
		if (it->remaining < 0.0f) {
			Notify(it->event, it->arg);
			operator delete(it->arg);
			m_timers.erase(it);
		}
		it = next;
	}
}

void WebEventDispatcher::UpdateTimersCB(void *userdata)
{
	if (userdata != NULL)
		((WebEventDispatcher *)userdata)->UpdateTimers();
}

/* ========================================================================= */
/* WebDialogPage                                                             */
/* ========================================================================= */

#define WEB_DIALOG_PAGE_SLIDE_HEIGHT	544.0f
#define WEB_DIALOG_PAGE_SLIDE_WIDTH	960.0f
#define WEB_DIALOG_PAGE_SLIDE_FUNC	21

static inline void ShowDialogWidget(Widget *widget, Timer *timer)
{
	if (!widget->m_transition_complete) {
		widget->m_transition = 0xff;
		widget->m_transition_complete = true;
		widget->DoTransition_core(0.0f, true);
	}
	ScePafWidget_FF5BC957(widget, timer, 2, 0.0f, NULL);
}

static inline void HideDialogWidget(Widget *widget, Timer *timer)
{
	widget->m_transition_complete = false;
	widget->m_transition = 0xff;
	widget->DoTransitionReverse_core(timer != NULL ? timer->GetTotalTime() : 0.0f, true);
	ScePafWidget_4588699E(widget, timer, 2, 0.0f, NULL);
}

WebDialogPage::WebDialogPage(Plugin *plugin, const IDParam &id,
			     const Plugin::PageOpenParam &openParam)
	: m_plugin(plugin), m_id(id), m_openParam(openParam)
{
}

WebDialogPage::WebDialogPage(Plugin *plugin, const IDParam &id,
			     const Plugin::PageOpenParam &openParam,
			     const Plugin::PageCloseParam &closeParam)
	: m_plugin(plugin), m_id(id), m_openParam(openParam), m_closeParam(closeParam)
{
}

WebDialogPage::~WebDialogPage()
{
}

int WebDialogPage::OnCreate()
{
	return 0;
}

int WebDialogPage::OnDestroy()
{
	return 0;
}

int WebDialogPage::Open()
{
	Scene *scene = m_plugin->PageOpen(m_id, m_openParam);

	if (scene == NULL)
		return -1;
	scene->AddEventCallback(Handler::CB_STATE_INIT, InitCB, this);
	scene->AddEventCallback(WEB_PAGE_EVENT_PRESS, PressCB, this);
	scene->AddEventCallback(WEB_PAGE_EVENT_PRESS_OUT, PressOutCB, this);
	return 0;
}

int WebDialogPage::Close()
{
	m_plugin->PageClose(m_id, m_closeParam);
	return 0;
}

int WebDialogPage::Activate()
{
	m_plugin->PageActivate(m_id);
	return 0;
}

int WebDialogPage::Inactivate()
{
	m_plugin->PageInactivate(m_id);
	return 0;
}

Scene *WebDialogPage::GetRoot()
{
	if (m_plugin != NULL)
		return m_plugin->PageRoot(m_id);
	return NULL;
}

void WebDialogPage::FadeIn(float timeMs, float delayMs)
{
	Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL)
		scene->Show(0xFF, new Timer(timeMs, 0, 0, -1, NULL), NULL, delayMs);
}

void WebDialogPage::FadeOut(float timeMs, float delayMs)
{
	Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL)
		scene->Hide(0xFF, new Timer(timeMs, 0, 0, -1, NULL), NULL, delayMs);
}

void WebDialogPage::Hide(float timeMs)
{
	Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL)
		scene->SetMetaAlpha(0.0f, new Timer(timeMs), Widget::ANIM_META_ALPHA, 2, 0.0f,
				    HiddenCB, this);
}

void WebDialogPage::SlideOut(int32_t direction, float timeMs)
{
	Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL) {
		v4 pos = scene->GetPos(0, NULL, v4(0.0f, 0.0f, 0.0f, 0.0f));

		switch (direction) {
		case 1:
			pos = pos + v4(0.0f, WEB_DIALOG_PAGE_SLIDE_HEIGHT, 0.0f, 0.0f);
			break;
		case 2:
			pos = pos + v4(0.0f, -WEB_DIALOG_PAGE_SLIDE_HEIGHT, 0.0f, 0.0f);
			break;
		case 3:
			pos = pos + v4(-WEB_DIALOG_PAGE_SLIDE_WIDTH, 0.0f, 0.0f, 0.0f);
			break;
		case 4:
			pos = pos + v4(WEB_DIALOG_PAGE_SLIDE_WIDTH, 0.0f, 0.0f, 0.0f);
			break;
		}
		scene->SetPos(pos, new Timer(timeMs, WEB_DIALOG_PAGE_SLIDE_FUNC),
			      Widget::ANIM_MOVE, 2, 0.0f, NULL, NULL);
		scene->SetMetaAlpha(0.0f, new Timer(timeMs, WEB_DIALOG_PAGE_SLIDE_FUNC),
				    Widget::ANIM_META_ALPHA, 2, 0.0f, HiddenCB, this);
	}
}

bool WebDialogPage::IsOpen()
{
	return m_plugin != NULL && m_plugin->PageRoot(m_id) != NULL;
}

Widget *WebDialogPage::FindChild(const IDParam &id, int32_t opt)
{
	Scene *scene;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL)
		return scene->FindChild(id, opt);
	return NULL;
}

void WebDialogPage::ShowChild(const IDParam &id, float timeMs)
{
	Scene *scene;
	Widget *widget;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL &&
	    (widget = scene->FindChild(id, 0)) != NULL) {
		if (timeMs > 0.0f)
			ShowDialogWidget(widget, new Timer(timeMs));
		else
			ShowDialogWidget(widget, NULL);
	}
}

void WebDialogPage::HideChild(const IDParam &id, float timeMs)
{
	Scene *scene;
	Widget *widget;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL &&
	    (widget = scene->FindChild(id, 0)) != NULL) {
		if (timeMs > 0.0f)
			HideDialogWidget(widget, new Timer(timeMs));
		else
			HideDialogWidget(widget, NULL);
	}
}

void WebDialogPage::ListenDecide(const IDParam &id)
{
	Scene *scene;
	Widget *widget;

	if (m_plugin != NULL && (scene = m_plugin->PageRoot(m_id)) != NULL &&
	    (widget = scene->FindChild(id, 0)) != NULL)
		widget->AddEventCallback(WEB_PAGE_EVENT_DECIDE, DecideCB, this);
}

void WebDialogPage::MakeButton(Widget *widget)
{
	if (widget != NULL) {
		widget->m_event_enable |= 0x10;
		widget->AddEventCallback(WEB_PAGE_EVENT_BUTTON, ButtonCB, this);
	}
}

void WebDialogPage::OnInit(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void WebDialogPage::OnPress(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void WebDialogPage::OnPressOut(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void WebDialogPage::OnUnused64()
{
}

void WebDialogPage::OnDecide(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void WebDialogPage::OnButton(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void WebDialogPage::OnUnused76()
{
}

void WebDialogPage::OnUnused80()
{
}

void WebDialogPage::OnUnused84()
{
}

void WebDialogPage::OnUnused88()
{
}

void WebDialogPage::OnFadeEnd(Timer *t, AnimListener *listener, void *animObj,
			      void *pageUserData, void *extraUserData)
{
	(void)t;
	(void)listener;
	(void)animObj;
	(void)pageUserData;
	(void)extraUserData;
}

void WebDialogPage::OnHidden()
{
}

void WebDialogPage::InitCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	if (userdata != NULL)
		((WebDialogPage *)userdata)->OnInit(type, self, e);
}

void WebDialogPage::PressCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	if (userdata != NULL)
		((WebDialogPage *)userdata)->OnPress(type, self, e);
}

void WebDialogPage::PressOutCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	if (userdata != NULL)
		((WebDialogPage *)userdata)->OnPressOut(type, self, e);
}

void WebDialogPage::DecideCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	if (userdata != NULL)
		((WebDialogPage *)userdata)->OnDecide(type, self, e);
}

void WebDialogPage::ButtonCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	if (userdata != NULL)
		((WebDialogPage *)userdata)->OnButton(type, self, e);
}

void WebDialogPage::FadeEndCB(Timer *t, AnimListener *listener, void *animObj,
			      void *pageUserData, void *extraUserData)
{
	if (pageUserData != NULL)
		((WebDialogPage *)pageUserData)->OnFadeEnd(t, listener, animObj, pageUserData,
							   extraUserData);
}

void WebDialogPage::HiddenCB(Timer *t, AnimListener *listener, void *animObj,
			     void *pageUserData, void *extraUserData)
{
	(void)t;
	(void)listener;
	(void)animObj;
	(void)extraUserData;
	if (pageUserData != NULL)
		((WebDialogPage *)pageUserData)->OnHidden();
}

/* ========================================================================= */
/* WebUiManagerBase                                                          */
/* ========================================================================= */

WebUiManagerBase::WebUiManagerBase() : m_plugin(NULL)
{
}

WebUiManagerBase::~WebUiManagerBase()
{
}

Plugin *WebUiManagerBase::GetPlugin()
{
	if (m_plugin != NULL)
		m_plugin->Notify(0);
	return m_plugin;
}

/* ========================================================================= */
/* WebPopupListPage                                                          */
/* ========================================================================= */

WebPopupListPage::WebPopupListPage(Plugin *plugin, const IDParam &id,
				   const Plugin::PageOpenParam &openParam)
	: WebDialogPage(plugin, id, openParam, Plugin::PageCloseParam())
{
}

WebPopupListPage::~WebPopupListPage()
{
}

int WebPopupListPage::Open()
{
	return WebDialogPage::Open();
}

int WebPopupListPage::Close()
{
	PopupListViewPopTo(0);
	return WebDialogPage::Close();
}

int WebPopupListPage::Activate()
{
	return WebDialogPage::Activate();
}

int WebPopupListPage::Inactivate()
{
	return WebDialogPage::Inactivate();
}

void WebPopupListPage::NotifyPopup(int32_t event, void *arg)
{
	Notify(event, arg);
}

void WebPopupListPage::OnInit(int32_t type, Handler *self, Event *e)
{
	(void)type;
	(void)self;
	(void)e;
}

void WebPopupListPage::CloseCB(int32_t selectedIndex, void *userdata)
{
	((WebPopupListPage *)userdata)->OnSelected(selectedIndex);
}

void WebPopupListPage::OnSelected(int32_t index)
{
	int32_t selected = index;

	if (selected < 0) {
		NotifyPopup(2, NULL);
		NotifyPopup(0, NULL);
	} else {
		NotifyPopup(1, &selected);
		NotifyPopup(0, NULL);
	}
	Close();
}

int WebPopupListPage::SetupConfig(PopupListViewConfig *cfg, const WebPopupListOption &opt)
{
	cfg->plugin = m_plugin;
	PopupListViewSetCloseCallback(cfg, CloseCB, this);
	if (opt.bindCb != NULL)
		PopupListViewSetBindCallback(cfg, opt.bindCb, opt.bindArg);

	cfg->alignX = 2;
	cfg->alignY = 1;
	if (opt.mode == 2) {
		cfg->checkMarkSide = 0;
		cfg->position = v4(0.0f, 0.0f, 0.0f, 0.0f);
		cfg->minSize.set_x(200.0f);
		cfg->maxSize.set_x(760.0f);
		cfg->anchorWidget = opt.anchorWidget;
		cfg->anchorRadius = opt.anchorRadius;
		cfg->style = 3;
		cfg->leftPad = 20.0f;
		cfg->rightPad = 20.0f;
	} else if (opt.mode == 1) {
		cfg->checkMarkSide = 0;
		cfg->position = v4(456.0f, -212.0f, 0.0f, 0.0f);
		cfg->minSize.set_x(200.0f);
		cfg->maxSize.set_x(760.0f);
		cfg->style = 2;
		cfg->leftPad = 20.0f;
		cfg->rightPad = 20.0f;
	} else {
		cfg->alignX = 0;
		cfg->alignY = 0;
		cfg->minSize = v4(760.0f, 440.0f, 0.0f, 0.0f);
		cfg->maxSize = v4(760.0f, 440.0f, 0.0f, 0.0f);
		cfg->style = 0;
		cfg->leftPad = 80.0f;
		cfg->rightPad = 32.0f;
	}
	return 0;
}

void WebPopupListPage::ShowItems(int32_t itemCount, const WebPopupListOption &opt)
{
	if (!IsOpen())
		return;

	PopupListViewConfig cfg;
	SetupConfig(&cfg, opt);
	cfg.itemCount = itemCount;
	cfg.initialSelectIndex = opt.initialIndex;
	cfg.checkMarkSide = 1;
	PopupListViewPush(cfg, 0, 0);
	if (cfg.itemCount <= 0)
		WebDialogPage::Close();
}

void WebPopupListPage::ShowLabels(const vector<wstring> &labels, const WebPopupListOption &opt)
{
	if (!IsOpen())
		return;

	PopupListViewConfig cfg;
	SetupConfig(&cfg, opt);
	cfg.legacyLabels = labels;
	cfg.initialSelectIndex = opt.initialIndex;
	cfg.checkMarkSide = 1;
	PopupListViewPush(cfg, 0, 0);
	if (cfg.legacyLabels.empty())
		WebDialogPage::Close();
}

/* ========================================================================= */
/* WebGuiDialog hierarchy                                                    */
/* ========================================================================= */

class WebGuiDialogCallbackHandler : public CommonGuiDialogHandler {
public:
	WebGuiDialogCallbackHandler(Plugin *plugin, CommonGuiDialogFunction func, void *arg)
		: m_plugin(plugin), m_func(func), m_arg(arg)
	{
	}

	virtual void operator()(SceInt32 value, SceInt32 button)
	{
		if (m_func != NULL)
			m_func(value, button, m_arg);
	}

	Plugin *m_plugin;
	CommonGuiDialogFunction m_func;
	void *m_arg;
};

WebGuiDialog::WebGuiDialog(const CommonGuiDialogLayout *layout)
	: m_param(), m_layout(layout), m_closeOnResult(true), m_dialogId(-1)
{
}

WebGuiDialog::~WebGuiDialog()
{
}

int WebGuiDialog::Open(const WebGuiDialogParam &param)
{
	const wchar_t *text;
	if (param.text.length() != 0)
		text = param.text.c_str();
	else
		text = param.plugin->GetString(param.textId);

	wstring textStr(text != NULL ? text : L"");
	wstring heading;
	int dialogId = SceCommonGuiDialog_6CE14F66(param.plugin, heading, textStr, m_layout,
						   ResultCB, this);
	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

int WebGuiDialog::Close()
{
	if (m_dialogId != -1)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
	return -1;
}

bool WebGuiDialog::IsOpen()
{
	return m_dialogId != -1;
}

void WebGuiDialog::ResultCB(SceInt32 value, SceInt32 button, void *arg)
{
	((WebGuiDialog *)arg)->OnResult(value, button);
}

WebGuiWaitDialog::WebGuiWaitDialog() : WebGuiDialog(&SceCommonGuiDialog_2A68B4A4)
{
}

void WebGuiWaitDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
}

WebGuiCancelWaitDialog::WebGuiCancelWaitDialog() : WebGuiDialog(&SceCommonGuiDialog_F8B2D7E1)
{
}

void WebGuiCancelWaitDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		WebGuiDialogResult res(m_param.name, 0);
		Notify(2, &res);
	}
}

WebGuiAlertDialog::WebGuiAlertDialog() : WebGuiDialog(&SceCommonGuiDialog_AF75CA6D)
{
}

void WebGuiAlertDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	int32_t decided = (button == 2) ? 0 : -1;
	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		WebGuiDialogResult res(m_param.name, decided);
		Notify(decided == 0 ? 1 : 0, &res);
	}
}

WebGuiConfirmDialog::WebGuiConfirmDialog() : WebGuiDialog(&SceCommonGuiDialog_92752DE2)
{
}

void WebGuiConfirmDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	int32_t decided = (button != 2) ? 1 : 0;
	int32_t event = (button == 2) ? 1 : 2;
	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		WebGuiDialogResult res(m_param.name, decided);
		Notify(event, &res);
	}
}

WebGuiProgressDialog::WebGuiProgressDialog()
	: WebGuiDialog(&SceCommonGuiDialog_446F8B49), m_progressBar(NULL)
{
}

int WebGuiProgressDialog::Open(const WebGuiDialogParam &param)
{
	int ret = WebGuiDialog::Open(param);
	if (ret == 0)
		m_progressBar = SceCommonGuiDialog_8947FC23(m_dialogId, 18);
	return ret;
}

int WebGuiProgressDialog::Close()
{
	if (m_dialogId != -1)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
	m_progressBar = NULL;
	return 0;
}

Widget *WebGuiProgressDialog::GetProgressBar()
{
	if (IsOpen())
		return m_progressBar;
	return NULL;
}

void WebGuiProgressDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		WebGuiDialogResult res(m_param.name, 0);
		Notify(2, &res);
	}
}

WebGuiErrorDialog::WebGuiErrorDialog() : WebGuiDialog(&SceCommonGuiDialog_AF75CA6D)
{
}

int WebGuiErrorDialog::OpenError(const WebGuiErrorDialogParam &param)
{
	CommonGuiMessageDialogParam msgParam;

	msgParam.resourcePlugin = param.plugin;
	msgParam.type = param.type;
	msgParam.messageId = param.textId.GetIDHash();
	msgParam.handler = new WebGuiDialogCallbackHandler(msgParam.resourcePlugin, ResultCB, this);
	msgParam.notifyClose = true;
	if (param.optionFlags != 0)
		msgParam.option.flags = param.optionFlags;
	msgParam.option.reserved = (uint32_t)param.optionExtra;
	if (param.addHistory)
		msgParam.buttonCount = 1;
	if (param.text.length() != 0)
		msgParam.title.format = param.text;

	int dialogId = SceCommonGuiDialog_20B141F1(&msgParam);
	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

int WebGuiErrorDialog::Close()
{
	if (m_dialogId != -1)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
	return -1;
}

void WebGuiErrorDialog::OnResult(SceInt32 value, SceInt32 button)
{
	(void)value;
	(void)button;
	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		WebGuiDialogResult res(m_param.name, 0);
		Notify(2, &res);
	}
}

WebGuiAuthDialog::WebGuiAuthDialog() : WebGuiDialog(&SceCommonGuiDialog_92752DE2)
{
}

int WebGuiAuthDialog::OpenAuth(const WebGuiAuthParam &param, const string &name)
{
	(void)name;
	int dialogId = WebOpenAuthGuiDialog(&param, ResultCB, this);
	if (dialogId < 0)
		return dialogId;
	m_dialogId = dialogId;
	return 0;
}

int WebGuiAuthDialog::Close()
{
	if (m_dialogId != -1)
		SceCommonGuiDialog_BC311DC0(m_dialogId);
	m_dialogId = -1;
	return -1;
}

struct WebGuiAuthNotifyArg : public WebGuiDialogResult {
	WebGuiAuthNotifyArg(const string &n, int32_t d, const string &u, const string &p)
		: WebGuiDialogResult(n, d), username(u), password(p)
	{
	}

	string username;
	string password;
};

void WebGuiAuthDialog::OnResult(SceInt32 value, SceInt32 button)
{
	int32_t decided = (button == 2) ? 0 : -1;
	string userStr;
	string passStr;

	Widget *userWidget = SceCommonGuiDialog_8947FC23(value, 22);
	if (userWidget != NULL && userWidget->IsInherit(TextBox::TypeName())) {
		TextBox *tb = (TextBox *)SceCommonGuiDialog_8947FC23(value, 22);
		if (tb != NULL) {
			wstring wideText;
			tb->GetString(wideText);
			Utf16ToUtf8(wideText, &userStr);
		}
	}

	Widget *passWidget = SceCommonGuiDialog_8947FC23(value, 28);
	if (passWidget != NULL && passWidget->IsInherit(TextBox::TypeName())) {
		TextBox *tb = (TextBox *)SceCommonGuiDialog_8947FC23(value, 28);
		if (tb != NULL) {
			wstring wideText;
			tb->GetString(wideText);
			Utf16ToUtf8(wideText, &passStr);
		}
	}

	if (IsOpen()) {
		if (m_closeOnResult)
			Close();
		WebGuiAuthNotifyArg arg(m_param.name, decided, userStr, passStr);
		Notify(decided == 0 ? 1 : 0, &arg);
	}
}

/* ========================================================================= */
/* AuthDialog low-level CommonGuiDialog builder (0x8100bbe4)                 */
/* ========================================================================= */

static const CommonGuiDialogButton s_authDialogButtons[3] = {
	{ 12, WEB_RCO_BTN_LABEL_CANCEL, 3, WEB_RCO_BTN_STYLE_CANCEL },
	{ 13, WEB_RCO_BTN_LABEL_OK,     2, WEB_RCO_BTN_STYLE_OK     },
	{  0, 0,                        0, 0                        }
};

static void AuthTextBoxEnterCB(int32_t type, Handler *self, Event *e, void *userdata)
{
	(void)type;
	(void)self;
	(void)e;
	if (userdata != NULL)
		((TextBox *)userdata)->EndEdit();
}

int WebOpenAuthGuiDialog(const WebGuiAuthParam *param,
			 CommonGuiDialogFunction cb, void *userdata)
{
	CommonGuiDialogPage page = {
		{ WEB_RCO_DLG_PAGE_BASE, WEB_RCO_DLG_PAGE_STYLE, WEB_RCO_DLG_PAGE_AUTH }
	};
	Dialog::PartsList parts[7] = {
		{ 23, IDParam(WEB_RCO_DLG_PART_TEXT1) },
		{ 24, IDParam(WEB_RCO_DLG_PART_TEXT2) },
		{ 22, IDParam(0x174D65DCU) },
		{ 28, IDParam(0xCE7DDDFCU) },
		{ 12, IDParam(WEB_RCO_DLG_PART_BTN1) },
		{ 13, IDParam(WEB_RCO_DLG_PART_BTN2) },
		{  0, IDParam("") }
	};

	CommonGuiLayoutDialogParam layoutParam;
	layoutParam.resourcePlugin = param->resourcePlugin;
	layoutParam.priority = param->priority;
	layoutParam.notifyClose = param->notifyClose;
	layoutParam.layout.page = &page;
	layoutParam.layout.parts = parts;
	layoutParam.layout.buttons = s_authDialogButtons;
	layoutParam.handler = new WebGuiDialogCallbackHandler(param->resourcePlugin, cb, userdata);

	int dialogId = SceCommonGuiDialog_CCFCD9A6(&layoutParam);
	if (dialogId >= 0) {
		Widget *wHost = SceCommonGuiDialog_8947FC23(dialogId, 23);
		if (wHost != NULL && wHost->IsInherit(Text::TypeName())) {
			Text *t = (Text *)SceCommonGuiDialog_8947FC23(dialogId, 23);
			if (t != NULL) {
				wstring ws;
				Utf8ToUtf16(param->host, &ws, 0);
				t->SetString(ws);
			}
		}

		Widget *wRealm = SceCommonGuiDialog_8947FC23(dialogId, 24);
		if (wRealm != NULL && wRealm->IsInherit(Text::TypeName())) {
			Text *t = (Text *)SceCommonGuiDialog_8947FC23(dialogId, 24);
			if (t != NULL) {
				wstring ws;
				Utf8ToUtf16(param->realm, &ws, 0);
				t->SetString(ws);
			}
		}

		TextBox::ImeParam imeParam;
		imeParam.type = 1;

		Widget *wUser = SceCommonGuiDialog_8947FC23(dialogId, 22);
		if (wUser != NULL && wUser->IsInherit(TextBox::TypeName())) {
			TextBox *tb = (TextBox *)SceCommonGuiDialog_8947FC23(dialogId, 22);
			if (tb != NULL) {
				tb->SetImeParam(imeParam);
				wstring ws;
				Utf8ToUtf16(param->username, &ws, 0);
				tb->SetString(ws);
				tb->AddEventCallback(0x1000000B, AuthTextBoxEnterCB, tb);
			}
		}

		Widget *wPass = SceCommonGuiDialog_8947FC23(dialogId, 28);
		if (wPass != NULL && wPass->IsInherit(TextBox::TypeName())) {
			TextBox *tb = (TextBox *)SceCommonGuiDialog_8947FC23(dialogId, 28);
			if (tb != NULL) {
				tb->SetImeParam(imeParam);
				tb->SetPasswordMode(true);
				wstring ws;
				Utf8ToUtf16(param->password, &ws, 0);
				tb->SetString(ws);
				tb->AddEventCallback(0x1000000B, AuthTextBoxEnterCB, tb);
			}
		}
	}
	return dialogId;
}
