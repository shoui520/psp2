#include "quick_signup_page.h"
#include "quick_signup_internal.h"
#include "signin_ext_internal.h"
#include <std/math.h>
#include <inputdevice/inputdevice.h>
#include <widget/core/animlistener.h>
#include <widget/w_scene.h>
#include <math/using_vectormath/quaternion.h>

using namespace paf;
using namespace paf::ui;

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
	math::quaternion p(offset.extract_x(), offset.extract_y(), offset.extract_z(), 0.0f);
	math::quaternion qConj(sce::Vectormath::Simd::Aos::conj(q.getImpl()));
	math::quaternion rotated = (q * p) * qConj;
	math::v4 newPos = math::v4(sce::Vectormath::Simd::Aos::Vector4(rotated.getImpl())) + pivot;
	widget->SetPos_core(newPos, 0xFF01, false);
	math::quaternion newQuat = origQuat * q;
	widget->SetQuat_core(newQuat, 0xFF08);
}

class SignupPageRotateListener : public AnimListener {
public:
	SignupPageRotateListener(Timer *timer, Widget *target, const math::v4 &pivot,
				 const math::v4 &axis, float angle, Widget *scrollView, bool closing);
	virtual ~SignupPageRotateListener() {}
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

SignupPageRotateListener::SignupPageRotateListener(Timer *timer, Widget *target, const math::v4 &pivot,
						   const math::v4 &axis, float angle, Widget *scrollView, bool closing)
	: AnimListener(timer, target, NULL, NULL, NULL), m_scrollView(scrollView), m_axis(axis),
	  m_angle(angle), m_pivot(pivot), m_origQuat(0.0f, 0.0f, 0.0f, 1.0f), m_closing(closing)
{
	if (m_widget == NULL)
		return;
	m_origPos = m_widget->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	m_origQuat = m_widget->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f));
	if (m_scrollView != NULL) {
		m_scrollView->m_clip_mode = 1;
		math::v4 size = *m_scrollView->GetSize(0);
		Widget *view = m_scrollView;
		math::rect clip(math::v2(0.0f, 0.0f), math::v2(size.extract_x() * 4.0f, size.extract_y()));
		if (view->m_layout_rect == NULL)
			view->m_layout_rect = new math::rect();
		*view->m_layout_rect = clip;
		m_scrollView->SetMetaAlpha(0.2f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

void SignupPageRotateListener::OnTick(void *, void *)
{
	ApplyPivotRotation(m_widget, m_origPos, m_origQuat, m_pivot, m_axis, m_angle * m_timer->m_mapped_x);
}

void SignupPageRotateListener::OnFinish(void *, void *)
{
	if (m_scrollView == NULL)
		return;
	Widget *view = m_scrollView;
	if (view->m_layout_rect != NULL) {
		delete view->m_layout_rect;
		view->m_layout_rect = NULL;
	}
	m_scrollView->m_clip_mode = 0;
	m_scrollView->SetMetaAlpha(m_closing ? 0.0f : 1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
}

SignupPageBase::SignupPageBase(const IDParam &pageId)
	: m_pageId(pageId), m_scene(NULL), m_scrollView(NULL)
{
}

SignupPageBase::~SignupPageBase()
{
}

void SignupPageBase::Start(Callback1<int32_t> *callback)
{
	QuickSignupScene::Start(callback);
	Open();
}

void SignupPageBase::Finish()
{
	QuickSignupScene::Finish();
}

void SignupPageBase::Abort()
{
	if (m_result == 0x7FFFFFFF) {
		CloseWithResult(-2);
		return;
	}
	m_result = -2;
	QuickSignupPageClose(m_pageId);
	m_scene = NULL;
	inputdevice::Unlock(0x7f);
	Finish();
}

void SignupPageBase::PlayOpenAnim()
{
	if (g_signupTransitionMode == 0)
		return;
	if (g_signupTransitionMode == 1) {
		m_scene->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_scene->SetMetaAlpha(1.0f, new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				      Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	} else if (g_signupTransitionMode == 2) {
		Scene *scene = m_scene;
		math::v4 pos = scene->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		math::quaternion quat = m_scene->GetQuat(0, NULL, math::quaternion(0.0f, 0.0f, 0.0f, 1.0f));
		math::v4 pivot(0.0f, 0.0f, 500.0f, 0.0f);
		math::v4 axis(0.0f, 1.0f, 0.0f, 0.0f);
		ApplyPivotRotation(scene, pos, quat, pivot, axis, -1.57079632679f);
		SignupPageRotateListener *anim = new SignupPageRotateListener(
			new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			m_scene, pivot, axis, 1.57079632679f, m_scrollView, false);
		m_scene->SetAnimListener(0xFF0000, anim, 2);
	}
}

void SignupPageBase::Open()
{
	m_scene = QuickSignupPageOpen(m_pageId);
	OnCreate();
	m_scrollView = m_scene->FindChild(IDParam(RCO_DIALOG_SCROLL), 0);
	if (m_scrollView != NULL) {
		Widget *footer = m_scene->FindChild(IDParam(0xCCA8F3EEU), 0);
		if (footer == NULL) {
			m_edgeBinder.Attach(m_scrollView, QuickSignupGetBackground(), IDParam(0x976AC506U),
					    math::v4(0.0f, 0.0f, 0.0f, 0.0f), math::v4(0.0f, 0.0f, 0.0f, 0.0f));
		} else {
			float height = footer->GetSize(0)->extract_y();
			m_edgeBinder.Attach(m_scrollView, QuickSignupGetBackground(), IDParam(0xB4E545E1U),
					    math::v4(0.0f, height * 0.5f, 0.0f, 0.0f),
					    *m_scrollView->GetSize(0) - math::v4(0.0f, height, 0.0f, 0.0f));
		}
	}
	PlayOpenAnim();
}

void SignupPageBase::PlayCloseAnim()
{
	if (g_signupTransitionMode == 0) {
		QuickSignupPageClose(m_pageId);
		m_scene = NULL;
		inputdevice::Unlock(0x7f);
		Finish();
		return;
	}
	if (g_signupTransitionMode == 1) {
		m_scene->SetMetaAlpha(0.0f, new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				      Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
	} else {
		m_scene->SetMetaAlpha(0.2f, new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				      Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
		if (g_signupTransitionMode == 2) {
			SignupPageRotateListener *anim = new SignupPageRotateListener(
				new Timer(300.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				m_scene, math::v4(-480.0f, 0.0f, 0.0f, 0.0f), math::v4(0.0f, 1.0f, 0.0f, 0.0f),
				1.57079632679f, m_scrollView, true);
			m_scene->SetAnimListener(0xFF0000, anim, 2);
			SigninExtPlayCommonSE(0);
		}
	}
	m_scene->SetTimerListener(Handler::CB_TIMEOUT, 300.0f,
		new SignupEventListener<SignupPageBase>(this, &SignupPageBase::OnCloseTimer, NULL));
}

void SignupPageBase::CloseWithResult(int32_t result)
{
	m_result = result;
	inputdevice::Lock(0x7f);
	SetupCloseTransition();
	PlayCloseAnim();
}

void SignupPageBase::SetupCloseTransition()
{
	g_signupTransitionMode = m_result < 0 || m_result == 1 ? 0 : 2;
}

void SignupPageBase::OnCloseTimer(EventListener *, int32_t, Handler *, Event *, void *)
{
	QuickSignupPageClose(m_pageId);
	m_scene = NULL;
	inputdevice::Unlock(0x7f);
	Finish();
}

void SignupPageBase::OnButtonPressed(int32_t buttonId, void *)
{
	switch (buttonId) {
	case 0:
		SigninExtPlayCommonSE(1);
		CloseWithResult(-1);
		break;
	case 1:
		CloseWithResult(0);
		break;
	}
}
