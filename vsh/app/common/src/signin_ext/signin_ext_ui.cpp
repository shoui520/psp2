/*
 * SceSigninExt (vs0:sys/external/signin_ext.suprx):
 * Flow scenes (ResetPasswordDone, Eula, CompleteNotice, InitSession,
 * SessionExpired, TermSession, ChangePassword, VerifyDob), PageBase with
 * PageTurn animations, PopupDialog/ErrorDialog managers, form rows
 * (TextFieldRow, DobFieldRow, SelectListFieldRow, PasswordInputGroup),
 * RichTextController, IME/TextBox helpers, HeaderBar/FooterBar,
 * environment helpers, and CountryTable/CountryModel.
 */
#define PAF_VECTOR_INLINE_WSTRING_DTOR
#define PAF_ARL_NO_TILE_SIZE
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/math.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <framework.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/surface/surface.h>
#include <inputdevice/inputdevice.h>
#include <math/using_vectormath/quaternion.h>
#include <math/using_vectormath/v2.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/core/animlistener.h>
#include <widget/core/event.h>
#include <widget/core/handler.h>
#include <widget/core/widget.h>
#include <widget/w_box.h>
#include <widget/w_busyindicator.h>
#include <widget/w_button_base.h>
#include <widget/w_pageturn.h>
#include <widget/w_rich_text.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_scroll_bar.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include <widget/wutil.h>
#include "signin_ext_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::ui;

PAF_VECTOR_INLINE_DTOR(SceUInt32)
PAF_VECTOR_INLINE_DTOR(int32_t)

/* ---- Static state ---- */

static vector<CountryEntry> s_countryList((allocator<CountryEntry>()));
static int32_t s_savedSystemLocale = -1;
int32_t g_pageTransitionMode = 1;
static TextBox *s_suspendedEditTextBox = NULL;

void SigninExtSetPageTransitionMode(int32_t mode)
{
	g_pageTransitionMode = mode;
}

/* ---- PageRotateAnimListener & SceneBase / PageBase ---- */

static void ApplyPivotRotation(Widget *widget, const math::v4 &origPos,
			       const math::quaternion &origQuat,
			       const math::v4 &pivot, const math::v4 &axis,
			       float angle)
{
	if (widget == NULL)
		return;
	float half = angle * 0.5f;
	float s = sce_paf_sinf(half);
	float c = sce_paf_cosf(half);
	math::quaternion q(axis.extract_x() * s, axis.extract_y() * s,
			   axis.extract_z() * s, c);
	math::v4 offset = origPos - pivot;
	math::quaternion p(offset.extract_x(), offset.extract_y(), offset.extract_z(), 0.0f);
	math::quaternion qConj(sce::Vectormath::Simd::Aos::conj(q.getImpl()));
	math::quaternion rotated = (q * p) * qConj;
	math::v4 newPos = math::v4(sce::Vectormath::Simd::Aos::Vector4(rotated.getImpl())) + pivot;
	widget->SetPos_core(newPos, 0xFF01, false);
	math::quaternion newQuat = origQuat * q;
	widget->SetQuat_core(newQuat, 0xFF08);
}

class PageRotateAnimListener : public AnimListener {
public:
	PageRotateAnimListener(Timer *timer, Widget *target,
			       const math::v4 &pivot, const math::v4 &axis, float angle);
	virtual ~PageRotateAnimListener() {}

	virtual void OnTick(void *tickContext, void *userContext);

	math::v4 m_axis;
	float m_angle;
	math::v4 m_pivot;
	math::v4 m_origPos;
	math::quaternion m_origQuat;
};

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
SceneBase::SceneBase() : m_finishCallback(NULL), m_result(0x7FFFFFFF)
{
}

SceneBase::~SceneBase()
{
}
#endif

void SceneBase::Start(Callback1<int32_t> *callback)
{
	m_finishCallback = callback;
}

void SceneBase::Finish(void)
{
	if (SigninExtTaskIsRunning()) {
		SigninExtTaskCancel();
		return;
	}
	SigninExtCloseAllDialogs();
	if (m_finishCallback != NULL) {
		Callback1<int32_t> *callback = m_finishCallback;
		m_finishCallback = NULL;
		callback->Invoke(m_result);
		delete callback;
	}
}

void SceneBase::Abort(void)
{
	m_result = -2;
	Finish();
}

void SceneBase::OnSessionExpired(void)
{
	Callback0 *callback = new MemberCallback0<SceneBase>(
		this, &SceneBase::OnSessionExpiredClosed);
	ErrorDialogParam err(IDParam(0U), SCE_NP_COMMERCE2_SERVER_ERROR_SESSION_EXPIRED);
	SigninExtErrorShow(&err, NULL, callback);
}

void SceneBase::OnSessionExpiredClosed(void *userData)
{
	(void)userData;
	m_result = -3;
	Finish();
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
PageBase::PageBase(const IDParam &pageId)
	: SceneBase(), m_pageId(pageId), m_scene(NULL)
{
}

PageBase::~PageBase()
{
}
#endif

void PageBase::Start(Callback1<int32_t> *callback)
{
	SceneBase::Start(callback);
	Open();
}

void PageBase::Finish(void)
{
	SceneBase::Finish();
}

void PageBase::Abort(void)
{
	if (m_result == 0x7FFFFFFF) {
		CloseWithResult(-2);
		return;
	}
	m_result = -2;
	SigninExtPageClose(m_pageId);
	m_scene = NULL;
	inputdevice::Unlock(0x7FU);
	Finish();
}

void PageBase::OnSessionExpired(void)
{
	Scene *scene = m_scene;
	Callback0 *callback = new MemberCallback0<PageBase>(
		this, &PageBase::OnSessionExpiredClosed);
	ErrorDialogParam err(IDParam(0U), SCE_NP_COMMERCE2_SERVER_ERROR_SESSION_EXPIRED);
	SigninExtErrorShow(&err, scene, callback);
}

void PageBase::OnSessionExpiredClosed(void *userData)
{
	(void)userData;
	CloseWithResult(-3);
}

PageRotateAnimListener::PageRotateAnimListener(Timer *timer, Widget *target,
					       const math::v4 &pivot,
					       const math::v4 &axis, float angle)
	: AnimListener(timer, target, NULL, NULL, NULL),
	  m_axis(axis), m_angle(angle), m_pivot(pivot),
	  m_origQuat(0.0f, 0.0f, 0.0f, 1.0f)
{
	if (m_widget != NULL) {
		m_origPos = m_widget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		m_origQuat = m_widget->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f));
	}
}

void PageBase::PlayOpenAnim(void)
{
	if (g_pageTransitionMode == 0)
		return;

	if (g_pageTransitionMode == 1) {
		m_scene->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_scene->SetMetaAlpha(1.0f,
				      new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				      Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	} else if (g_pageTransitionMode == 2) {
		ApplyPivotRotation(m_scene,
				   m_scene->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f)),
				   m_scene->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f)),
				   math::v4(0.0f, 0.0f, 500.0f, 0.0f),
				   math::v4(0.0f, 1.0f, 0.0f, 0.0f), -1.5707964f);
		PageRotateAnimListener *anim = new PageRotateAnimListener(
			new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			m_scene, math::v4(0.0f, 0.0f, 500.0f, 0.0f),
			math::v4(0.0f, 1.0f, 0.0f, 0.0f), 1.5707964f);
		m_scene->SetAnimListener(0xFF0000, anim, 2);
	} else if (g_pageTransitionMode == 3) {
		ApplyPivotRotation(m_scene,
				   m_scene->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f)),
				   m_scene->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f)),
				   math::v4(-480.0f, 0.0f, 0.0f, 0.0f),
				   math::v4(0.0f, 1.0f, 0.0f, 0.0f), 1.5707964f);
		PageRotateAnimListener *anim = new PageRotateAnimListener(
			new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			m_scene, math::v4(-480.0f, 0.0f, 0.0f, 0.0f),
			math::v4(0.0f, 1.0f, 0.0f, 0.0f), -1.5707964f);
		m_scene->SetAnimListener(0xFF0000, anim, 2);
	}
}
void PageBase::Open(void)
{
	m_scene = SigninExtPageOpen(m_pageId);
	ScePafWidget_42C5A4D4(m_scene, 0, 0);
	OnCreate();
	PlayOpenAnim();
}

void PageBase::PlayCloseAnim(void)
{
	if (g_pageTransitionMode == 0) {
		SigninExtPageClose(m_pageId);
		m_scene = NULL;
		inputdevice::Unlock(0x7FU);
		Finish();
		return;
	}

	if (g_pageTransitionMode == 1) {
		m_scene->SetMetaAlpha(0.0f,
				      new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				      Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
	} else {
		m_scene->SetMetaAlpha(0.2f,
				      new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				      Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
		if (g_pageTransitionMode == 2) {
			PageRotateAnimListener *anim = new PageRotateAnimListener(
				new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				m_scene, math::v4(-480.0f, 0.0f, 0.0f, 0.0f),
				math::v4(0.0f, 1.0f, 0.0f, 0.0f), 1.5707964f);
			m_scene->SetAnimListener(0xFF0000, anim, 2);
			SigninExtPlayCommonSE(0);
		} else if (g_pageTransitionMode == 3) {
			PageRotateAnimListener *anim = new PageRotateAnimListener(
				new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				m_scene, math::v4(0.0f, 0.0f, 500.0f, 0.0f),
				math::v4(0.0f, 1.0f, 0.0f, 0.0f), -1.5707964f);
			m_scene->SetAnimListener(0xFF0000, anim, 2);
			SigninExtPlayCommonSE(2);
		}
	}

	m_scene->SetTimerListener(
		Handler::CB_TIMEOUT, 300.0f,
		new MemberEventListener<PageBase>(this, &PageBase::OnCloseTimer, NULL));
}

void PageBase::CloseWithResult(int32_t result)
{
	m_result = result;
	inputdevice::Lock(0x7FU);
	SetupCloseTransition();
	PlayCloseAnim();
}

void PageBase::SetupCloseTransition(void)
{
	int32_t mode;
	if (m_result < 0 || m_result == 1)
		mode = 0;
	else if (m_result == 2)
		mode = 3;
	else
		mode = 2;
	g_pageTransitionMode = mode;
}

void PageBase::OnCloseTimer(EventListener *listener, int32_t type, Handler *self, Event *e,
			    void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	SigninExtPageClose(m_pageId);
	m_scene = NULL;
	inputdevice::Unlock(0x7FU);
	Finish();
}

void PageBase::OnButtonPressed(int32_t buttonId, void *userData)
{
	(void)userData;
	switch (buttonId) {
	case 0: {
		SigninExtPopupShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *cb = new SceneTaskCallback<PageBase>(
			this, &PageBase::OnLogoutDone);
		SigninExtTaskStart(new Commerce2LogoutTask(cb));
		break;
	}
	case 1:
		CloseWithResult(0);
		break;
	}
}

void PageBase::OnLogoutDone(int32_t result, void *userData)
{
	(void)result;
	(void)userData;
	SigninExtPopupClose(-2);
	SigninExtPlayCommonSE(1);
	CloseWithResult(-1);
}

void PageRotateAnimListener::OnTick(void *tickContext, void *userContext)
{
	(void)tickContext;
	(void)userContext;
	ApplyPivotRotation(m_widget, m_origPos, m_origQuat, m_pivot, m_axis,
			   m_angle * m_timer->m_mapped_x);
}

/* ---- ResetPasswordDoneScene ---- */

void ResetPasswordDoneScene::ShowConfirmPopup(void)
{
	wstring email(m_email);
	SigninExtPopupShow(4, email, NULL,
			   new MemberCallback1<ResetPasswordDoneScene, int32_t>(
				   this, &ResetPasswordDoneScene::OnConfirmResult));
}

void ResetPasswordDoneScene::Start(Callback1<int32_t> *callback)
{
	SceneBase::Start(callback);
	m_email = g_credentialsModel->m_credentials.m_id.m_buf;
	ShowConfirmPopup();
}

void ResetPasswordDoneScene::OnConfirmResult(int32_t result, void *userData)
{
	(void)userData;
	if (result > -2) {
		if (result >= 0) {
			if (result == 0) {
				SigninExtPopupShow(2, NULL, NULL,
						   new MemberCallback1<ResetPasswordDoneScene, int32_t>(
							   this, &ResetPasswordDoneScene::OnBusyCancel));
				Callback1<int32_t> *cb = new SceneCancelTaskCallback<ResetPasswordDoneScene>(
					this, &ResetPasswordDoneScene::OnResetMailDone);
				SigninExtTaskStart(new Commerce2ResetPasswordTask(cb));
			}
		} else {
			m_result = 0;
			Finish();
		}
	} else if (result == -3) {
		wstring email(m_email);
		SigninExtPopupShow(5, email, NULL,
				   new MemberCallback1<ResetPasswordDoneScene, int32_t>(
					   this, &ResetPasswordDoneScene::OnHelpClosed));
	}
}
void ResetPasswordDoneScene::OnHelpClosed(int32_t result, void *userData)
{
	(void)result;
	(void)userData;
	ShowConfirmPopup();
}

void ResetPasswordDoneScene::OnSentOk(int32_t result, void *userData)
{
	(void)result;
	(void)userData;
	m_result = 0;
	Finish();
}

void ResetPasswordDoneScene::OnBusyCancel(int32_t result, void *userData)
{
	(void)userData;
	if (result == -1)
		SigninExtTaskCancel();
}

void ResetPasswordDoneScene::OnResetMailDone(int32_t result, void *userData)
{
	(void)userData;
	SigninExtPopupClose(-2);
	if (result >= 0) {
		wstring msg = SigninExtFormatMessage(SigninExtGetString(IDParam(0x353BC01DU)),
						     m_email);
		SigninExtPopupShow(6, msg, NULL,
				   new MemberCallback1<ResetPasswordDoneScene, int32_t>(
					   this, &ResetPasswordDoneScene::OnSentOk));
	} else if (result == -1) {
		ShowConfirmPopup();
	} else {
		Callback0 *callback = new MemberCallback0<ResetPasswordDoneScene, int32_t>(
			this, &ResetPasswordDoneScene::OnErrorDismissed, result);
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, NULL, callback);
	}
}

void ResetPasswordDoneScene::OnErrorDismissed(int32_t errCode)
{
	if (errCode != -2141908877 && errCode != -2130706424) {
		ShowConfirmPopup();
		return;
	}
	m_result = -3;
	Finish();
}

/* ---- EulaScene ---- */

EulaScene::EulaScene()
	: PageBase(IDParam(RCO_PAGE_TOSUA)),
	  m_header(),
	  m_langRow(),
	  m_richTextCtrl(),
	  m_buttonBase(NULL),
	  m_langModel(),
	  m_urlBuilder(),
	  m_account(NULL),
	  m_showBusy(false),
	  m_loading(false)
{
}

void EulaScene::Finish(void)
{
	if (m_richTextCtrl.m_active)
		m_richTextCtrl.CancelAndNotify();
	else
		PageBase::Finish();
}

void EulaScene::StartLoadDocument(void)
{
	if (m_showBusy)
		SigninExtPopupShow(2, NULL, m_scene,
				   new PopupResultCallback<EulaScene>(
					   this, &EulaScene::OnBusyPopupResult));
	m_urlBuilder.SetLanguage(m_langModel.GetLanguageCode(m_langModel.m_selectedIndex));
	m_richTextCtrl.m_richText->Hide(0xff, NULL, NULL, 0.0f);
	m_loading = true;
	m_richTextCtrl.LoadUrl(m_urlBuilder.GetUrl());
}

void EulaScene::OnCreate(void)
{
	m_account = g_accountInfoModel;
	m_langModel = m_account->m_language;
	m_header.Init(m_scene, IDParam(0x7BD1C964U));

	RichText *richText =
		static_cast<RichText *>(m_scene->FindChild(IDParam(0xE9B9C88BU), 0));
	Widget *langBase = m_scene->FindChild(IDParam(0x00900E9AU), 0);
	Widget *scrollBar = m_scene->FindChild(IDParam(0xD2C8F0C2U), 0);
	m_buttonBase = m_scene->FindChild(IDParam(0x67B23A7CU), 0);
	Widget *notAcceptButton = m_buttonBase->FindChild(IDParam(0x43014FF2U), 0);
	Widget *acceptButton = m_buttonBase->FindChild(IDParam(0x2A371B86U), 0);

	float topMargin = langBase->GetSize(0)->extract_y();
	if (m_langModel.GetCount() > 1) {
		{
			IDParam nameId(0x04D5D3A9U);
			Widget *nameWidget = langBase->FindChild(nameId, 0);
			IDParam buttonId(0x4A406452U);
			Widget *buttonWidget = langBase->FindChild(buttonId, 0);
			IDParam labelId(0x3B761AF1U);
			m_langRow.Bind(nameWidget, buttonWidget, labelId, labelId,
				       &m_langModel,
				       new RowSelectCallback<EulaScene>(
					       this, &EulaScene::OnLanguageSelected));
		}
		m_langRow.SyncFromModel(0);
	} else {
		langBase->Hide(0xff, NULL, NULL, 0.0f);
		topMargin = 12.0f;
	}
	richText->m_margin_x = topMargin;
	richText->m_margin_y = m_buttonBase->GetSize(0)->extract_y();

	scrollBar->SetParent(m_scene, NULL, 0);
	scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
	scrollBar->SetAlign(2, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
	scrollBar->SetPos(math::v4(-24.0f, -40.0f, 0.0f, 0.0f), NULL, Widget::ANIM_MOVE, 0,
			  0.0f, NULL, NULL);
	richText->SetScrollBarController(new SigninExtScrollBarController());
	richText->SetHorizontalScrollBar(NULL);
	m_richTextCtrl.Bind(richText, new RichTextStatusCallback<EulaScene>(
					      this, &EulaScene::OnRichTextStatus));

	m_urlBuilder.SetDocType(7);
	m_urlBuilder.SetCountry(
		m_account->m_country.GetCountryCode(m_account->m_country.m_selectedIndex));
	int32_t docCount = m_account->m_eulaDocCount;
	int32_t docIndex = m_account->m_eulaDocIndex;
	if (docCount > 0) {
		m_urlBuilder.SetVersioned(1);
		m_urlBuilder.SetPageIndex(docIndex);
		wstring label(SigninExtGetString(IDParam(0xAC29B742U)));
		wchar_t pageText[16];
		sce_paf_swprintf(pageText, 16, L" (%d/%d)", docIndex, docCount);
		label.append(pageText, sce_paf_wcslen(pageText));
		acceptButton->SetString(label);
	}

	notAcceptButton->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<EulaScene>(this, &EulaScene::OnDisagreeClicked, NULL),
		false);
	acceptButton->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<EulaScene>(this, &EulaScene::OnAgreeClicked, NULL),
		false);

	g_pageTransitionMode = 0;
	if (docCount > 0 && docIndex > 1) {
		m_showBusy = true;
	} else {
		SigninExtPopupShow(0, wstring(SigninExtGetString(IDParam(0x34055AB3U))), m_scene,
				   new PopupResultCallback<EulaScene>(
					   this, &EulaScene::OnNoticeClosed));
	}
	StartLoadDocument();
}

void EulaScene::SetupCloseTransition(void)
{
	if (m_result != 0)
		PageBase::SetupCloseTransition();
	else
		g_pageTransitionMode = 1;
}

void EulaScene::OnLanguageSelected(int32_t index, void *userData)
{
	(void)userData;
	SelectListModel *model = &m_langModel;
	model->SetSelectedIndex(index);
	m_langRow.SyncFromModel(0);
	StartLoadDocument();
}

void EulaScene::OnRichTextStatus(int32_t status, void *userData)
{
	(void)userData;
	if (status == 1) {
		Finish();
		return;
	}
	m_loading = false;
	if (status < 0) {
		IDParam titleId(0U);
		Callback0 *callback =
			new MemberCallback0<EulaScene>(this, &EulaScene::OnLoadErrorClosed);
		ErrorDialogParam err(titleId, status, m_richTextCtrl.m_lastHttpStatus);
		SigninExtErrorShow(&err, m_scene, callback);
		return;
	}
	if (m_showBusy) {
		SigninExtPopupClose(-2);
		SigninExtPlayCommonSE(0);
	}
	RichText *richText = m_richTextCtrl.m_richText;
	m_buttonBase->SetPos(math::v4(0.0f, -richText->m_view_box_size.extract_y(), 0.0f, 0.0f),
			     NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	richText->Show(0xff, new Timer(200.0f), NULL, 0.0f);
}

void EulaScene::OnDisagreeClicked(EventListener *listener, int32_t type, Handler *self,
				  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	SigninExtPopupShow(3, NULL, m_scene,
			   new PopupResultCallback<EulaScene>(
				   this, &EulaScene::OnDisagreeConfirmed));
}

void EulaScene::OnAgreeClicked(EventListener *listener, int32_t type, Handler *self, Event *e,
			       void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	AccountInfoModel *account = m_account;
	if (account->m_eulaDocCount > 0 && account->m_eulaDocIndex < account->m_eulaDocCount) {
		account->AdvanceEulaDoc();
		CloseWithResult(4);
		return;
	}
	SigninExtPopupShow(2, NULL, m_scene,
			   new PopupResultCallback<EulaScene>(
				   this, &EulaScene::OnBusyPopupResult));
	Callback1<int32_t> *cb = new SceneTaskCallback<EulaScene>(
		this, &EulaScene::OnAcceptDone);
	SigninExtTaskStart(new Commerce2AcceptEulaTask(cb));
}

void EulaScene::OnLoadErrorClosed(void *userData)
{
	(void)userData;
	CloseWithResult(-3);
}

void EulaScene::OnNoticeClosed(int32_t result, void *userData)
{
	(void)result;
	(void)userData;
	m_showBusy = true;
	if (m_loading)
		SigninExtPopupShow(2, NULL, m_scene,
				   new PopupResultCallback<EulaScene>(
					   this, &EulaScene::OnBusyPopupResult));
	else
		SigninExtPlayCommonSE(0);
}

void EulaScene::OnDisagreeConfirmed(int32_t result, void *userData)
{
	(void)userData;
	if (result != 0)
		return;
	SigninExtPopupShow(1, NULL, m_scene, NULL);
	Callback1<int32_t> *cb = new SceneTaskCallback<EulaScene>(
		this, &EulaScene::OnLogoutDone, reinterpret_cast<void *>(-1));
	SigninExtTaskStart(new Commerce2LogoutTask(cb));
}

void EulaScene::OnBusyPopupResult(int32_t result, void *userData)
{
	(void)userData;
	if (result != -1)
		return;
	if (SigninExtTaskIsRunning()) {
		SigninExtTaskCancel();
		return;
	}
	m_richTextCtrl.Clear();
	Callback1<int32_t> *cb = new SceneTaskCallback<EulaScene>(
		this, &EulaScene::OnLogoutDone, reinterpret_cast<void *>(-1));
	SigninExtTaskStart(new Commerce2LogoutTask(cb));
}

void EulaScene::OnAcceptDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, m_scene, NULL);
	} else {
		SigninExtPopupClose(-2);
		SigninExtPopupShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *cb = new SceneTaskCallback<EulaScene>(
			this, &EulaScene::OnLogoutDone);
		SigninExtTaskStart(new Commerce2LogoutTask(cb));
	}
}

void EulaScene::OnLogoutDone(int32_t result, void *userData)
{
	(void)result;
	SigninExtPopupClose(-2);
	CloseWithResult(reinterpret_cast<intptr_t>(userData));
}

void SigninExtScrollBarController::UpdateLayout(const ScrollViewBarLayout &layout)
{
	ScrollBar *bar = layout.m_vertical_bar;
	if (bar != NULL) {
		math::v4 sz = *bar->GetSize(0);
		sz.set_y(layout.m_view_size.extract_y() - 36.0f);
		bar->SetSize(sz, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
}

/* ---- CompleteNoticeScene ---- */

CompleteNoticeScene::CompleteNoticeScene(int32_t noticeType)
	: PageBase(IDParam(RCO_PAGE_COMPLETE)), m_noticeType(noticeType), m_header(), m_footer()
{
}

void CompleteNoticeScene::OnCreate(void)
{
	IDParam titleId;
	titleId.SetIDHash(m_noticeType == 0 ? 0xB992EEBCU : 0x46F815EBU);
	m_header.Init(m_scene, titleId);
	m_footer.Init(m_scene, new FooterButtonCallback<CompleteNoticeScene>(
				       this, &CompleteNoticeScene::OnButtonPressed));
	m_footer.SetButtonVisible(1, true);
	m_footer.SetNextLabel(IDParam(0x805BECA6U));

	wstring text;
	if (m_noticeType == 1) {
		text = SigninExtGetString(IDParam(0x3D421641U));
	} else {
		const TextInputField &field = m_noticeType != 0
			? g_passwordChangeModel->m_signInId : g_dobVerifyModel->m_signInId;
		text = SigninExtFormatMessage(SigninExtGetString(IDParam(0xCFEF0105U)), field.m_buf);
	}
	m_scene->FindChild(IDParam(0x19F34EE1U), 0)->SetString(text);
}

void CompleteNoticeScene::SetupCloseTransition(void)
{
	if (m_result != 0) {
		PageBase::SetupCloseTransition();
		return;
	}
	g_pageTransitionMode = 1;
	SigninExtPlayCommonSE(0);
}

/* ---- InitSessionScene ---- */

void InitSessionScene::Start(Callback1<int32_t> *callback)
{
	SceneBase::Start(callback);
	if (m_mode == 0 || m_mode == 2) {
		SigninExtPopupShow(2, NULL, NULL,
				   new MemberCallback1<InitSessionScene, int32_t, int32_t>(
					   this, &InitSessionScene::OnPopupResult));
	}
	Callback1<int32_t> *cb = new SceneTaskCallback<InitSessionScene>(
		this, &InitSessionScene::OnCommerceInitDone);
	SigninExtTaskStart(new Commerce2InitTask(cb));
}

void InitSessionScene::Finish(void)
{
	if (m_httpClient.HasActiveJobs()) {
		m_httpClient.CancelAll();
		return;
	}
	SceneBase::Finish();
}

void InitSessionScene::OnCommerceInitDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		Callback0 *callback = new MemberCallback0<InitSessionScene>(
			this, &InitSessionScene::OnErrorDismissed);
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, NULL, callback);
		return;
	}

	switch (m_mode) {
	case 0: {
		SigninExtCommerceSetServerEnv(0);
		Callback1<int32_t> *cb = new SceneTaskCallback<InitSessionScene>(
			this, &InitSessionScene::OnCountryListDone);
		SigninExtTaskStart(new Commerce2GetCountryListTask(cb));
		break;
	}
	case 1: {
		Callback1<int32_t> *cb = new SceneTaskCallback<InitSessionScene>(
			this, &InitSessionScene::OnRegDateFormatDone);
		SigninExtTaskStart(new RegDateFormatTask(cb));
		break;
	}
	case 2: {
		SigninExtCommerceSetServerEnv(4);
		Callback1<int32_t> *cb = new SceneTaskCallback<InitSessionScene>(
			this, &InitSessionScene::OnPasswordLoginDone);
		SigninExtTaskStart(new Commerce2PasswordLoginTask(cb));
		break;
	}
	default:
		SigninExtCommerceSetServerEnv(0);
		m_result = 0;
		Finish();
		break;
	}
}

void InitSessionScene::OnCountryListDone(int32_t result, void *userData)
{
	(void)userData;
	SigninExtCommerceSetServerEnv(1);
	if (result < 0) {
		Callback0 *callback = new MemberCallback0<InitSessionScene>(
			this, &InitSessionScene::OnErrorDismissed);
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, NULL, callback);
		return;
	}
	Callback1<int32_t> *cb = new SceneTaskCallback<InitSessionScene>(
		this, &InitSessionScene::OnEulaLoginDone);
	SigninExtTaskStart(new Commerce2EulaLoginTask(cb));
}

void InitSessionScene::OnEulaLoginDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		Callback0 *callback = new MemberCallback0<InitSessionScene>(
			this, &InitSessionScene::OnErrorDismissed);
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, NULL, callback);
		return;
	}

	AccountInfoModel *account = g_accountInfoModel;
	EulaUrlBuilder builder;
	builder.SetVersioned(1);
	builder.SetDocType(7);
	builder.SetCountry(account->m_country.GetCountryCode(account->m_country.m_selectedIndex));
	builder.SetLanguage(account->m_language.GetLanguageCode(account->m_language.m_selectedIndex));
	m_httpClient.Enqueue(builder.GetUrl(), 0,
			     new MemberCallback2<InitSessionScene, HttpRequestJob *, int32_t>(
				     this, &InitSessionScene::OnEulaDatFetched));
}

void InitSessionScene::OnPasswordLoginDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0 && result != SIGNIN_EXT_ERROR_NP_ACCOUNT_NOT_MATCH) {
		Callback0 *callback = new MemberCallback0<InitSessionScene>(
			this, &InitSessionScene::OnErrorDismissed);
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, NULL, callback);
		return;
	}
	IDParam textId(0xEF8B3350U);
	wstring text(SigninExtGetString(textId));
	SigninExtPopupShow(0, text, NULL,
			   new MemberCallback1<InitSessionScene, int32_t, int32_t>(
				   this, &InitSessionScene::OnPasswordNoticeClosed, result));
}

void InitSessionScene::OnRegDateFormatDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		Callback0 *callback = new MemberCallback0<InitSessionScene>(
			this, &InitSessionScene::OnErrorDismissed);
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, NULL, callback);
		return;
	}
	m_result = 0;
	Finish();
}

void InitSessionScene::OnEulaDatFetched(HttpRequestJob *job, int32_t result, void *userData)
{
	(void)userData;
	if (m_result != 0x7FFFFFFF) {
		if (!m_httpClient.HasActiveJobs())
			Finish();
		return;
	}
	if (result == -1)
		return;
	if (result < 0) {
		if (result != SIGNIN_EXT_ERROR_HTTP_STATUS || job->m_statusCode != 404) {
			Callback0 *callback = new MemberCallback0<InitSessionScene>(
				this, &InitSessionScene::OnErrorDismissed);
			ErrorDialogParam err(IDParam(0U), result);
			SigninExtErrorShow(&err, NULL, callback);
			return;
		}
	} else {
		SharedPtr<HeapAllocBuffer> buffer = job->m_buffer;
		g_accountInfoModel->SetEulaDocCount(
			sce_paf_strtol(static_cast<const char *>(buffer->GetAddr()), NULL, 0));
	}
	SigninExtPopupClose(-2);
	m_result = 0;
	Finish();
}

void InitSessionScene::OnPopupResult(int32_t result, int32_t userData)
{
	(void)userData;
	if (result == -1) {
		m_result = -1;
		Finish();
	}
}

void InitSessionScene::OnPasswordNoticeClosed(int32_t result, int32_t loginResult)
{
	(void)result;
	m_result = loginResult == SIGNIN_EXT_ERROR_NP_ACCOUNT_NOT_MATCH ? 4 : 0;
	Finish();
}

void InitSessionScene::OnErrorDismissed(void *userData)
{
	(void)userData;
	m_result = -3;
	Finish();
}

/* ---- SessionExpiredScene ---- */

SessionExpiredScene::SessionExpiredScene(int32_t reason)
	: PageBase(IDParam(RCO_PAGE_RESET_EMAIL)), m_reason(reason), m_header(), m_footer()
{
}

void SessionExpiredScene::OnCreate(void)
{
	IDParam titleId;
	const TextInputField *signInId;
	if (m_reason == 0) {
		titleId.SetIDHash(0xB992EEBCU);
		signInId = &g_dobVerifyModel->m_signInId;
	} else {
		titleId.SetIDHash(0x46F815EBU);
		signInId = &g_passwordChangeModel->m_signInId;
	}
	m_header.Init(m_scene, titleId);
	m_footer.Init(m_scene, new FooterButtonCallback<SessionExpiredScene>(
				       this, &SessionExpiredScene::OnButtonPressed));
	m_footer.SetButtonVisible(0, true);
	m_footer.SetButtonVisible(1, true);
	m_footer.SetNextLabel(IDParam(0x805BECA6U));

	Widget *box = m_scene->FindChild(IDParam(0xC8E58A1FU), 0)->GetInternalWidget();
	if (m_reason == 0) {
		SigninExtTemplateOpen(box, IDParam(0x4B58EEF9U), Plugin::TemplateOpenParam());
		m_scene->FindChild(IDParam(0xA88B7DCDU), 0)->SetString(wstring(signInId->m_buf));
	} else {
		SigninExtTemplateOpen(box, IDParam(0xCFB0CA84U), Plugin::TemplateOpenParam());
		wstring text = SigninExtFormatMessage(SigninExtGetString(IDParam(0x8F322688U)),
						      signInId->m_buf);
		m_scene->FindChild(IDParam(0xDEB80331U), 0)->SetString(text);
		if (g_passwordChangeModel->m_countryCode == COUNTRY_CODE('j', 'p'))
			m_scene->FindChild(IDParam(0x0085FF48U), 0)
				->SetString(wstring(SigninExtGetString(IDParam(0x128E2B03U))));
	}
}

void SessionExpiredScene::OnButtonPressed(int32_t buttonId, void *userData)
{
	if (buttonId != 1) {
		PageBase::OnButtonPressed(buttonId, userData);
		return;
	}
	SigninExtPopupShow(2, NULL, m_scene,
			   new PopupResultCallback<SessionExpiredScene>(
				   this, &SessionExpiredScene::OnSendMailPopupResult));
	Callback1<int32_t> *cb = new SceneTaskCallback<SessionExpiredScene>(
		this, &SessionExpiredScene::OnSendMailDone);
	SigninExtTaskStart(new Commerce2SendResetMailTask(cb));
}

void SessionExpiredScene::OnSendMailDone(int32_t result, void *userData)
{
	(void)userData;
	if (result != SIGNIN_EXT_ERROR_COMMERCE_RESET_SENT && result < 0) {
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, m_scene, NULL);
	} else {
		SigninExtPopupClose(-2);
		CloseWithResult(0);
	}
}

void SessionExpiredScene::OnSendMailPopupResult(int32_t result, void *userData)
{
	(void)userData;
	if (result == -1)
		SigninExtTaskCancel();
}

/* ---- TermSessionScene ---- */

void TermSessionScene::Start(Callback1<int32_t> *callback)
{
	SceneBase::Start(callback);
	SigninExtImageCancelAll(NULL);
	Callback1<int32_t> *cb = new SceneTaskCallback<TermSessionScene>(
		this, &TermSessionScene::OnLogoutDone);
	SigninExtTaskStart(new Commerce2LogoutTask(cb));
}

void TermSessionScene::Abort(void)
{
}

void TermSessionScene::OnLogoutDone(int32_t result, void *userData)
{
	(void)result;
	(void)userData;
	SigninExtImageCancelAll(new MemberCallback0<TermSessionScene>(
		this, &TermSessionScene::OnImageCanceled));
}

void TermSessionScene::OnImageCanceled(void *userData)
{
	(void)userData;
	Callback1<int32_t> *cb = new SceneTaskCallback<TermSessionScene>(
		this, &TermSessionScene::OnCommerceTermDone);
	SigninExtTaskStart(new Commerce2TermTask(cb));
}

void TermSessionScene::OnCommerceTermDone(int32_t result, void *userData)
{
	(void)result;
	(void)userData;
	m_result = 1;
	Finish();
}

/* ---- ChangePasswordScene ---- */

ChangePasswordScene::ChangePasswordScene()
	: PageBase(IDParam(RCO_PAGE_CHANGE_PW)),
	  m_passwordGroup(),
	  m_header(),
	  m_footer(),
	  m_model(NULL)
{
}

void ChangePasswordScene::OnCreate(void)
{
	m_header.Init(m_scene, IDParam(0x46F815EBU));
	m_footer.Init(m_scene, new FooterButtonCallback<ChangePasswordScene>(
			      this, &ChangePasswordScene::OnButtonPressed));
	m_footer.SetButtonVisible(0, true);
	m_footer.SetButtonVisible(1, true);
	m_footer.SetNextLabel(IDParam(0x805BECA6U));

	m_model = g_passwordChangeModel;
	m_passwordGroup.Bind(
		m_scene->FindChild(IDParam(0xF97164E4U), 0),
		&m_model->m_newPassword, &m_model->m_confirmPassword,
		new MemberCallback2<ChangePasswordScene, int32_t, const wchar_t *>(
			this, &ChangePasswordScene::OnPasswordFieldChanged),
		false);

	bool ready = (m_model->m_newPassword.m_status != 2) &&
		     (m_model->m_confirmPassword.m_status != 1);
	m_footer.SetNextEnabled(ready, false);
}

void ChangePasswordScene::OnButtonPressed(int32_t buttonId, void *userData)
{
	if (buttonId != 1) {
		PageBase::OnButtonPressed(buttonId, userData);
		return;
	}
	SigninExtPopupShow(2, NULL, m_scene,
			   new PopupResultCallback<ChangePasswordScene>(
				   this, &ChangePasswordScene::OnChangePopupResult));
	Callback1<int32_t> *cb = new SceneTaskCallback<ChangePasswordScene>(
		this, &ChangePasswordScene::OnChangePasswordDone);
	SigninExtTaskStart(new Commerce2ChangePasswordTask(cb));
}

void ChangePasswordScene::OnPasswordFieldChanged(int32_t fieldIndex, const wchar_t *text,
						 void *userData)
{
	(void)userData;
	IDParam errTitle;
	int32_t errCode = 0;
	uint32_t ruleFlags = 0;

	if (fieldIndex > 0) {
		if (fieldIndex <= 1) {
			m_model->SetConfirmPassword(text);
			errTitle.SetIDHash(0xBA366822U);
			errCode = m_model->m_confirmPassword.m_errorCode;
		}
	} else if (fieldIndex >= 0) {
		m_model->SetNewPassword(text);
		errTitle.SetIDHash(0x46F815EBU);
		errCode = m_model->m_newPassword.m_errorCode;
		ruleFlags = m_model->m_newPassword.m_ruleFlags;
	}

	m_passwordGroup.SyncFromModels();
	bool ready = (m_model->m_newPassword.m_status != 2) &&
		     (m_model->m_confirmPassword.m_status != 1);
	m_footer.SetNextEnabled(ready, true);

	if (errCode < 0) {
		ErrorDialogParam err(errTitle, errCode, ruleFlags);
		SigninExtErrorShow(&err, m_scene, NULL);
	} else {
		if (fieldIndex == 0 && m_passwordGroup.GetFieldEditState(0) == 0)
			m_passwordGroup.BeginEditField(1);
	}
}

void ChangePasswordScene::OnChangePasswordDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, m_scene, NULL);
	} else {
		SigninExtPopupClose(-2);
		SigninExtPopupShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *cb = new SceneTaskCallback<ChangePasswordScene>(
			this, &ChangePasswordScene::OnLogoutAfterChangeDone);
		SigninExtTaskStart(new Commerce2LogoutTask(cb));
	}
}

void ChangePasswordScene::OnLogoutAfterChangeDone(int32_t result, void *userData)
{
	(void)result;
	(void)userData;
	SigninExtPopupClose(-2);
	CloseWithResult(0);
}

void ChangePasswordScene::OnChangePopupResult(int32_t result, void *userData)
{
	(void)userData;
	if (result == -1)
		SigninExtTaskCancel();
}

/* ---- VerifyDobScene ---- */

VerifyDobScene::VerifyDobScene()
	: PageBase(IDParam(RCO_PAGE_VERIFY_DOB)),
	  m_signInIdRow(),
	  m_dobRow(),
	  m_header(),
	  m_footer(),
	  m_model(NULL)
{
}

void VerifyDobScene::OnCreate(void)
{
	m_header.Init(m_scene, IDParam(0xB992EEBCU));
	m_footer.Init(m_scene, new FooterButtonCallback<VerifyDobScene>(
			      this, &VerifyDobScene::OnButtonPressed));
	m_footer.SetButtonVisible(0, true);
	m_footer.SetButtonVisible(1, true);

	m_model = g_dobVerifyModel;

	m_signInIdRow.BindDirect(
		m_scene->FindChild(IDParam(0x2B165F49U), 0),
		m_scene->FindChild(IDParam(0xF70B5DF3U), 0),
		IDParam(0xC1C0718BU), &m_model->m_signInId,
		new MemberCallback1<VerifyDobScene, const wchar_t *>(
			this, &VerifyDobScene::OnSignInIdCommit));
	m_signInIdRow.m_textBox.SetHintText(IDParam(0xB459CB1FU));
	m_signInIdRow.SyncFromModel(0);

	{
		const IDParam &dobBaseId = IDParam(0x801E7179U);
		Widget *dobContainer = m_scene->FindChild(dobBaseId, 0);
		IDParam dobId(0x02987E29U);
		m_dobRow.Bind(
			dobContainer, dobId, dobId,
			&m_model->m_birthDate,
			new MemberCallback1<VerifyDobScene, BirthDateModel *>(
				this, &VerifyDobScene::OnDobSelected),
			false);
	}
	m_dobRow.SyncFromModel();

	bool ready = (m_model->m_signInId.m_length != 0) &&
		     (m_model->m_birthDate.m_status != 2);
	m_footer.SetNextEnabled(ready, false);
}

void VerifyDobScene::OnButtonPressed(int32_t buttonId, void *userData)
{
	(void)userData;
	switch (buttonId) {
	case 0:
		SigninExtPlayCommonSE(1);
		CloseWithResult(-1);
		break;
	case 1:
		SigninExtPopupShow(2, NULL, m_scene,
				   new PopupResultCallback<VerifyDobScene>(
					   this, &VerifyDobScene::OnVerifyPopupResult));
		Callback1<int32_t> *cb = new SceneTaskCallback<VerifyDobScene>(
			this, &VerifyDobScene::OnVerifyDone);
		SigninExtTaskStart(new Commerce2VerifyDobTask(cb));
		break;
	}
}

void VerifyDobScene::OnSignInIdCommit(const wchar_t *text, void *userData)
{
	(void)userData;
	m_model->m_signInId.SetWide(text);
	m_signInIdRow.SyncFromModel(0);
	bool ready = (m_model->m_signInId.m_length != 0) &&
		     (m_model->m_birthDate.m_status != 2);
	m_footer.SetNextEnabled(ready, true);
}

void VerifyDobScene::OnDobSelected(BirthDateModel *date, void *userData)
{
	(void)userData;
	m_model->m_birthDate.CopyFrom(*date);
	m_dobRow.SyncFromModel();
	bool ready = (m_model->m_signInId.m_length != 0) &&
		     (m_model->m_birthDate.m_status != 2);
	m_footer.SetNextEnabled(ready, true);
}

void VerifyDobScene::OnVerifyDone(int32_t result, void *userData)
{
	(void)userData;
	if (result < 0) {
		Callback0 *cb = NULL;
		if (result == SIGNIN_EXT_ERROR_COMMERCE_SESSION_EXPIRED) {
			cb = new MemberCallback0<VerifyDobScene>(
				this, &VerifyDobScene::OnSessionExpiredDismissed);
		}
		ErrorDialogParam err(IDParam(0U), result);
		SigninExtErrorShow(&err, m_scene, cb);
	} else {
		SigninExtPopupClose(-2);
		CloseWithResult(0);
	}
}

void VerifyDobScene::OnSessionExpiredDismissed(void *userData)
{
	(void)userData;
	CloseWithResult(-3);
}

void VerifyDobScene::OnVerifyPopupResult(int32_t result, void *userData)
{
	(void)userData;
	if (result == -1)
		SigninExtTaskCancel();
}

/* ---- DobFieldRow ---- */

DobFieldRow::DobFieldRow()
	: FormRowBase(), m_label(), m_dobButton(), m_model(NULL)
{
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
DobFieldRow::~DobFieldRow()
{
}
#endif

void DobFieldRow::Bind(Widget *parent, const IDParam &labelId, const IDParam &dialogTitleId,
		       BirthDateModel *model, Callback1<BirthDateModel *> *onSelected,
		       bool openWrapper)
{
	SetupContainer(parent, false, openWrapper);
	int32_t result = SigninExtTemplateOpen(m_container, IDParam(0xA23E30E9U), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onSelected != NULL)
			delete onSelected;
		return;
	}

	Widget *labelWidget = m_container->FindChild(IDParam(0x1F717488U), 0);
	Widget *btnWidget = m_container->FindChild(IDParam(0x77CBEFD6U), 0);
	labelWidget->m_name.SetIDHash(0);
	btnWidget->m_name.SetIDHash(0);

	m_model = model;
	m_label.Bind(labelWidget, labelId);
	m_dobButton.Bind(btnWidget, dialogTitleId, model, onSelected);
}

void DobFieldRow::SyncFromModel(void)
{
	if (m_model != NULL) {
		m_label.SetErrorState(m_model->m_errorCode);
		m_dobButton.RefreshText();
	}
}

/* ---- PopupDialog & PopupDialogManager ---- */

static const CommonGuiDialogButton s_resetMailConfirmButtons[4] = {
	{ 12, 0x3887A5A3U, 10, 0x20413274U },
	{ 13, 0xE10ACC33U, 2,  0x20413274U },
	{ 14, 0x805BECA6U, 3,  0x20413274U },
	{ 0,  0,           0,  0 }
};

class PopupDialog;
static PopupDialog *s_popupDialog = NULL;
static Callback1<int32_t> *s_popupCallback = NULL;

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

class PopupDialog : public DialogBase {
public:
	PopupDialog() : DialogBase(), m_busyIndicator(NULL), m_powerTick() {}
	virtual ~PopupDialog() {}

	void ShowCommonGui(const wstring &text, const CommonGuiDialogLayout &layout);
	void ShowResetMailHelp(const wstring &email);
	void ShowResetMailConfirm(const wstring &email);
	void ShowCancelConfirm(void);
	void SetupPanelReadyShow(void);
	void ShowCancelableBusy(void);
	void ShowBusy(void);
	void ShowCustomPopup(const IDParam &tmplId, const IDParam &textWidgetId,
			     const wstring &text);
	void Open(int32_t type, const wstring *text, Widget *parentScene);

	virtual void PlayOpenAnim(void);
	virtual void PlayCloseAnim(void);
	virtual void Close(bool animate);

	void OnPanelReady(EventListener *listener, int32_t type, Handler *self, Event *e,
			  void *userData);
	void OnInfoOkClicked(EventListener *listener, int32_t type, Handler *self, Event *e,
			     void *userData);
	void OnBusyCancelClicked(EventListener *listener, int32_t type, Handler *self, Event *e,
				 void *userData);
	void OnCommonGuiButton(SceInt32 button, void *userData);

	Widget *m_busyIndicator;
	PowerTickGuard m_powerTick;
};

void PopupDialog::ShowCommonGui(const wstring &text, const CommonGuiDialogLayout &layout)
{
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = SigninExtGetPlugin();
	param.handler = new MemberCommonGuiHandler<PopupDialog>(
		this, &PopupDialog::OnCommonGuiButton);
	param.text = text;
	param.layout = layout;
	*(math::v4 *)param.dimmerColor = math::v4(0.0f, 0.0f, 0.0f, 0.0f);
	param.soundId = 0xE0D9F918U;

	int32_t id = SceCommonGuiDialog_CCFCD9A6(&param);
	if (id < 0)
		return;
	m_commonDialogId = id;
	PrepareAndShow(true);
}

void PopupDialog::ShowResetMailHelp(const wstring &email)
{
	ShowCommonGui(wstring((const wchar_t *)NULL), SceCommonGuiDialog_AF75CA6D);
	if (m_commonDialogId < 0)
		return;

	Box *contentBox = static_cast<Box *>(
		SceCommonGuiDialog_8947FC23(m_commonDialogId, 10));
	if (contentBox == NULL)
		return;

	Box::LayoutVars vars = contentBox->GetLayoutVars();
	vars.space = 24.0f;
	contentBox->SetLayoutVars(vars);
	contentBox->SetChildrenAdjustX(Box::CHILDREN_ADJUST_MAX, 0.0f);

	Widget *textPart = SceCommonGuiDialog_8947FC23(m_commonDialogId, 1);
	if (textPart != NULL)
		textPart->DestroyWidget();

	int32_t result = SigninExtTemplateOpen(contentBox, IDParam(0x3CDA1414U), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	wstring desc(SigninExtGetString(IDParam(0xC0B25283U)));
	desc.append(L"\n");
	desc.append(SigninExtGetString(IDParam(0xF3A620DDU)));
	contentBox->FindChild(IDParam(0xDD949BA0U), 0)->SetString(desc);

	wstring mailMsg = SigninExtFormatMessage(
		SigninExtGetString(IDParam(0xB956EA1FU)), email.c_str());
	contentBox->FindChild(IDParam(0x1854EBC2U), 0)->SetString(mailMsg);

	contentBox->FindChild(IDParam(0x4AC0C3C0U), 0)->SetString(wstring(L"1. "));
	contentBox->FindChild(IDParam(0x7414A469U), 0)->SetString(wstring(L"2. "));
}

void PopupDialog::ShowResetMailConfirm(const wstring &email)
{
	CommonGuiDialogButton buttons[4];
	sce_paf_memcpy(buttons, s_resetMailConfirmButtons, sizeof(buttons));

	CommonGuiDialogLayout layout;
	layout.page = SceCommonGuiDialog_78399261.page;
	layout.parts = SceCommonGuiDialog_AF75CA6D.parts;
	layout.buttons = buttons;

	wstring text = SigninExtFormatMessage(SigninExtGetString(IDParam(0x3ACC69B1U)), email.c_str());
	ShowCommonGui(text, layout);
}

void PopupDialog::ShowCancelConfirm(void)
{
	ShowCommonGui(wstring(SigninExtGetString(IDParam(0x44BA1BEFU))),
		      SceCommonGuiDialog_6CD802FC);
}

void PopupDialog::SetupPanelReadyShow(void)
{
	m_panel->Show(0xff, NULL, NULL, 0.0f);
	m_panel->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	m_panel->AddEventListener(
		0x20100004,
		new MemberEventListener<PopupDialog>(
			this, &PopupDialog::OnPanelReady, NULL),
		false);
	PrepareAndShow(false);
}

void PopupDialog::ShowCancelableBusy(void)
{
	m_pageId.SetIDHash(RCO_PAGE_BUSY_CANCELABLE);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 2;
	m_scene = SigninExtPageOpenWithParam(m_pageId, openParam);
	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);
	m_busyIndicator = m_scene->FindChild(IDParam(RCO_DIALOG_BUSY_INDICATOR), 0);

	m_panel->FindChild(IDParam(RCO_BTN_POPUP_ACTION), 0)->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<PopupDialog>(
			this, &PopupDialog::OnBusyCancelClicked, NULL),
		false);

	SetupPanelReadyShow();
	m_powerTick.Enable();
}

void PopupDialog::ShowBusy(void)
{
	m_pageId.SetIDHash(RCO_PAGE_BUSY);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 2;
	m_scene = SigninExtPageOpenWithParam(m_pageId, openParam);
	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);
	m_busyIndicator = m_scene->FindChild(IDParam(RCO_DIALOG_BUSY_INDICATOR), 0);

	SetupPanelReadyShow();
	m_powerTick.Enable();
}

void PopupDialog::ShowCustomPopup(const IDParam &tmplId, const IDParam &textWidgetId,
				  const wstring &text)
{
	m_pageId.SetIDHash(RCO_PAGE_POPUP_INFO);
	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 2;
	m_scene = SigninExtPageOpenWithParam(m_pageId, openParam);
	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);

	m_panel->FindChild(IDParam(RCO_BTN_POPUP_ACTION), 0)->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<PopupDialog>(
			this, &PopupDialog::OnInfoOkClicked, NULL),
		false);

	int32_t result = SigninExtTemplateOpen(
		m_panel->FindChild(IDParam(RCO_DIALOG_POPUP_CONTAINER), 0),
		tmplId, Plugin::TemplateOpenParam());
	if (result >= 0) {
		Widget *textWidget = m_panel->FindChild(textWidgetId, 0);
		textWidget->SetString(text);
		SetupPanelReadyShow();
	}
}

void PopupDialog::Open(int32_t type, const wstring *text, Widget *parentScene)
{
	m_parentScene = parentScene;
	switch (type) {
	case 0:
		ShowCustomPopup(IDParam(0x588E6FD9U), IDParam(RCO_DIALOG_POPUP_TEXT), *text);
		break;
	case 1:
		ShowBusy();
		break;
	case 2:
		ShowCancelableBusy();
		break;
	case 3:
		ShowCancelConfirm();
		break;
	case 4:
		ShowResetMailConfirm(*text);
		break;
	case 5:
		ShowResetMailHelp(*text);
		break;
	case 6:
		ShowCommonGui(*text, SceCommonGuiDialog_AF75CA6D);
		break;
	default:
		break;
	}
}

void PopupDialog::PlayOpenAnim(void)
{
	DialogBase::PlayOpenAnim();
	if (m_busyIndicator != NULL)
		static_cast<BusyIndicator *>(m_busyIndicator)->Start();
}

void PopupDialog::PlayCloseAnim(void)
{
	if (m_busyIndicator != NULL)
		static_cast<BusyIndicator *>(m_busyIndicator)->Stop();
	DialogBase::PlayCloseAnim();
}

void PopupDialog::Close(bool animate)
{
	if (animate && m_panel != NULL &&
	    m_panel->m_map_e_listener.find(0x20100004) != m_panel->m_map_e_listener.end()) {
		animate = false;
	}
	DialogBase::Close(animate);
}

void PopupDialog::OnPanelReady(EventListener *listener, int32_t type, Handler *self, Event *e,
			       void *userData)
{
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	m_panel->DeleteEventListener(0x20100004, listener);
	SigninExtPlayCommonSE(4);
	PlayOpenAnim();
}

static __attribute__((always_inline)) inline void SigninExtPopupCloseInline(int32_t result)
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

void PopupDialog::OnInfoOkClicked(EventListener *listener, int32_t type, Handler *self, Event *e,
				  void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	if (s_popupCallback == NULL)
		SigninExtPlayCommonSE(0);
	SigninExtPopupCloseInline((int32_t)(intptr_t)userData);
}

void PopupDialog::OnBusyCancelClicked(EventListener *listener, int32_t type, Handler *self,
				      Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	static_cast<ButtonBase *>(self)->Disable(false);
	SigninExtPlayCommonSE(1);
	if (s_popupCallback != NULL)
		s_popupCallback->Invoke(-1);
}

void PopupDialog::OnCommonGuiButton(SceInt32 button, void *userData)
{
	(void)userData;
	int32_t mapped = -3;
	switch (button) {
	case 2:
	case 4:
		mapped = 0;
		break;
	case 3:
	case 5:
		mapped = -1;
		break;
	default:
		break;
	}

	SceCommonGuiDialog_BC311DC0(m_commonDialogId);
	m_commonDialogId = -1;
	SigninExtPopupCloseInline(mapped);
}

void SigninExtPopupInit(void)
{
	s_popupDialog = NULL;
	s_popupCallback = NULL;
}

void SigninExtPopupCloseImmediate(void)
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

void SigninExtPopupTerm(void)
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

void SigninExtPopupClose(int32_t result)
{
	SigninExtPopupCloseInline(result);
}

int32_t SigninExtPopupShow(int32_t type, const wstring &text,
			   Widget *parentScene, Callback1<int32_t> *callback)
{
	if (s_popupDialog != NULL) {
		s_popupDialog->Close(true);
		delete s_popupDialog;
		s_popupDialog = NULL;
		if (s_popupCallback != NULL) {
			Callback1<int32_t> *oldCb = s_popupCallback;
			s_popupCallback = NULL;
			delete oldCb;
		}
	}

	SigninExtImeEndEdit();
	s_popupDialog = new PopupDialog();
	if (s_popupDialog == NULL) {
		if (callback != NULL)
			delete callback;
		return SIGNIN_EXT_ERROR_NOMEM;
	}

	s_popupDialog->Open(type, &text, parentScene);
	s_popupCallback = callback;
	return 0;
}

/* ---- ErrorDialog & ErrorDialogManager ---- */

class ErrorDialog;
static ErrorDialog *s_errorDialog = NULL;
static Callback0 *s_errorCallback = NULL;

static void LookupErrorMessage(int32_t errorCode, wstring &outMsg)
{
	IDParam msgId;

	switch (errorCode) {
	case static_cast<int32_t>(0x80550F16U):
		msgId.SetIDHash(0xD679B275U);
		break;
	case SCE_NP_COMMERCE2_SERVER_ERROR_SESSION_EXPIRED:
		msgId.SetIDHash(0xADAF0EBAU);
		break;
	case SCE_NP_COMMERCE2_SERVER_ERROR_ACCOUNT_SUSPENDED1:
	case SCE_NP_COMMERCE2_SERVER_ERROR_ACCOUNT_SUSPENDED2:
		msgId.SetIDHash(0x6FF4BFE4U);
		break;
	case static_cast<int32_t>(0x8055101DU):
		msgId.SetIDHash(0x391BA5FAU);
		break;
	case SIGNIN_EXT_ERROR_COMMERCE_REJECTED_INFORMATION:
	case SIGNIN_EXT_ERROR_COMMERCE_PW_EXPIRED:
	case static_cast<int32_t>(0x80551050U):
		msgId.SetIDHash(0x305E6DDFU);
		break;
	case SIGNIN_EXT_ERROR_COMMERCE_INVALID_SIGNIN:
		msgId.SetIDHash(0xD7D2840BU);
		break;
	case static_cast<int32_t>(0x80550F93U):
		msgId.SetIDHash(0xD25537E8U);
		break;
	case SIGNIN_EXT_ERROR_COMMERCE_SESSION_EXPIRED:
		msgId.SetIDHash(0x1AB1F233U);
		break;
	case SIGNIN_EXT_ERROR_PW_INVALID_CHAR:
		msgId.SetIDHash(0x305E6DDFU);
		break;
	case SIGNIN_EXT_ERROR_PW_POLICY:
		msgId.SetIDHash(0x970B278BU);
		break;
	case SIGNIN_EXT_ERROR_PW_MISMATCH:
		msgId.SetIDHash(0x33750881U);
		break;
	case SIGNIN_EXT_ERROR_PW_CONTAINS_SIGNIN_ID:
		msgId.SetIDHash(0xA7DA53EDU);
		break;
	case SIGNIN_EXT_ERROR_PW_SAME_AS_OLD:
		msgId.SetIDHash(0x9BF6DAD5U);
		break;
	case SIGNIN_EXT_ERROR_INVALID_CHARACTER:
		msgId.SetIDHash(0xD25537E8U);
		break;
	case SIGNIN_EXT_ERROR_HTTP_STATUS:
		msgId.SetIDHash(0x5EB9A66FU);
		break;
	case SIGNIN_EXT_ERROR_ACCOUNT_NOT_FOUND:
		msgId.SetIDHash(0x462FD403U);
		break;
	default:
		break;
	}

	const wchar_t *str = SigninExtGetString(msgId);
	outMsg.assign(str);
}

static void AppendPasswordRuleLine(Widget *parent, const IDParam &strId,
				   bool addSpacing, int32_t highlightError)
{
	int32_t result = SigninExtTemplateOpen(parent, IDParam(0xB02BB2F2U), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	Widget *textW = parent->FindChild(IDParam(0xB4EF5C28U), 0);
	Widget *bulletW = parent->FindChild(IDParam(0x1AA7D054U), 0);
	textW->m_name.SetIDHash(0);
	bulletW->m_name.SetIDHash(0);

	const wchar_t *s = SigninExtGetString(strId);
	textW->SetString(wstring(s));

	if (addSpacing) {
		AdjustParam *adj = new AdjustParam();
		*adj = textW->GetAdjustParam();
		adj->m_ref_count = 0;
		adj->m_bottom_margin = 10.0f;
		ScePafWidget_55D83675(textW, adj);
	}

	if (highlightError) {
		math::v4 errColor = SigninExtUnpackColor(0xFF4F00E5U);
		textW->SetColor(errColor, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
		bulletW->SetColor(errColor, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	}
}

static void AppendPasswordRuleList(Widget *parent, uint32_t ruleFlags)
{
	AppendPasswordRuleLine(parent, IDParam(0xFE9BC4DBU), true, (ruleFlags & 0x01U));
	AppendPasswordRuleLine(parent, IDParam(0xBDC9EA3DU), true, (ruleFlags & 0x02U));
	AppendPasswordRuleLine(parent, IDParam(0x60695FB3U), true, (ruleFlags & 0x04U));
	AppendPasswordRuleLine(parent, IDParam(0x6C6D342DU), true, false);
	AppendPasswordRuleLine(parent, IDParam(0xA7DA53EDU), false, (ruleFlags & 0x60U));
}

static void BuildErrorContent(Widget *parent, ErrorDialogParam *param)
{
	int32_t result = SigninExtTemplateOpen(parent, IDParam(0x06A73A4EU), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	if (param->message.empty())
		LookupErrorMessage(param->errorCode, param->message);

	Widget *msgW = parent->FindChild(IDParam(0x8A59ACDDU), 0);
	msgW->m_name.SetIDHash(0);
	msgW->SetString(param->message);

	if (param->errorCode == SIGNIN_EXT_ERROR_PW_POLICY) {
		AdjustParam *adj = new AdjustParam();
		*adj = msgW->GetAdjustParam();
		adj->m_ref_count = 0;
		adj->m_bottom_margin = 13.0f;
		ScePafWidget_55D83675(msgW, adj);
		AppendPasswordRuleList(parent, param->pwRuleFlags);
	}
}

class ErrorDialog : public DialogBase {
public:
	ErrorDialog() : DialogBase(), m_edgeBinder() {}
	virtual ~ErrorDialog() {}

	void OpenCustom(ErrorDialogParam *param);
	void OpenSystemError(ErrorDialogParam *param);
	void OnCustomOkClicked(EventListener *listener, int32_t type, Handler *self, Event *e,
			       void *userData);
	void CloseAndNotify(void *userData);

	ScrollListEdgeHelper m_edgeBinder;
};

template <>
class MemberCommonGuiHandler<ErrorDialog> : public CommonGuiDialogHandler {
public:
	typedef void (ErrorDialog::*Method)(void *);

	MemberCommonGuiHandler(ErrorDialog *obj, Method method, void *userData = NULL)
		: m_obj(obj), m_method(method), m_userData(userData)
	{
	}

	virtual ~MemberCommonGuiHandler() {}

	virtual void operator()(SceInt32, SceInt32)
	{
		if (m_obj != NULL && m_method != NULL)
			(m_obj->*m_method)(m_userData);
	}

	ErrorDialog *m_obj;
	Method m_method;
	void *m_userData;
};

void ErrorDialog::OpenCustom(ErrorDialogParam *param)
{
	IDParam edgeStyle(0U);
	math::v4 scrollBarPos(0.0f, 0.0f, 0.0f, 0.0f);

	if (param->titleId.GetIDHash() != 0) {
		m_pageId.SetIDHash(RCO_PAGE_ERROR_WITH_TITLE);
		edgeStyle.SetIDHash(RCO_STYLE_LIST_EDGE_STD);
		scrollBarPos = math::v4(-12.0f, 0.0f, 0.0f, 0.0f);
	} else {
		m_pageId.SetIDHash(RCO_PAGE_ERROR_NO_TITLE);
		edgeStyle.SetIDHash(RCO_STYLE_LIST_EDGE_NO_TITLE);
		scrollBarPos = math::v4(-12.0f, 32.0f, 0.0f, 0.0f);
	}

	Plugin::PageOpenParam openParam;
	openParam.overwrite_draw_priority = 3;
	m_scene = SigninExtPageOpenWithParam(m_pageId, openParam);
	if (m_scene == NULL)
		return;

	m_panel = m_scene->FindChild(IDParam(RCO_DIALOG_PANEL), 0);
	ScrollViewBase *scrollView = static_cast<ScrollViewBase *>(
		m_scene->FindChild(IDParam(RCO_DIALOG_SCROLL), 0));
	Widget *scrollBar = m_scene->FindChild(IDParam(RCO_DIALOG_SCROLLBAR), 0);

	scrollBar->SetParent(m_panel, NULL, 0);
	scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
	scrollBar->SetAlign(2, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
	scrollBar->SetPos(scrollBarPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

	scrollView->SetScrollBarController(new NoopScrollBarController());
	m_edgeBinder.Attach(m_scene->FindChild(IDParam(RCO_DIALOG_SCROLL), 0), m_panel, edgeStyle);

	if (param->titleId.GetIDHash() != 0) {
		SigninExtSetAutoShrinkText(m_scene->FindChild(IDParam(RCO_DIALOG_TITLE), 0),
					   SigninExtGetString(param->titleId));
	}

	BuildErrorContent(m_scene->FindChild(IDParam(RCO_DIALOG_CONTENT), 0), param);

	m_scene->FindChild(IDParam(RCO_BTN_ERROR_OK), 0)->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<ErrorDialog>(
			this, &ErrorDialog::OnCustomOkClicked, NULL),
		false);

	SigninExtPlayCommonSE(5);
}

void ErrorDialog::OpenSystemError(ErrorDialogParam *param)
{
	CommonGuiMessageDialogParam dlgParam(param->errorCode);
	dlgParam.resourcePlugin = SigninExtGetPlugin();
	dlgParam.option.flags = 4;
	dlgParam.handler = new MemberCommonGuiHandler<ErrorDialog>(
		this, &ErrorDialog::CloseAndNotify);
	*(math::v4 *)dlgParam.dimmerColor = math::v4(0.0f, 0.0f, 0.0f, 0.0f);

	int32_t id = SceCommonGuiDialog_20B141F1(&dlgParam);
	if (id < 0)
		return;
	m_commonDialogId = id;
}

void ErrorDialog::OnCustomOkClicked(EventListener *listener, int32_t type, Handler *self,
				    Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	SigninExtPlayCommonSE(0);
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

void ErrorDialog::CloseAndNotify(void *userData)
{
	(void)userData;
	m_commonDialogId = -1;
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

void SigninExtErrorInit(void)
{
	s_errorDialog = NULL;
	s_errorCallback = NULL;
}

void SigninExtErrorCloseImmediate(void)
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

void SigninExtErrorTerm(void)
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

int32_t SigninExtErrorShow(ErrorDialogParam *param, Widget *parentScene, Callback0 *callback)
{
	if (s_errorDialog != NULL) {
		s_errorDialog->Close(true);
		delete s_errorDialog;
		s_errorDialog = NULL;
		if (s_errorCallback != NULL) {
			Callback0 *oldCb = s_errorCallback;
			s_errorCallback = NULL;
			delete oldCb;
		}
	}

	SigninExtImeEndEdit();
	SigninExtPopupClose(-2);

	ErrorDialog *dialog = new ErrorDialog();
	s_errorDialog = dialog;
	if (dialog == NULL) {
		if (callback != NULL)
			delete callback;
		return SIGNIN_EXT_ERROR_NOMEM;
	}

	dialog->m_parentScene = parentScene;
	if (param->message.empty())
		LookupErrorMessage(param->errorCode, param->message);

	if (!param->message.empty())
		dialog->OpenCustom(param);
	else
		dialog->OpenSystemError(param);

	dialog->PrepareAndShow(true);
	s_errorCallback = callback;
	return 0;
}

/* ---- FieldLabel & FormRowBase ---- */

FieldLabel::FieldLabel() : m_widget(NULL), m_textId()
{
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
FieldLabel::~FieldLabel()
{
}
#endif

void FieldLabel::Bind(Widget *widget, const IDParam &textId)
{
	Widget *label = NULL;
	if (widget != NULL && widget->IsInherit(Text::TypeName()))
		label = widget;
	m_widget = label;

	if (m_widget != NULL) {
		m_textId = textId;
		const wchar_t *str = SigninExtGetString(m_textId);
		m_widget->SetString(wstring(str));
	}
}

static const uint32_t s_errorColor[] = { 0xFF4F00E5U };

void FieldLabel::SetErrorState(int32_t errCode)
{
	if (m_widget == NULL)
		return;

	uint32_t packed = (errCode < 0) ? s_errorColor[0] : 0xFFFFFFFFU;
	math::v4 col = SigninExtUnpackColor(packed);
	m_widget->SetColor(col, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
}

void FormRowBase::SetupContainer(Widget *parent, bool verticalBox, bool openWrapperTemplate)
{
	if (openWrapperTemplate) {
		int32_t result = SigninExtTemplateOpen(parent, IDParam(0x6004E20CU), Plugin::TemplateOpenParam());
		if (result < 0)
			return;
		m_container = parent->FindChild(IDParam(0xD5558737U), 0);
		m_container->m_name.SetIDHash(0);
	} else {
		m_container = parent;
	}

	if (verticalBox && m_container != NULL && m_container->IsInherit(Box::TypeName())) {
		Box *box = static_cast<Box *>(m_container);
		if (box != NULL) {
			box->SetLayoutType(Box::LAYOUT_VERTICAL);
			Box::LayoutVars vars = box->GetLayoutVars();
			vars.space = GetBoxSpacing();
			box->SetLayoutVars(vars);
		}
	}
}

float FormRowBase::GetBoxSpacing(void)
{
	return 20.0f;
}

/* ---- ScrollListEdgeHelper ---- */

void ScrollListEdgeHelper::Attach(Widget *parent, Widget *target, const IDParam &styleId)
{
	m_listEdge = static_cast<ListEdge *>(
		SigninExtCreateWidget(parent, ListEdge::TypeName(), IDParam(0U), styleId));
	m_listEdge->SetAdjust(1, 1, 1);
	m_listEdge->AttachTarget(target);
}

/* ---- TextFieldRow & SelectListFieldRow ---- */

TextFieldRow::TextFieldRow() : FormRowBase(), m_label(), m_textBox()
{
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
TextFieldRow::~TextFieldRow()
{
}
#endif

void TextFieldRow::BindDirect(Widget *labelWidget, Widget *textBoxWidget,
			      const IDParam &labelId, TextInputField *field,
			      Callback1<const wchar_t *> *onCommit)
{
	m_label.Bind(labelWidget, labelId);
	m_textBox.Bind(static_cast<TextBox *>(textBoxWidget), field, onCommit);
}

void TextFieldRow::BindTemplate(Widget *parent, const IDParam &labelId,
				TextInputField *field, Callback1<const wchar_t *> *onCommit,
				bool openWrapper)
{
	SetupContainer(parent, false, openWrapper);
	int32_t result = SigninExtTemplateOpen(m_container, IDParam(0xDE955EB1U), Plugin::TemplateOpenParam());
	if (result < 0) {
		if (onCommit != NULL)
			delete onCommit;
		return;
	}

	Widget *labelW = m_container->FindChild(IDParam(0x0F9A0238U), 0);
	Widget *boxW = m_container->FindChild(IDParam(0x65DA33C1U), 0);
	labelW->m_name.SetIDHash(0);
	boxW->m_name.SetIDHash(0);

	m_label.Bind(labelW, labelId);
	m_textBox.Bind(static_cast<TextBox *>(boxW), field, onCommit);
}

void TextFieldRow::BeginEdit(void)
{
	m_textBox.BeginEdit();
}

void TextFieldRow::SyncFromModel(int32_t errCode)
{
	m_label.SetErrorState(errCode);
	m_textBox.SyncFromModel();
}

SelectListFieldRow::SelectListFieldRow() : FormRowBase(), m_label(), m_selectButton()
{
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
SelectListFieldRow::~SelectListFieldRow()
{
}
#endif

void SelectListFieldRow::Bind(Widget *labelWidget, Widget *btnWidget,
			      const IDParam &labelId, const IDParam &dialogTitleId,
			      SelectListModel *model, Callback1<int32_t> *onSelected)
{
	m_label.Bind(labelWidget, labelId);
	m_selectButton.Bind(btnWidget, dialogTitleId, model, onSelected);
}

void SelectListFieldRow::SyncFromModel(int32_t errCode)
{
	m_label.SetErrorState(errCode);
	m_selectButton.RefreshText();
}

/* ---- FooterBar ---- */

FooterBar::FooterBar()
	: m_onButton(NULL), m_root(NULL), m_nextLabelId(0U)
{
	m_buttons[0] = NULL;
	m_buttons[1] = NULL;
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
FooterBar::~FooterBar()
{
	if (m_onButton != NULL) {
		delete m_onButton;
		m_onButton = NULL;
	}
}
#endif

void FooterBar::Init(Widget *parent, Callback1<int32_t> *onButton)
{
	m_onButton = onButton;
	int32_t result = SigninExtTemplateOpen(parent, IDParam(0xEB67F49FU), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	m_root = parent->FindChild(IDParam(0xE8125EABU), 0);
	m_buttons[0] = parent->FindChild(IDParam(0xC2D51A7FU), 0);
	m_buttons[1] = parent->FindChild(IDParam(0xB9085902U), 0);

	m_root->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	for (int32_t i = 0; i < 2; ++i) {
		m_buttons[i]->AddEventListener(
			ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<FooterBar>(
				this, &FooterBar::OnButtonEvent, (void *)(intptr_t)i),
			false);
		m_buttons[i]->Hide(0xff, NULL, NULL, 0.0f);
	}
	m_buttons[0]->m_focus_in_group = false;
}

void FooterBar::SetButtonVisible(int32_t index, bool visible)
{
	if (visible) {
		m_root->SetMetaAlpha(1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_buttons[index]->Show(0xff, NULL, NULL, 0.0f);
	} else {
		m_buttons[index]->Hide(0xff, NULL, NULL, 0.0f);
	}
}

void FooterBar::SetNextLabel(const IDParam &labelId)
{
	m_nextLabelId = labelId;
	const wchar_t *str = SigninExtGetString(m_nextLabelId);
	m_buttons[1]->SetString(wstring(str));
}

void FooterBar::SetNextEnabled(bool enabled, bool animated)
{
	ButtonBase *btn = static_cast<ButtonBase *>(m_buttons[1]);
	if (enabled)
		btn->Enable(!animated);
	else
		btn->Disable(!animated);
}

void FooterBar::OnButtonEvent(EventListener *listener, int32_t type, Handler *self, Event *e,
			      void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	if (m_onButton != NULL)
		m_onButton->Invoke((int32_t)(intptr_t)userData);
}

/* ---- PasswordInputGroup ---- */

PasswordInputGroup::PasswordInputGroup()
	: FormRowBase(),
	  m_pwRow(),
	  m_confirmRow(),
	  m_pwField(NULL),
	  m_confirmField(NULL),
	  m_onFieldCommit(NULL)
{
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
PasswordInputGroup::~PasswordInputGroup()
{
	if (m_onFieldCommit != NULL)
		delete m_onFieldCommit;
}
#endif

void PasswordInputGroup::Bind(Widget *parent, PasswordField *pwField,
			      ConfirmPasswordField *confirmField,
			      Callback2<int32_t, const wchar_t *> *onFieldCommit,
			      bool openWrapper)
{
	m_pwField = pwField;
	m_confirmField = confirmField;
	m_onFieldCommit = onFieldCommit;
	SetupContainer(parent, true, openWrapper);

	int32_t result = SigninExtTemplateOpen(m_container, IDParam(0x40843CB6U), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	m_pwRow.BindDirect(
		m_container->FindChild(IDParam(0x772B8868U), 0),
		m_container->FindChild(IDParam(0x150400FFU), 0),
		IDParam(0x46F815EBU), m_pwField,
		new MemberCallback1<PasswordInputGroup, const wchar_t *, int32_t>(
			this, &PasswordInputGroup::OnFieldCommit, 0));
	m_confirmRow.BindTemplate(
		m_container->FindChild(IDParam(0xBC8EA7A0U), 0),
		IDParam(0xBA366822U), m_confirmField,
		new MemberCallback1<PasswordInputGroup, const wchar_t *, int32_t>(
			this, &PasswordInputGroup::OnFieldCommit, 1),
		false);
	m_container->FindChild(IDParam(0xC4F67398U), 0)->AddEventListener(
		ButtonBase::CB_BTN_DECIDE,
		new MemberEventListener<PasswordInputGroup>(
			this, &PasswordInputGroup::OnPolicyInfoClicked, NULL),
		false);
	m_container->FindChild(IDParam(0x3C41D6E4U), 0)->AddEventListener(
		0x100004,
		new MemberEventListener<PasswordInputGroup>(
			this, &PasswordInputGroup::OnPolicyLabelLayout, NULL),
		false);

	if (m_pwField != NULL && m_confirmField != NULL) {
		m_pwRow.SyncFromModel(m_pwField->m_errorCode);
		m_confirmRow.SyncFromModel(m_confirmField->m_errorCode);
	}
}
float PasswordInputGroup::GetBoxSpacing(void)
{
	return 12.0f;
}

void PasswordInputGroup::SyncFromModels(void)
{
	if (m_pwField != NULL && m_confirmField != NULL) {
		m_pwRow.SyncFromModel(m_pwField->m_errorCode);
		m_confirmRow.SyncFromModel(m_confirmField->m_errorCode);
	}
}

void PasswordInputGroup::BeginEditField(int32_t fieldIndex)
{
	switch (fieldIndex) {
	case 0:
		m_pwRow.BeginEdit();
		break;
	case 1:
		m_confirmRow.BeginEdit();
		break;
	}
}

int32_t PasswordInputGroup::GetFieldEditState(int32_t fieldIndex) const
{
	if (fieldIndex != 0)
		return m_confirmRow.m_textBox.m_editState;
	return m_pwRow.m_textBox.m_editState;
}

void PasswordInputGroup::OnFieldCommit(const wchar_t *text, int32_t fieldIndex)
{
	if (m_onFieldCommit != NULL)
		m_onFieldCommit->Invoke(fieldIndex, text);
}

void PasswordInputGroup::OnPolicyInfoClicked(EventListener *listener, int32_t type, Handler *self,
					     Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	Widget *btn = static_cast<Widget *>(self);
	SigninExtShowInfoScrollDialog(IDParam(0x46F815EBU), IDParam(0xA1D83B04U),
				      btn->m_scene, NULL);
}

void PasswordInputGroup::OnPolicyLabelLayout(EventListener *listener, int32_t type, Handler *self,
					     Event *e, void *userData)
{
	(void)type;
	(void)e;
	(void)userData;
	Text *textW = static_cast<Text *>(self);
	TextObj *textObj = static_cast<TextObj *>(textW->GetDrawObj(0));
	textW->DeleteEventListener(0x100004, listener);

	uint32_t lineCount = 0;
	textW->GetLineCount(lineCount);
	if (lineCount <= 1) {
		math::v2 bounds;
		textW->GetBounds(bounds);
		if (bounds.extract_x() > 446.0f) {
			math::v4 size = *textW->GetSize(0);
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 pos = textW->GetPos(0, NULL, zero);
			pos.set_x(size.extract_x() * 0.5f);
			textW->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			textW->SetAlign(2, textW->m_align_y, textW->m_align_z, NULL);
			textObj->SetLayoutAttribute(TextLayoutAttribute_AlignX, 2);
		}
	} else {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = textW->GetPos(0, NULL, zero);
		pos.set_x(0.0f);
		textW->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		textW->SetAlign(0, textW->m_align_y, textW->m_align_z, NULL);
		textObj->SetLayoutAttribute(TextLayoutAttribute_AlignX, 1);
	}
}

/* ---- RichTextController ---- */

RichTextController::RichTextController()
	: m_httpClient(NULL),
	  m_richText(NULL),
	  m_onStatus(NULL),
	  m_url(),
	  m_lastHttpStatus(0),
	  m_active(true)
{
	m_httpClient.m_maxHttpConns = 1;
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
RichTextController::~RichTextController()
{
	if (m_onStatus != NULL)
		delete m_onStatus;
}
#endif

void RichTextController::Bind(RichText *richText, Callback1<int32_t> *onStatus)
{
	m_onStatus = onStatus;
	m_richText = richText;
	richText->m_no_list_type = true;

	m_richText->AddEventListener(
		RichText::CB_RICH_TEXT_REQ_IMG_SIZE,
		new MemberEventListener<RichTextController>(
			this, &RichTextController::OnReqImageSize, NULL),
		false);
	m_richText->AddEventListener(
		RichText::CB_RICH_TEXT_SCROLL_IN,
		new MemberEventListener<RichTextController>(
			this, &RichTextController::OnScrollInItem, NULL),
		false);
	m_richText->AddEventListener(
		RichText::CB_RICH_TEXT_FINISH_LAYOUT,
		new MemberEventListener<RichTextController>(
			this, &RichTextController::OnLayoutFinished, NULL),
		false);
}

void RichTextController::LoadUrl(const char *url)
{
	if (m_richText == NULL)
		return;

	if (m_httpClient.HasActiveJobs())
		m_httpClient.CancelAll();
	SigninExtImageClearAll();
	m_richText->Clear();

	if (url != NULL)
		m_url = url;
	m_lastHttpStatus = 0;

	m_httpClient.Enqueue(
		m_url.c_str(), 0,
		new MemberCallback2<RichTextController, HttpRequestJob *, int32_t>(
			this, &RichTextController::OnHttpDone));
}

void RichTextController::Clear(void)
{
	if (m_richText == NULL)
		return;

	if (m_httpClient.HasActiveJobs())
		m_httpClient.CancelAll();
	SigninExtImageClearAll();
	m_richText->Clear();
	m_url.clear();
}

void RichTextController::CancelAndNotify(void)
{
	m_active = false;
	if (m_httpClient.HasActiveJobs()) {
		m_httpClient.CancelAll();
		return;
	}
	SigninExtImageClearAll();
	if (m_onStatus != NULL)
		m_onStatus->Invoke(1);
}

void RichTextController::OnHttpDone(HttpRequestJob *job, int32_t result, void *userData)
{
	(void)userData;
	if (!m_active) {
		if (!m_httpClient.HasActiveJobs() && m_onStatus != NULL)
			m_onStatus->Invoke(1);
		return;
	}
	if (result == -1)
		return;

	if (result < 0) {
		m_lastHttpStatus = job->m_statusCode;
		if (m_onStatus != NULL)
			m_onStatus->Invoke(result);
		return;
	}

	SharedPtr<HeapAllocBuffer> buf = job->m_buffer;
	const char *html = static_cast<const char *>(buf->GetAddr());
	int32_t setRet = m_richText->SetCText(html, sce_paf_strlen(html));
	if (setRet < 0) {
		if (m_onStatus != NULL)
			m_onStatus->Invoke(SIGNIN_EXT_ERROR_NOMEM);
		return;
	}
}

void RichTextController::OnReqImageSize(EventListener *listener, int32_t type, Handler *self,
					Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)userData;
	RichText *rt = static_cast<RichText *>(self);
	int32_t imgIdx = e->m_data[0];

	string imgUrl;
	rt->GetImageUrl(imgIdx, imgUrl);

	math::v4 htmlSize;
	rt->GetHtmlImageSize(imgIdx, htmlSize);

	ImageExtentRequest extent = { 0, 0 };
	ImageLoadCallback *cb = NULL;
	int32_t w = (int32_t)htmlSize.extract_x();
	int32_t h = (int32_t)htmlSize.extract_y();
	if (w > 0 && h > 0) {
		rt->SetImageSize(imgIdx, htmlSize);
		extent.width = w;
		extent.height = h;
	} else {
		cb = new MemberCallback3<RichTextController, const char *, int32_t,
					 intrusive_ptr<Surface>, int32_t>(
			this, &RichTextController::OnImageSizeLoaded, imgIdx);
	}
	SigninExtImageRequest(imgUrl.c_str(), cb, &extent);
}

void RichTextController::OnScrollInItem(EventListener *listener, int32_t type, Handler *self,
					Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)userData;
	RichText *rt = static_cast<RichText *>(self);
	int32_t itemIdx = e->m_data[0];

	if (rt->GetItemType(itemIdx) == RichText::ITEM_TYPE_IMAGE) {
		string itemUrl;
		rt->GetItemUrl(itemIdx, itemUrl);
		ImageLoadCallback *cb = new MemberCallback3<
			RichTextController, const char *, int32_t,
			intrusive_ptr<Surface>, int32_t>(
			this, &RichTextController::OnImageTexLoaded, itemIdx);
		ImageExtentRequest extent = { 0, 0 };
		SigninExtImageRequest(itemUrl.c_str(), cb, &extent);
	}
}

void RichTextController::OnImageSizeLoaded(const char *url, int32_t result,
					   const intrusive_ptr<Surface> &surf, int32_t imgIndex)
{
	(void)url;
	if (result >= 0) {
		math::v4 sz((float)surf->GetWidth(), (float)surf->GetHeight(), 0.0f, 0.0f);
		m_richText->SetImageSize(imgIndex, sz);
	} else {
		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		m_richText->SetImageSize(imgIndex, zero);
	}
}

void RichTextController::OnImageTexLoaded(const char *url, int32_t result,
					  const intrusive_ptr<Surface> &surf, int32_t itemIndex)
{
	(void)url;
	if (result >= 0) {
		m_richText->SetTexture(surf, itemIndex, 0);
	} else {
		m_richText->SetTexture(SigninExtGetTexture(IDParam(0x5F99494FU)), itemIndex, 0);
	}
}

void RichTextController::OnLayoutFinished(EventListener *listener, int32_t type, Handler *self,
					  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	if (m_onStatus != NULL)
		m_onStatus->Invoke(0);
}

/* ---- IME edit helpers ---- */

void SigninExtImeInit(void)
{
	s_suspendedEditTextBox = NULL;
}

void SigninExtImeEndEdit(void)
{
	s_suspendedEditTextBox = NULL;
	TextBoxEditListener *listener = wutil::GetEditListener();
	if (listener != NULL) {
		TextBox *tb = listener->GetTextBox();
		if (tb != NULL)
			tb->EndEdit();
	}
}

void SigninExtImeTerm(void)
{
	s_suspendedEditTextBox = NULL;
	TextBoxEditListener *listener = wutil::GetEditListener();
	if (listener != NULL) {
		TextBox *tb = listener->GetTextBox();
		if (tb != NULL)
			tb->EndEdit();
	}
}

void SigninExtImeSuspendEdit(void)
{
	TextBoxEditListener *listener = wutil::GetEditListener();
	if (listener != NULL) {
		s_suspendedEditTextBox = listener->GetTextBox();
		if (s_suspendedEditTextBox != NULL)
			s_suspendedEditTextBox->EndEdit();
	}
}

void SigninExtImeResumeEdit(void)
{
	if (s_suspendedEditTextBox != NULL) {
		s_suspendedEditTextBox->BeginEdit();
		s_suspendedEditTextBox = NULL;
	}
}

/* ---- TextBoxController ---- */

TextBoxController::TextBoxController()
	: m_textBox(NULL), m_field(NULL), m_onCommit(NULL), m_editState(1), m_suspended(false)
{
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
TextBoxController::~TextBoxController()
{
	if (m_onCommit != NULL)
		delete m_onCommit;
}
#endif

void TextBoxController::ConfigureIme(const TextInputField *field)
{
	TextBox::ImeParam ime;
	switch (field->m_fieldType) {
	case 1:
		ime.type = 2;
		break;
	case 2:
		ime.type = 2;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
			ScePafWidget_48D5B0D2);
		break;
	case 3:
	case 5:
	case 7:
		ime.type = 1;
		break;
	case 4:
		ime.type = 1;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
			ScePafWidget_48D5B0D2);
		break;
	case 6:
		ime.type = 4;
		ime.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *, uint32_t)>(
			ScePafWidget_48D5B0D2);
		break;
	default:
		break;
	}
	m_textBox->SetImeParam(ime);
}

void TextBoxController::Bind(TextBox *textBox, TextInputField *field,
			     Callback1<const wchar_t *> *onCommit)
{
	m_textBox = textBox;
	m_field = field;
	m_onCommit = onCommit;

	m_textBox->SetMaxLength(m_field->m_maxLen);
	if (m_field->m_fieldType == 7)
		m_textBox->SetPasswordMode(true);

	m_textBox->SetString(wstring(m_field->m_buf));
	ConfigureIme(m_field);

	m_textBox->AddEventListener(
		TextBox::CB_TEXT_BOX_EDIT_BEGIN,
		new MemberEventListener<TextBoxController>(
			this, &TextBoxController::OnEditBegin, NULL),
		false);
	m_textBox->AddEventListener(
		TextBox::CB_TEXT_BOX_ENTER_PRESSED,
		new MemberEventListener<TextBoxController>(
			this, &TextBoxController::OnEnterPressed, NULL),
		false);
	m_textBox->AddEventListener(
		TextBox::CB_TEXT_BOX_EDIT_END,
		new MemberEventListener<TextBoxController>(
			this, &TextBoxController::OnEditEnd, NULL),
		false);
}

void TextBoxController::SetHintText(const IDParam &textId)
{
	TextBox *textBox = m_textBox;
	if (textBox == NULL)
		return;
	const wchar_t *s = SigninExtGetString(textId);
	wstring ws(s);
	ScePafWidget_3CA096AE(textBox, ws);
}

void TextBoxController::BeginEdit(void)
{
	if (m_textBox != NULL && m_field != NULL)
		m_textBox->BeginEdit();
}

void TextBoxController::SyncFromModel(void)
{
	TextBox *textBox = m_textBox;
	TextInputField *field = m_field;
	if (textBox != NULL && field != NULL) {
		wstring ws(field->m_buf);
		textBox->SetString(ws);
	}
}

void TextBoxController::OnEditBegin(EventListener *listener, int32_t type, Handler *self,
				    Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	if (s_popupDialog != NULL || s_errorDialog != NULL) {
		m_editState = 2;
		m_textBox->EndEdit();
		return;
	}

	m_editState = 1;
	if (!m_suspended)
		SigninExtPlayCommonSE(0);
	m_suspended = false;

	Widget *tb = static_cast<Widget *>(self);
	Widget *footerRoot = tb->m_scene->FindChild(IDParam(0xE8125EABU), 0);
	if (footerRoot != NULL) {
		Timer *t = new Timer(150.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);
		footerRoot->Hide(0xff, t, NULL, 0.0f);
	}
}

void TextBoxController::OnEnterPressed(EventListener *listener, int32_t type, Handler *self,
				       Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)self;
	(void)e;
	(void)userData;
	m_editState = 0;
	wstring str;
	m_textBox->GetString(str);
	if (m_onCommit != NULL)
		m_onCommit->Invoke(str.c_str());
	m_textBox->EndEdit();
}

void TextBoxController::OnEditEnd(EventListener *listener, int32_t type, Handler *self,
				  Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	Widget *tb = static_cast<Widget *>(self);
	Widget *footerRoot = tb->m_scene->FindChild(IDParam(0xE8125EABU), 0);
	if (footerRoot != NULL) {
		Timer *t = new Timer(150.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);
		footerRoot->Show(0xff, t, NULL, 0.0f);
	}

	if (s_suspendedEditTextBox != NULL) {
		m_suspended = true;
	} else if (m_editState == 1) {
		wstring str;
		m_textBox->GetString(str);
		if (m_onCommit != NULL)
			m_onCommit->Invoke(str.c_str());
	}
}

/* ---- AutoShrinkTextListener & HeaderBar ---- */

class AutoShrinkTextListener : public EventListener {
public:
	AutoShrinkTextListener(float targetWidth, float posDeltaX)
		: m_targetWidth(targetWidth), m_posDeltaX(posDeltaX)
	{
	}

	virtual ~AutoShrinkTextListener() {}

	virtual int32_t Do(int32_t type, Handler *self, Event *e)
	{
		(void)type;
		(void)e;
		Text *textW = static_cast<Text *>(self);
		float fontSize;
		textW->GetStyleAttribute(TextStyleAttribute_Point, 0, fontSize);
		uint32_t lineCount;
		if (fontSize != 24.0f && (textW->GetLineCount(lineCount), lineCount > 1)) {
			scePafWidgetSetFontSize(textW, 24.0f, TextStyleAttribute_Point, 0, 0);
			if (m_targetWidth > 0.0f) {
				math::v4 size = *textW->GetSize(0);
				size.set_x(m_targetWidth);
				textW->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
			}
			if (m_posDeltaX > 0.0f) {
				math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
				math::v4 pos = textW->GetPos(0, NULL, zero);
				pos.set_x(pos.extract_x() + m_posDeltaX);
				textW->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
			}
		} else {
			textW->DeleteEventListener(0x100004, this);
			textW->Show(0xff, NULL, NULL, 0.0f);
		}
		return 0;
	}

	float m_targetWidth;
	float m_posDeltaX;
};

void SigninExtSetAutoShrinkText(Widget *widget, const wchar_t *text, float extraWidth)
{
	widget->Hide(0xff, NULL, NULL, 0.0f);
	float targetWidth = widget->GetSize(0)->extract_x();
	float deltaX = 0.0f;
	if (extraWidth > 0.0f) {
		targetWidth += extraWidth;
		deltaX = extraWidth * 0.5f;
	}

	widget->AddEventListener(0x100004, new AutoShrinkTextListener(targetWidth, deltaX), false);
	widget->SetString(wstring(text));
}

HeaderBar::HeaderBar() : m_titleWidget(NULL), m_titleId(0U)
{
}

#ifndef SIGNUP_SEPARATE_SHARED_DTORS
HeaderBar::~HeaderBar()
{
}
#endif

void HeaderBar::Init(Widget *parent, const IDParam &titleId)
{
	m_titleId = titleId;
	int32_t result = SigninExtTemplateOpen(parent, IDParam(0x9879D3D9U), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	m_titleWidget = parent->FindChild(IDParam(0x5990D060U), 0);
	if (m_titleWidget != NULL) {
		scePafWidgetSetFontSize(m_titleWidget, 32.0f, TextStyleAttribute_Point, 0, 0);
		SigninExtSetAutoShrinkText(m_titleWidget, SigninExtGetString(m_titleId));
	}
}

/* ---- Environment & Plugin helpers ---- */

void SigninExtSetLanguageId(int32_t locale)
{
	Plugin *plugin = SigninExtGetPlugin();
	if (plugin->m_locale != locale)
		plugin->SetLocale((Locale)locale);

	Framework *fw = Framework::Instance();
	if ((int32_t)fw->GetLocale() != locale) {
		fw->SetLocale((Locale)locale);
		fw->SetCommonResourceLocale((Locale)locale);
	}
}

void SigninExtEnvInit(void)
{
	s_savedSystemLocale = (int32_t)Framework::Instance()->GetLocale();
	SigninExtImeInit();
	SigninExtListDialogInit();
	SigninExtDobDialogInit();
	SigninExtPopupInit();
	SigninExtErrorInit();

	int32_t locale = (int32_t)Framework::Instance()->GetLocale();
	if (locale >= 20)
		locale = 1;

	Plugin *plugin = SigninExtGetPlugin();
	if (plugin->m_locale != locale)
		plugin->SetLocale((Locale)locale);

	Framework *fw = Framework::Instance();
	if ((int32_t)fw->GetLocale() != locale) {
		fw->SetLocale((Locale)locale);
		fw->SetCommonResourceLocale((Locale)locale);
	}
}

void SigninExtEnvTerm(void)
{
	SigninExtErrorTerm();
	SigninExtPopupTerm();
	SigninExtDobDialogTerm();
	SigninExtListDialogTerm();
	SigninExtImeTerm();

	Framework *fw = Framework::Instance();
	fw->SetLocale((Locale)s_savedSystemLocale);
	fw->SetCommonResourceLocale((Locale)s_savedSystemLocale);
}

const wchar_t *SigninExtGetString(const IDParam &id)
{
	Plugin *plugin = SigninExtGetPlugin();
	return plugin->GetString(id);
}

intrusive_ptr<Surface> SigninExtGetTexture(const IDParam &id)
{
	Plugin *plugin = SigninExtGetPlugin();
	return plugin->GetTexture(id);
}

Scene *SigninExtPageOpenWithParam(const IDParam &id, Plugin::PageOpenParam &param)
{
	Plugin *plugin = SigninExtGetPlugin();
	plugin->PageClose(id, Plugin::PageCloseParam());

	if (param.overwrite_draw_priority >= 0)
		param.overwrite_draw_priority = plugin->m_draw_priority - param.overwrite_draw_priority;
	return plugin->PageOpen(id, param);
}

Scene *SigninExtPageOpen(const IDParam &id)
{
	Plugin::PageOpenParam openParam;
	Plugin *plugin = SigninExtGetPlugin();
	plugin->PageClose(id, Plugin::PageCloseParam());
	if (openParam.overwrite_draw_priority >= 0)
		openParam.overwrite_draw_priority = plugin->m_draw_priority -
			openParam.overwrite_draw_priority;
	return plugin->PageOpen(id, openParam);
}

void SigninExtPageClose(const IDParam &id)
{
	Plugin *plugin = SigninExtGetPlugin();
	plugin->PageClose(id, Plugin::PageCloseParam());
}

void SigninExtPageCloseAll(void)
{
	Plugin *plugin = SigninExtGetPlugin();
	plugin->PageCloseAll();
}

int32_t SigninExtTemplateOpen(Widget *parent, const IDParam &id,
			      const Plugin::TemplateOpenParam &param)
{
	Plugin *plugin = SigninExtGetPlugin();
	return plugin->TemplateOpen(parent, id, param);
}

Widget *SigninExtCreateWidget(Widget *parent, const char *type,
			      const IDParam &id, const IDParam &style)
{
	Plugin *plugin = SigninExtGetPlugin();
	return plugin->CreateWidget(parent, type, id, style);
}

void SigninExtCloseAllDialogs(void)
{
	SigninExtDobDialogCloseImmediate();
	SigninExtListDialogCloseImmediate();
	SigninExtImeEndEdit();
	SigninExtPopupCloseImmediate();
	SigninExtErrorCloseImmediate();
}

/* ---- CountryTable & CountryModel ---- */

static inline void PackCountryCodeLower(uint32_t *code, const char *src)
{
	if (src != NULL) {
		uint8_t *bytes = reinterpret_cast<uint8_t *>(code);
		bytes[0] = src[0] | 0x20;
		bytes[1] = src[1] | 0x20;
	}
}

void SigninExtCountryTableClear(void)
{
	s_countryList.clear();
}

int32_t SigninExtCountryTableParse(const void *buf, SceSize size)
{
	s_countryList.clear();

	SceNpCommerce2CountryList list;
	int32_t ret = SceNpCommerce2_86405E79(&list, buf, size);
	if (ret < 0)
		return ret;

	if (s_countryList.capacity() < list.count)
		s_countryList.reserve(list.count);

	for (uint32_t i = 0; i < list.count; ++i) {
		SceNpCommerce2CountryInfo info;
		ret = SceNpCommerce2_4BE534B6(&list, i, &info);
		if (ret < 0)
			return ret;

		CountryEntry entry;
		entry.code = 0;
		PackCountryCodeLower(&entry.code, info.countryCode);

		switch (info.dateFormat) {
		case 3:
			entry.dateFormat = 0;
			break;
		case 2:
			entry.dateFormat = 2;
			break;
		default:
			entry.dateFormat = 1;
			break;
		}

		entry.flag = (info.flag != 0);

		for (uint32_t j = 0; j < info.langCount; ++j) {
			const char *langStr = NULL;
			int32_t lret = SceNpCommerce2_BDECB406(&info, j, &langStr);
			if (lret < 0)
				return lret;

			int32_t langId = SigninExtFindLanguageIndex(langStr);
			langId = SigninExtAdjustLanguageForCountry(langId, entry.code);
			entry.languages.push_back(langId);
		}

		if (entry.languages.empty())
			continue;
		s_countryList.push_back(entry);
	}
	return 0;
}

const CountryEntry *SigninExtCountryTableGet(int32_t index)
{
	if (index >= 0 && index < (int32_t)s_countryList.size())
		return &s_countryList[index];
	return NULL;
}

void SigninExtCountryTableAddFallback(const char *countryCode, const char *langCode)
{
	CountryEntry entry;
	entry.code = 0;
	PackCountryCodeLower(&entry.code, countryCode);

	int32_t langId = SigninExtFindLanguageIndex(langCode);
	langId = SigninExtAdjustLanguageForCountry(langId, entry.code);
	entry.languages.push_back(langId);
	entry.dateFormat = 1;
	entry.flag = false;

	s_countryList.push_back(entry);
}

int32_t SigninExtCountryTableCount(void)
{
	return (int32_t)s_countryList.size();
}

int32_t CountryModel::GetCount(void)
{
	return (int32_t)s_countryList.size();
}

const wchar_t *CountryModel::GetLabel(int32_t index)
{
	(void)index;
	return NULL;
}

const char *CountryModel::GetCountryCode(int32_t index)
{
	const CountryEntry *entry = NULL;
	if (index >= 0 && index < (int32_t)s_countryList.size())
		entry = &s_countryList[index];
	if (entry == NULL)
		return NULL;
	return reinterpret_cast<const char *>(&entry->code);
}

int32_t CountryModel::FindByCode(const char *code)
{
	if (code == NULL || sce_paf_strlen(code) < 2)
		return -1;

	for (int32_t i = 0; i < GetCount(); ++i) {
		uint32_t target = 0;
		PackCountryCodeLower(&target, code);
		if (s_countryList[i].code == target)
			return i;
	}
	return -1;
}
