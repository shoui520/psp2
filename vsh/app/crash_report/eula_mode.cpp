/*
 * eula_mode.cpp: Crash report EULA / privacy notice screen (EulaMode).
 */
#include "crash_report.h"

#include <plugin.h>
#include <common/transition.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <timer/timer.h>
#include <widget/core/handler.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_scroll_bar.h>

using namespace paf;

const char *EulaMode::s_className = "EulaMode";

static EulaMode *s_eulaInstance = NULL;

namespace {

template<class T, class W>
class EulaEventListener : public ui::EventListener {
public:
	typedef void (T::*Method)(W *);

	EulaEventListener(T *owner, Method method, W *widget)
		: m_owner(owner), m_method(method), m_widget(widget)
	{
	}

	virtual ~EulaEventListener() {}

	virtual int32_t Do(int32_t type, ui::Handler *self, ui::Event *e)
	{
		(void)type;
		(void)self;
		(void)e;
		if (m_killed)
			return 0x80AF4101;
		if (m_owner != NULL && m_method != NULL)
			(m_owner->*m_method)(m_widget);
		return 0;
	}

	T *m_owner;
	Method m_method;
	W *m_widget;
};

/* the accept button enabled once the vertical scroll reaches the end of the notice */
class EulaScrollBarController : public ui::ScrollViewScrollBarController {
public:
	virtual ~EulaScrollBarController() {}

	virtual void UpdateScrollBar(ui::ScrollBar *bar, float value, float max, float visible,
				     float time)
	{
		(void)time;
		if (bar->m_scroll_type == ui::ScrollBar::SCROLL_TYPE_VERTICAL &&
		    s_eulaInstance != NULL && value > 0.1f &&
		    value >= max - bar->m_visible_amount)
			s_eulaInstance->m_acceptButton->Enable(false);
		ScrollViewScrollBarController::UpdateScrollBar(bar, value, max, visible, 0.0f);
	}
};

} /* namespace */

const char *EulaMode::GetName()
{
	return s_className;
}

EulaMode::EulaMode()
	: m_page(NULL), m_cancelButton(NULL), m_acceptButton(NULL)
{
	s_eulaInstance = this;
	Plugin *plugin = g_modeManager->m_plugin;
	ui::Scene *root = g_modeManager->m_rootPage;
	ui::Widget *page = new ui::Widget(root, NULL);

	Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(page, IDParam(0x686743D9u), openParam);
	m_page = page;

	ui::Widget *scrollW = page->FindChild(IDParam(0x5605E4BEu), 0);
	ui::ScrollView *scrollView = (scrollW != NULL && scrollW->IsInherit(ui::ScrollView::TypeName()))
		? static_cast<ui::ScrollView *>(scrollW) : NULL;
	if (scrollView != NULL)
		scrollView->SetScrollBarController(new EulaScrollBarController());

	ui::Widget *titleW = page->FindChild(IDParam(0xFBA6DBEDu), 0);
	ui::Text *titleText = (titleW != NULL && titleW->IsInherit(ui::Text::TypeName()))
		? static_cast<ui::Text *>(titleW) : NULL;
	if (titleText != NULL) {
		titleText->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
		const wchar_t *hdr = plugin->GetString(IDParam(0x1DECCFC7u));
		wstring text(hdr != NULL ? hdr : L"");
		text += L"\n(C2-12828-1)\n";
		titleText->SetString(text);
		titleText->AddEventListener(0x20100004,
			new EulaEventListener<EulaMode, ui::Text>(
				this, &EulaMode::OnTitleTextResize, titleText),
			true);
	}

	ui::Widget *bodyW = page->FindChild(IDParam(0x2282D324u), 0);
	ui::Text *bodyText = (bodyW != NULL && bodyW->IsInherit(ui::Text::TypeName()))
		? static_cast<ui::Text *>(bodyW) : NULL;
	if (bodyText != NULL) {
		bodyText->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
		const wchar_t *bodyStr = plugin->GetString(IDParam(0x90AC4CB7u));
		wstring text(bodyStr != NULL ? bodyStr : L"");
		bodyText->SetString(text);
		bodyText->AddEventListener(0x20100004,
			new EulaEventListener<EulaMode, ui::Text>(
				this, &EulaMode::OnBodyTextResize, bodyText),
			true);
	}

	ui::Widget *cancelW = page->FindChild(IDParam(0xD036887Du), 0);
	ui::Button *cancelBtn = (cancelW != NULL && cancelW->IsInherit(ui::Button::TypeName()))
		? static_cast<ui::Button *>(cancelW) : NULL;
	if (cancelBtn != NULL) {
		cancelBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new EulaEventListener<EulaMode, ui::Widget>(
				this, &EulaMode::OnButtonDecide, cancelBtn),
			true);
		cancelBtn->AddEventListener(0x20100004,
			new EulaEventListener<EulaMode, ui::Widget>(
				this, &EulaMode::OnButtonResize, cancelBtn),
			true);
		m_cancelButton = cancelBtn;
	}

	ui::Widget *acceptW = page->FindChild(IDParam(0xE6E8A9B2u), 0);
	ui::Button *acceptBtn = (acceptW != NULL && acceptW->IsInherit(ui::Button::TypeName()))
		? static_cast<ui::Button *>(acceptW) : NULL;
	if (acceptBtn != NULL) {
		acceptBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new EulaEventListener<EulaMode, ui::Widget>(
				this, &EulaMode::OnButtonDecide, acceptBtn),
			true);
		acceptBtn->AddEventListener(0x20100004,
			new EulaEventListener<EulaMode, ui::Widget>(
				this, &EulaMode::OnButtonResize, acceptBtn),
			true);
		m_acceptButton = acceptBtn;
	}

	page->SetPos(math::v4(480.0f, 0.0f, 24.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	page->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f),
		new Timer(400.0f, Timer::FUNC_QUAD_OUT), 0x10000, 2, 0.0f, NULL, NULL);

	page->SetRot(math::v4(0.0f, -0.78539819f, 0.0f, 0.0f), 0, NULL, 0x10006, 0, 0.0f, NULL, NULL);
	page->SetRot(math::v4(0.0f, 0.0f, 0.0f, 0.0f), 0,
		new Timer(400.0f, Timer::FUNC_QUAD_OUT), 0x10006, 2, 0.0f, NULL, NULL);

	ScePafCommon_6CF3A3C8(0.0f, page, common::transition::Type_FadeinFast, false, false);

	if (scrollView != NULL)
		scrollView->SetFocus(false);
}

EulaMode::~EulaMode()
{
	s_eulaInstance = NULL;
}

void EulaMode::OnButtonDecide(ui::Widget *widget)
{
	if (m_acceptButton == widget) {
		ScePafCommon_B48C9BDC(0.0f, m_page, common::transition::Type_FadeinFast, false, false);
		g_modeManager->ChangeMode(CRASH_REPORT_MODE_UPLOAD);
	} else if (m_cancelButton == widget) {
		ScePafCommon_B48C9BDC(0.0f, m_page, common::transition::Type_FadeinFast, false, false);
		CrashReportDeleteAndExit();
	}
}

void EulaMode::OnButtonResize(ui::Widget *widget)
{
	ui::Button *btn = static_cast<ui::Button *>(widget);
	ui::Button *other = (m_acceptButton == btn) ? m_cancelButton : m_acceptButton;
	if (other->GetSize(1)->extract_x() != 0.0f)
		return;

	math::v2 labelBounds(0.0f, 0.0f);
	math::v2 otherLabelBounds(0.0f, 0.0f);

	graph::DrawObj *label = btn->GetDrawObj(1);
	if (label != NULL && label->IsInherit(graph::TextObj::DrawObjType()))
		static_cast<graph::TextObj *>(label)->GetBounds(labelBounds);

	graph::DrawObj *otherLabel = other->GetDrawObj(1);
	if (otherLabel != NULL && otherLabel->IsInherit(graph::TextObj::DrawObjType()))
		static_cast<graph::TextObj *>(otherLabel)->GetBounds(otherLabelBounds);

	float width = labelBounds.extract_x();
	if (labelBounds.extract_x() < otherLabelBounds.extract_x())
		width = otherLabelBounds.extract_x() + 60.0f;
	if (width < 142.0f)
		width = 142.0f;

	math::v4 size(width, 48.0f, 0.0f, 0.0f);
	btn->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	other->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
}

void EulaMode::OnBodyTextResize(ui::Text *text)
{
	text->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f),
		new Timer(200.0f, Timer::FUNC_QUAD_OUT), 0x10001, 2, 0.0f, NULL, NULL);
}

void EulaMode::OnTitleTextResize(ui::Text *text)
{
	math::v4 pos = text->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	math::v4 size = *text->GetSize(0);

	text->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f),
		new Timer(200.0f, Timer::FUNC_QUAD_OUT), 0x10001, 2, 0.0f, NULL, NULL);

	ui::Widget *bodyW = m_page->FindChild(IDParam(0x2282D324u), 0);
	ui::Text *bodyText = (bodyW != NULL && bodyW->IsInherit(ui::Text::TypeName()))
		? static_cast<ui::Text *>(bodyW) : NULL;
	if (bodyText != NULL) {
		pos.set_y(-size.extract_y());
		bodyText->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}
