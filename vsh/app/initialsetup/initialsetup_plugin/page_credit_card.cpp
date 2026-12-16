/*
 * page_credit_card: Page 13 (credit card / billing details) of initialsetup_plugin
 * (0x81015180..0x8101b54c).
 */
#define PAF_TEXTBOX_NOINLINE_IMEPARAM
#include <std/stdio.h>
#include <std/string>
#include <common/string_util.h>
#include <graphics/drawobj/draw_obj.h>
#include <inputdevice/inputdevice.h>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <rtc/rtc.h>
#include <versatileparam/idparam.h>
#include <widget/w_box.h>
#include <widget/w_button.h>
#include <widget/w_plane.h>
#include <widget/w_text.h>
#include <widget/w_text_box.h>
#include "initialsetup_pages.h"

using namespace paf;
using namespace paf::ui;

PageCreditCard::PageCreditCard() : m_state(0), m_expireDateView(), m_startDateView()
{
}

PageCreditCard::~PageCreditCard()
{
}

void PageCreditCard::UpdateFooterLocks()
{
	int32_t month, year;

	InitialSetupData::Instance()->GetRegionInfo(&month, &year);
	if (m_state > 1) {
		if (m_state <= 2) {
			InitialSetupApp::Create()->SetBackLocked(false);
			InitialSetupApp::Create()->SetProceedLocked(false);
			return;
		}
	} else if (m_state > 0) {
		InitialSetupApp::Create()->SetBackVisible(false);
		InitialSetupApp::Create()->SetProceedVisible(false);
		return;
	}
	InitialSetupApp::Create()->SetBackVisible(true);
	InitialSetupApp::Create()->SetProceedVisible(true);
	InitialSetupApp::Create()->SetBackLocked(true);
	if (month != 0 && year != 0)
		InitialSetupApp::Create()->SetProceedLocked(true);
	else
		InitialSetupApp::Create()->SetProceedLocked(false);
}

void PageCreditCard::OnBack()
{
	SwitchSubPage("main_panel");
	m_state = 0;
	UpdateFooterLocks();
}

void PageCreditCard::OnCancel()
{
	clearManagedImages();
	wstring empty;
	empty.assign(static_cast<const wchar_t *>(NULL), 0);
	if (m_state == 0) {
		InitialSetupData::Instance()->SetRegionInfo(0, 0);
		InitialSetupData::Instance()->SetBirthDate(0, 0);
		InitialSetupData::Instance()->SetCountry(empty);
		InitialSetupData::Instance()->SetPostalCode(empty);
		InitialSetupApp::Create()->PrevPage();
	}
}

void PageCreditCard::OnProceed()
{
	if (m_state == 0) {
		int32_t mode = 0;
		InitialSetupData::Instance()->SetGender(&mode);
		InitialSetupApp::Create()->NextPage(14);
	}
}

void PageCreditCard::OnDialogButton(const string &pageName, int32_t buttonIndex)
{
	if (pageName == string("remove_panel")) {
		if (buttonIndex == 0) {
			int32_t mode = 1;
			InitialSetupData::Instance()->SetGender(&mode);
			InitialSetupApp::Create()->NextPage(14);
		} else {
			SwitchSubPage("main_panel");
			m_state = 0;
			UpdateFooterLocks();
		}
	}
}

void PageCreditCard::BuildStartDatePanel()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	uint64_t tick;
	if (rtc::GetCurrentNetworkTick(&tick) < 0)
		rtc::GetCurrentTick(&tick);

	rtc::DateTime dt;
	rtc::ConvertTickToDateTime(&tick, &dt, NULL);

	OpenSubPage("start_date_panel", IDParam(0xF1E150F2u));
	if (m_startDateView.get() == NULL)
		m_startDateView = common::SharedPtr<DateTimeSettingView>(new DateTimeSettingView());

	DateTimeSettingModel *model = DateTimeSettingModel::Instance();
	Plane *panelPlane = FIND_PAGE_CHILD(Plane, "start_date_panel", IDParam(0x566D029Cu));
	Text *titleText = FIND_PAGE_CHILD(Text, "start_date_panel", IDParam(0x9ABF7C18u));

	DateTimeSettingParam param;
	param.mode = 2;
	param.flags = 1;
	param.showSeconds = 1;
	param.dateFormat = model->GetDateFormat();
	param.timeFormat = 2;
	param.dateTime.year = dt.year - 11;
	param.dateTime.month = 1;
	param.dateTime.day = 1;
	param.dateTime.hour = 0;
	param.dateTime.minute = 0;
	param.dateTime.second = 0;
	param.dateTime.microsecond = 0;
	param.minYear = dt.year - 11;
	param.maxYear = dt.year;
	param.plugin = plugin;
	param.parentPlane = panelPlane;

	if (titleText != NULL)
		titleText->SetString(wstring(plugin->GetString(IDParam(0x2D445884u))));

	m_startDateView->Build(param);

	Button *okBtn = FIND_PAGE_CHILD(Button, "start_date_panel", IDParam(0xA5854179u));
	if (okBtn != NULL) {
		okBtn->SetName("set_start_date_ok_button");
		okBtn->EnableEvent(0x10);
		ScePafWidget_21125870(okBtn, 0x10);
		okBtn->AddEventCallback(0x10000008, OnDatePanelButtonCallback, this);
	}

	Button *cancelBtn = FIND_PAGE_CHILD(Button, "start_date_panel", IDParam(0xBB36AA36u));
	if (cancelBtn != NULL) {
		cancelBtn->SetName("set_start_date_cancel_button");
		cancelBtn->EnableEvent(0x10);
		ScePafWidget_21125870(cancelBtn, 0x20);
		cancelBtn->AddEventCallback(0x10000008, OnDatePanelButtonCallback, this);
	}
}

void PageCreditCard::BuildExpireDatePanel()
{
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	uint64_t tick;
	if (rtc::GetCurrentNetworkTick(&tick) < 0)
		rtc::GetCurrentTick(&tick);

	rtc::DateTime dt;
	rtc::ConvertTickToDateTime(&tick, &dt, NULL);

	OpenSubPage("expire_date_panel", IDParam(0xF1E150F2u));
	if (m_expireDateView.get() == NULL)
		m_expireDateView =
			common::SharedPtr<DateTimeSettingView>(new DateTimeSettingView());

	DateTimeSettingModel *model = DateTimeSettingModel::Instance();
	Plane *panelPlane = FIND_PAGE_CHILD(Plane, "expire_date_panel", IDParam(0x566D029Cu));
	Text *titleText = FIND_PAGE_CHILD(Text, "expire_date_panel", IDParam(0x9ABF7C18u));

	DateTimeSettingParam param;
	param.mode = 2;
	param.flags = 1;
	param.showSeconds = 1;
	param.dateFormat = model->GetDateFormat();
	param.timeFormat = 2;
	param.dateTime.year = dt.year;
	param.dateTime.month = 1;
	param.dateTime.day = 1;
	param.dateTime.hour = 0;
	param.dateTime.minute = 0;
	param.dateTime.second = 0;
	param.dateTime.microsecond = 0;
	param.minYear = dt.year;
	param.maxYear = dt.year + 11;
	param.plugin = plugin;
	param.parentPlane = panelPlane;

	if (titleText != NULL)
		titleText->SetString(wstring(plugin->GetString(IDParam(0xB2652B02u))));

	m_expireDateView->Build(param);

	Button *okBtn = FIND_PAGE_CHILD(Button, "expire_date_panel", IDParam(0xA5854179u));
	if (okBtn != NULL) {
		okBtn->SetName("set_expire_date_ok_button");
		okBtn->EnableEvent(0x10);
		ScePafWidget_21125870(okBtn, 0x10);
		okBtn->AddEventCallback(0x10000008, OnDatePanelButtonCallback, this);
	}

	Button *cancelBtn = FIND_PAGE_CHILD(Button, "expire_date_panel", IDParam(0xBB36AA36u));
	if (cancelBtn != NULL) {
		cancelBtn->SetName("set_expire_date_cancel_button");
		cancelBtn->EnableEvent(0x10);
		ScePafWidget_21125870(cancelBtn, 0x20);
		cancelBtn->AddEventCallback(0x10000008, OnDatePanelButtonCallback, this);
	}
}

void PageCreditCard::SetupFocusDirections(int32_t accountType)
{
	Widget *removeBtn = FindPageChild("main_panel", IDParam(0xBF2F298Au));
	if (removeBtn != NULL) {
		removeBtn->SetFocusDirection(1, IDParam(0xAEB5EA1Du));
		removeBtn->SetFocusDirection(3, IDParam(0x66509527u));
		removeBtn->SetFocusDirection(2, IDParam(0x7CAB656Au));
	}

	Widget *expireBox = FindPageChild("main_panel", IDParam(0xAEB5EA1Du));
	if (expireBox != NULL) {
		expireBox->SetFocusDirection(2, IDParam(0x7CAB656Au));
		if (accountType == 0)
			expireBox->SetFocusDirection(1, IDParam(0xA67A1DB5u));
	}

	Widget *startBox = FindPageChild("main_panel", IDParam(0x670A4695u));
	if (startBox != NULL)
		startBox->SetFocusDirection(2, IDParam(0x7CAB656Au));

	Widget *issueBox = FindPageChild("main_panel", IDParam(0xADB10ACCu));
	if (issueBox != NULL)
		issueBox->SetFocusDirection(2, IDParam(0x7CAB656Au));

	Widget *secBox = FindPageChild("main_panel", IDParam(0xA67A1DB5u));
	if (secBox != NULL) {
		secBox->SetFocusDirection(3, IDParam(0x66509527u));
		secBox->SetFocusDirection(2, IDParam(0x7CAB656Au));
	}

	Widget *legalBtn = FindPageChild("main_panel", IDParam(0xA21757E1u));
	if (legalBtn != NULL) {
		legalBtn->SetFocusDirection(3, IDParam(0x66509527u));
		legalBtn->SetFocusDirection(2, IDParam(0x7CAB656Au));
		if (accountType == 0)
			legalBtn->SetFocusDirection(0, IDParam(0xA67A1DB5u));
	}
}

void PageCreditCard::UpdateStartDateText()
{
	char buf[10];
	for (int32_t i = 0; i < 10; i++)
		buf[i] = 0;

	wstring wstr;
	wchar_t wbuf[10];
	for (int32_t i = 0; i < 10; i++)
		wbuf[i] = 0;

	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	int32_t month, year;
	InitialSetupData::Instance()->GetBirthDate(&month, &year);

	TextBox *startBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0x670A4695u));
	if (startBox != NULL) {
		if (month != 0 && year != 0) {
			sce_paf_snprintf(buf, sizeof(buf), "%d/%d", month, year);
			common::Utf8ToUtf16(buf, &wstr);
			startBox->SetString(wstr);
		} else {
			const wchar_t *monthStr = plugin->GetString(IDParam(0x5C0F43EEu));
			const wchar_t *yearStr = plugin->GetString(IDParam(0x8622F99Bu));
			sce_paf_swprintf(wbuf, 10, L"%s / %s", monthStr, yearStr);
			startBox->SetString(wstring(wbuf));
		}
	}
}

void PageCreditCard::UpdateExpireDateText()
{
	char buf[10];
	for (int32_t i = 0; i < 10; i++)
		buf[i] = 0;

	wstring wstr;
	wchar_t wbuf[10];
	for (int32_t i = 0; i < 10; i++)
		wbuf[i] = 0;

	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	int32_t month, year;
	InitialSetupData::Instance()->GetRegionInfo(&month, &year);

	TextBox *expireBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xAEB5EA1Du));
	if (expireBox != NULL) {
		if (month != 0 && year != 0) {
			sce_paf_snprintf(buf, sizeof(buf), "%d/%d", month, year);
			common::Utf8ToUtf16(buf, &wstr);
			expireBox->SetString(wstr);
		} else {
			const wchar_t *monthStr = plugin->GetString(IDParam(0x5C0F43EEu));
			const wchar_t *yearStr = plugin->GetString(IDParam(0x8622F99Bu));
			sce_paf_swprintf(wbuf, 10, L"%s / %s", monthStr, yearStr);
			expireBox->SetString(wstring(wbuf));
		}
	}
}

void PageCreditCard::BuildMainPanel()
{
	Plugin::Find("initialsetup_plugin");
	int32_t accountType = *InitialSetupData::Instance()->GetAccountTypePtr();
	if (accountType == 1)
		OpenSubPage("main_panel", IDParam(0xECA42050u));
	else
		OpenSubPage("main_panel", IDParam(0xE2CEECACu));

	Button *removeBtn = FIND_PAGE_CHILD(Button, "main_panel", IDParam(0xBF2F298Au));
	if (removeBtn != NULL) {
		graph::DrawObj *drawObj = removeBtn->GetDrawObj(0);
		if (drawObj != NULL)
			drawObj->SetColor(math::v4(0.0f, 0.6f, 0.1f, 0.75f));
		removeBtn->AddEventCallback(0x10000008, OnRemoveButtonCallback, this);
	}

	Text *onlineIdText = FIND_PAGE_CHILD(Text, "main_panel", IDParam(0x28B6D3C5u));
	if (onlineIdText != NULL)
		onlineIdText->SetString(*InitialSetupData::Instance()->GetOnlineIdPtr());

	Text *firstNameText = FIND_PAGE_CHILD(Text, "main_panel", IDParam(0xB6DFCB5Eu));
	if (firstNameText != NULL)
		firstNameText->SetString(*InitialSetupData::Instance()->GetFirstNamePtr());

	Text *lastNameText = FIND_PAGE_CHILD(Text, "main_panel", IDParam(0x61190413u));
	if (lastNameText != NULL)
		lastNameText->SetString(*InitialSetupData::Instance()->GetLastNamePtr());

	TextBox *expireBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xAEB5EA1Du));
	if (expireBox != NULL) {
		expireBox->SetSelectionMode(false);
		ScePafWidget_10E22E5A(expireBox, false);
		expireBox->AddEventCallback(0x10000006, OnDateFieldClickCallback, this);
	}
	UpdateExpireDateText();

	TextBox::ImeParam imeParam;
	imeParam.supportedLanguages = 0;
	imeParam.languagesForced = false;
	imeParam.type = 2;
	imeParam.option = 0;
	imeParam.filter = reinterpret_cast<int32_t (*)(wchar_t *, uint32_t *, const wchar_t *,
						       uint32_t)>(ScePafWidget_48D5B0D2);

	Button *legalBtn = FIND_PAGE_CHILD(Button, "main_panel", IDParam(0xA21757E1u));
	if (legalBtn != NULL)
		legalBtn->AddEventCallback(0x10000008, OnLegalButtonCallback, this);

	if (accountType == 1) {
		TextBox *issueBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xADB10ACCu));
		if (issueBox != NULL) {
			issueBox->SetImeParam(imeParam);
			issueBox->AddEventCallback(0x10000006, OnTextBoxEvent, this);
			issueBox->AddEventCallback(0x10000007, OnTextBoxEvent, this);
			issueBox->AddEventCallback(0x1000000B, OnTextBoxEvent, this);
			issueBox->AddEventCallback(0x10000008, OnTextBoxEvent, this);
		}

		TextBox *startBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0x670A4695u));
		if (startBox != NULL) {
			startBox->SetSelectionMode(false);
			ScePafWidget_10E22E5A(startBox, false);
			startBox->AddEventCallback(0x10000006, OnDateFieldClickCallback, this);
		}
		UpdateStartDateText();
	} else {
		TextBox *secBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xA67A1DB5u));
		if (secBox != NULL) {
			secBox->SetImeParam(imeParam);
			secBox->AddEventCallback(0x10000006, OnTextBoxEvent, this);
			secBox->AddEventCallback(0x10000007, OnTextBoxEvent, this);
			secBox->AddEventCallback(0x1000000B, OnTextBoxEvent, this);
			secBox->AddEventCallback(0x10000008, OnTextBoxEvent, this);
		}

		Plane *cardPlane = FIND_PAGE_CHILD(Plane, "main_panel", IDParam(0x1D4311C8u));
		if (cardPlane != NULL) {
			cardPlane->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f));
			cardPlane->SetMetaAlpha(0.0f);
			string url = *InitialSetupData::Instance()->GetRegionCodePtr();
			ImageManagerListener *listener =
				new ImageManagerMemberListener<PageCreditCard>(
					this, &PageCreditCard::OnImageReady, cardPlane);
			ImageSizeParam sizeParam = { 0, 0 };
			requestManagedImage(url.c_str(), listener, &sizeParam);
		}
	}

	RegisterScaleToWidth(FindPageChild("main_panel", IDParam(0xBF2F298Au)), 666);
	RegisterScaleToWidth(FindPageChild("main_panel", IDParam(0x1A282BFCu)), 325);
	RegisterScaleToWidth(FindPageChild("main_panel", IDParam(0xA21757E1u)), 666);

	Box *box = FIND_PAGE_CHILD(Box, "main_panel", IDParam(0xC0277F3Du));
	if (box != NULL)
		box->AddEventCallback(0x100004, OnBoxReadyCallback, this);

	EnableDrawTarget(FindPageChild("main_panel", IDParam(0x33B23E32u)));
	SetupFocusDirections(accountType);
}

void PageCreditCard::OnOpen()
{
	BuildMainPanel();
	BuildExpireDatePanel();
	BuildStartDatePanel();
	SwitchSubPage("main_panel");
	m_state = 0;
	UpdateFooterLocks();
	FocusWidget(FindPageChild("main_panel", IDParam(0xAEB5EA1Du)));
}

void PageCreditCard::OnImageReady(const char *url, int32_t result,
				  intrusive_ptr<graph::Surface> *surface, void *userdata)
{
	(void)url;
	if (result >= 0 && userdata != NULL) {
		Widget *widget = static_cast<Widget *>(userdata);
		if (widget->IsInherit(Plane::TypeName())) {
			static_cast<Plane *>(widget)->SetTexture(*surface);
			widget->SetMetaAlpha(1.0f);
		}
	}
}

void PageCreditCard::EndActiveTextEdit()
{
	TextBox *box;
	if (*InitialSetupData::Instance()->GetAccountTypePtr() == 1)
		box = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xADB10ACCu));
	else
		box = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xA67A1DB5u));

	if (box != NULL && box->IsEditing())
		box->EndEdit();
}

void PageCreditCard::OnBoxReady()
{
	ScrollToTop(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f, 200.0f);
}

void PageCreditCard::OnBoxReadyCallback(int32_t eventId, Handler *handler, Event *event,
					void *userdata)
{
	(void)eventId;
	(void)event;
	handler->DeleteEventCallback(0x100004, OnBoxReadyCallback, NULL);
	static_cast<PageCreditCard *>(userdata)->OnBoxReady();
}

void PageCreditCard::OpenRemovePanel()
{
	EndActiveTextEdit();
	Plugin *plugin = Plugin::Find("initialsetup_plugin");
	ShowMessagePage("remove_panel", wstring(plugin->GetString(IDParam(0xC0EFD95Du))), 2);
	m_state = 1;
	UpdateFooterLocks();
}

void PageCreditCard::OnRemoveButtonCallback(int32_t eventId, Handler *handler, Event *event,
					    void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	static_cast<PageCreditCard *>(userdata)->OpenRemovePanel();
}

void PageCreditCard::OnLegalButtonCallback(int32_t eventId, Handler *handler, Event *event,
					   void *userdata)
{
	(void)eventId;
	(void)handler;
	(void)event;
	static_cast<PageCreditCard *>(userdata)->EndActiveTextEdit();
	openLegalNoticePopup();
}

void PageCreditCard::OnDateCancel()
{
	ScrollToBottom(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f);
	SwitchSubPage("main_panel");
	m_state = 0;
	UpdateFooterLocks();
}

void PageCreditCard::OnStartDateOk()
{
	if (!m_startDateView->IsBusy()) {
		SceDateTime dt;
		dt.year = 0;
		dt.month = 1;
		dt.day = 1;
		dt.hour = 0;
		dt.minute = 0;
		dt.second = 0;
		dt.microsecond = 0;
		m_startDateView->GetSelectedDateTime(&dt);
		InitialSetupData::Instance()->SetBirthDate(dt.month, dt.year);
		UpdateStartDateText();
		ScrollToBottom(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f);
		SwitchSubPage("main_panel");
		m_state = 0;
		UpdateFooterLocks();
	}
}

void PageCreditCard::OnExpireDateOk()
{
	if (!m_expireDateView->IsBusy()) {
		SceDateTime dt;
		dt.year = 0;
		dt.month = 1;
		dt.day = 1;
		dt.hour = 0;
		dt.minute = 0;
		dt.second = 0;
		dt.microsecond = 0;
		m_expireDateView->GetSelectedDateTime(&dt);
		InitialSetupData::Instance()->SetRegionInfo(dt.month, dt.year);
		UpdateExpireDateText();
		ScrollToBottom(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f);
		SwitchSubPage("main_panel");
		m_state = 0;
		UpdateFooterLocks();
	}
}

void PageCreditCard::OnDatePanelButtonCallback(int32_t eventId, Handler *handler, Event *event,
					       void *userdata)
{
	(void)eventId;
	(void)event;
	Widget *widget = static_cast<Widget *>(handler);
	PageCreditCard *page = static_cast<PageCreditCard *>(userdata);
	if (widget->m_name.GetIDHash() == IDParam("set_expire_date_ok_button").GetIDHash())
		page->OnExpireDateOk();
	else if (widget->m_name.GetIDHash() == IDParam("set_start_date_ok_button").GetIDHash())
		page->OnStartDateOk();
	else
		page->OnDateCancel();
}

void PageCreditCard::OnTextCommitted(int32_t field)
{
	wstring text;
	ExpandScrollBox(FindPageChild("main_panel", IDParam(0x33B23E32u)));
	ScrollToBottom(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f);
	UpdateFooterLocks();

	if (field == 0) {
		TextBox *secBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xA67A1DB5u));
		if (secBox != NULL)
			secBox->GetString(text);
		InitialSetupData::Instance()->SetCountry(text);
	} else if (field == 1) {
		TextBox *issueBox = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xADB10ACCu));
		if (issueBox != NULL)
			issueBox->GetString(text);
		InitialSetupData::Instance()->SetPostalCode(text);
	}
}

void PageCreditCard::OnTextEnter(int32_t field)
{
	TextBox *box = NULL;
	if (field == 0)
		box = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xA67A1DB5u));
	else if (field == 1)
		box = FIND_PAGE_CHILD(TextBox, "main_panel", IDParam(0xADB10ACCu));
	else
		return;

	if (box != NULL)
		box->EndEdit();
}

void PageCreditCard::OnTextBeginEdit(int32_t field)
{
	(void)field;
	ShrinkScrollBox(FindPageChild("main_panel", IDParam(0x33B23E32u)));
	ScrollToBottom(FindPageChild("main_panel", IDParam(0x33B23E32u)), 0.0f);
	InitialSetupApp::Create()->SetBackLocked(false);
	InitialSetupApp::Create()->SetProceedLocked(false);
}

void PageCreditCard::OnTextBoxEvent(int32_t eventId, Handler *handler, Event *event,
				    void *userdata)
{
	(void)event;
	Widget *widget = static_cast<Widget *>(handler);
	PageCreditCard *page = static_cast<PageCreditCard *>(userdata);
	switch (eventId) {
	case 0x10000007:
		if (widget->m_name.GetIDHash() == IDParam("security_value").GetIDHash())
			page->OnTextBeginEdit(0);
		else if (widget->m_name.GetIDHash() == IDParam("issue_number_value").GetIDHash())
			page->OnTextBeginEdit(1);
		break;
	case 0x1000000B:
		if (widget->m_name.GetIDHash() == IDParam("security_value").GetIDHash())
			page->OnTextEnter(0);
		else if (widget->m_name.GetIDHash() == IDParam("issue_number_value").GetIDHash())
			page->OnTextEnter(1);
		break;
	case 0x10000008:
		if (widget->m_name.GetIDHash() == IDParam("security_value").GetIDHash())
			page->OnTextCommitted(0);
		else if (widget->m_name.GetIDHash() == IDParam("issue_number_value").GetIDHash())
			page->OnTextCommitted(1);
		break;
	case 0x10000006:
		ScePafMisc_CAABF0B0(0x7Fu, 30.0f);
		break;
	default:
		break;
	}
}

void PageCreditCard::OpenDatePanel(int32_t field)
{
	EndActiveTextEdit();
	Plugin::Find("initialsetup_plugin");
	if (field == 0) {
		m_expireDateView->Cancel();
		SwitchSubPage("expire_date_panel");
		m_state = 2;
		UpdateFooterLocks();
		int32_t month, year;
		InitialSetupData::Instance()->GetRegionInfo(&month, &year);
		if (month != 0 && year != 0) {
			SceDateTime dt;
			dt.year = year;
			dt.month = month;
			dt.day = 1;
			dt.hour = 0;
			dt.minute = 0;
			dt.second = 0;
			dt.microsecond = 0;
			m_expireDateView->SetDateTime(dt);
		}
	} else if (field == 1) {
		m_startDateView->Cancel();
		SwitchSubPage("start_date_panel");
		m_state = 2;
		UpdateFooterLocks();
		int32_t month, year;
		InitialSetupData::Instance()->GetBirthDate(&month, &year);
		if (month != 0 && year != 0) {
			SceDateTime dt;
			dt.year = year;
			dt.month = month;
			dt.day = 1;
			dt.hour = 0;
			dt.minute = 0;
			dt.second = 0;
			dt.microsecond = 0;
			m_startDateView->SetDateTime(dt);
		}
	}
}

void PageCreditCard::OnDateFieldClickCallback(int32_t eventId, Handler *handler, Event *event,
					      void *userdata)
{
	(void)eventId;
	(void)event;
	Widget *widget = static_cast<Widget *>(handler);
	PageCreditCard *page = static_cast<PageCreditCard *>(userdata);
	if (widget->m_name.GetIDHash() == IDParam("expire_date_value").GetIDHash())
		page->OpenDatePanel(0);
	else
		page->OpenDatePanel(1);
}
