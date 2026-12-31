/*
 * signup_app.cpp: SignupApp state machine, SignupScene / SignupPageScene bases,
 * the 4 non-UI scenes (CheckEnv, SigninExtLaunch, InitSession, TermSession),
 * and all 28 SignupState subclasses (0x81001182..0x810028cc,
 * 0x81010686..0x8101092a, 0x81012920..0x81014298, 0x81016ad0..0x81016c18,
 * 0x8105383c..0x81053e80).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/math.h>
#include <std/string.h>
#include <std/string>
#include <common/main_thread_call_list.h>
#include <framework.h>
#include <inputdevice/inputdevice.h>
#include <math/using_vectormath/quaternion.h>
#include <plugin.h>
#include <widget/core/animlistener.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include <vsh/app/shell/sysupchk.h>
#include "signup_app.h"
#include "signup_account_models.h"
#include "signup_commerce.h"
#include "signup_env.h"
#include "signup_http.h"
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_nsx.h"
#include "signup_ui_base.h"
#include "signup_ui_rows.h"

using namespace paf;
using namespace paf::common;
using namespace paf::graph;
using namespace paf::ui;

#define RCO_MSG_RETRY_CONNECT	0xC8515C03U
#define RCO_SCROLL_VIEW		0xC8E58A1FU
#define RCO_SCROLL_BASE		0x514BC8E5U
#define RCO_NAVI_BASE_BG	0xCCA8F3EEU
#define RCO_TEMPLATE_MORE	0xFC9A7909U
#define RCO_MORE_BUTTON		0x36520965U
#define RCO_TEMPLATE_LINK_TEXT	0x334461B9U
#define RCO_LINK_TEXT		0xAF122628U
#define RCO_EDGE_WITH_NAVI	0xB4E545E1U
#define RCO_EDGE_NO_NAVI	0x976AC506U

extern "C" {
int32_t SceNetCtl_2792E1B6();
int32_t ScePafWidget_4D5F35D5(Text *self, uint32_t start, uint32_t len);
int32_t SceNpManager_27112D01(void);
int32_t SceNpManager_E41932D4(int32_t *outReqId, int32_t priority);
int32_t SceNpManager_D1D191FB(int32_t reqId);
int32_t SceNpManager_96534006(int32_t reqId, int32_t *outResult);
int32_t SceNpManager_FAEA7A73(void);
int32_t SceNpManager_EB16514C(int32_t reqId);
}

/* ---- SignupAuthTask (16B, vtbl 0x81083BE0, 0x810313c2..0x810314f8) ---- */

class SignupAuthTask : public SignupTaskBase {
public:
	explicit SignupAuthTask(Callback1<int32_t> *callback)
		: SignupTaskBase(callback), m_reqId(0), m_canceled(false)
	{
	}

	virtual ~SignupAuthTask() {}

	virtual void Start()
	{
		int32_t ret = SceNpManager_27112D01();
		if (ret < 0) {
			Complete(ret);
			return;
		}
		ret = SceNpManager_E41932D4(&m_reqId, 0);
		if (ret < 0) {
			SceNpManager_FAEA7A73();
			Complete(ret);
			return;
		}
		MainThreadCallList::Register(OnPoll, this);
	}

	virtual void Abort()
	{
		m_canceled = true;
		if (m_reqId != 0)
			SceNpManager_EB16514C(m_reqId);
	}

	static void OnPoll(void *userData)
	{
		SignupAuthTask *self = static_cast<SignupAuthTask *>(userData);
		int32_t result = 0;
		if (SceNpManager_D1D191FB(self->m_reqId) == 2) {
			int32_t ret = SceNpManager_96534006(self->m_reqId, &result);
			if (ret < 0)
				result = ret;
			self->m_reqId = 0;
			SceNpManager_FAEA7A73();
			if (self->m_canceled)
				result = -1;
			MainThreadCallList::Unregister(OnPoll, self);
			self->Complete(result);
		}
	}

	int32_t m_reqId;
	bool m_canceled;
};

void SignupStartAuthTask(Callback1<int32_t> *callback)
{
	SignupTaskStart(new SignupAuthTask(callback));
}

void SignupBackgroundCreate();
void SignupBackgroundDestroy();

void SigninExtSetParam(Plugin::InitParam2 *param);
void SigninExtInit(Plugin *plugin);
void SigninExtStart(Plugin *plugin);
void SigninExtStop(Plugin *plugin);
void SigninExtExit(Plugin *plugin);

extern void SignupLoadPluginAsync(Callback1<int32_t> *onComplete,
				  Callback1<Plugin::InitParam *> *onSetup,
				  Callback1<int32_t *> *onNotify);

/* ---- Helper functions for singleton model lifecycle ---- */

static void EnsureRegionModel()
{
	if (g_signupRegion == NULL)
		g_signupRegion = new SignupRegionModel();
}

static void EnsureAccountModel()
{
	if (g_signupAccount == NULL)
		g_signupAccount = new SignupAccountModel();
}

static void EnsureAuthModel()
{
	if (g_signupAuth == NULL)
		g_signupAuth = new SignupAuthModel();
}

static void EnsureBillingModel()
{
	if (g_signupBilling == NULL)
		g_signupBilling = new BillingInfoModel();
}

static void EnsureAccountInfoModel(int32_t mode)
{
	if (g_signupAccountInfo == NULL)
		g_signupAccountInfo = new SignupAccountInfoModel(mode);
}

static void DestroyRegionModels()
{
	if (g_signupRegionBackup != NULL) {
		delete g_signupRegionBackup;
		g_signupRegionBackup = NULL;
	}
	if (g_signupRegion != NULL) {
		delete g_signupRegion;
		g_signupRegion = NULL;
	}
}

static void DestroyAccountModels()
{
	if (g_signupAccountBackup != NULL) {
		delete g_signupAccountBackup;
		g_signupAccountBackup = NULL;
	}
	if (g_signupAccount != NULL) {
		delete g_signupAccount;
		g_signupAccount = NULL;
	}
}

static void DestroyBillingModels()
{
	if (g_signupBillingBackup != NULL) {
		delete g_signupBillingBackup;
		g_signupBillingBackup = NULL;
	}
	if (g_signupBilling != NULL) {
		delete g_signupBilling;
		g_signupBilling = NULL;
	}
}

static void DestroyAuthModels()
{
	if (g_signupAuthBackup != NULL) {
		delete g_signupAuthBackup;
		g_signupAuthBackup = NULL;
	}
	if (g_signupAuth != NULL) {
		delete g_signupAuth;
		g_signupAuth = NULL;
	}
}

static void DestroyAccountInfoModels()
{
	if (g_signupAccountInfoBackup != NULL) {
		delete g_signupAccountInfoBackup;
		g_signupAccountInfoBackup = NULL;
	}
	if (g_signupAccountInfo != NULL) {
		delete g_signupAccountInfo;
		g_signupAccountInfo = NULL;
	}
}

static inline void DestroyInfoAndAuthModels()
{
	DestroyAccountInfoModels();
	DestroyAuthModels();
}

static void PrepareSubOrAccountModels()
{
	EnsureAuthModel();
	if (g_signupRegion->m_genderPolicy == 1)
		EnsureBillingModel();
	else
		EnsureAccountInfoModel(0);
}

static void CopyAccountInfoCredsToAccount()
{
	EnsureAccountModel();
	SignupAccountModel *account = g_signupAccount;
	SignupAccountInfoModel *info = g_signupAccountInfo;
	account->m_login.m_loginId.SetWide(info->m_credentials.m_signInId.c_str());
	account->m_login.m_password.SetWide(info->m_credentials.m_password.c_str());
}

static inline __attribute__((always_inline)) void ShowErrorDialog(int32_t errorCode,
								 Widget *parentScene,
								 Callback0 *onClosed)
{
	SignupErrorInfo info(paf::IDParam(), errorCode, 0);
	SignupErrorDialogShow(&info, parentScene, onClosed);
}

/* ---- SignupScene base (0x81003a24..0x81003ac8) ---- */

SignupScene::SignupScene()
	: m_finishCallback(NULL),
	  m_result(0x7FFFFFFF)
{
}

SignupScene::~SignupScene()
{
}

void SignupScene::Start(Callback1<int32_t> *callback)
{
	m_finishCallback = callback;
}

void SignupScene::Finish()
{
	if (SignupTaskIsRunning()) {
		SignupTaskCancel();
		return;
	}
	if (m_result == -2 && SignupEventIsBusy())
		SignupEventCancelAll();

	SignupDialogsTerm();
	if (m_finishCallback != NULL) {
		Callback1<int32_t> *cb = m_finishCallback;
		int32_t result = m_result;
		m_finishCallback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

void SignupScene::Abort()
{
	m_result = -2;
	Finish();
}

void SignupScene::OnSessionExpired()
{
	ShowErrorDialog(
		SIGNUP_ERR_COMMERCE_SESSION_EXPIRED, NULL,
		new MemberCallback0<SignupScene>(
			this, &SignupScene::OnSessionExpiredClosed, NULL));
}

void SignupScene::OnSessionExpiredClosed(void *userData)
{
	(void)userData;
	SignupModelsBackupAll();
	m_result = 4;
	Finish();
}

/* ---- SignupPageScene base (0x81010686..0x810128f8) ---- */

int32_t g_signupTransitionMode = 1;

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
	math::quaternion p(offset.extract_x(), offset.extract_y(),
			   offset.extract_z(), 0.0f);
	math::quaternion qConj(sce::Vectormath::Simd::Aos::conj(q.getImpl()));
	math::quaternion rotated = (q * p) * qConj;
	math::v4 newPos =
		math::v4(sce::Vectormath::Simd::Aos::Vector4(rotated.getImpl())) + pivot;
	widget->SetPos_core(newPos, 0xFF01, false);
	math::quaternion newQuat = origQuat * q;
	widget->SetQuat_core(newQuat, 0xFF08);
}

class SignupPageRotateAnimListener : public AnimListener {
public:
	SignupPageRotateAnimListener(Timer *timer, Widget *target, const math::v4 &pivot,
				     const math::v4 &axis, float angle, Widget *scrollView,
				     bool closing);
	virtual ~SignupPageRotateAnimListener() {}
	virtual void OnTick(void *, void *);
	virtual void OnFinish(void *, void *);

	Widget *m_scrollView;
	math::v4 m_axis;
	float m_angle;
	math::v4 m_pivot;
	math::v4 m_origPos;
	math::quaternion m_origQuat;
	bool m_closing;
};

SignupPageRotateAnimListener::SignupPageRotateAnimListener(Timer *timer, Widget *target,
							   const math::v4 &pivot,
							   const math::v4 &axis, float angle,
							   Widget *scrollView, bool closing)
	: AnimListener(timer, target, NULL, NULL, NULL),
	  m_scrollView(scrollView),
	  m_axis(axis),
	  m_angle(angle),
	  m_pivot(pivot),
	  m_origQuat(0.0f, 0.0f, 0.0f, 1.0f),
	  m_closing(closing)
{
	if (m_widget == NULL)
		return;
	m_origPos = m_widget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	m_origQuat = m_widget->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f));
	if (m_scrollView != NULL) {
		m_scrollView->m_clip_mode = 1;
		math::v4 size = *m_scrollView->GetSize(0);
		math::rect clip(math::v2(0.0f, 0.0f),
				math::v2(size.extract_x() * 4.0f, size.extract_y()));
		Widget *scrollView = m_scrollView;
		math::rect *layoutRect = scrollView->m_layout_rect;
		if (layoutRect == NULL) {
			layoutRect = new math::rect();
			scrollView->m_layout_rect = layoutRect;
		}
		*layoutRect = clip;
		m_scrollView->SetMetaAlpha(0.2f, NULL, Widget::ANIM_META_ALPHA, 0,
					   0.0f, NULL, NULL);
	}
}

void SignupPageRotateAnimListener::OnTick(void *, void *)
{
	ApplyPivotRotation(m_widget, m_origPos, m_origQuat, m_pivot, m_axis,
			   m_angle * m_timer->m_mapped_x);
}

void SignupPageRotateAnimListener::OnFinish(void *, void *)
{
	if (m_scrollView == NULL)
		return;
	if (m_scrollView->m_layout_rect != NULL) {
		delete m_scrollView->m_layout_rect;
		m_scrollView->m_layout_rect = NULL;
	}
	m_scrollView->m_clip_mode = 0;
	m_scrollView->SetMetaAlpha(m_closing ? 0.0f : 1.0f, NULL,
				   Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

class SignupMoreButtonAnimListener : public AnimListener {
public:
	SignupMoreButtonAnimListener(Timer *timer, Widget *target)
		: AnimListener(timer, target, NULL, NULL, NULL)
	{
		if (m_widget != NULL) {
			m_origPos = m_widget->GetPos(0, NULL,
						     math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		}
	}
	virtual ~SignupMoreButtonAnimListener() {}
	virtual void OnTick(void *, void *)
	{
		if (m_widget == NULL)
			return;
		float t = m_timer->m_mapped_x;
		math::v4 color(1.0f, 1.0f, 1.0f, t);
		m_widget->SetColor_core(color);
		math::v4 offset(-32.0f, -32.0f, 0.0f, 0.0f);
		m_widget->SetPos_core(m_origPos + offset * t, 0xFF01, false);
	}

	math::v4 m_origPos;
};

SignupPageScene::SignupPageScene(const IDParam &pageId)
	: m_pageId(pageId),
	  m_scene(NULL),
	  m_scrollView(NULL),
	  m_edgeHelper(),
	  m_hasFooterLink(0),
	  m_footerLinkOffset(0.0f),
	  m_moreButton(NULL),
	  m_moreEnabled(true)
{
}

SignupPageScene::~SignupPageScene()
{
}

void SignupPageScene::Start(Callback1<int32_t> *callback)
{
	SignupScene::Start(callback);
	OpenPage();
}

void SignupPageScene::Finish()
{
	SignupScene::Finish();
}

void SignupPageScene::Abort()
{
	if (m_result == 0x7FFFFFFF) {
		CloseWithResult(-2);
		return;
	}
	m_result = -2;
	SignupPageClose(m_pageId);
	m_scene = NULL;
	m_scrollView = NULL;
	inputdevice::Unlock(0x7F);
	Finish();
}

void SignupPageScene::OnSessionExpired()
{
	ShowErrorDialog(
		SIGNUP_ERR_COMMERCE_SESSION_EXPIRED, m_scene,
		new MemberCallback0<SignupPageScene>(
			this, &SignupPageScene::OnSessionExpiredClosed, NULL));
}

void SignupPageScene::OnSessionExpiredClosed(void *userData)
{
	(void)userData;
	SignupModelsBackupAll();
	CloseWithResult(4);
}

void SignupPageScene::BeginOpenTransition()
{
	if (g_signupTransitionMode == 0)
		return;
	if (g_signupTransitionMode == 1 || g_signupTransitionMode == 4) {
		m_scene->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0,
				      0.0f, NULL, NULL);
		m_scene->SetMetaAlpha(1.0f, new Timer(300.0f),
				      Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	} else if (g_signupTransitionMode == 2) {
		ApplyPivotRotation(m_scene,
				   m_scene->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f)),
				   m_scene->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f)),
				   math::v4(0.0f, 0.0f, 500.0f, 0.0f),
				   math::v4(0.0f, 1.0f, 0.0f, 0.0f), -1.57079632679f);
		SignupPageRotateAnimListener *anim = new SignupPageRotateAnimListener(
			new Timer(300.0f), m_scene,
			math::v4(0.0f, 0.0f, 500.0f, 0.0f),
			math::v4(0.0f, 1.0f, 0.0f, 0.0f), 1.57079632679f,
			m_scrollView, false);
		m_scene->SetAnimListener(0xFF0000, anim, 2);
	} else if (g_signupTransitionMode == 3) {
		ApplyPivotRotation(m_scene,
				   m_scene->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f)),
				   m_scene->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f)),
				   math::v4(-480.0f, 0.0f, 0.0f, 0.0f),
				   math::v4(0.0f, 1.0f, 0.0f, 0.0f), 1.57079632679f);
		SignupPageRotateAnimListener *anim = new SignupPageRotateAnimListener(
			new Timer(300.0f), m_scene,
			math::v4(-480.0f, 0.0f, 0.0f, 0.0f),
			math::v4(0.0f, 1.0f, 0.0f, 0.0f), -1.57079632679f,
			m_scrollView, false);
		m_scene->SetAnimListener(0xFF0000, anim, 2);
	}
}

void SignupPageScene::AddFocusListeners(Widget *widget)
{
	if ((widget->m_event_enable & 0x400) != 0) {
		widget->AddEventListener(
			0x20040001,
			new MemberEventListener<SignupPageScene>(
				this, &SignupPageScene::OnFocusIn, NULL),
			false);
	}
	for (list<Widget *>::iterator it = widget->m_children.begin();
	     it != widget->m_children.end(); ++it) {
		AddFocusListeners(*it);
	}
}

void SignupPageScene::OpenPage()
{
	m_scene = SignupPageOpen(m_pageId);
	OnPageOpen();
	m_scrollView = static_cast<ScrollViewBase *>(
		m_scene->FindChild(IDParam(RCO_SCROLL_VIEW), 0));
	if (m_scrollView != NULL) {
		Widget *naviBg = m_scene->FindChild(IDParam(RCO_NAVI_BASE_BG), 0);
		if (naviBg == NULL) {
			m_edgeHelper.Attach(
				m_scrollView, SignupBackgroundGetWidget(),
				IDParam(RCO_EDGE_NO_NAVI),
				math::v4(0.0f, 0.0f, 0.0f, 0.0f),
				math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		} else {
			float height = naviBg->GetSize(0)->extract_y();
			m_edgeHelper.Attach(
				m_scrollView, SignupBackgroundGetWidget(),
				IDParam(RCO_EDGE_WITH_NAVI),
				math::v4(0.0f, height * 0.5f, 0.0f, 0.0f),
				*m_scrollView->GetSize(0) -
					math::v4(0.0f, height, 0.0f, 0.0f));
			AddFocusListeners(m_scrollView->FindChild(
				IDParam(RCO_SCROLL_BASE), 0));
			m_scene->AddEventListener(
				0x0080000A,
				new MemberEventListener<SignupPageScene>(
					this, &SignupPageScene::OnFocusOut, NULL),
				false);
		}
		SignupTemplateOpen(m_scene, IDParam(RCO_TEMPLATE_MORE),
				    Plugin::TemplateOpenParam());
		m_moreButton = m_scene->FindChild(IDParam(RCO_MORE_BUTTON), 0);
		if (m_moreButton != NULL) {
			m_moreButton->AddEventListener(
				0x10000008,
				new MemberEventListener<SignupPageScene>(
					this, &SignupPageScene::OnScrollMore, NULL),
				false);
		}
		m_scrollView->AddEventListener(
			0x10000001,
			new MemberEventListener<SignupPageScene>(
				this, &SignupPageScene::OnScrollViewChanged, NULL),
			false);
		m_scrollView->AddEventListener(
			0x00040006,
			new MemberEventListener<SignupPageScene>(
				this, &SignupPageScene::OnScrollViewReady, NULL),
			false);
	}
	OnSetupLinkText();
	OnRestoreScrollFocus();
	BeginOpenTransition();
}

void SignupPageScene::BeginCloseTransition()
{
	if (g_signupTransitionMode == 0) {
		SignupPageClose(m_pageId);
		m_scene = NULL;
		m_scrollView = NULL;
		inputdevice::Unlock(0x7F);
		Finish();
		return;
	}
	if (g_signupTransitionMode == 1) {
		m_scene->SetMetaAlpha(0.0f, new Timer(300.0f),
				      Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
	} else {
		m_scene->SetMetaAlpha(0.2f, new Timer(300.0f),
				      Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
		if (g_signupTransitionMode == 2) {
			SignupPageRotateAnimListener *anim = new SignupPageRotateAnimListener(
				new Timer(300.0f), m_scene,
				math::v4(-480.0f, 0.0f, 0.0f, 0.0f),
				math::v4(0.0f, 1.0f, 0.0f, 0.0f),
				1.57079632679f, m_scrollView, true);
			m_scene->SetAnimListener(0xFF0000, anim, 2);
			SignupPlayCommonSE(0, 1.0f);
		} else if (g_signupTransitionMode == 3 || g_signupTransitionMode == 4) {
			SignupPageRotateAnimListener *anim = new SignupPageRotateAnimListener(
				new Timer(300.0f), m_scene,
				math::v4(0.0f, 0.0f, 500.0f, 0.0f),
				math::v4(0.0f, 1.0f, 0.0f, 0.0f),
				-1.57079632679f, m_scrollView, true);
			m_scene->SetAnimListener(0xFF0000, anim, 2);
			SignupPlayCommonSE((g_signupTransitionMode == 3) ? 2 : 1, 1.0f);
		}
	}
	m_scene->SetTimerListener(
		Handler::CB_TIMEOUT, 300.0f,
		new MemberEventListener<SignupPageScene>(
			this, &SignupPageScene::OnCloseTimer, NULL));
}

void SignupPageScene::CloseWithResult(int32_t result)
{
	m_result = result;
	if (result == 3)
		OnSaveScrollFocus(m_scene->FindChild(IDParam(RCO_LINK_TEXT), 0), true);
	inputdevice::Lock(0x7F);
	OnPageClose();
	BeginCloseTransition();
}

void SignupPageScene::OnFocusIn(EventListener *listener, int32_t type,
				Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	Environment *env = Framework::Instance()->GetEnvironmentInstance();
	if (!ScePafWidget_529FB877(env, -1))
		return;
	Widget *widget = static_cast<Widget *>(src);
	Widget *naviBg = m_scene->FindChild(IDParam(RCO_NAVI_BASE_BG), 0);
	math::v4 wPos = widget->GetWorldMatrix().w();
	float wBottom = wPos.extract_y() - widget->GetSize(0)->extract_y() * 0.5f;
	float naviH = naviBg->GetSize(0)->extract_y();
	math::v4 nPos = naviBg->GetWorldMatrix().w();
	float nTop = nPos.extract_y() + naviH * 0.5f;
	if (wBottom < nTop) {
		math::v2 focus = m_scrollView->GetViewFocus();
		focus.set_y(focus.extract_y() - ((nTop - wBottom) + 12.0f));
		m_scrollView->SetViewFocus(focus, new Timer(300.0f, Timer::FUNC_QUART_OUT),
					   true, true);
	}
}

void SignupPageScene::OnFocusOut(EventListener *listener, int32_t type,
				 Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)userData;
	if (e->m_data[0] == 1)
		return;
	Widget *focus = static_cast<Widget *>(src)->m_env->m_focus_cursor.m_target;
	if (focus == NULL)
		return;
	Widget *parent = focus->m_parent;
	while (parent != NULL && parent != m_scene) {
		if (parent == m_scrollView) {
			OnFocusIn(NULL, 0x20040001, focus, NULL, NULL);
			return;
		}
		parent = parent->m_parent;
	}
}

void SignupPageScene::OnSetupLinkText()
{
	if (!m_hasFooterLink)
		return;
	Text *linkText = static_cast<Text *>(
		m_scene->FindChild(IDParam(RCO_LINK_TEXT), 0));
	if (linkText == NULL) {
		Widget *scrollBase = m_scene->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if (scrollBase != NULL) {
			SignupTemplateOpen(scrollBase, IDParam(RCO_TEMPLATE_LINK_TEXT),
					   Plugin::TemplateOpenParam());
			linkText = static_cast<Text *>(
				scrollBase->FindChild(IDParam(RCO_LINK_TEXT), 0));
		}
	}
	if (linkText == NULL)
		return;
	uint32_t len;
	linkText->GetLength(len);
	ScePafWidget_4D5F35D5(linkText, 0, len);
	TextStyle style;
	linkText->GetStyle(0, style);
	style.SetStyleAttribute(TextStyleAttribute_Color,
				math::v4(1.0f, 1.0f, 1.0f, 0.7f));
	ScePafWidget_B2A7DF66(linkText, 1, style);
	style.SetStyleAttribute(TextStyleAttribute_Color,
				math::v4(1.0f, 1.0f, 1.0f, 1.0f));
	ScePafWidget_B2A7DF66(linkText, 2, style);
	AdjustParam *adj = new AdjustParam();
	*adj = (linkText->m_adjust_param != NULL)
		? *linkText->m_adjust_param : ScePafWidget_BE1CEA2E;
	adj->m_ref_count = 0;
	adj->m_top_margin = m_footerLinkOffset + 12.0f;
	ScePafWidget_55D83675(linkText, adj);
	linkText->AddEventListener(
		0x10000003,
		new MemberEventListener<SignupPageScene>(
			this, &SignupPageScene::OnMoreButtonPressed, NULL),
		false);
	linkText->m_focus_in_group = false;
	if (m_scrollView != NULL &&
	    m_scene->FindChild(IDParam(RCO_NAVI_BASE_BG), 0) != NULL) {
		AddFocusListeners(linkText);
	}
}

void SignupPageScene::OnSaveScrollFocus(Widget *focusWidget, bool pushMarker)
{
	if (focusWidget != NULL) {
		SignupScrollEntry entry;
		entry.kind = 2;
		entry.widgetId = focusWidget->m_name.m_idhash;
		g_signupScrollHistory.m_entries.push_back(entry);
	} else {
		if (m_scrollView == NULL)
			return;
		math::v2 focus = m_scrollView->GetViewFocus();
		SignupScrollEntry entry;
		entry.kind = 0;
		entry.posY = focus.extract_y();
		g_signupScrollHistory.m_entries.push_back(entry);
	}
	if (pushMarker) {
		SignupScrollEntry marker;
		marker.kind = 3;
		marker.widgetId = 0;
		g_signupScrollHistory.m_entries.push_back(marker);
	}
}

void SignupPageScene::OnRestoreScrollFocus()
{
	if (g_signupScrollHistory.m_entries.empty())
		return;
	SignupScrollEntry entry = g_signupScrollHistory.m_entries.back();
	g_signupScrollHistory.m_entries.pop_back();
	if (entry.kind > 1) {
		if (entry.kind <= 2) {
			Widget *target = m_scene->FindChild(IDParam(entry.widgetId), 0);
			if (target == NULL)
				return;
			Widget *scrollBase = NULL;
			if (m_scrollView != NULL)
				scrollBase = m_scrollView->FindChild(
					IDParam(RCO_SCROLL_BASE), 0);
			if (scrollBase != NULL) {
				scrollBase->AddEventListener(
					0x20100004,
					new MemberEventListener<SignupPageScene>(
						this,
						&SignupPageScene::OnRestoreWidgetFocusAndScroll,
						target),
					false);
			} else if (target->m_state != 0) {
				target->AddEventListener(
					0x00100004,
					new MemberEventListener<SignupPageScene>(
						this,
						&SignupPageScene::OnRestoreWidgetFocus, NULL),
					false);
			} else {
				target->SetFocus(NULL);
			}
		}
	} else if (entry.kind == 0) {
		if (m_scrollView == NULL)
			return;
		Widget *scrollBase =
			m_scrollView->FindChild(IDParam(RCO_SCROLL_BASE), 0);
		if (scrollBase != NULL) {
			scrollBase->AddEventListener(
				0x20100004,
				new MemberEventListener<SignupPageScene>(
					this, &SignupPageScene::OnRestoreScrollPos,
					reinterpret_cast<void *>(entry.widgetId)),
				false);
		}
	}
}

void SignupPageScene::OnRestoreScrollPos(EventListener *listener, int32_t type,
					 Handler *src, Event *e, void *userData)
{
	(void)type;
	(void)e;
	Widget *widget = static_cast<Widget *>(src);
	uint32_t raw = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(userData));
	float targetY = *reinterpret_cast<const float *>(&raw);
	widget->DeleteEventListener(0x20100004, listener);
	const math::v4 *viewSize = m_scrollView->GetSize(0);
	const math::v4 *baseSize = widget->GetSize(0);
	float upper = viewSize->extract_y() * 0.5f - baseSize->extract_y();
	if (upper > targetY)
		targetY = upper;
	float lower = viewSize->extract_y() * -0.5f;
	if (lower > targetY)
		lower = targetY;
	m_scrollView->SetViewFocus(math::v2(0.0f, lower), NULL, true, true);
}

void SignupPageScene::OnRestoreWidgetFocus(EventListener *listener, int32_t type,
					   Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	static_cast<Widget *>(src)->SetFocus(false);
}

void SignupPageScene::OnRestoreWidgetFocusAndScroll(EventListener *listener,
						    int32_t type, Handler *src,
						    Event *e, void *userData)
{
	(void)type;
	(void)e;
	Widget *scrollBase = static_cast<Widget *>(src);
	Widget *target = static_cast<Widget *>(userData);
	scrollBase->DeleteEventListener(0x20100004, listener);
	math::v4 pos = target->GetPos(0, scrollBase, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	float targetY = pos.extract_y() - target->GetSize(0)->extract_y();
	const math::v4 *viewSize = m_scrollView->GetSize(0);
	const math::v4 *baseSize = scrollBase->GetSize(0);
	float upper = viewSize->extract_y() * 0.5f - baseSize->extract_y();
	if (upper > targetY)
		targetY = upper;
	float lower = viewSize->extract_y() * -0.5f;
	if (lower > targetY)
		lower = targetY;
	m_scrollView->SetViewFocus(math::v2(0.0f, lower), NULL, true, true);
	target->SetFocus(false);
}

void SignupPageScene::OnPageClose()
{
	if (m_result < 0 || m_result == 1)
		g_signupTransitionMode = 0;
	else if (m_result == 2 || m_result == 4)
		g_signupTransitionMode = 3;
	else
		g_signupTransitionMode = 2;
}

void SignupPageScene::OnCloseTimer(EventListener *listener, int32_t type,
				   Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)src;
	(void)e;
	(void)userData;
	SignupPageClose(m_pageId);
	m_scene = NULL;
	m_scrollView = NULL;
	inputdevice::Unlock(0x7F);
	Finish();
}

void SignupPageScene::OnNaviPressed(int32_t button, void *userData)
{
	(void)userData;
	if (button > 0) {
		if (button <= 1)
			CloseWithResult(0);
	} else if (button >= 0) {
		CloseWithResult(2);
	}
}

void SignupPageScene::OnMoreButtonPressed(EventListener *listener, int32_t type,
					  Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)src;
	(void)e;
	(void)userData;
	CloseWithResult(3);
}

void SignupPageScene::OnScrollMore(EventListener *listener, int32_t type,
				   Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)src;
	(void)e;
	(void)userData;
	if (m_scrollView == NULL)
		return;
	math::v2 focus = m_scrollView->GetViewFocus();
	const math::v4 *size = m_scrollView->GetSize(0);
	focus.set_y(focus.extract_y() - size->extract_y() * 0.8f);
	m_scrollView->SetViewFocus(focus, new Timer(300.0f), true, true);
	SignupPlayCommonSE(0, 1.0f);
}

void SignupPageScene::OnScrollViewChanged(EventListener *listener, int32_t type,
					  Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	if (m_moreButton == NULL)
		return;
	ScrollViewBase *sv = static_cast<ScrollViewBase *>(src);
	math::v2 target = sv->GetViewFocusTarget();
	float viewBoxY = sv->m_view_box_size.extract_y();
	float viewSizeY = sv->GetSize(0)->extract_y();
	if (viewSizeY * 0.5f - viewBoxY >= target.extract_y()) {
		m_moreButton->Hide(0xFF, NULL, NULL, 0.0f);
		m_moreButton->KillAnim(0xFF0000);
		m_moreEnabled = true;
	} else if (m_moreButton->m_show_alpha == 0.0f) {
		m_moreButton->Show(0xFF, NULL, NULL, 0.0f);
		m_moreButton->SetPos(math::v4(0.0f, -208.0f, 0.0f, 0.0f), NULL,
				     Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		SignupMoreButtonAnimListener *anim = new SignupMoreButtonAnimListener(
			new Timer(900.0f, Timer::FUNC_SLOWDOWN, Timer::REPEAT_LOOP, -1, NULL),
			m_moreButton);
		m_moreButton->SetAnimListener(0xFF0000, anim, 2);
		m_moreEnabled = false;
	}
}

void SignupPageScene::OnScrollViewReady(EventListener *listener, int32_t type,
					Handler *src, Event *e, void *userData)
{
	(void)listener;
	(void)type;
	(void)e;
	(void)userData;
	if (!m_moreEnabled)
		static_cast<Widget *>(src)->SetFocus(false);
}

void SignupPageScene::CompleteFromCallback(int32_t result, void *userData)
{
	(void)userData;
	Complete(result);
}

/* ---- Forward state declarations ---- */

class StateCheckEnv;
class StateWelcome;
class StateCountry;
class StateTosua;
class StateOnlineId;
class StateAccount;
class StateConfirm;
class StateEditAccount;
class StateComplete;
class StateSub;
class StateMasterNew;
class StateSubLegalNotice;
class StateSubBillingInfo;
class StateBilling;
class StateCompleteSub;
class StateExist;
class StateLaunchSigninExt;
class StateVerifyBilling;
class StateSubVerify;
class StateCompleteVerify;
class StateInitSession;
class StateMasterExist;
class StateCompleteAlt;
class StateCompleteUpgrade;
class SignupStateTermSession;
class StatePrivacyPolicy;
class StateLegalSingle;
class StateLegalNotice;

/* ---- CheckEnvScene (136B, vtbl 0x81081DFC, 0x81012c54..0x81013d90) ---- */

class CheckEnvScene : public SignupScene {
public:
	CheckEnvScene()
		: m_nsxClient(NULL),
		  m_imageClient(NULL),
		  m_materialId()
	{
	}

	virtual ~CheckEnvScene() {}

	virtual void Start(Callback1<int32_t> *callback)
	{
		SignupScene::Start(callback);
		SignupCommonDialogShow(2, NULL, NULL, NULL);
		StartSysupchk();
	}

	virtual void Finish()
	{
		if (m_nsxClient.HasActiveJobs()) {
			m_nsxClient.CancelAll();
			return;
		}
		if (m_imageClient.HasActiveJobs()) {
			m_imageClient.CancelAll();
			return;
		}
		SignupScene::Finish();
	}

private:
	void StartSysupchk();

	void OnSetupSysupchk(Plugin::InitParam *outParam, void *userData)
	{
		(void)userData;
		ShellSysupchkParam param;
		param.caller.assign("signup_plugin");
		param.checkMode = 2;
		param.dialogMode = 3;
		param.launchMode = 1;
		param.acceptedFlag = 1;
		param.npCacheOpt = 1;
		param.npDownloadOpt = 1;

		ShellSysupchkInitParam initParam;
		int32_t ret = initParam.SetParam(param);
		if (ret >= 0) {
			*outParam = initParam.m_initParam;
		} else {
			ShowErrorDialog(ret, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
		}
	}

	void OnSysupchkDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowErrorDialog(result, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
			return;
		}
		if ((result & 0xF) == 2) {
			SignupStartAuthTask(new SignupSceneTaskCallback<CheckEnvScene>(
				this, &CheckEnvScene::OnAuthDone, NULL));
		} else {
			m_result = -1;
			Finish();
		}
	}

	void StartCommerceInit()
	{
		SignupTaskStart(new SignupCommerce2InitTask(
			new SignupSceneTaskCallback<CheckEnvScene>(
				this, &CheckEnvScene::OnCommerceInit, NULL)));
	}

	void OnAuthDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowErrorDialog(result, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
			return;
		}
		SignupRegionModel *region = g_signupRegion;
		if (region != NULL) {
			SignupBirthDateModel normalized = region->m_birthDate;
			normalized.SetRange(0, -1, -1);
			region->m_birthDate.CopyFrom(normalized);
		}
		StartCommerceInit();
	}

	void StartGetCountryList()
	{
		SignupTaskStart(new SignupCommerce2GetCountryListTask(
			new SignupSceneTaskCallback<CheckEnvScene>(
				this, &CheckEnvScene::OnCountryListLoaded, NULL)));
	}

	void OnCommerceInit(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowErrorDialog(result, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
			return;
		}
		StartGetCountryList();
	}

	void StartLoadPrefs()
	{
		SignupTaskStart(new SignupPreferencesTask(
			new SignupSceneTaskCallback<CheckEnvScene>(
				this, &CheckEnvScene::OnPrefsLoaded, NULL)));
	}

	void OnCountryListLoaded(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowErrorDialog(result, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
			return;
		}
		StartLoadPrefs();
	}

	void OnPrefsLoaded(int32_t result, void *userData)
	{
		(void)userData;
		if (result == SIGNUP_ERR_INTERNAL_PREFS_LOADED) {
			SignupCommerceSetEnv(1);
			SignupSceneTaskCallback<CheckEnvScene> *callback =
				new SignupSceneTaskCallback<CheckEnvScene>(
					this, &CheckEnvScene::OnAutoLoginDone, NULL);
			SignupTaskStart(new Commerce2AutoLoginTask(callback));
			return;
		}
		if (result < 0) {
			ShowErrorDialog(result, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
			return;
		}
		m_nsxClient.FetchRegTop(
			new MemberCallback3<CheckEnvScene, int32_t, const string &, const string &>(
				this, &CheckEnvScene::OnRegTopLoaded, NULL));
	}

	void OnAutoLoginDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			SignupCommerceSetEnv(0);
			ShowErrorDialog(result, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
			return;
		}
		SignupSceneTaskCallback<CheckEnvScene> *callback =
			new SignupSceneTaskCallback<CheckEnvScene>(
				this, &CheckEnvScene::OnLogoutDone, NULL);
		SignupTaskStart(new SignupCommerce2LogoutTask(callback));
	}

	void OnLogoutDone(int32_t result, void *userData)
	{
		(void)userData;
		SignupCommerceSetEnv(0);
		if (result < 0) {
			ShowErrorDialog(result, NULL,
				new MemberCallback0<CheckEnvScene>(
					this, &CheckEnvScene::OnRetryPrompt, NULL));
			return;
		}
		FinishWithNextState();
	}

	void OnRegTopLoaded(int32_t result, const string &materialId,
			    const string &materialUrl, void *userData)
	{
		(void)userData;
		if (m_result != 0x7FFFFFFF) {
			if (!m_nsxClient.HasActiveJobs())
				Finish();
			return;
		}
		if (result == -1)
			return;
		if (result >= 0) {
			m_materialId = materialId;
			m_imageClient.EnqueueImage(
				materialUrl.c_str(),
				new MemberCallback2<CheckEnvScene, SignupImageFetchJob *, int32_t>(
					this, &CheckEnvScene::OnBannerLoaded, NULL),
				NULL);
		} else {
			FinishWithNextState();
		}
	}

	void OnBannerLoaded(SignupImageFetchJob *job, int32_t result, void *userData)
	{
		(void)userData;
		if (m_result != 0x7FFFFFFF) {
			if (!m_imageClient.HasActiveJobs())
				Finish();
			return;
		}
		if (result == -1)
			return;
		if (result >= 0) {
			SignupRegionModel *region = g_signupRegion;
			region->m_text.assign(m_materialId.c_str());
			region->m_surface = job->m_surface;
		}
		FinishWithNextState();
	}

	void OnRetryPrompt(void *userData)
	{
		(void)userData;
		SignupCommonDialogShow(
			5, SignupGetString(IDParam("", RCO_MSG_RETRY_CONNECT)), NULL,
			new MemberCallback1<CheckEnvScene, int32_t>(
				this, &CheckEnvScene::OnRetryDialogResult, NULL));
	}

	void OnRetryDialogResult(int32_t choice, void *userData)
	{
		(void)userData;
		if (choice == -1) {
			m_result = -1;
			Finish();
			return;
		}
		SignupCommonDialogShow(1, NULL, NULL, NULL);
		SceNetCtl_2792E1B6();
		StartSysupchk();
	}

	void FinishWithNextState()
	{
		SignupCommonDialogDismiss(-2);
		int32_t next = 0;
		if (g_signupAccount->m_onlineId.m_length != 0)
			next = 6;
		else if (g_signupAccount->m_login.m_loginId.m_length != 0)
			next = 5;
		m_result = next;
		Finish();
	}

	SignupNsxClient m_nsxClient;
	SignupImageClient m_imageClient;
	string m_materialId;
};

void CheckEnvScene::StartSysupchk()
{
	SignupLoadPluginAsync(
		new SignupSceneTaskCallback<CheckEnvScene>(
			this, &CheckEnvScene::OnSysupchkDone, NULL),
		new MemberCallback1<CheckEnvScene, Plugin::InitParam *>(
			this, &CheckEnvScene::OnSetupSysupchk, NULL),
		NULL);
}

/* ---- SigninExtLaunchScene (204B, vtbl 0x81081D74, 0x81012920..0x81012c44) ---- */

class SigninExtLaunchScene : public SignupScene {
public:
	SigninExtLaunchScene()
	{
	}

	virtual ~SigninExtLaunchScene() {}

	virtual void Start(Callback1<int32_t> *callback)
	{
		SignupScene::Start(callback);
		sce_paf_memset(m_signInId, 0, sizeof(m_signInId));
		sce_paf_memset(m_password, 0, sizeof(m_password));
		sce_paf_wcsncpy(m_signInId, g_signupAccount->m_login.m_loginId.c_str(), 63);
		SignupLoadPluginAsync(
			new SignupSceneTaskCallback<SigninExtLaunchScene>(
				this, &SigninExtLaunchScene::OnFinished, NULL),
			new MemberCallback1<SigninExtLaunchScene, Plugin::InitParam *>(
				this, &SigninExtLaunchScene::OnSetupParam, NULL),
			new MemberCallback1<SigninExtLaunchScene, int32_t *>(
				this, &SigninExtLaunchScene::OnNotify, NULL));
	}

private:
	void OnSetupParam(Plugin::InitParam *param, void *userData)
	{
		(void)userData;
		param->name.assign("signin_ext_plugin");
		param->resource_file.assign("vs0:data/external/cdlg/signin_ext_plugin.rco");
		param->caller_name.assign("signup_plugin");
		param->set_param_func = SigninExtSetParam;
		param->init_func = SigninExtInit;
		param->start_func = SigninExtStart;
		param->stop_func = SigninExtStop;
		param->exit_func = SigninExtExit;

		param->arguments[string("mode")] = Plugin::Argument(1);
		param->arguments[string("id")] =
			Plugin::Argument(reinterpret_cast<int32_t>(m_signInId));
		param->arguments[string("pw")] =
			Plugin::Argument(reinterpret_cast<int32_t>(m_password));
	}

	void OnNotify(int32_t *outResult, void *userData)
	{
		(void)userData;
		if (*outResult == 0) {
			SignupAccountModel *account = g_signupAccount;
			account->m_login.m_loginId.SetWide(m_signInId);
			account->m_login.m_password.SetWide(m_password);
		}
		*outResult = 0;
	}

	void OnFinished(int32_t result, void *userData)
	{
		(void)userData;
		m_result = result;
		Finish();
	}

	wchar_t m_signInId[64];
	wchar_t m_password[31];
};

/* ---- SignupInitSessionScene (12B, vtbl 0x81081EF8, 0x81013da4..0x81014288) ---- */

class SignupInitSessionScene : public SignupScene {
public:
	SignupInitSessionScene() {}
	virtual ~SignupInitSessionScene() {}

	virtual void Start(Callback1<int32_t> *callback)
	{
		SignupScene::Start(callback);
		SignupCommonDialogShow(2, NULL, NULL, NULL);
		SignupTaskStart(new Commerce2GetNameInfoTask(
			new SignupSceneTaskCallback<SignupInitSessionScene>(
				this, &SignupInitSessionScene::OnNameInfoLoaded, NULL)));
	}

private:
	void OnNameInfoLoaded(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutAndFail(result);
			return;
		}
		SignupTaskStart(new Commerce2GetAddressTask(
			new SignupSceneTaskCallback<SignupInitSessionScene>(
				this, &SignupInitSessionScene::OnAddressLoaded, NULL)));
	}

	void OnAddressLoaded(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutAndFail(result);
			return;
		}
		SignupTaskStart(new Commerce2GetOptInTask(
			new SignupSceneTaskCallback<SignupInitSessionScene>(
				this, &SignupInitSessionScene::OnOptInLoaded, NULL)));
	}

	void OnOptInLoaded(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutAndFail(result);
			return;
		}
		SignupTaskStart(new Commerce2CheckSecurityTask(
			new SignupSceneTaskCallback<SignupInitSessionScene>(
				this, &SignupInitSessionScene::OnSecurityChecked, NULL)));
	}

	void OnSecurityChecked(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			LogoutAndFail(result);
			return;
		}
		SignupCommonDialogDismiss(-2);
		m_result = (g_signupAccountInfo->m_mode == 2) ? 0 : 5;
		Finish();
	}

	void LogoutAndFail(int32_t errorCode)
	{
		SignupTaskStart(new SignupCommerce2LogoutTask(
			new SignupSceneTaskCallback<SignupInitSessionScene>(
				this, &SignupInitSessionScene::OnErrorLogoutDone,
				reinterpret_cast<void *>(errorCode))));
	}

	void OnErrorLogoutDone(int32_t unused, void *userData)
	{
		(void)unused;
		int32_t origError = reinterpret_cast<int32_t>(userData);
		SignupCommerceSetEnv(0);
		Callback0 *onClosed = new MemberCallback0<SignupInitSessionScene>(
			this, &SignupInitSessionScene::OnErrorClosed, NULL);
		ShowErrorDialog(origError, NULL, onClosed);
	}

	void OnErrorClosed(void *userData)
	{
		(void)userData;
		m_result = 2;
		Finish();
	}
};

/* ---- SignupTermSessionScene (12B, vtbl 0x81082150, 0x81016ad0..0x81016c18) ---- */

class SignupTermSessionScene : public SignupScene {
public:
	SignupTermSessionScene() {}
	virtual ~SignupTermSessionScene() {}

	virtual void Start(Callback1<int32_t> *callback)
	{
		SignupScene::Start(callback);
		SignupImageCancelAll(NULL);
		SignupTaskStart(new SignupCommerce2LogoutTask(
			new SignupSceneTaskCallback<SignupTermSessionScene>(
				this, &SignupTermSessionScene::OnLogoutDone, NULL)));
	}

	virtual void Abort() {}

private:
	void OnLogoutDone(int32_t result, void *userData)
	{
		(void)result;
		(void)userData;
		SignupImageCancelAll(
			new MemberCallback0<SignupTermSessionScene>(
				this, &SignupTermSessionScene::OnImageCanceled, NULL));
	}

	void OnImageCanceled(void *userData)
	{
		(void)userData;
		SignupTaskStart(new SignupCommerce2TermTask(
			new SignupSceneTaskCallback<SignupTermSessionScene>(
				this, &SignupTermSessionScene::OnTermDone, NULL)));
	}

	void OnTermDone(int32_t result, void *userData)
	{
		(void)result;
		(void)userData;
		SignupEventEnqueueCallback(
			new SignupEventEnqueuedCallback<SignupTermSessionScene>(
				this, &SignupTermSessionScene::OnEventsDrained, NULL));
	}

	void OnEventsDrained(void *userData)
	{
		(void)userData;
		m_result = 1;
		Finish();
	}
};

/* ---- All 28 SignupState subclasses (0x81080cec..0x81080f74) ---- */

class SignupStateTermSession : public SignupState {
public:
	virtual void CreateScene() { m_scene = new SignupTermSessionScene(); }
	virtual SignupState *Next(int32_t *result) { (void)result; return NULL; }
};

class LegalStateBase : public SignupState {
public:
	explicit LegalStateBase(SignupState *prev) : m_prev(prev) {}
	virtual SignupState *Next(int32_t *result)
	{
		SignupState *prev = m_prev;
		m_prev = NULL;
		if (*result == 2)
			return prev;
		if (prev != NULL)
			delete prev;
		return NULL;
	}
	SignupState *m_prev;
};

/* Scene constructors live in the scene translation units; the state
   machine allocates and runs them here (as Sony's synchronous new does). */
extern "C" SignupScene *_ZN12ConfirmSceneC1Ev(void *mem);
static inline SignupScene *ConstructConfirmScene(void *mem)
{
	return _ZN12ConfirmSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN13OnlineIdSceneC1Ei(void *mem, int32_t mode);
static inline SignupScene *ConstructOnlineIdScene(void *mem, int32_t mode)
{
	return _ZN13OnlineIdSceneC1Ei(mem, mode);
}
extern "C" SignupScene *_ZN12AccountSceneC1Ei(void *mem, int32_t step);
static inline SignupScene *ConstructAccountScene(void *mem, int32_t step)
{
	return _ZN12AccountSceneC1Ei(mem, step);
}
extern "C" SignupScene *_ZN12BillingSceneC1Ev(void *mem);
static inline SignupScene *ConstructBillingScene(void *mem)
{
	return _ZN12BillingSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN18VerifyBillingSceneC1Ev(void *mem);
static inline SignupScene *ConstructVerifyBillingScene(void *mem)
{
	return _ZN18VerifyBillingSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN12WelcomeSceneC1Ev(void *mem);
static inline SignupScene *ConstructWelcomeScene(void *mem)
{
	return _ZN12WelcomeSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN12CountrySceneC1Ev(void *mem);
static inline SignupScene *ConstructCountryScene(void *mem)
{
	return _ZN12CountrySceneC1Ev(mem);
}
extern "C" SignupScene *_ZN10TosuaSceneC1Ev(void *mem);
static inline SignupScene *ConstructTosuaScene(void *mem)
{
	return _ZN10TosuaSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN16LegalNoticeSceneC1Ev(void *mem);
static inline SignupScene *ConstructLegalNoticeScene(void *mem)
{
	return _ZN16LegalNoticeSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN16LegalSingleSceneC1Ei(void *mem, int32_t mode);
static inline SignupScene *ConstructLegalSingleScene(void *mem, int32_t mode)
{
	return _ZN16LegalSingleSceneC1Ei(mem, mode);
}
extern "C" SignupScene *_ZN18PrivacyPolicySceneC1Ev(void *mem);
static inline SignupScene *ConstructPrivacyPolicyScene(void *mem)
{
	return _ZN18PrivacyPolicySceneC1Ev(mem);
}
extern "C" SignupScene *_ZN14MasterNewSceneC1Ev(void *mem);
static inline SignupScene *ConstructMasterNewScene(void *mem)
{
	return _ZN14MasterNewSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN16MasterExistSceneC1Ev(void *mem);
static inline SignupScene *ConstructMasterExistScene(void *mem)
{
	return _ZN16MasterExistSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN19SubBillingInfoSceneC1Ev(void *mem);
static inline SignupScene *ConstructSubBillingInfoScene(void *mem)
{
	return _ZN19SubBillingInfoSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN19SubLegalNoticeSceneC1Ev(void *mem);
static inline SignupScene *ConstructSubLegalNoticeScene(void *mem)
{
	return _ZN19SubLegalNoticeSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN8SubSceneC1Ev(void *mem);
static inline SignupScene *ConstructSubScene(void *mem)
{
	return _ZN8SubSceneC1Ev(mem);
}
extern "C" SignupScene *_ZN14SubVerifySceneC1Ev(void *mem);
static inline SignupScene *ConstructSubVerifyScene(void *mem)
{
	return _ZN14SubVerifySceneC1Ev(mem);
}

class StatePrivacyPolicy : public LegalStateBase {
public:
	explicit StatePrivacyPolicy(SignupState *prev) : LegalStateBase(prev) {}
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x1cc));
		if (scene != NULL)
			scene = ConstructPrivacyPolicyScene(scene);
		m_scene = scene;
	}
};

class StateLegalSingle : public LegalStateBase {
public:
	StateLegalSingle(SignupState *prev, int32_t mode) : LegalStateBase(prev), m_mode(mode) {}
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x134));
		if (scene != NULL)
			scene = ConstructLegalSingleScene(scene, m_mode);
		m_scene = scene;
	}
	int32_t m_mode;
};

class StateLegalNotice : public LegalStateBase {
public:
	explicit StateLegalNotice(SignupState *prev) : LegalStateBase(prev) {}
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x15c));
		if (scene != NULL)
			scene = ConstructLegalNoticeScene(scene);
		m_scene = scene;
	}
};

class StateCompleteUpgrade : public SignupState {
public:
	virtual void CreateScene() { m_scene = new CompleteScene(1); }
	virtual SignupState *Next(int32_t *result)
	{
		if (*result == 0) {
			DestroyAccountModels();
			return new SignupStateTermSession();
		}
		return NULL;
	}
};

class StateCompleteAlt : public SignupState {
public:
	virtual void CreateScene() { m_scene = new CompleteAltScene(); }
	virtual SignupState *Next(int32_t *result);
};

class StateCompleteVerify : public SignupState {
public:
	virtual void CreateScene() { m_scene = new CompleteScene(3); }
	virtual SignupState *Next(int32_t *result);
};

class StateCompleteSub : public SignupState {
public:
	virtual void CreateScene() { m_scene = new CompleteScene(2); }
	virtual SignupState *Next(int32_t *result)
	{
		if (*result == 0) {
			DestroyAuthModels();
			return new SignupStateTermSession();
		}
		return NULL;
	}
};

class StateComplete : public SignupState {
public:
	virtual void CreateScene() { m_scene = new CompleteScene(0); }
	virtual SignupState *Next(int32_t *result)
	{
		if (*result == 0) {
			DestroyInfoAndAuthModels();
			return new SignupStateTermSession();
		}
		return NULL;
	}
};

class StateSubVerify : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x98));
		if (scene != NULL)
			scene = ConstructSubVerifyScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateVerifyBilling : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x1fc));
		if (scene != NULL)
			scene = ConstructVerifyBillingScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateLaunchSigninExt : public SignupState {
public:
	virtual void CreateScene() { m_scene = new SigninExtLaunchScene(); }
	virtual SignupState *Next(int32_t *result);
};

class StateBilling : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x3a8));
		if (scene != NULL)
			scene = ConstructBillingScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateSubBillingInfo : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x9c));
		if (scene != NULL)
			scene = ConstructSubBillingInfoScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateSubLegalNotice : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x98));
		if (scene != NULL)
			scene = ConstructSubLegalNoticeScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateMasterNew : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x170));
		if (scene != NULL)
			scene = ConstructMasterNewScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateSub : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x98));
		if (scene != NULL)
			scene = ConstructSubScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateEditAccount : public SignupState {
public:
	explicit StateEditAccount(int32_t field) : m_field(field) {}
	virtual void CreateScene()
	{
		switch (m_field) {
		case 5:
			{
				SignupScene *scene = static_cast<SignupScene *>(::operator new(0x10c));
				if (scene != NULL)
					scene = ConstructOnlineIdScene(scene, 1);
				m_scene = scene;
			}
			break;
		case 6:
			{
				SignupScene *scene = static_cast<SignupScene *>(::operator new(0x434));
				if (scene != NULL)
					scene = ConstructAccountScene(scene, 1);
				m_scene = scene;
			}
			break;
		case 7:
			{
				SignupScene *scene = static_cast<SignupScene *>(::operator new(0x434));
				if (scene != NULL)
					scene = ConstructAccountScene(scene, 2);
				m_scene = scene;
			}
			break;
		case 8:
			{
				SignupScene *scene = static_cast<SignupScene *>(::operator new(0x434));
				if (scene != NULL)
					scene = ConstructAccountScene(scene, 3);
				m_scene = scene;
			}
			break;
		default:
			{
				SignupScene *scene = static_cast<SignupScene *>(::operator new(0x434));
				if (scene != NULL)
					scene = ConstructAccountScene(scene, 5);
				m_scene = scene;
			}
			break;
		}
	}
	virtual SignupState *Next(int32_t *result);
	int32_t m_field;
};

class StateConfirm : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0xb0));
		if (scene != NULL)
			scene = ConstructConfirmScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateAccount : public SignupState {
public:
	explicit StateAccount(int32_t step) : m_step(step) {}
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x434));
		if (scene != NULL)
			scene = ConstructAccountScene(scene, m_step);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
	int32_t m_step;
};

class StateOnlineId : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x10c));
		if (scene != NULL)
			scene = ConstructOnlineIdScene(scene, 0);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateTosua : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x14c));
		if (scene != NULL)
			scene = ConstructTosuaScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateCountry : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x1e8));
		if (scene != NULL)
			scene = ConstructCountryScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateWelcome : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x5c));
		if (scene != NULL)
			scene = ConstructWelcomeScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateInitSession : public SignupState {
public:
	virtual void CreateScene() { m_scene = new SignupInitSessionScene(); }
	virtual SignupState *Next(int32_t *result);
};

class StateMasterExist : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x16c));
		if (scene != NULL)
			scene = ConstructMasterExistScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

extern "C" SignupScene *_ZN10ExistSceneC1Ev(void *mem);
static inline SignupScene *ConstructExistScene(void *mem)
{
	return _ZN10ExistSceneC1Ev(mem);
}

class StateExist : public SignupState {
public:
	virtual void CreateScene()
	{
		SignupScene *scene = static_cast<SignupScene *>(::operator new(0x170));
		if (scene != NULL)
			scene = ConstructExistScene(scene);
		m_scene = scene;
	}
	virtual SignupState *Next(int32_t *result);
};

class StateCheckEnv : public SignupState {
public:
	virtual void CreateScene() { m_scene = new CheckEnvScene(); }
	virtual SignupState *Next(int32_t *result)
	{
		if (*result == 0)
			return new StateWelcome();
		if (*result == 5)
			return new StateExist();
		if (*result == 6)
			return new StateCompleteUpgrade();
		return NULL;
	}
};

/* ---- State transition implementations ---- */

SignupState *StateWelcome::Next(int32_t *result)
{
	if (*result == 0) {
		DestroyAccountModels();
		return new StateCountry();
	}
	if (*result == 5) {
		EnsureAccountModel();
		return new StateExist();
	}
	return NULL;
}

SignupState *StateCountry::Next(int32_t *result)
{
	if (*result == 0)
		return new StateTosua();
	if (*result == 5) {
		PrepareSubOrAccountModels();
		return new StateSub();
	}
	if (*result == 2)
		return new StateWelcome();
	if (*result == 3)
		return new StatePrivacyPolicy(this);
	return NULL;
}

SignupState *StateTosua::Next(int32_t *result)
{
	switch (*result) {
	case 0:
		EnsureAccountInfoModel(0);
		return new StateOnlineId();
	case 4: return new StateCountry();
	case 5: return new StateTosua();
	case 6:
		PrepareSubOrAccountModels();
		return new StateSub();
	default: return NULL;
	}
}

SignupState *StateOnlineId::Next(int32_t *result)
{
	if (*result == 0)
		return new StateAccount(0);
	if (*result == 3)
		return new StateLegalNotice(this);
	if (*result == 4) {
		if (g_signupAccountInfo->m_mode != 0) {
			DestroyInfoAndAuthModels();
			return new StateExist();
		}
		return new StateCountry();
	}
	return NULL;
}

SignupState *StateAccount::Next(int32_t *result)
{
	if (*result == 0)
		return new StateConfirm();
	if (*result == 2)
		return new StateOnlineId();
	if (*result == 5)
		return new StateAccount(4);
	if (*result == 3)
		return new StateLegalNotice(this);
	if (*result == 4) {
		if (g_signupAccountInfo->m_mode != 0) {
			DestroyInfoAndAuthModels();
			return new StateExist();
		}
		return new StateCountry();
	}
	if (*result == 6) {
		CopyAccountInfoCredsToAccount();
		DestroyInfoAndAuthModels();
		return new StateExist();
	}
	return NULL;
}

SignupState *StateConfirm::Next(int32_t *result)
{
	if (*result == 0) {
		if (g_signupAccountInfo->m_mode != 0) {
			DestroyInfoAndAuthModels();
			return new StateCompleteAlt();
		}
		return new StateComplete();
	}
	if (*result >= 5 && *result <= 8)
		return new StateEditAccount(*result);
	if (*result == 2)
		return new StateAccount(0);
	if (*result == 3)
		return new StateLegalNotice(this);
	if (*result == 4) {
		if (g_signupAccountInfo->m_mode != 0) {
			DestroyInfoAndAuthModels();
			return new StateExist();
		}
		return new StateCountry();
	}
	return NULL;
}

SignupState *StateEditAccount::Next(int32_t *result)
{
	if (*result == 0 || *result == 2)
		return new StateConfirm();
	if (*result == 5)
		return new StateEditAccount(-1);
	if (*result == 3)
		return new StateLegalNotice(this);
	if (*result == 4) {
		if (g_signupAccountInfo->m_mode != 0) {
			DestroyInfoAndAuthModels();
			return new StateExist();
		}
		return new StateCountry();
	}
	if (*result == 6) {
		CopyAccountInfoCredsToAccount();
		DestroyInfoAndAuthModels();
		return new StateExist();
	}
	return NULL;
}

SignupState *StateSub::Next(int32_t *result)
{
	if (*result == 0)
		return new StateMasterNew();
	if (*result == 3)
		return new StateLegalSingle(this, 1);
	return NULL;
}

SignupState *StateMasterNew::Next(int32_t *result)
{
	if (*result == 0)
		return new StateSubLegalNotice();
	if (*result == 5)
		return new StateSubBillingInfo();
	if (*result == 2)
		return new StateSub();
	if (*result == 3)
		return new StateLegalSingle(this, 1);
	if (*result == 4)
		return new StateCountry();
	return NULL;
}

SignupState *StateSubLegalNotice::Next(int32_t *result)
{
	if (*result == 0)
		return new StateOnlineId();
	if (*result == 2)
		return new StateMasterNew();
	if (*result == 5) {
		*result = 3;
		return new StateLegalSingle(this, 0);
	}
	if (*result == 6) {
		*result = 3;
		return new StateLegalSingle(this, 1);
	}
	return NULL;
}

SignupState *StateSubBillingInfo::Next(int32_t *result)
{
	if (*result == 0) {
		DestroyBillingModels();
		return new StateCompleteSub();
	}
	if (*result == 5)
		return new StateBilling();
	if (*result == 2)
		return new StateMasterNew();
	if (*result == 3)
		return new StateLegalSingle(this, 1);
	if (*result == 4)
		return new StateCountry();
	return NULL;
}

SignupState *StateBilling::Next(int32_t *result)
{
	switch (*result) {
	case 0:
		DestroyBillingModels();
		return new StateCompleteSub();
	case 2: return new StateSubBillingInfo();
	case 3: return new StateLegalSingle(this, 1);
	case 4: return new StateCountry();
	default: return NULL;
	}
}

SignupState *StateExist::Next(int32_t *result)
{
	if (*result == 0)
		return new StateCompleteUpgrade();
	if (*result == 2)
		return new StateWelcome();
	if (*result == 5)
		return new StateLaunchSigninExt();
	if (*result == 6)
		return new StateVerifyBilling();
	if (*result == 7)
		return new StateSubVerify();
	if (*result == 8) {
		SignupAccountInfoModel::CreateSubAccount();
		return new StateInitSession();
	}
	if (*result == 9) {
		EnsureAuthModel();
		SignupAccountInfoModel::CreateSubAccount();
		return new StateMasterExist();
	}
	if (*result == 3)
		return new StatePrivacyPolicy(this);
	return NULL;
}

SignupState *StateLaunchSigninExt::Next(int32_t *result)
{
	return (*result == 0) ? new StateExist() : NULL;
}

SignupState *StateVerifyBilling::Next(int32_t *result)
{
	switch (*result) {
	case 0: return new StateCompleteUpgrade();
	case 2:
	case 4: return new StateExist();
	case 3: return new StateLegalNotice(this);
	default: return NULL;
	}
}

SignupState *StateSubVerify::Next(int32_t *result)
{
	switch (*result) {
	case 0: return new StateCompleteVerify();
	case 2:
	case 4: return new StateExist();
	default: return NULL;
	}
}

SignupState *StateCompleteVerify::Next(int32_t *result)
{
	return (*result == 0) ? new StateExist() : NULL;
}

SignupState *StateInitSession::Next(int32_t *result)
{
	if (*result == 0)
		return new StateAccount(0);
	if (*result == 5)
		return new StateOnlineId();
	if (*result == 2 || *result == 4) {
		DestroyAccountInfoModels();
		return new StateExist();
	}
	return NULL;
}

SignupState *StateMasterExist::Next(int32_t *result)
{
	if (*result == 0)
		return new StateAccount(0);
	if (*result == 5)
		return new StateOnlineId();
	if (*result == 3)
		return new StateLegalNotice(this);
	if (*result == 2 || *result == 4) {
		DestroyInfoAndAuthModels();
		return new StateExist();
	}
	return NULL;
}

SignupState *StateCompleteAlt::Next(int32_t *result)
{
	switch (*result) {
	case 0: return new StateCompleteUpgrade();
	case 5: return new StateExist();
	case 6: return new StateVerifyBilling();
	case 7: return new StateSubVerify();
	default: return NULL;
	}
}

/* ---- SignupApp (0x81001182..0x8100137e) ---- */

SignupApp::SignupApp()
	: m_finishCallback(NULL),
	  m_state(NULL),
	  m_result(0)
{
	SignupEnvInit();
	SignupBackgroundCreate();
}

SignupApp::~SignupApp()
{
	SignupBackgroundDestroy();
	SignupPageCloseAll();
	SignupEnvTerm();
}

void SignupApp::Start(Callback1<int32_t> *callback)
{
	m_finishCallback = callback;
	SignupModelsInit();
	EnsureRegionModel();
	EnsureAccountModel();
	StateCheckEnv *state = new StateCheckEnv();
	m_state = state;
	Callback1<int32_t> *cb = new MemberCallback1<SignupApp, int32_t>(
		this, &SignupApp::OnStateFinished, NULL);
	state->CreateScene();
	state->m_scene->Start(cb);
}

void SignupApp::Abort()
{
	if (m_state != NULL)
		m_state->m_scene->Abort();
}

void SignupApp::Shutdown()
{
	DestroyRegionModels();
	SignupModelsTerm();
	if (m_finishCallback != NULL) {
		Callback1<int32_t> *cb = m_finishCallback;
		int32_t result = m_result;
		m_finishCallback = NULL;
		cb->Invoke(result);
		delete cb;
	}
}

void SignupApp::OnStateFinished(int32_t result, void *userData)
{
	(void)userData;
	SignupState *state = m_state;
	if (state->m_scene != NULL) {
		delete state->m_scene;
		state->m_scene = NULL;
	}
	int32_t code = result;
	SignupState *next = state->Next(&code);
	if (code != 3 && m_state != NULL)
		delete m_state;
	m_state = next;
	if (next == NULL) {
		if (code == 1) {
			Shutdown();
			return;
		}
		m_result = code;
		next = new SignupStateTermSession();
		m_state = next;
	}
	Callback1<int32_t> *cb = new MemberCallback1<SignupApp, int32_t>(
		this, &SignupApp::OnStateFinished, NULL);
	next->CreateScene();
	next->m_scene->Start(cb);
}
