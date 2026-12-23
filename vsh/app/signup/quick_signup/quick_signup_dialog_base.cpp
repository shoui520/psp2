#include "quick_signup_dialog.h"
#include "quick_signup_internal.h"
#include "signin_ext_internal.h"
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <widget/core/animlistener.h>
#include <widget/w_plane.h>
#include <timer/timer.h>

using namespace paf;
using namespace paf::ui;

class DialogOpenAnimListener : public AnimListener {
public:
	DialogOpenAnimListener(Timer *timer, Widget *target);
	virtual ~DialogOpenAnimListener()
	{
		if (m_shadow != NULL)
			m_shadow->DestroyWidget();
	}

	virtual void OnTick(void *, void *)
	{
		if (m_shadow == NULL)
			return;
		float t = m_timer->m_mapped_x;
		if (t < 0.8f) {
			float s = (t / 0.8f) * 0.3f + 0.8f;
			m_shadow->SetScale_core(math::v4(s, s, s, s), 0xFF04);
			m_shadow->SetMetaAlpha_core(t / 0.8f);
		} else {
			float s = 1.1f - ((t - 0.8f) / (1.0f - 0.8f)) * (1.1f - 1.0f);
			m_shadow->SetScale_core(math::v4(s, s, s, s), 0xFF04);
		}
	}

	virtual void OnFinish(void *, void *)
	{
		if (m_shadow != NULL) {
			m_shadow->DestroyWidget();
			m_shadow = NULL;
		}
		if (m_widget != NULL)
			m_widget->SetMetaAlpha_core(1.0f);
	}

	Widget *m_shadow;
};

DialogOpenAnimListener::DialogOpenAnimListener(Timer *timer, Widget *target)
	: AnimListener(timer, target, NULL, NULL, NULL), m_shadow(NULL)
{
	if (m_widget != NULL) {
		m_shadow = QuickSignupCreateWidget(
			m_widget->m_scene, PlaneShadow::TypeName(),
			IDParam(0U), IDParam(RCO_STYLE_DIALOG_SHADOW));
		Widget *widget = m_widget;
		if ((widget->m_update_flag & 7) != 0)
			widget->UpdateMatrix();
		m_shadow->SetPos(widget->m_world_matrix.w(), NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		m_shadow->SetSize(*m_widget->GetSize(0), NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		m_shadow->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_widget->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

class DialogCloseAnimListener : public AnimListener {
public:
	typedef void (*DoneFunc)(uint32_t pageId);

	DialogCloseAnimListener(Timer *timer, Widget *target, DoneFunc doneFunc, uint32_t pageId);
	virtual ~DialogCloseAnimListener()
	{
		if (m_shadow != NULL)
			m_shadow->DestroyWidget();
	}

	virtual void OnTick(void *, void *)
	{
		if (m_shadow == NULL)
			return;
		float t = m_timer->m_mapped_x;
		float s = 1.0f - t * (1.0f - 0.8f);
		m_shadow->SetScale_core(math::v4(s, s, s, s), 0xFF04);
		m_shadow->SetMetaAlpha_core(1.0f - t);
	}

	virtual void OnFinish(void *, void *)
	{
		if (m_shadow != NULL) {
			m_shadow->DestroyWidget();
			m_shadow = NULL;
		}
		if (m_doneFunc != NULL)
			m_doneFunc(m_pageId);
	}

	Widget *m_shadow;
	DoneFunc m_doneFunc;
	uint32_t m_pageId;
};

DialogCloseAnimListener::DialogCloseAnimListener(Timer *timer, Widget *target, DoneFunc doneFunc,
						 uint32_t pageId)
	: AnimListener(timer, target, NULL, NULL, NULL),
	  m_shadow(NULL), m_doneFunc(doneFunc), m_pageId(pageId)
{
	if (m_widget != NULL) {
		m_shadow = QuickSignupCreateWidget(
			m_widget->m_scene, PlaneShadow::TypeName(),
			IDParam(0U), IDParam(RCO_STYLE_DIALOG_SHADOW));
		Widget *widget = m_widget;
		if ((widget->m_update_flag & 7) != 0)
			widget->UpdateMatrix();
		m_shadow->SetPos(widget->m_world_matrix.w(), NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		m_shadow->SetSize(*m_widget->GetSize(0), NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		m_widget->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
}

static void CloseDialogPageById(uint32_t pageId)
{
	QuickSignupPageClose(IDParam(pageId));
}

QuickSignupDialog::QuickSignupDialog()
	: m_pageId(0U),
	  m_commonDialogId(-1),
	  m_parentScene(NULL),
	  m_scene(NULL),
	  m_panel(NULL)
{
}

QuickSignupDialog::~QuickSignupDialog()
{
}

void QuickSignupDialog::PrepareAndShow(bool playOpenAnim)
{
	Widget *parent = m_parentScene;
	if (parent != NULL) {
		Timer *t = new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);
		parent->SetMetaAlpha(0.5f, t, Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
	}

	if (m_pageId.GetIDHash() != 0) {
		if (m_panel != NULL) {
			ScePafWidget_42C5A4D4(m_panel, 0, 0);
			Plane *blocker = new Plane(m_panel->m_scene, NULL);
			blocker->SetColor(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
					  Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
			blocker->SetAdjust(1, 1, 1);
			blocker->SetParent(blocker->m_parent, NULL, 5);
		}
		if (playOpenAnim)
			PlayOpenAnim();
	}
}

void QuickSignupDialog::PlayOpenAnim(void)
{
	if (m_panel == NULL)
		return;
	DialogOpenAnimListener *anim = new DialogOpenAnimListener(
		new Timer(250.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL), m_panel);
	m_panel->SetAnimListener(0xFF0000, anim, 2);
}

void QuickSignupDialog::PlayCloseAnim(void)
{
	Widget *parent = m_parentScene;
	if (parent != NULL) {
		Timer *t = new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);
		parent->SetMetaAlpha(1.0f, t, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
	if (m_panel != NULL) {
		DialogCloseAnimListener *anim = new DialogCloseAnimListener(
			new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			m_panel, CloseDialogPageById, m_pageId.GetIDHash());
		m_panel->SetAnimListener(0xFF0000, anim, 2);
	}
}

void QuickSignupDialog::Close(bool animate)
{
	if (animate) {
		PlayCloseAnim();
		return;
	}

	if (m_parentScene != NULL)
		m_parentScene->SetMetaAlpha(1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);

	if (m_pageId.GetIDHash() != 0)
		QuickSignupPageClose(m_pageId);
	else if (m_commonDialogId >= 0)
		SceCommonGuiDialog_BC311DC0(m_commonDialogId);
}
