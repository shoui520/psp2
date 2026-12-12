/*
 * confirmation_mode.cpp: Crash report confirmation page, comment input overlay,
 * and background application metadata/icon loader (LoadInfoJob).
 */
#include "crash_report.h"

#include <std/string.h>
#include <framework.h>
#include <plugin.h>
#include <common/char_encoding.h>
#include <common/shared_ptr.h>
#include <common/transition.h>
#include <file/localfile.h>
#include <graphics/drawobj/draw_obj.h>
#include <graphics/drawobj/text_obj.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <timer/timer.h>
#include <widget/core/handler.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text_box.h>
#include <livespace_db/appinfo_sclient_g.h>
#include <livespace_db/lsdb_keys.h>

using namespace paf;

const char *ConfirmationMode::s_className = "ConfirmationMode";

static ConfirmationMode *s_instance = NULL;
static string s_appTitle;
static intrusive_ptr<graph::Surface> s_appIcon;

namespace {

template<class T, class W>
class MemberEventListener : public ui::EventListener {
public:
	typedef void (T::*Method)(W *);

	MemberEventListener(T *owner, Method method, W *widget)
		: m_owner(owner), m_method(method), m_widget(widget)
	{
	}

	virtual ~MemberEventListener() {}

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

/* the scroll bar moved at once, without the fade-in time the view gives it */
class NoFadeScrollBarController : public ui::ScrollViewScrollBarController {
public:
	virtual ~NoFadeScrollBarController() {}

	virtual void UpdateScrollBar(ui::ScrollBar *bar, float value, float max, float visible,
				     float time)
	{
		(void)time;
		ScrollViewScrollBarController::UpdateScrollBar(bar, value, max, visible, 0.0f);
	}
};

static uint32_t GetLocaleTitleKey(int locale)
{
	switch (locale) {
	case 0:  return 0xCF222172u; /* TITLE_00 */
	case 1:  return 0xD0222305u; /* TITLE_01 */
	case 2:  return 0xCD221E4Cu; /* TITLE_02 */
	case 3:  return 0xCE221FDFu; /* TITLE_03 */
	case 4:  return 0xCB221B26u; /* TITLE_04 */
	case 5:  return 0xCC221CB9u; /* TITLE_05 */
	case 6:  return 0xC9221800u; /* TITLE_06 */
	case 7:  return 0xCA221993u; /* TITLE_07 */
	case 8:  return 0xD7222E0Au; /* TITLE_08 */
	case 9:  return 0xD8222F9Du; /* TITLE_09 */
	case 10: return 0x5525993Bu; /* TITLE_10 */
	case 11: return 0x542597A8u; /* TITLE_11 */
	case 12: return 0x57259C61u; /* TITLE_12 */
	case 13: return 0x56259ACEu; /* TITLE_13 */
	case 14: return 0x59259F87u; /* TITLE_14 */
	case 15: return 0x58259DF4u; /* TITLE_15 */
	case 16: return 0x5B25A2ADu; /* TITLE_16 */
	case 17: return 0x5A25A11Au; /* TITLE_17 */
	case 18: return 0x4D258CA3u; /* TITLE_18 */
	case 19: return 0x4C258B10u; /* TITLE_19 */
	default: return LSDB_KEY_TITLE;
	}
}

static const char *FindLocalizedTitle(const LsdbAppInfoPtr &info)
{
	LsdbAppInfo *mapPtr = info.get();
	uint32_t key = GetLocaleTitleKey((int)Framework::Instance()->GetLocale());
	LsdbAppInfo::iterator it = mapPtr->find(key);
	if (it == mapPtr->end())
		it = mapPtr->find(LSDB_KEY_TITLE);
	if (it != mapPtr->end())
		return LsdbValueText(it->second);
	return NULL;
}

class LoadInfoJob : public job::JobItem {
public:
	LoadInfoJob()
		: job::JobItem("LoadInfoJob", NULL), m_isSystemError(false)
	{
	}

	virtual ~LoadInfoJob() {}

	virtual int Run()
	{
		AppInfoSClientG client;
		client.Initialize();

		LsdbAppInfoPtr appInfo(new LsdbAppInfo());
		LsdbIconPtr iconInfo(new LsdbIcon());

		string titleId(CrashReportGetTitleId());
		if (client.GetAppInfo(&titleId, &appInfo) == 0) {
			LsdbAppInfo::iterator it = appInfo->find(LSDB_KEY_LAREA_TYPE);
			if (it != appInfo->end() &&
			    it->second.type == LSDB_VALUE_INTEGER &&
			    it->second.integer == 3) {
				m_isSystemError = true;
			} else {
				const char *title = FindLocalizedTitle(appInfo);
				s_appTitle = (title != NULL) ? title : "";
			}
		}

		if (!m_isSystemError) {
			string iconTitleId(CrashReportGetTitleId());
			if (client.FindTitleIcon(&iconTitleId, &iconInfo, false) == 0) {
				int32_t openErr = 0;
				common::SharedPtr<File> file = LocalFile::Open(
					iconInfo->iconPath.c_str(), 1, 0xF000, &openErr);
				if (!file || !file->IsOpened())
					return -1;

				graph::Surface::LoadOption opt;
				opt.decode_heap = Framework::Instance()->GetDecodeHeap();
				graph::SurfacePool *pool = Framework::Instance()->GetSurfacePool();
				intrusive_ptr<graph::Surface> surf =
					graph::Surface::Load(pool, file, &opt);
				s_appIcon = surf;
			}
		}

		client.Terminate();
		return 0;
	}

	virtual void Finish(int result)
	{
		if (result != 0)
			CrashReportDeleteAndExit();
		else
			s_instance->BuildPage(m_isSystemError);
	}

	bool m_isSystemError;
};

} /* namespace */

const char *ConfirmationMode::GetName()
{
	return s_className;
}

ConfirmationMode::ConfirmationMode()
	: m_page(NULL), m_commentPage(NULL), m_scrollView(NULL), m_iconPlane(NULL),
	  m_cancelButton(NULL), m_sendButton(NULL), m_commentButton(NULL), m_comment("")
{
	s_instance = this;
	if (CrashReportIsCafMode() != 0) {
		s_instance->BuildPage(true);
	} else {
		common::SharedPtr<job::JobItem> item(new LoadInfoJob());
		job::JobQueue::default_queue->Enqueue(item);
	}
}

ConfirmationMode::~ConfirmationMode()
{
	m_cancelButton = NULL;
	m_sendButton = NULL;
	m_page = NULL;
	s_instance = NULL;
}

void ConfirmationMode::BuildPage(bool isSystemError)
{
	Plugin *plugin = g_modeManager->m_plugin;
	ui::Scene *root = g_modeManager->m_rootPage;
	ui::Widget *page = new ui::Widget(root, NULL);
	Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(page, IDParam(0xB3FA75ADu), openParam);
	m_page = page;

	ui::Widget *scrollW = page->FindChild(IDParam(0xCEE18A27u), 0);
	ui::ScrollView *scrollView = (scrollW != NULL && scrollW->IsInherit(ui::ScrollView::TypeName()))
		? static_cast<ui::ScrollView *>(scrollW) : NULL;
	if (scrollView != NULL) {
		scrollView->SetScrollBarController(new NoFadeScrollBarController());
		scrollView->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		m_scrollView = scrollView;
	}

	ui::Widget *msgW = page->FindChild(IDParam(0x62308D11u), 0);
	ui::Text *msgText = (msgW != NULL && msgW->IsInherit(ui::Text::TypeName()))
		? static_cast<ui::Text *>(msgW) : NULL;

	ui::Widget *titleW = page->FindChild(IDParam(0x8C36FDE1u), 0);
	ui::Text *titleText = (titleW != NULL && titleW->IsInherit(ui::Text::TypeName()))
		? static_cast<ui::Text *>(titleW) : NULL;

	ui::Widget *iconW = page->FindChild(IDParam(0x78B4C629u), 0);
	ui::Plane *iconPlane = (iconW != NULL && iconW->IsInherit(ui::Plane::TypeName()))
		? static_cast<ui::Plane *>(iconW) : NULL;
	m_iconPlane = iconPlane;

	ui::Widget *cancelW = page->FindChild(IDParam(0xF7E20B15u), 0);
	ui::Button *cancelBtn = (cancelW != NULL && cancelW->IsInherit(ui::Button::TypeName()))
		? static_cast<ui::Button *>(cancelW) : NULL;
	if (cancelBtn != NULL) {
		cancelBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<ConfirmationMode, ui::Widget>(
				this, &ConfirmationMode::OnButtonDecide, cancelBtn),
			true);
		cancelBtn->AddEventListener(0x20100004,
			new MemberEventListener<ConfirmationMode, ui::Widget>(
				this, &ConfirmationMode::OnButtonResize, cancelBtn),
			true);
		m_cancelButton = cancelBtn;
	}

	ui::Widget *sendW = page->FindChild(IDParam(0x0CEAF3E4u), 0);
	ui::Button *sendBtn = (sendW != NULL && sendW->IsInherit(ui::Button::TypeName()))
		? static_cast<ui::Button *>(sendW) : NULL;
	if (sendBtn != NULL) {
		sendBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<ConfirmationMode, ui::Widget>(
				this, &ConfirmationMode::OnButtonDecide, sendBtn),
			true);
		sendBtn->AddEventListener(0x20100004,
			new MemberEventListener<ConfirmationMode, ui::Widget>(
				this, &ConfirmationMode::OnButtonResize, sendBtn),
			true);
		m_sendButton = sendBtn;
	}

	ui::Widget *commentBtn = page->FindChild(IDParam(0xEF94C272u), 0);
	if (commentBtn != NULL) {
		commentBtn->AddEventListener(ui::ButtonBase::CB_BTN_DECIDE,
			new MemberEventListener<ConfirmationMode, ui::Widget>(
				this, &ConfirmationMode::OpenCommentInput, commentBtn),
			true);
		m_commentButton = commentBtn;
	}

	wstring message(L"");
	if (isSystemError) {
		const wchar_t *sysMsg = plugin->GetString(IDParam(0xBA7C2D0Eu));
		message = (sysMsg != NULL) ? sysMsg : L"";

		if (m_scrollView != NULL) {
			Timer *timer = new Timer(600.0f, Timer::FUNC_QUAD_OUT);
			m_scrollView->SetMetaAlpha(1.0f, timer, 0x10003, 2, 0.0f, NULL, NULL);
		}

		ui::Widget *msgBox = page->FindChild(IDParam(0x66733212u), 0);
		if (msgBox != NULL) {
			math::v4 pos = msgBox->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y((Framework::Instance()->GetLocale() == 8) ? -10.0f : 28.0f);
			msgBox->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}

		if (m_commentButton != NULL) {
			math::v4 pos = m_commentButton->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(-100.0f);
			m_commentButton->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	} else {
		const wchar_t *appMsg = plugin->GetString(IDParam(0x6EC1FD40u));
		message = (appMsg != NULL) ? appMsg : L"";

		if (titleText != NULL) {
			wstring wideTitle;
			common::Utf8ToUtf16(s_appTitle, &wideTitle, 0);
			titleText->SetString(wideTitle);
			titleText->AddEventListener(0x20100004,
				new MemberEventListener<ConfirmationMode, ui::Text>(
					this, &ConfirmationMode::OnTitleResize, titleText),
				true);
		}

		if (iconPlane != NULL) {
			graph::DrawObj *drawObj = iconPlane->GetDrawObj(0);
			drawObj->SetTexture(s_appIcon, 0);
			intrusive_ptr<graph::Surface> maskTex =
				Framework::Instance()->GetCommonTexture(IDParam(0x45BE2620u));
			drawObj->SetTexture(maskTex, 1);
		}
	}

	if (msgText != NULL) {
		message += L"\n(C2-12828-1)";
		msgText->SetString(message);
	}

	if (CrashReportGetUploaderMode() == 0) {
		ui::Widget *msgBox = page->FindChild(IDParam(0x66733212u), 0);
		if (msgBox != NULL)
			msgBox->Hide(0.0f, 0.0f);
	}

	ScePafCommon_6CF3A3C8(0.0f, page, common::transition::Type_FadeinFast, false, false);
}

void ConfirmationMode::OnButtonDecide(ui::Widget *widget)
{
	if (m_commentPage != NULL) {
		ui::Widget *tbW = m_commentPage->FindChild(IDParam(0x862E78D7u), 0);
		ui::TextBox *tb = (tbW != NULL && tbW->IsInherit(ui::TextBox::TypeName()))
			? static_cast<ui::TextBox *>(tbW) : NULL;
		if (tb != NULL)
			tb->EndEdit();
	}

	if (m_sendButton == widget) {
		Timer *posTimer = new Timer(400.0f, Timer::FUNC_QUAD_OUT);
		math::v4 slidePos(-480.0f, -16.0f, -24.0f, 0.0f);
		m_page->SetPos(slidePos, posTimer, 0x10000, 2, 0.0f, NULL, NULL);

		Timer *rotTimer = new Timer(400.0f, Timer::FUNC_QUAD_OUT);
		math::v4 rotVal(0.0f, 0.78539819f, 0.0f, 0.0f);
		m_page->SetRot(rotVal, 0, rotTimer, 0x10006, 2, 0.0f, NULL, NULL);

		ScePafCommon_B48C9BDC(0.0f, m_page, common::transition::Type_FadeinFast, false, false);
		CrashReportSetComment(m_comment);

		if (CrashReportGetUploaderMode() != 0)
			g_modeManager->ChangeMode(CRASH_REPORT_MODE_EULA);
		else
			g_modeManager->ChangeMode(CRASH_REPORT_MODE_UPLOAD);
	} else if (m_cancelButton == widget) {
		ScePafCommon_B48C9BDC(0.0f, m_page, common::transition::Type_FadeinFast, false, false);
		CrashReportDeleteAndExit();
	}
}

void ConfirmationMode::OnTitleResize(ui::Text *titleText)
{
	math::v2 bounds;
	titleText->GetBounds(bounds);

	float titleX = -310.0f;
	float iconX = -326.0f;
	float posY = 0.0f;

	if (bounds.extract_x() < 700.0f) {
		titleX = 48.0f - bounds.extract_x() * 0.5f;
		iconX = titleX - 16.0f;
	}

	if (bounds.extract_y() > 64.0f) {
		float delta = bounds.extract_y() - 64.0f;
		posY = -(bounds.extract_y() * 0.5f - 32.0f);

		ui::Widget *msgBox = m_page->FindChild(IDParam(0x66733212u), 0);
		if (msgBox != NULL) {
			math::v4 pos = msgBox->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(-98.0f - delta);
			msgBox->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}

		if (m_commentButton != NULL) {
			math::v4 pos = m_commentButton->GetPos(0, NULL, math::v4(0.0f, 0.0f, 0.0f, 0.0f));
			pos.set_y(-180.0f - delta);
			m_commentButton->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}

	titleText->SetPos(math::v4(titleX, posY, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
	titleText->SetSize(math::v4(bounds.extract_x(), 0.0f, 0.0f, 0.0f), NULL, 0x10004, 0, 0.0f, NULL, NULL);
	titleText->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
	titleText->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f),
		new Timer(200.0f, Timer::FUNC_QUAD_OUT), 0x10001, 2, 0.0f, NULL, NULL);

	if (m_iconPlane != NULL) {
		m_iconPlane->SetPos(math::v4(iconX, posY, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
		m_iconPlane->SetColor(math::v4(1.0f, 1.0f, 1.0f, 0.0f), NULL, 0x10001, 0, 0.0f, NULL, NULL);
		m_iconPlane->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f),
			new Timer(200.0f, Timer::FUNC_QUAD_OUT), 0x10001, 2, 0.0f, NULL, NULL);
	}

	if (m_scrollView != NULL) {
		m_scrollView->SetMetaAlpha(1.0f,
			new Timer(600.0f, Timer::FUNC_QUAD_OUT), 0x10003, 2, 0.0f, NULL, NULL);
	}
}

void ConfirmationMode::OnButtonResize(ui::Widget *widget)
{
	ui::Button *btn = static_cast<ui::Button *>(widget);
	ui::Button *other = (m_sendButton == btn) ? m_cancelButton : m_sendButton;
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

void ConfirmationMode::OpenCommentInput(ui::Widget *widget)
{
	(void)widget;
	if (m_commentPage != NULL)
		return;

	Plugin *plugin = g_modeManager->m_plugin;
	ui::Scene *root = g_modeManager->m_rootPage;
	ui::Widget *page = new ui::Widget(root, NULL);
	m_commentPage = page;

	Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(page, IDParam(0x3BC63B1Du), openParam);

	ui::Widget *tbW = m_commentPage->FindChild(IDParam(0x862E78D7u), 0);
	ui::TextBox *tb = (tbW != NULL && tbW->IsInherit(ui::TextBox::TypeName()))
		? static_cast<ui::TextBox *>(tbW) : NULL;
	if (tb != NULL) {
		ui::TextBox::ImeParam imeParam;
		imeParam.option = 1;
		tb->SetImeParam(imeParam);
		tb->SetMaxLength(140);
		tb->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_BEGIN,
			new MemberEventListener<ConfirmationMode, ui::TextBox>(
				this, &ConfirmationMode::OnCommentCancel, tb),
			true);
		tb->AddEventListener(ui::TextBox::CB_TEXT_BOX_EDIT_END,
			new MemberEventListener<ConfirmationMode, ui::TextBox>(
				this, &ConfirmationMode::OnCommentSubmit, tb),
			true);
		tb->AddEventListener(0x20100004,
			new MemberEventListener<ConfirmationMode, ui::TextBox>(
				this, &ConfirmationMode::OnCommentLineChange, tb),
			true);
		tb->BeginEdit();

		if (m_comment.length() != 0) {
			wstring wideComment;
			common::Utf8ToUtf16(m_comment, &wideComment, 0);
			tb->SetString(wideComment);
		}
	}

	ScePafCommon_6CF3A3C8(0.0f, m_commentPage, common::transition::Type_SlideFromBottom4,
		false, false);
}

void ConfirmationMode::OnCommentCancel(ui::TextBox *textBox)
{
	(void)textBox;
}

void ConfirmationMode::OnCommentSubmit(ui::TextBox *textBox)
{
	if (g_modeManager->m_currentMode != CRASH_REPORT_MODE_CONFIRMATION ||
	    m_commentPage == NULL)
		return;

	wstring text;
	textBox->GetString(text);
	if (text.length() != 0) {
		common::Utf16ToUtf8(text, &m_comment, 0);
		m_commentButton->SetString(text);
	} else {
		Plugin *plugin = g_modeManager->m_plugin;
		const wchar_t *emptyLabel = plugin->GetString(IDParam(0xF0AAE973u));
		wstring defaultLabel(emptyLabel != NULL ? emptyLabel : L"");
		m_commentButton->SetString(defaultLabel);
	}

	ScePafCommon_B48C9BDC(0.0f, m_commentPage, common::transition::Type_SlideFromBottom4,
		true, false);
	m_commentPage = NULL;
}

void ConfirmationMode::OnCommentLineChange(ui::TextBox *tb)
{
	uint32_t lines = 0;
	tb->GetLineCount(lines);
	if (lines == 0)
		lines = 1;

	float bottomMargin = 256.0f - (float)lines * 40.0f;
	if (bottomMargin < 60.0f)
		bottomMargin = 60.0f;

	ui::AdjustParam param;
	if (tb->m_adjust_param != NULL)
		param = *tb->m_adjust_param;
	if (param.m_bottom_margin != bottomMargin) {
		param.m_bottom_margin = bottomMargin;
		ScePafWidget_B1C23134(tb, param);
	}
}
