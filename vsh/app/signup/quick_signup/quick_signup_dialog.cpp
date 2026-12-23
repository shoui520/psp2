#include "quick_signup_dialog.h"
#include "signin_ext_internal.h"
#include "quick_signup_internal.h"
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button_base.h>
#include <widget/w_scroll_view_base.h>
#include <kernel/regmgr.h>
#include <np/np_error.h>

extern "C" int SceShellUtil_BB54D049(int mode, uint32_t errorCode, int opt);

using namespace paf;
using namespace paf::ui;

static const math::v4 s_dialogBackground(0.15f, 0.13f, 0.26f, 1.0f);

static QuickSignupDialog *s_popupDialog;
static Callback1<int32_t> *s_popupCallback;
static QuickSignupDialog *s_errorDialog;
static Callback0 *s_errorCallback;
static QuickSignupDialog *s_listDialog;
static Callback1<int32_t> *s_listDialogCallback;

void QuickSignupPopupInit(void)
{
	s_popupDialog = NULL;
	s_popupCallback = NULL;
}

void QuickSignupPopupTerm(void)
{
	if (s_popupDialog != NULL) {
		s_popupDialog->Close(false);
		delete s_popupDialog;
		s_popupDialog = NULL;
		if (s_popupCallback != NULL) {
			delete s_popupCallback;
			s_popupCallback = NULL;
		}
	}
}

void QuickSignupErrorInit(void)
{
	s_errorDialog = NULL;
	s_errorCallback = NULL;
}

void QuickSignupErrorTerm(void)
{
	if (s_errorDialog != NULL) {
		s_errorDialog->Close(false);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			delete s_errorCallback;
			s_errorCallback = NULL;
		}
	}
}

void QuickSignupListDialogInit(void)
{
}

void QuickSignupListDialogTerm(void)
{
	if (s_listDialog != NULL) {
		s_listDialog->Close(false);
		delete s_listDialog;
		s_listDialog = NULL;
		if (s_listDialogCallback != NULL) {
			delete s_listDialogCallback;
			s_listDialogCallback = NULL;
		}
	}
}

void QuickSignupPopupCloseImmediate(void)
{
	if (s_popupDialog != NULL) {
		s_popupDialog->Close(false);
		delete s_popupDialog;
		s_popupDialog = NULL;
		if (s_popupCallback != NULL) {
			delete s_popupCallback;
			s_popupCallback = NULL;
		}
	}
}

void QuickSignupErrorCloseImmediate(void)
{
	if (s_errorDialog != NULL) {
		s_errorDialog->Close(false);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			delete s_errorCallback;
			s_errorCallback = NULL;
		}
	}
}

void QuickSignupListDialogCloseImmediate(void)
{
	if (s_listDialog != NULL) {
		s_listDialog->Close(false);
		delete s_listDialog;
		s_listDialog = NULL;
		if (s_listDialogCallback != NULL) {
			delete s_listDialogCallback;
			s_listDialogCallback = NULL;
		}
	}
}

static inline void ClosePopup(int32_t result)
{
	if (s_popupDialog != NULL) {
		s_popupDialog->Close(true);
		delete s_popupDialog;
		s_popupDialog = NULL;
		if (s_popupCallback != NULL) {
			Callback1<int32_t> *cb = s_popupCallback;
			s_popupCallback = NULL;
			if (result != -2)
				cb->Invoke(result);
			delete cb;
		}
	}
}

void QuickSignupPopupClose(int32_t result)
{
	ClosePopup(result);
}


template <typename Obj>
class MemberCommonGuiHandler : public CommonGuiDialogHandler {
public:
	typedef void (Obj::*Method)(SceInt32, void *);

	MemberCommonGuiHandler(Obj *obj, Method method, void *userData = NULL)
		: m_obj(obj), m_method(method), m_userData(userData)
	{
	}

	virtual ~MemberCommonGuiHandler() {}

	virtual void operator()(SceInt32, SceInt32 button)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(button, m_userData);
	}

	Obj *m_obj;
	Method m_method;
	void *m_userData;
};

class SignupPopupDialog : public QuickSignupDialog {
public:
	SignupPopupDialog() : QuickSignupDialog(), m_busyIndicator(NULL), m_powerTick() {}
	virtual ~SignupPopupDialog() {}

	void ShowCommonGui(const wstring &text, const CommonGuiDialogLayout &layout);
	void SetupPanelReadyShow(void);
	void ShowBusy(void);

	virtual void PlayOpenAnim(void);
	virtual void PlayCloseAnim(void);
	virtual void Close(bool animate);

	void ShowRetry();
	void OnPanelReady(EventListener *listener, int32_t type, Handler *self, Event *e, void *userData);
	void OnCommonGuiButton(SceInt32 button, void *userData);

	Widget *m_busyIndicator;
	PowerTickGuard m_powerTick;
};

void SignupPopupDialog::ShowCommonGui(const wstring &text, const CommonGuiDialogLayout &layout)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = QuickSignupPlugin::GetPlugin();
	param.handler = new MemberCommonGuiHandler<SignupPopupDialog>(
		this, &SignupPopupDialog::OnCommonGuiButton);
	param.text = text;
	param.layout = layout;
	*(math::v4 *)param.bgColor = s_dialogBackground;
	*(math::v4 *)param.dimmerColor = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	param.soundId = 0xE0D9F918U;

	int32_t id = SceCommonGuiDialog_CCFCD9A6(&param);
	if (id >= 0) {
		m_commonDialogId = id;
		QuickSignupDialog::PrepareAndShow(true);
	}
}

void SignupPopupDialog::SetupPanelReadyShow(void)
{
	m_panel->Show(0xff, NULL, NULL, 0.0f);
	m_panel->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_panel->AddEventListener(
		0x20100004,
		new SignupEventListener<SignupPopupDialog>(
			this, &SignupPopupDialog::OnPanelReady, NULL),
		false);
	QuickSignupDialog::PrepareAndShow(false);
}

void SignupPopupDialog::ShowBusy(void)
{
	m_pageId.SetIDHash(0xE6DE5320U);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 2;
	m_scene = QuickSignupPageOpenWithParam(m_pageId, openParam);
	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);
	m_busyIndicator = m_scene->FindChild(IDParam(0xE18A89F9U), 0);

	SetupPanelReadyShow();
	m_powerTick.Enable();
}

void SignupPopupDialog::PlayOpenAnim(void)
{
	QuickSignupDialog::PlayOpenAnim();
	if (m_busyIndicator != NULL)
		static_cast<BusyIndicator *>(m_busyIndicator)->Start();
}

void SignupPopupDialog::PlayCloseAnim(void)
{
	if (m_busyIndicator != NULL)
		static_cast<BusyIndicator *>(m_busyIndicator)->Stop();
	QuickSignupDialog::PlayCloseAnim();
}

void SignupPopupDialog::Close(bool animate)
{
	if (animate && m_panel != NULL &&
	    m_panel->m_map_e_listener.find(0x20100004) != m_panel->m_map_e_listener.end()) {
		animate = false;
	}
	QuickSignupDialog::Close(animate);
}

void SignupPopupDialog::OnPanelReady(EventListener *listener, int32_t type, Handler *self, Event *e, void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	m_panel->DeleteEventListener(0x20100004, listener);
	SigninExtPlayCommonSE(4);
	PlayOpenAnim();
}

void SignupPopupDialog::ShowRetry()
{
	ShowCommonGui(wstring(QuickSignupGetString(IDParam(0xC8515C03U))), SceCommonGuiDialog_6CD802FC);
}

void SignupPopupDialog::OnCommonGuiButton(SceInt32 button, void *)
{
	int32_t result = -3;
	switch (button) {
	case 2:
	case 4:
		result = 0;
		break;
	case 3:
	case 5:
		result = -1;
		break;
	}
	SceCommonGuiDialog_BC311DC0(m_commonDialogId);
	m_commonDialogId = -1;
	ClosePopup(result);
}

int32_t QuickSignupPopupShow(int32_t type, const wstring &, Widget *parent, Callback1<int32_t> *callback)
{
	if (s_popupDialog != NULL) {
		s_popupDialog->Close(true);
		delete s_popupDialog;
		s_popupDialog = NULL;
		if (s_popupCallback != NULL) {
			Callback1<int32_t> *old = s_popupCallback;
			s_popupCallback = NULL;
			delete old;
		}
	}

	SignupPopupDialog *dialog = new SignupPopupDialog();
	s_popupDialog = dialog;
	if (dialog == NULL) {
		delete callback;
		return SIGNIN_EXT_ERROR_NOMEM;
	}

	dialog->m_parentScene = parent;
	switch (type) {
	case 0:
		dialog->ShowBusy();
		break;
	case 1:
		dialog->ShowRetry();
		break;
	}
	s_popupCallback = callback;
	return 0;
}

void SignupScrollListEdge::Attach(Widget *parent, Widget *target, const IDParam &style,
				  const math::v4 &pos, const math::v4 &size)
{
	m_listEdge = static_cast<ListEdge *>(
		QuickSignupCreateWidget(parent, ListEdge::TypeName(), IDParam(0U), style));
	m_listEdge->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	if (size == math::v4(0.0f, 0.0f, 0.0f, 0.0f))
		m_listEdge->SetAdjust(1, 1, 1);
	else
		m_listEdge->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	m_listEdge->AttachTarget(target);
}

static void LookupErrorMessage(int32_t error, wstring &message)
{
	IDParam id;
	switch (error) {
	case SCE_NP_COMMERCE2_ERROR_SERVER_MAINTENANCE:
		id.SetIDHash(0xD679B275U);
		break;
	case (int32_t)0x81000001:
		id.SetIDHash(0xEDDAFC59U);
		break;
	}
	message = QuickSignupGetString(id);
}

static void BuildErrorContent(Widget *parent, int32_t error)
{
	IDParam templateId(0x06A73A4EU);
	if (QuickSignupTemplateOpen(parent, templateId, Plugin::TemplateOpenParam()) < 0)
		return;

	wstring message;
	LookupErrorMessage(error, message);
	Widget *text = parent->FindChild(IDParam(0x8A59ACDDU), 0);
	text->m_name.m_id = 0;
	text->SetString(message);
}

class SignupErrorDialog : public QuickSignupDialog {
public:
	virtual ~SignupErrorDialog() {}
	void OpenCustom(int32_t error);
	void OpenSystemError(int32_t error);
	void OnCustomOkClicked(EventListener *, int32_t, Handler *, Event *, void *);
	void CloseAndNotify(void *);

	SignupScrollListEdge m_edgeBinder;
};

void SignupErrorDialog::OpenCustom(int32_t error)
{
	m_pageId.SetIDHash(0x70161365U);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 3;
	m_scene = QuickSignupPageOpenWithParam(m_pageId, openParam);
	if (m_scene == NULL)
		return;

	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);
	ScrollViewBase *scrollView = static_cast<ScrollViewBase *>(
		m_scene->FindChild(IDParam(RCO_DIALOG_SCROLL), 0));
	Widget *bar = m_scene->FindChild(IDParam(RCO_DIALOG_SCROLLBAR), 0);
	bar->SetParent(m_panel, NULL, 0);
	bar->SetAnchor(2, bar->m_anchor_y, bar->m_anchor_z, NULL);
	bar->SetAlign(2, bar->m_align_y, bar->m_align_z, NULL);
	bar->SetPos(math::v4(-12.0f, 32.0f, 0.0f, 0.0f), NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	scrollView->SetScrollBarController(new NoopScrollBarController());
	m_edgeBinder.Attach(m_scene->FindChild(IDParam(RCO_DIALOG_SCROLL), 0), m_panel,
			    IDParam(0x029DCE97U), math::v4(0.0f, 0.0f, 0.0f, 0.0f),
			    math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	BuildErrorContent(m_scene->FindChild(IDParam(RCO_DIALOG_CONTENT), 0), error);
	m_scene->FindChild(IDParam(RCO_BTN_ERROR_OK), 0)->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new SignupEventListener<SignupErrorDialog>(this, &SignupErrorDialog::OnCustomOkClicked, NULL),
		false);
	SigninExtPlayCommonSE(5);
}

template <typename Obj>
class SignupErrorHandler : public CommonGuiDialogHandler {
public:
	typedef void (Obj::*Method)(void *);

	SignupErrorHandler(Obj *obj, Method method, void *userData = NULL)
		: m_obj(obj), m_method(method), m_userData(userData)
	{
	}

	virtual ~SignupErrorHandler() {}

	virtual void operator()(SceInt32, SceInt32)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(m_userData);
	}

	Obj *m_obj;
	Method m_method;
	void *m_userData;
};

void SignupErrorDialog::OpenSystemError(int32_t error)
{
	CommonGuiMessageDialogParam param(error);
	param.resourcePlugin = QuickSignupPlugin::GetPlugin();
	param.handler = new SignupErrorHandler<SignupErrorDialog>(this, &SignupErrorDialog::CloseAndNotify);
	*(math::v4 *)param.bgColor = s_dialogBackground;
	*(math::v4 *)param.dimmerColor = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	int32_t id = SceCommonGuiDialog_20B141F1(&param);
	if (id >= 0)
		m_commonDialogId = id;
}

static inline void CloseErrorDialog()
{
	if (s_errorDialog != NULL) {
		s_errorDialog->Close(true);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			Callback0 *cb = s_errorCallback;
			s_errorCallback = NULL;
			cb->Invoke();
			delete cb;
		}
	}
}

void SignupErrorDialog::OnCustomOkClicked(EventListener *, int32_t, Handler *, Event *, void *)
{
	SigninExtPlayCommonSE(0);
	CloseErrorDialog();
}

void SignupErrorDialog::CloseAndNotify(void *)
{
	m_commonDialogId = -1;
	CloseErrorDialog();
}

int32_t QuickSignupErrorShow(int32_t error, Widget *parent, Callback0 *callback)
{
	if (s_errorDialog != NULL) {
		s_errorDialog->Close(true);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			Callback0 *old = s_errorCallback;
			s_errorCallback = NULL;
			delete old;
		}
	}
	QuickSignupPopupClose(-2);

	SignupErrorDialog *dialog = new SignupErrorDialog();
	s_errorDialog = dialog;
	if (dialog == NULL) {
		delete callback;
		return SIGNIN_EXT_ERROR_NOMEM;
	}
	dialog->m_parentScene = parent;
	{
		wstring message;
		LookupErrorMessage(error, message);
		if (!message.empty())
			dialog->OpenCustom(error);
		else if (((error >> 16) & 0xfff) == 0xd)
			SceShellUtil_BB54D049(sceRegMgrIsBlueScreen(error) == 1 ? 4 : 5, error, 0);
		else
			dialog->OpenSystemError(error);
		dialog->QuickSignupDialog::PrepareAndShow(true);
	}
	s_errorCallback = callback;
	return 0;
}
