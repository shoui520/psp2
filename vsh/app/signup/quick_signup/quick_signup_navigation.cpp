#include "quick_signup_navigation.h"
#include "quick_signup_internal.h"
#include "signin_ext_internal.h"
#include <widget/w_button_base.h>
#include <widget/w_text.h>

using namespace paf;
using namespace paf::graph;
using namespace paf::ui;

SignupFooterBar::SignupFooterBar()
	: m_onButton(NULL), m_background(NULL), m_root(NULL), m_nextLabelId(0U), m_backgroundListener(NULL)
{
	m_buttons[0] = NULL;
	m_buttons[1] = NULL;
}

SignupFooterBar::~SignupFooterBar()
{
	if (m_backgroundListener != NULL)
		QuickSignupGetBackground()->DeleteEventListener(0x20100004, m_backgroundListener);
	if (m_onButton != NULL) {
		delete m_onButton;
		m_onButton = NULL;
	}
}

void SignupFooterBar::Init(Widget *parent, Callback1<int32_t> *onButton)
{
	m_onButton = onButton;
	int32_t result = QuickSignupTemplateOpen(parent, IDParam(0xEB67F49FU), Plugin::TemplateOpenParam());
	if (result < 0)
		return;

	m_background = static_cast<ListEdge *>(parent->FindChild(IDParam(0xCCA8F3EEU), 0));
	m_root = parent->FindChild(IDParam(0xE8125EABU), 0);
	m_buttons[0] = parent->FindChild(IDParam(0xC2D51A7FU), 0);
	m_buttons[1] = parent->FindChild(IDParam(0xB9085902U), 0);

	Widget *background = QuickSignupGetBackground();
	m_background->AttachTarget(background);
	m_backgroundListener = new SignupEventListener<SignupFooterBar>(
		this, &SignupFooterBar::OnBackgroundReady, NULL);
	background->AddEventListener(0x20100004, m_backgroundListener, false);
	for (int i = 0; i < 2; ++i) {
		m_buttons[i]->AddEventListener(ButtonBase::CB_BTN_DECIDE,
			new SignupEventListener<SignupFooterBar>(
				this, &SignupFooterBar::OnButtonEvent, (void *)(intptr_t)i), false);
		m_buttons[i]->Hide(0xff, NULL, NULL, 0.0f);
	}
}

void SignupFooterBar::SetButtonVisible(int32_t index, bool visible)
{
	Widget *button = m_buttons[index];
	if (visible)
		button->Show(0xff, NULL, NULL, 0.0f);
	else
		button->Hide(0xff, NULL, NULL, 0.0f);
}

void SignupFooterBar::SetNextLabel(const IDParam &label)
{
	m_nextLabelId = label;
	m_buttons[1]->SetString(wstring(QuickSignupGetString(m_nextLabelId)));
}

void SignupFooterBar::SetNextEnabled(bool enabled)
{
	ButtonBase *button = static_cast<ButtonBase *>(m_buttons[1]);
	if (enabled)
		button->Enable(false);
	else
		button->Disable(false);
}

void SignupFooterBar::OnBackgroundReady(EventListener *, int32_t, Handler *self, Event *, void *)
{
	m_background->AttachTarget(static_cast<Widget *>(self));
}

void SignupFooterBar::OnButtonEvent(EventListener *, int32_t, Handler *, Event *, void *userData)
{
	if (m_onButton != NULL)
		m_onButton->Invoke((int32_t)(intptr_t)userData);
}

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
		if (fontSize != 24.0f) {
			textW->GetLineCount(lineCount);
			if (lineCount > 1) {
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
				return 0;
			}
		}
		textW->DeleteEventListener(0x100004, this);
		textW->Show(0xff, NULL, NULL, 0.0f);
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

SignupHeaderBar::SignupHeaderBar() : m_titleWidget(NULL), m_titleId(0U)
{
}

SignupHeaderBar::~SignupHeaderBar()
{
}

void SignupHeaderBar::Open(Widget *parent)
{
	int32_t result = QuickSignupTemplateOpen(parent, IDParam(0x9879D3D9U), Plugin::TemplateOpenParam());
	if (result < 0)
		return;
	m_titleWidget = parent->FindChild(IDParam(0x5990D060U), 0);
}

void SignupHeaderBar::Init(Widget *parent, const IDParam &title)
{
	m_titleId = title;
	Open(parent);
	if (m_titleWidget != NULL) {
		scePafWidgetSetFontSize(m_titleWidget, 32.0f, TextStyleAttribute_Point, 0, 0);
		const wchar_t *text = m_titleId.GetIDHash() != 0 ? QuickSignupGetString(m_titleId) : NULL;
		SigninExtSetAutoShrinkText(m_titleWidget, text, 0.0f);
	}
}
