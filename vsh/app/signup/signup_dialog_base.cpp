/*
 * signup_dialog_base.cpp: DialogBase, PageDialogBase, FieldLabel,
 * FormRowBase, and auto-shrink text helper
 * (0x8101ce90..0x8101da74, 0x81022048..0x810227b0, 0x81025aac..0x81026636, 0x810283e0).
 */
#include <stddef.h>
#include <stdint.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include <graphics/text/text_style.h>
#include <math/using_vectormath/v4.h>
#include <timer/timer.h>
#include <plugin.h>
#include <widget/core/animlistener.h>
#include <widget/w_box.h>
#include <widget/w_plane.h>
#include <widget/w_scene.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "signup_env.h"
#include "signup_ui_base.h"

using namespace paf;
using namespace paf::ui;
using namespace paf::graph;

#define RCO_ITEM_BASE		0xD5558737U
#define RCO_MORE_BUTTON		0x36520965U
#define RCO_SCROLL_VIEW		0xC8E58A1FU
#define RCO_SCROLL_BASE		0x514BC8E5U
#define RCO_TEMPLATE_ITEM_BASE	0x6004E20CU
#define RCO_MSG_ASTERISK	0xB4953820U
#define RCO_TEXT_STYLE_ITEM_CENTER	0xD7600998U

extern "C" int32_t ScePafWidget_42C5A4D4(paf::ui::Widget *widget, int32_t mode, int32_t option);

class PlaneShadow : public paf::ui::Plane {
public:
	static const char *TypeName();
};

/* ---- SignupAutoShrinkTextListener (0x810283e0) ---- */

class SignupAutoShrinkTextListener : public EventListener {
public:
	SignupAutoShrinkTextListener(float targetWidth, float posDeltaX)
		: m_targetWidth(targetWidth), m_posDeltaX(posDeltaX)
	{
	}

	virtual ~SignupAutoShrinkTextListener() {}

	virtual int32_t Do(int32_t type, Handler *self, Event *e)
	{
		(void)type;
		(void)e;
		Text *textW = static_cast<Text *>(self);
		float fontSize;
		textW->GetStyleAttribute(TextStyleAttribute_Point, 0, fontSize);
		uint32_t lineCount;
		if (fontSize != 24.0f &&
		    (textW->GetLineCount(lineCount), lineCount > 1)) {
			scePafWidgetSetFontSize(textW, 24.0f, TextStyleAttribute_Point, 0, 0);
			math::v4 size = *textW->GetSize(0);
			size.set_x(m_targetWidth);
			textW->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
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

void SignupSetAutoShrinkText(Widget *widget, const wchar_t *text, float extraWidth)
{
	widget->Hide(0xff, NULL, NULL, 0.0f);
	float targetWidth = widget->GetSize(0)->extract_x();
	float deltaX = 0.0f;
	if (extraWidth > 0.0f) {
		targetWidth += extraWidth;
		deltaX = extraWidth * 0.5f;
	}

	widget->AddEventListener(0x100004, new SignupAutoShrinkTextListener(targetWidth, deltaX), false);
	widget->SetString(wstring(text));
}

/* ---- FieldLabel (0x81022048..0x81022566) ---- */

SignupFieldLabel::SignupFieldLabel()
	: m_text(NULL), m_subText(NULL), m_textId()
{
}

SignupFieldLabel::~SignupFieldLabel()
{
}

void SignupFieldLabel::Bind(Widget *widget, const IDParam &textId)
{
	Text *text = NULL;
	if (widget != NULL && widget->IsInherit(Text::TypeName()))
		text = static_cast<Text *>(widget);
	m_text = text;
	if (text != NULL) {
		m_textId = textId;
		const wchar_t *str = SignupGetString(m_textId);
		m_text->SetString(wstring(str));
	}
}

static void UpdateSubTextPos(int32_t type, Handler *self, Event *event, void *userData);
static math::v4 UnpackColorARGB(uint32_t argb);

void SignupFieldLabel::SetRequired(bool required)
{
	if (required) {
		if (m_subText == NULL) {
			m_subText = static_cast<Text *>(SignupCreateWidget(
				m_text, Text::TypeName(), IDParam(0U),
				IDParam(RCO_TEXT_STYLE_ITEM_CENTER)));
			m_subText->SetAnchor(1, 10, 0, NULL);
			m_subText->SetAlign(2, 4, 0, NULL);
			m_subText->SetAdjust(2, 2, 2);
			m_subText->SetString(wstring(SignupGetString(IDParam(RCO_MSG_ASTERISK))));
			uint32_t argb = (m_text->m_color & 0xFFFFFFU) |
				(static_cast<uint32_t>(static_cast<uint8_t>(
					m_text->m_color_alpha * 255.0f)) << 24);
			m_subText->SetColor(UnpackColorARGB(argb), NULL, Widget::ANIM_COLOR, 0, 0.0f,
					    NULL, NULL);
			m_text->AddEventListener(
				0x20100004, new EventCBListener(UpdateSubTextPos, m_subText), true);
		}
		m_subText->Show(0xff, NULL, NULL, 0.0f);
	} else if (m_subText != NULL) {
		m_subText->Hide(0xff, NULL, NULL, 0.0f);
	}
}

static math::v4 UnpackColorARGB(uint32_t argb)
{
	uint16x8_t wide = vmovl_u8(vreinterpret_u8_u32(vdup_n_u32(argb)));
	return math::v4(sce::Vectormath::Simd::Aos::Vector4(
		vmulq_f32(vcvtq_f32_u32(vmovl_u16(vget_low_u16(wide))),
			  vdupq_n_f32(1.0f / 255.0f))));
}

void SignupFieldLabel::SetError(int32_t errorCode)
{
	if (m_text == NULL)
		return;
	uint32_t argb = (errorCode < 0) ? g_signupFieldErrorColor : 0xFFFFFFFFU;
	math::v4 color = UnpackColorARGB(argb);
	m_text->SetColor(color, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
	if (m_subText != NULL)
		m_subText->SetColor(color, NULL, Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);
}

static void UpdateSubTextPos(int32_t type, Handler *self, Event *event, void *userData)
{
	(void)type;
	(void)event;
	graph::TextLayoutLineInfo info;
	if (static_cast<Text *>(self)->GetLineInfo(0, info) >= 0) {
		math::v4 pos(info.frame.extract_x(), 0.0f, 0.0f, 0.0f);
		static_cast<Widget *>(userData)->SetPos(pos, NULL, Widget::ANIM_MOVE, 0, 0.0f,
						       NULL, NULL);
	}
}

/* ---- FormRowBase (0x810225f8) ---- */

void SignupFormRowBase::SetupContainer(Widget *parent, bool verticalBox, bool openWrapperTemplate)
{
	if (openWrapperTemplate) {
		int32_t result = SignupTemplateOpen(parent, IDParam(RCO_TEMPLATE_ITEM_BASE),
					      Plugin::TemplateOpenParam());
		if (result < 0)
			return;
		m_container = parent->FindChild(IDParam(RCO_ITEM_BASE), 0);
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

/* ---- DialogOpenAnimListener / DialogCloseAnimListener ---- */

class SignupDialogOpenAnimListener : public AnimListener {
public:
	SignupDialogOpenAnimListener(Timer *timer, Widget *target);
	virtual ~SignupDialogOpenAnimListener()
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

SignupDialogOpenAnimListener::SignupDialogOpenAnimListener(Timer *timer, Widget *target)
	: AnimListener(timer, target, NULL, NULL, NULL), m_shadow(NULL)
{
	if (m_widget != NULL) {
		m_shadow = SignupCreateWidget(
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

class SignupDialogCloseAnimListener : public AnimListener {
public:
	typedef void (*DoneFunc)(uint32_t pageId);

	SignupDialogCloseAnimListener(Timer *timer, Widget *target, DoneFunc doneFunc, uint32_t pageId);
	virtual ~SignupDialogCloseAnimListener()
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

SignupDialogCloseAnimListener::SignupDialogCloseAnimListener(Timer *timer, Widget *target, DoneFunc doneFunc,
						 uint32_t pageId)
	: AnimListener(timer, target, NULL, NULL, NULL),
	  m_shadow(NULL), m_doneFunc(doneFunc), m_pageId(pageId)
{
	if (m_widget != NULL) {
		m_shadow = SignupCreateWidget(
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
	SignupPageClose(IDParam(pageId));
}

/* ---- DialogBase (0x8101ce90..0x8101d83c) ---- */

SignupDialogBase::SignupDialogBase()
	: m_pageId(0U),
	  m_commonDialogId(-1),
	  m_parentScene(NULL),
	  m_parentMoreButton(NULL),
	  m_scene(NULL),
	  m_panel(NULL)
{
}

SignupDialogBase::~SignupDialogBase()
{
}

void SignupDialogBase::PrepareAndShow(bool playOpenAnim)
{
	if (m_parentScene != NULL) {
		m_parentScene->SetMetaAlpha(
			0.5f, new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
		m_parentMoreButton = m_parentScene->FindChild(IDParam(RCO_MORE_BUTTON), 0);
		if (m_parentMoreButton != NULL) {
			m_parentMoreButton->SetMetaAlpha(
				0.0f,
				new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				Widget::ANIM_META_ALPHA, 2, 0.0f, NULL, NULL);
		}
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

void SignupDialogBase::PlayOpenAnim()
{
	if (m_panel == NULL)
		return;
	SignupDialogOpenAnimListener *anim = new SignupDialogOpenAnimListener(
		new Timer(250.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL), m_panel);
	m_panel->SetAnimListener(0xFF0000, anim, 2);
}

void SignupDialogBase::PlayCloseAnim()
{
	if (m_parentScene != NULL) {
		m_parentScene->SetMetaAlpha(
			1.0f, new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		if (m_parentMoreButton != NULL) {
			m_parentMoreButton->SetMetaAlpha(
				1.0f,
				new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
				Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}
	if (m_panel != NULL) {
		SignupDialogCloseAnimListener *anim = new SignupDialogCloseAnimListener(
			new Timer(200.0f, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			m_panel, CloseDialogPageById, m_pageId.GetIDHash());
		m_panel->SetAnimListener(0xFF0000, anim, 2);
	}
}

void SignupDialogBase::Close(bool animate)
{
	if (animate) {
		PlayCloseAnim();
		return;
	}

	if (m_parentScene != NULL) {
		m_parentScene->SetMetaAlpha(1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		if (m_parentMoreButton != NULL) {
			m_parentMoreButton->SetMetaAlpha(
				1.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}

	if (m_pageId.GetIDHash() != 0)
		SignupPageClose(m_pageId);
	else if (m_commonDialogId >= 0)
		SceCommonGuiDialog_BC311DC0(m_commonDialogId);
}

/* ---- PageDialogBase (0x81025aac..0x81026636) ---- */

PageDialogBase::PageDialogBase()
	: m_fadeTarget(NULL), m_fadeEnabled(false), m_canceled(false)
{
}

PageDialogBase::~PageDialogBase()
{
}

void PageDialogBase::PrepareAndShow(bool playOpenAnim)
{
	if (m_fadeTarget != NULL)
		m_parentScene = m_fadeTarget->m_scene;

	if (!m_fadeEnabled) {
		SignupDialogBase::PrepareAndShow(playOpenAnim);
		return;
	}

	if (m_parentScene != NULL)
		m_parentScene->Hide(g_signupDialogOpenTime, 0.0f);

	if (playOpenAnim)
		PlayOpenAnim();
}

void PageDialogBase::Close(bool animate)
{
	if (m_fadeEnabled && m_parentScene != NULL) {
		m_parentScene->Show(0xff, NULL, NULL, 0.0f);
		m_parentScene->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	}
	SignupDialogBase::Close(animate);
}

/* ---- PageDialogOpenAnimListener (104B = 0x68, 0x81025c6a, vtbl 0x81082a60) ---- */

class PageDialogOpenAnimListener : public AnimListener {
public:
	PageDialogOpenAnimListener(Timer *timer, Widget *target,
				   const math::v4 &targetPos, const math::v4 &targetSize);
	virtual ~PageDialogOpenAnimListener()
	{
		if (m_shadow != NULL)
			m_shadow->DestroyWidget();
	}

	virtual void OnTick(void *, void *)
	{
		if (m_shadow == NULL)
			return;
		float t = m_timer->m_mapped_x;
		if (t < g_signupDialogShadowTime) {
			float f = 1.0f - (t / g_signupDialogShadowTime);
			m_shadow->SetPos_core(m_startPos + m_deltaPos * f, 0xFF01, false);
			m_shadow->SetSize_core(m_startSize * g_signupDialogShadowScale + m_deltaSize * f,
					       0xFF02, false);
		} else {
			float f = 1.0f - (t - g_signupDialogShadowTime) /
					   (1.0f - g_signupDialogShadowTime);
			m_shadow->SetPos_core(m_startPos, 0xFF01, false);
			float s = 1.0f + (g_signupDialogShadowScale - 1.0f) * f;
			m_shadow->SetSize_core(m_startSize * s, 0xFF02, false);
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
	math::v4 m_startPos;
	math::v4 m_startSize;
	math::v4 m_deltaPos;
	math::v4 m_deltaSize;
};

PageDialogOpenAnimListener::PageDialogOpenAnimListener(Timer *timer, Widget *target,
						       const math::v4 &targetPos,
						       const math::v4 &targetSize)
	: AnimListener(timer, target, NULL, NULL, NULL), m_shadow(NULL)
{
	if (m_widget != NULL) {
		m_startPos = m_widget->GetWorldMatrix().w();
		m_startSize = *m_widget->GetSize(0);
		m_shadow = SignupCreateWidget(
			m_widget->m_scene, PlaneShadow::TypeName(),
			IDParam(0U), IDParam(RCO_STYLE_DIALOG_SHADOW));
		m_shadow->SetPos(targetPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		m_shadow->SetSize(targetSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		m_widget->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_deltaPos = targetPos - m_startPos;
		m_deltaSize = targetSize - m_startSize * g_signupDialogShadowScale;
	}
}

/* ---- PageDialogCloseAnimListener (120B = 0x78, 0x81026166, vtbl 0x81082a88) ---- */

class PageDialogCloseAnimListener : public AnimListener {
public:
	typedef void (*DoneFunc)(uint32_t pageId);

	PageDialogCloseAnimListener(Timer *timer, Widget *target,
				    const math::v4 &targetPos, const math::v4 &targetSize,
				    float targetAlpha, DoneFunc doneFunc, uint32_t pageId);
	virtual ~PageDialogCloseAnimListener()
	{
		if (m_shadow != NULL)
			m_shadow->DestroyWidget();
	}

	virtual void OnTick(void *, void *)
	{
		if (m_shadow == NULL)
			return;
		float f = 1.0f - m_timer->m_mapped_x;
		m_shadow->SetPos_core(m_targetPos + m_deltaPos * f, 0xFF01, false);
		m_shadow->SetSize_core(m_targetSize + m_deltaSize * f, 0xFF02, false);
		m_shadow->SetMetaAlpha_core(m_targetAlpha + m_deltaAlpha * f);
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
	math::v4 m_targetPos;
	math::v4 m_targetSize;
	math::v4 m_deltaPos;
	math::v4 m_deltaSize;
	float m_targetAlpha;
	float m_deltaAlpha;
	DoneFunc m_doneFunc;
	uint32_t m_pageId;
};

PageDialogCloseAnimListener::PageDialogCloseAnimListener(Timer *timer, Widget *target,
							 const math::v4 &targetPos,
							 const math::v4 &targetSize,
							 float targetAlpha, DoneFunc doneFunc,
							 uint32_t pageId)
	: AnimListener(timer, target, NULL, NULL, NULL),
	  m_shadow(NULL),
	  m_targetPos(targetPos),
	  m_targetSize(targetSize),
	  m_targetAlpha(targetAlpha),
	  m_doneFunc(doneFunc),
	  m_pageId(pageId)
{
	if (m_widget != NULL) {
		math::v4 curPos = m_widget->GetWorldMatrix().w();
		math::v4 curSize = *m_widget->GetSize(0);
		float curAlpha = m_widget->m_meta_alpha;
		m_shadow = SignupCreateWidget(
			m_widget->m_scene, PlaneShadow::TypeName(),
			IDParam(0U), IDParam(RCO_STYLE_DIALOG_SHADOW));
		m_shadow->SetPos(curPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		m_shadow->SetSize(curSize, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		m_widget->SetMetaAlpha(0.0f, NULL, Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		m_deltaPos = curPos - m_targetPos;
		m_deltaSize = curSize - m_targetSize;
		m_deltaAlpha = curAlpha - m_targetAlpha;
	}
}

void PageDialogBase::PlayOpenAnim()
{
	if (m_fadeTarget == NULL) {
		SignupDialogBase::PlayOpenAnim();
		return;
	}
	if (m_panel == NULL)
		return;

	Timer *timer = new Timer(g_signupDialogOpenTime / g_signupDialogShadowTime,
				 Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL);
	math::v4 targetPos = m_fadeTarget->GetWorldMatrix().w();
	math::v4 targetSize = *m_fadeTarget->GetSize(0);
	PageDialogOpenAnimListener *anim = new PageDialogOpenAnimListener(
		timer, m_panel, targetPos, targetSize);
	m_panel->SetAnimListener(0xFF0000, anim, 2);

	ScrollViewBase *scrollView = static_cast<ScrollViewBase *>(
		m_parentScene->FindChild(IDParam(RCO_SCROLL_VIEW), 0));
	if (scrollView == NULL)
		return;
	Widget *scrollBase = scrollView->FindChild(IDParam(RCO_SCROLL_BASE), 0);
	if (scrollBase == NULL)
		return;

	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 center = m_fadeTarget->GetPosCenter(0, scrollBase, zero);
	float y = center.extract_y() - m_fadeTarget->GetSize(0)->extract_y();
	float viewH = scrollView->GetSize(0)->extract_y();
	float baseH = scrollBase->GetSize(0)->extract_y();
	float maxY = viewH * 0.5f - baseH;
	float minY = viewH * -0.5f;
	if (maxY > y)
		y = maxY;
	if (minY > y)
		y = minY;
	scrollView->SetViewFocus(
		math::v2(0.0f, y),
		new Timer(g_signupDialogOpenTime, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
		true, true);
}

void PageDialogBase::PlayCloseAnim()
{
	if (m_fadeTarget == NULL || m_canceled) {
		SignupDialogBase::PlayCloseAnim();
		return;
	}

	if (m_parentScene != NULL) {
		m_parentScene->SetMetaAlpha(
			1.0f,
			new Timer(g_signupDialogOpenTime, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1, NULL),
			Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		if (m_parentMoreButton != NULL) {
			m_parentMoreButton->SetMetaAlpha(
				1.0f,
				new Timer(g_signupDialogOpenTime, Timer::FUNC_LINEAR, Timer::REPEAT_NONE, -1,
					  NULL),
				Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
		}
	}

	if (m_panel != NULL) {
		Timer *timer = new Timer(g_signupDialogOpenTime, Timer::FUNC_LINEAR, Timer::REPEAT_NONE,
					 -1, NULL);
		math::v4 targetPos = m_fadeTarget->GetWorldMatrix().w();
		math::v4 targetSize = *m_fadeTarget->GetSize(0);
		PageDialogCloseAnimListener *anim = new PageDialogCloseAnimListener(
			timer, m_panel, targetPos, targetSize,
			0.5f, CloseDialogPageById, m_pageId.GetIDHash());
		m_panel->SetAnimListener(0xFF0000, anim, 2);
	}
}
