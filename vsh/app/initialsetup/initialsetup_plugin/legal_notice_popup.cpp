/*
 * legal_notice_popup.cpp: modal legal-notices list and document viewer popup
 * (0x810226e4..0x81024594, vtable 0x8108B2A8).
 */
#include "initialsetup_plugin/initialsetup_plugin.h"

#include <inputdevice/inputdevice.h>
#include <plugin.h>
#include <timer/timer.h>
#include <widget/w_button.h>
#include <widget/w_plane_button.h>
#include <widget/w_scene.h>
#include <widget/w_text.h>

const char *kLegalNoticePageName = "LegalNotice";
const char *kLegalNoticeCloseButtonName = "close";
const char *kLegalNoticeBackButtonName = "back";

namespace {

static const uint32_t kLegalNoticeTitleIds[7] = {
	0x4815B842u, 0x7E704BABu, 0x1723102Fu, 0x201547ACu,
	0x948B73A1u, 0x8D0F2B24u, 0xA1FE21AAu
};

static const int32_t kLegalNoticeDocTypes[7] = { 0, 1, 2, 3, 4, 5, 6 };

#define FIND_TYPED_CHILD(type, parent, id) \
	(((parent)->FindChild((id), 0) != NULL && \
	  (parent)->FindChild((id), 0)->IsInherit(type::TypeName())) \
		 ? static_cast<type *>((parent)->FindChild((id), 0)) \
		 : static_cast<type *>(NULL))

static void onTitleReadyCallback(int32_t eventId, paf::ui::Handler *handler, paf::ui::Event *event,
				 void *userdata)
{
	(void)eventId;
	(void)event;
	(void)userdata;
	if (handler == NULL)
		return;
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
	if (!widget->IsInherit(paf::ui::Text::TypeName()))
		return;
	if (widget->GetSize(0)->extract_x() <= 760.0f)
		return;

	paf::ui::Text *text = static_cast<paf::ui::Text *>(widget);
	text->SetAdjust(0);
	text->SetLayoutAttribute(paf::graph::TextLayoutAttribute(13), true);
	paf::math::v4 size(*text->GetSize(0));
	size.set_x(760.0f);
	text->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
	scePafWidgetSetFontSize(text, 28.0f, paf::graph::TextStyleAttribute(1), 0, 0);
}

static void playSlideIn(paf::ui::Widget *widget, bool delayed)
{
	float delay = delayed ? 150.0f : 0.0f;

	widget->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	widget->SetMetaAlpha(1.0f, new paf::Timer(500.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
			     0x10003, 0, delay, NULL, NULL);

	paf::math::v4 startPos = widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	startPos.set_z(120.0f);
	widget->SetPos(startPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	paf::math::v4 endPos = widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	endPos.set_z(0.0f);
	widget->SetPos(endPos, new paf::Timer(500.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
		       0x10000, 0, delay, NULL, NULL);
}

static void setupTitle(paf::ui::Widget *container, uint32_t messageId)
{
	paf::ui::Text *title = FIND_TYPED_CHILD(paf::ui::Text, container, paf::IDParam(0x0E23AD3Fu));
	if (title == NULL)
		return;
	paf::Plugin *plugin = paf::Plugin::Find("initialsetup_plugin");
	paf::wstring str(plugin->GetString(paf::IDParam(messageId)));
	title->SetString(str);
	title->AddEventListener(0x00100004,
				new paf::ui::EventCBListener(onTitleReadyCallback, NULL), false);
}

__attribute__((noinline)) static void playSlideOutLeft(paf::ui::Widget *widget, bool delayed)
{
	float delay = delayed ? 150.0f : 0.0f;

	widget->SetMetaAlpha(0.0f, new paf::Timer(300.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
			     0x10003, 0, delay, NULL, NULL);
	paf::math::v4 endPos = widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	endPos.set_z(-60.0f);
	widget->SetPos(endPos, new paf::Timer(300.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
		       0x10000, 0, delay, NULL, NULL);
}

__attribute__((noinline)) static void playSlideInBack(paf::ui::Widget *widget, bool delayed)
{
	float delay = delayed ? 150.0f : 0.0f;

	widget->SetMetaAlpha(1.0f, new paf::Timer(300.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
			     0x10003, 0, delay, NULL, NULL);
	paf::math::v4 endPos = widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	endPos.set_z(0.0f);
	widget->SetPos(endPos, new paf::Timer(300.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
		       0x10000, 0, delay, NULL, NULL);
}

static void playSlideOutRight(paf::ui::Widget *widget, bool delayed)
{
	float delay = delayed ? 150.0f : 0.0f;

	widget->SetMetaAlpha(0.0f, new paf::Timer(500.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
			     0x10003, 0, delay, NULL, NULL);
	paf::math::v4 endPos = widget->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	endPos.set_z(120.0f);
	widget->SetPos(endPos, new paf::Timer(500.0f, paf::Timer::FUNC_EXPONENT, 0, -1, NULL),
		       0x10000, 0, delay, NULL, NULL);
}

class LegalNoticePopup : public FirstBootPageBase {
public:
	explicit LegalNoticePopup(paf::ui::Widget *root)
		: FirstBootPageBase("LegalNotice"), m_root(root)
	{
		m_listView = new SystemLanguageView(this);
		m_listView->m_darkTheme = false;
		m_itemCount = (InitialSetupData::Instance()->GetStatus() == 1) ? 7 : 6;
	}
	virtual ~LegalNoticePopup();
	virtual const wchar_t *GetLanguageString(int32_t index);
	virtual void SelectLanguage(int32_t index);

	void ShowList();
	void ShowDocument(int32_t index);
	void ClosePopup();
	void GoBackToList();
	void UpdateBackButtonFocus();

	static void OnButtonDecideCallback(int32_t eventId, paf::ui::Handler *handler,
					   paf::ui::Event *event, void *userdata);
	static void OnDestroyCallback(int32_t eventId, paf::ui::Handler *handler,
				      paf::ui::Event *event, void *userdata);
	static void OnDocReadyCallback(void *userdata);

private:
	paf::ui::Widget *m_root;
	SystemLanguageView *m_listView;
	int32_t m_itemCount;
};

LegalNoticePopup::~LegalNoticePopup()
{
	delete m_listView;
}

const wchar_t *LegalNoticePopup::GetLanguageString(int32_t index)
{
	paf::Plugin *plugin = paf::Plugin::Find("initialsetup_plugin");
	if (index < 0 || index >= m_itemCount)
		return NULL;
	return plugin->GetString(paf::IDParam(kLegalNoticeTitleIds[index]));
}

void LegalNoticePopup::ShowList()
{
	ScePafMisc_CAABF0B0(127, 650.0f);

	paf::ui::PlaneButton *closeBtn =
		FIND_TYPED_CHILD(paf::ui::PlaneButton, m_root, paf::IDParam(0xC74A06B0u));
	if (closeBtn != NULL) {
		closeBtn->SetName(kLegalNoticeCloseButtonName);
		ScePafWidget_21125870(closeBtn, 32);
		closeBtn->AddEventListener(0x10000008,
					   new paf::ui::EventCBListener(OnButtonDecideCallback,
									this),
					   false);
	}

	paf::Plugin *plugin = paf::Plugin::Find("initialsetup_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(m_root, paf::IDParam(0x4D52993Eu), openParam);

	paf::ui::Widget *listPanel = m_root->FindChild(paf::IDParam(0x40F2B87Bu), 0);
	paf::ui::Widget *listArea = listPanel->FindChild(paf::IDParam(0x7061C2A1u), 0);
	m_listView->Build(listArea, m_itemCount, 2, 660.0f);
	setupTitle(listPanel, 0x7E704BABu);
	playSlideIn(m_root, false);
	playSlideIn(listPanel, true);
}

void LegalNoticePopup::ShowDocument(int32_t index)
{
	paf::Plugin *plugin = paf::Plugin::Find("initialsetup_plugin");
	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(m_root, paf::IDParam(0x38A13F26u), openParam);

	paf::ui::Widget *docPanel = m_root->FindChild(paf::IDParam(0xC2D75A4Fu), 0);
	paf::ui::Button *backBtn =
		FIND_TYPED_CHILD(paf::ui::Button, docPanel, paf::IDParam(0xA20371F2u));
	if (backBtn != NULL) {
		backBtn->SetName(kLegalNoticeBackButtonName);
		ScePafWidget_21125870(backBtn, 32);
		backBtn->AddEventListener(0x10000008,
					  new paf::ui::EventCBListener(OnButtonDecideCallback,
								       this),
					  false);
		backBtn->SetFocusDirection(0, paf::IDParam(kLegalNoticeCloseButtonName));
	}

	setupTitle(docPanel, kLegalNoticeTitleIds[index]);

	paf::string url(static_cast<const char *>(NULL), 0);
	getLegalNoticeUrl(kLegalNoticeDocTypes[index], &url);
	if (url.size() != 0) {
		paf::ui::Widget *viewerArea = docPanel->FindChild(paf::IDParam(0x0206A732u), 0);
		viewerArea->SetFocusDirection(0, paf::IDParam(kLegalNoticeCloseButtonName));
		openRichTextViewer(viewerArea, url.c_str(), OnDocReadyCallback, this);
	}

	playSlideIn(docPanel, true);
}

void LegalNoticePopup::SelectLanguage(int32_t index)
{
	ScePafMisc_CAABF0B0(127, 650.0f);
	paf::ui::Widget *listPanel = m_root->FindChild(paf::IDParam(0x40F2B87Bu), 0);
	if (listPanel != NULL)
		playSlideOutLeft(listPanel, false);
	ShowDocument(index);
}

void LegalNoticePopup::ClosePopup()
{
	ScePafMisc_CAABF0B0(127, 650.0f);

	paf::ui::Widget *docPanel = m_root->FindChild(paf::IDParam(0xC2D75A4Fu), 0);
	if (docPanel != NULL) {
		playSlideOutRight(docPanel, false);
		ScePafWidget_5A9793B0(docPanel, 650.0f);
	}

	paf::ui::Widget *listPanel = m_root->FindChild(paf::IDParam(0x40F2B87Bu), 0);
	if (listPanel != NULL) {
		playSlideOutRight(listPanel, false);
		ScePafWidget_5A9793B0(listPanel, 650.0f);
	}

	playSlideOutRight(m_root, true);
	ScePafWidget_5A9793B0(m_root, 650.0f);
}

void LegalNoticePopup::GoBackToList()
{
	ScePafMisc_CAABF0B0(127, 650.0f);

	paf::ui::Widget *docPanel = m_root->FindChild(paf::IDParam(0xC2D75A4Fu), 0);
	if (docPanel != NULL) {
		playSlideOutRight(docPanel, false);
		ScePafWidget_5A9793B0(docPanel, 650.0f);
	}

	paf::ui::Widget *listPanel = m_root->FindChild(paf::IDParam(0x40F2B87Bu), 0);
	if (listPanel != NULL)
		playSlideInBack(listPanel, true);
}

void LegalNoticePopup::OnButtonDecideCallback(int32_t eventId, paf::ui::Handler *handler,
					      paf::ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)event;
	paf::ui::Widget *widget = static_cast<paf::ui::Widget *>(handler);
	LegalNoticePopup *self = static_cast<LegalNoticePopup *>(userdata);
	paf::IDParam name = widget->m_name;

	if (name.GetIDHash() == paf::IDParam(kLegalNoticeCloseButtonName).GetIDHash()) {
		self->ClosePopup();
	} else if (name.GetIDHash() == paf::IDParam(kLegalNoticeBackButtonName).GetIDHash()) {
		self->GoBackToList();
	} else {
		return;
	}

	widget->SetMetaAlpha(0.0f, new paf::Timer(150.0f, paf::Timer::FUNC_LINEAR, 0, -1, NULL),
			     0x10003, 0, 0.0f, NULL, NULL);
}

void LegalNoticePopup::OnDestroyCallback(int32_t eventId, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	delete static_cast<LegalNoticePopup *>(userdata);
	paf::Plugin *plugin = paf::Plugin::Find("initialsetup_plugin");
	plugin->PageClose(paf::IDParam(kLegalNoticePageName), paf::Plugin::PageCloseParam());
}

void LegalNoticePopup::UpdateBackButtonFocus()
{
	paf::ui::Widget *docPanel = m_root->FindChild(paf::IDParam(0xC2D75A4Fu), 0);
	paf::ui::Button *backBtn =
		FIND_TYPED_CHILD(paf::ui::Button, docPanel, paf::IDParam(kLegalNoticeBackButtonName));
	if (backBtn != NULL)
		backBtn->SetFocusDirection(0, paf::IDParam(0x0206A732u));
}

void LegalNoticePopup::OnDocReadyCallback(void *userdata)
{
	if (userdata != NULL)
		static_cast<LegalNoticePopup *>(userdata)->UpdateBackButtonFocus();
}

} /* anonymous namespace */

void openLegalNoticePopup()
{
	paf::Plugin *plugin = paf::Plugin::Find("initialsetup_plugin");
	paf::Plugin::PageOpenParam pageParam;
	pageParam.option = 1;
	paf::ui::Scene *page = plugin->PageOpen(paf::IDParam(kLegalNoticePageName), pageParam);
	ScePafWidget_42C5A4D4(page, 0, 0);

	paf::Plugin::TemplateOpenParam openParam;
	plugin->TemplateOpen(page, paf::IDParam(0x74333F1Fu), openParam);
	paf::ui::Widget *root = page->FindChild(paf::IDParam(0x80A6892Eu), 0);

	LegalNoticePopup *popup = new LegalNoticePopup(root);
	popup->ShowList();
	root->AddEventListener(0x00100002,
			       new paf::ui::EventCBListener(LegalNoticePopup::OnDestroyCallback,
							    popup),
			       false);
}
