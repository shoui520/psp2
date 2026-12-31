/*
 * signup_scenes_legal.cpp: EulaUrlBuilder, LegalDocListModel, TosuaScene,
 * LegalNoticeScene, LegalSingleScene, and PrivacyPolicyScene
 * (0x810028cc..0x81003a24, 0x8100fd90..0x81010686, 0x81014298..0x81014fa4,
 *  0x8102c98c..0x8102cc70, 0x81040e68..0x81040f60).
 */
#include <stddef.h>
#include <stdint.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <math/using_vectormath/v4.h>
#include <plugin.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/w_rich_text.h>
#include <widget/w_scroll_bar.h>
#include <widget/w_scroll_view_base.h>
#include <widget/w_text.h>
#include "signup_app.h"
#include "signup_commerce.h"
#include "signup_env.h"
#include "signup_internal.h"
#include "signup_models.h"
#include "signup_rich_text.h"
#include "signup_ui_base.h"
#include "signup_ui_rows.h"
#include "signin_ext_eula_url_builder.h"

using namespace paf;

template <class Row, class Model, class Callback>
static inline __attribute__((always_inline)) void BindListRow(
	Row *row, paf::ui::Widget *label, paf::ui::Widget *button, const IDParam &id, Model *model,
	Callback *onSelected)
{
	row->BindWidgets(label, button, id, id, model, onSelected);
}
using namespace paf::ui;

#define RCO_PAGE_TOSUA			0x331D6F20U
#define RCO_PAGE_LEGAL_NOTICE		0xE71ED69CU
#define RCO_PAGE_LEGAL_SINGLE		0x308B2336U
#define RCO_PAGE_PRIVACY_POLICY		0x3FFD79EEU

#define RCO_RICH_TEXT			0xE9B9C88BU
#define RCO_COUNTRY_BASE		0x3D7E472BU
#define RCO_LANG_BASE			0x00900E9AU
#define RCO_SCROLLBAR			0xD2C8F0C2U
#define RCO_BUSY			0xE18A89F9U
#define RCO_RELOAD_BUTTON		0xB1D0A56AU
#define RCO_BUTTON_BASE			0x67B23A7CU
#define RCO_NOT_ACCEPT_BUTTON		0x43014FF2U
#define RCO_ACCEPT_BUTTON		0x2A371B86U
#define RCO_BUTTON			0x7B7FCC78U
#define RCO_BASE			0x1405DF66U
#define RCO_NAVI_BASE_BG		0xCCA8F3EEU

#define RCO_TEMPLATE_SELECT_ITEM	0xD0513B9FU
#define RCO_SELECT_ITEM_NAME		0x32789D61U
#define RCO_SELECT_ITEM_BUTTON		0xBA306F55U

#define RCO_STYLE_EDGE_PLAIN		0x976AC506U
#define RCO_STYLE_EDGE_NAVI		0xB4E545E1U

#define RCO_MSG_PSN			0x22BF40EDU
#define RCO_MSG_TOSUA			0x4815B842U
#define RCO_MSG_PP			0x7E704BABU
#define RCO_MSG_ABOUT_US		0x1723102FU
#define RCO_MSG_HEALTH_WARNINGS		0x201547ACU
#define RCO_MSG_ABOUT_RATINGS_PC	0x948B73A1U
#define RCO_MSG_COPYRIGHT_TRADEMARK	0x8D0F2B24U
#define RCO_MSG_SOFTWARE_USAGE_SCEE	0xA1FE21AAU
#define RCO_MSG_COUNTRY_RESIDENCE	0x07431CEFU
#define RCO_MSG_LANGUAGE		0x3B761AF1U
#define RCO_MSG_ACCEPT			0xAC29B742U
#define RCO_MSG_DECLINE_TOSUA_CONFIRM	0x5D911318U
#define RCO_MSG_RETRY_CONNECT		0xC8515C03U

#define EVENT_TOSUA_ENTER		30111
#define EVENT_TOSUA_DECLINE_CHOICE	30126

#define COUNTRY_CODE_KR			0x0000726BU

/* ---- LegalDocListModel (vtbl 0x81082F0C, 0x8102c98c..0x8102cc70) ---- */

class LegalDocListModel : public ListModel {
public:
	LegalDocListModel() : m_regionType(0)
	{
		m_selectedIndex = 0;
	}

	virtual ~LegalDocListModel() {}

	virtual int32_t GetCount()
	{
		return (m_regionType == 1) ? 7 : 6;
	}

	virtual const wchar_t *GetLabel(int32_t index)
	{
		switch (index) {
		case 0: return SignupGetString(IDParam("", RCO_MSG_TOSUA));
		case 1: return SignupGetString(IDParam("", RCO_MSG_PP));
		case 2: return SignupGetString(IDParam("", RCO_MSG_ABOUT_US));
		case 3: return SignupGetString(IDParam("", RCO_MSG_HEALTH_WARNINGS));
		case 4: return SignupGetString(IDParam("", RCO_MSG_ABOUT_RATINGS_PC));
		case 5: return SignupGetString(IDParam("", RCO_MSG_COPYRIGHT_TRADEMARK));
		case 6: return SignupGetString(IDParam("", RCO_MSG_SOFTWARE_USAGE_SCEE));
		default: return L"";
		}
	}

	int32_t m_regionType;
};

/* ---- Scrollbar layout controllers ---- */

class TosuaScrollBarController : public ScrollViewScrollBarController {
public:
	TosuaScrollBarController() {}
	virtual ~TosuaScrollBarController() {}

	virtual void UpdateLayout(const ScrollViewBarLayout &layout)
	{
		ScrollBar *bar = layout.m_vertical_bar;
		if (bar == NULL)
			return;
		math::v4 size = *bar->GetSize(0);
		size.set_y(layout.m_view_size.extract_y() - 36.0f);
		bar->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
};

class PrivacyScrollBarController : public ScrollViewScrollBarController {
public:
	PrivacyScrollBarController() {}
	virtual ~PrivacyScrollBarController() {}

	virtual void UpdateLayout(const ScrollViewBarLayout &layout)
	{
		ScrollBar *bar = layout.m_vertical_bar;
		if (bar == NULL)
			return;
		math::v4 size = *bar->GetSize(0);
		size.set_y(layout.m_view_size.extract_y() - 88.0f);
		bar->SetSize(size, NULL, Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	}
};

static inline void ShowRichTextError(Widget *root, int32_t errorCode,
			      int32_t detailFlags, Callback0 *retryCallback)
{
	SignupErrorInfo info(IDParam(static_cast<uint32_t>(0)), errorCode,
			     static_cast<uint32_t>(detailFlags));
	SignupErrorDialogShow(&info, root, retryCallback);
}

/* ---- TosuaScene (0x810028cc..0x810039a0) ---- */

class TosuaScene : public SignupPageScene {
public:
	TosuaScene();

	virtual ~TosuaScene() {}

	virtual void Finish()
	{
		if (m_richText.m_active)
			m_richText.CancelAndNotify();
		else
			SignupPageScene::Finish();
	}

	void ReloadDocument()
	{
		SignupCommonDialogShow(1, NULL, m_scene, NULL);

		const char *langCode = m_language.GetCode(m_language.m_selectedIndex);
		m_urlBuilder.SetLanguage(langCode);

		RichText *rt = m_richText.m_richText;
		rt->Hide(0.0f, 0.0f);
		m_richText.LoadUrl(m_urlBuilder.GetUrl());
	}

	virtual void OnPageOpen()
	{
		SignupEventSend(EVENT_TOSUA_ENTER, string((const char *)0, 0));
		m_region = g_signupRegion;
		m_language.m_selectedIndex = m_region->m_language.m_selectedIndex;
		m_language.m_country = m_region->m_language.m_country;

		m_title.InitWithStyle(m_scene, 1);

		RichText *rt = static_cast<RichText *>(
			m_scene->FindChild(IDParam(RCO_RICH_TEXT), 0));
		Widget *langBase = m_scene->FindChild(IDParam(RCO_LANG_BASE), 0);
		Widget *scrollBar = m_scene->FindChild(IDParam(RCO_SCROLLBAR), 0);
		m_buttonBase = m_scene->FindChild(IDParam(RCO_BUTTON_BASE), 0);
		Widget *declineBtn = m_buttonBase->FindChild(IDParam(RCO_NOT_ACCEPT_BUTTON), 0);
		Widget *acceptBtn = m_buttonBase->FindChild(IDParam(RCO_ACCEPT_BUTTON), 0);

		float topMargin = langBase->GetSize(0)->extract_y();
		if (m_language.GetCount() > 1) {
			SignupTemplateOpen(langBase, IDParam(RCO_TEMPLATE_SELECT_ITEM),
					   Plugin::TemplateOpenParam());
			BindListRow(&m_langRow,
				    langBase->FindChild(IDParam(RCO_SELECT_ITEM_NAME), 0),
				    langBase->FindChild(IDParam(RCO_SELECT_ITEM_BUTTON), 0),
				    IDParam(RCO_MSG_LANGUAGE), &m_language,
				    new SignupRowSelectCallback<TosuaScene>(
					    this, &TosuaScene::OnLanguageSelected));
			m_langRow.Refresh(0);
		} else {
			langBase->DestroyWidget();
			topMargin = 12.0f;
		}

		rt->m_margin_x = topMargin;
		rt->m_margin_y = m_buttonBase->GetSize(0)->extract_y();

		m_edgeHelper.Attach(rt, SignupBackgroundGetWidget(),
				    IDParam(RCO_STYLE_EDGE_PLAIN),
				    math::v4(0.0f, 0.0f, 0.0f, 0.0f),
				    math::v4(0.0f, 0.0f, 0.0f, 0.0f));

		scrollBar->SetParent(m_scene, NULL, 0);
		scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
		scrollBar->SetAlign(2, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
		scrollBar->SetPos(math::v4(-24.0f, -40.0f, 0.0f, 0.0f),
				  NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

		rt->SetScrollBarController(new TosuaScrollBarController());
		rt->SetHorizontalScrollBar(NULL);

		m_richText.Bind(
			rt,
			new SignupRichTextStatusCallback<TosuaScene>(
				this, &TosuaScene::OnRichTextStatus),
			NULL, NULL);

		m_urlBuilder.SetDocType(7);
		const char *countryCode =
			reinterpret_cast<const char *>(m_region->m_country.GetEntry(
				m_region->m_country.m_selectedIndex));
		m_urlBuilder.SetCountry(countryCode);

		int32_t totalPages = m_region->m_stepTotal;
		if (totalPages > 0) {
			int32_t currentPage = m_region->m_stepCurrent;
			m_urlBuilder.SetVersioned(1);
			m_urlBuilder.SetPageIndex(currentPage);

			wstring label = wstring(SignupGetString(IDParam(RCO_MSG_ACCEPT)));
			wchar_t suffix[16];
			sce_paf_swprintf(suffix, 16, L" (%d/%d)", currentPage, totalPages);
			label.append(suffix);
			acceptBtn->SetString(label);
		}

		declineBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<TosuaScene>(
				this, &TosuaScene::OnDeclinePressed, NULL),
			false);
		acceptBtn->AddEventListener(
			0x10000008,
			new MemberEventListener<TosuaScene>(
				this, &TosuaScene::OnAcceptPressed, NULL),
			false);

		ReloadDocument();
	}

	void OnLanguageSelected(int32_t index, void *userData)
	{
		(void)userData;
		ListModel *language = &m_language;
		language->SetSelectedIndex(index);
		m_langRow.Refresh(0);
		ReloadDocument();
	}

	void OnRichTextStatus(int32_t status, void *userData)
	{
		(void)userData;
		if (status == 1) {
			Finish();
			return;
		}
		if (status < 0) {
			IDParam title(static_cast<uint32_t>(0));
			Callback0 *retryCb = new MemberCallback0<TosuaScene>(
				this, &TosuaScene::OnErrorRetry);
			SignupErrorInfo info(title, status, m_richText.m_lastHttpStatus);
			SignupErrorDialogShow(&info, m_scene, retryCb);
			return;
		}
		SignupCommonDialogDismiss(-2);
		RichText *rt = m_richText.m_richText;
		math::v4 btnPos(0.0f, -rt->m_scroll_extent, 0.0f, 0.0f);
		m_buttonBase->SetPos(btnPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		rt->Show(0xff, new Timer(200.0f), NULL, 0.0f);
	}

	void OnDeclinePressed(EventListener *listener, int32_t type,
			      Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		IDParam title(RCO_MSG_DECLINE_TOSUA_CONFIRM);
		const wchar_t *msg = SignupGetString(title);
		wstring text = wstring(msg);
		Callback1<int32_t> *onChoice = new MemberCallback1<TosuaScene, int32_t>(
			this, &TosuaScene::OnDeclineDialogClosed);
		SignupCommonDialogShow(5, text, m_scene, onChoice);
	}

	void OnDeclineDialogClosed(int32_t choice, void *userData)
	{
		(void)userData;
		SignupEventSend(EVENT_TOSUA_DECLINE_CHOICE,
				string((choice == 0) ? "&choice=y" : "&choice=n"));
		if (choice == 0)
			Complete(-1);
	}

	void OnAcceptPressed(EventListener *listener, int32_t type,
			     Handler *self, Event *e, void *userData)
	{
		(void)listener;
		(void)type;
		(void)self;
		(void)e;
		(void)userData;
		if (m_region->m_stepTotal > 0 &&
		    m_region->m_stepCurrent < m_region->m_stepTotal) {
			m_region->AdvanceStep();
			Complete(5);
			return;
		}
		SignupCommonDialogShow(1, NULL, m_scene, NULL);
		Callback1<int32_t> *onDone = new SignupSceneTaskCallback<TosuaScene>(
			this, &TosuaScene::OnAcceptTaskDone);
		SignupTaskStart(new SignupCommerce2AcceptEulaTask(onDone));
	}

	void OnAcceptTaskDone(int32_t result, void *userData)
	{
		(void)userData;
		if (result < 0) {
			ShowRichTextError(m_scene, result, NULL, NULL);
			return;
		}
		SignupCommonDialogDismiss(-2);
		uint32_t kr = COUNTRY_CODE_KR;
		if (m_region->m_country.EqualsCodeRaw(&kr) && m_region->m_genderPolicy != 3)
			Complete(6);
		else
			Complete(0);
	}

	void OnErrorRetry(void *userData)
	{
		(void)userData;
		IDParam title(RCO_MSG_RETRY_CONNECT);
		const wchar_t *msg = SignupGetString(title);
		wstring text = wstring(msg);
		Callback1<int32_t> *onChoice = new MemberCallback1<TosuaScene, int32_t>(
			this, &TosuaScene::OnRetryDialogClosed);
		SignupCommonDialogShow(5, text, m_scene, onChoice);
	}

	void OnRetryDialogClosed(int32_t choice, void *userData)
	{
		(void)userData;
		if (choice == -1)
			Complete(-1);
		else
			ReloadDocument();
	}

	SignupTitleView m_title;
	ListSelectRow m_langRow;
	SignupRichTextController m_richText;
	Widget *m_buttonBase;
	SignupLanguageModel m_language;
	SignupEulaUrlBuilder m_urlBuilder;
	SignupRegionModel *m_region;
};
TosuaScene::TosuaScene()
	: SignupPageScene(IDParam(RCO_PAGE_TOSUA)),
	  m_title(),
	  m_langRow(),
	  m_richText(),
	  m_buttonBase(NULL),
	  m_language(),
	  m_urlBuilder(),
	  m_region(NULL)
{
}


/* ---- LegalNoticeScene (0x8100fd90..0x810102cc) ---- */

class LegalNoticeScene : public SignupPageScene {
public:
	LegalNoticeScene();

	virtual ~LegalNoticeScene() {}

	virtual void Finish()
	{
		if (m_richText.m_active)
			m_richText.CancelAndNotify();
		else
			SignupPageScene::Finish();
	}

	virtual void OnPageOpen()
	{
		SignupRegionModel *region = g_signupRegion;
		m_title.Init(m_scene, IDParam(RCO_MSG_PSN), false);

		m_naviBar.Setup(m_scene, new MemberCallback1<LegalNoticeScene, int32_t>(
			this, &LegalNoticeScene::OnNaviPressed));
		m_naviBar.SetButtonEnabled(0, true);

		if (region->m_regionType == 1)
			m_docList.m_regionType = 1;

		m_docButton.Bind(
			m_scene->FindChild(IDParam(RCO_BUTTON), 0), IDParam(RCO_MSG_PSN),
			&m_docList,
			new SignupRowSelectCallback<LegalNoticeScene>(
				this, &LegalNoticeScene::OnDocSelected));
		m_docButton.RefreshText();

		m_richText.Setup(
			m_scene->FindChild(IDParam(RCO_BASE), 0),
			new SignupRichTextStatusCallback<LegalNoticeScene>(
				this, &LegalNoticeScene::OnRichTextStatus));

		const char *countryCode =
			reinterpret_cast<const char *>(region->m_country.GetEntry(
				region->m_country.m_selectedIndex));
		m_urlBuilder.SetCountry(countryCode);
		const char *langCode = region->m_language.GetCode(
			region->m_language.m_selectedIndex);
		m_urlBuilder.SetLanguage(langCode);
		m_urlBuilder.SetDocType(m_docList.m_selectedIndex);
		m_richText.LoadUrl(m_urlBuilder.GetUrl());
	}

	void OnDocSelected(int32_t index, void *userData)
	{
		(void)userData;
		ListModel *docList = &m_docList;
		if (index < 0 || index >= docList->GetCount())
			index = -1;
		m_docList.m_selectedIndex = index;
		m_docButton.RefreshText();
		m_urlBuilder.SetDocType(m_docList.m_selectedIndex);
		m_richText.LoadUrl(m_urlBuilder.GetUrl());
	}

	void OnRichTextStatus(int32_t status, void *userData)
	{
		(void)userData;
		if (status == 1) {
			Finish();
		} else if (status < 0) {
			IDParam title(static_cast<uint32_t>(0));
			SignupErrorInfo info(title, status, m_richText.m_lastHttpStatus);
			SignupErrorDialogShow(&info, m_scene, NULL);
		}
	}

	SignupTitleView m_title;
	SignupListSelectButton m_docButton;
	SignupRichTextController m_richText;
	NaviBar m_naviBar;
	SignupEulaUrlBuilder m_urlBuilder;
	LegalDocListModel m_docList;
};
LegalNoticeScene::LegalNoticeScene()
	: SignupPageScene(IDParam(RCO_PAGE_LEGAL_NOTICE)),
	  m_title(),
	  m_docButton(),
	  m_richText(),
	  m_naviBar(),
	  m_urlBuilder(),
	  m_docList()
{
}


/* ---- LegalSingleScene (0x810102cc..0x81010686) ---- */

class LegalSingleScene : public SignupPageScene {
public:
	explicit LegalSingleScene(int32_t mode);

	virtual ~LegalSingleScene() {}

	virtual void Finish()
	{
		if (m_richText.m_active)
			m_richText.CancelAndNotify();
		else
			SignupPageScene::Finish();
	}

	virtual void OnPageOpen()
	{
		IDParam titleId;
		if (m_mode == 0)
			titleId.SetIDHash(RCO_MSG_TOSUA);
		else
			titleId.SetIDHash(RCO_MSG_PP);
		m_title.Init(m_scene, titleId, false);

		m_naviBar.Setup(m_scene, new MemberCallback1<LegalSingleScene, int32_t>(
			this, &LegalSingleScene::OnNaviPressed));
		m_naviBar.SetButtonEnabled(0, true);

		m_richText.Setup(
			m_scene->FindChild(IDParam(RCO_BASE), 0),
			new SignupRichTextStatusCallback<LegalSingleScene>(
				this, &LegalSingleScene::OnRichTextStatus));

		SignupRegionModel *region = g_signupRegion;
		const char *countryCode =
			reinterpret_cast<const char *>(region->m_country.GetEntry(
				region->m_country.m_selectedIndex));
		m_urlBuilder.SetCountry(countryCode);
		const char *langCode = region->m_language.GetCode(
			region->m_language.m_selectedIndex);
		m_urlBuilder.SetLanguage(langCode);
		m_richText.LoadUrl(m_urlBuilder.GetUrl());
	}

	void OnRichTextStatus(int32_t status, void *userData)
	{
		(void)userData;
		if (status == 1) {
			Finish();
		} else if (status < 0) {
			IDParam title(static_cast<uint32_t>(0));
			SignupErrorInfo info(title, status, m_richText.m_lastHttpStatus);
			SignupErrorDialogShow(&info, m_scene, NULL);
		}
	}

	int32_t m_mode;
	SignupTitleView m_title;
	SignupRichTextController m_richText;
	NaviBar m_naviBar;
	SignupEulaUrlBuilder m_urlBuilder;
};
LegalSingleScene::LegalSingleScene(int32_t mode)
	: SignupPageScene(IDParam(RCO_PAGE_LEGAL_SINGLE)),
	  m_mode(mode),
	  m_title(),
	  m_richText(),
	  m_naviBar(),
	  m_urlBuilder()
{
	m_urlBuilder.SetDocType((m_mode != 0) ? 1 : 0);
}


/* ---- PrivacyPolicyScene (0x81014298..0x81014fa4) ---- */

class PrivacyPolicyScene : public SignupPageScene {
public:
	PrivacyPolicyScene();

	virtual ~PrivacyPolicyScene() {}

	virtual void Finish()
	{
		if (m_richText.m_active)
			m_richText.CancelAndNotify();
		else
			SignupPageScene::Finish();
	}

	void LoadCurrentDocument()
	{
		if (m_country.m_selectedIndex >= 0 && m_language.m_selectedIndex >= 0) {
			const char *countryCode =
				reinterpret_cast<const char *>(
					m_country.GetEntry(m_country.m_selectedIndex));
			m_urlBuilder.SetCountry(countryCode);
			const char *langCode = m_language.GetCode(m_language.m_selectedIndex);
			m_urlBuilder.SetLanguage(langCode);
			m_richText.LoadUrl(m_urlBuilder.GetUrl());
		}
	}

	virtual void OnPageOpen()
	{
		SignupRegionModel *region = g_signupRegion;
		m_country.m_selectedIndex = region->m_country.m_selectedIndex;
		m_language.m_country = region->m_language.m_country;
		m_language.m_selectedIndex = region->m_language.m_selectedIndex;

		m_title.Init(m_scene, IDParam(RCO_MSG_PP), false);

		m_naviBar.Setup(m_scene, new MemberCallback1<PrivacyPolicyScene, int32_t>(
			this, &PrivacyPolicyScene::OnNaviPressed));
		m_naviBar.SetButtonEnabled(0, true);

		RichText *rt = static_cast<RichText *>(
			m_scene->FindChild(IDParam(RCO_RICH_TEXT), 0));
		Widget *countryBase = m_scene->FindChild(IDParam(RCO_COUNTRY_BASE), 0);
		Widget *langBase = m_scene->FindChild(IDParam(RCO_LANG_BASE), 0);
		Widget *scrollBar = m_scene->FindChild(IDParam(RCO_SCROLLBAR), 0);
		BusyIndicator *busy = static_cast<BusyIndicator *>(
			m_scene->FindChild(IDParam(RCO_BUSY), 0));
		Widget *reloadBtn = m_scene->FindChild(IDParam(RCO_RELOAD_BUTTON), 0);

		SignupTemplateOpen(countryBase, IDParam(RCO_TEMPLATE_SELECT_ITEM),
				   Plugin::TemplateOpenParam());
		BindListRow(&m_countryRow,
			    countryBase->FindChild(IDParam(RCO_SELECT_ITEM_NAME), 0),
			    countryBase->FindChild(IDParam(RCO_SELECT_ITEM_BUTTON), 0),
			    IDParam(RCO_MSG_COUNTRY_RESIDENCE), &m_country,
			    new SignupRowSelectCallback<PrivacyPolicyScene>(
				    this, &PrivacyPolicyScene::OnCountrySelected));
		m_countryRow.Refresh(0);

		SignupTemplateOpen(langBase, IDParam(RCO_TEMPLATE_SELECT_ITEM),
				   Plugin::TemplateOpenParam());
		BindListRow(&m_langRow,
			    langBase->FindChild(IDParam(RCO_SELECT_ITEM_NAME), 0),
			    langBase->FindChild(IDParam(RCO_SELECT_ITEM_BUTTON), 0),
			    IDParam(RCO_MSG_LANGUAGE), &m_language,
			    new SignupRowSelectCallback<PrivacyPolicyScene>(
				    this, &PrivacyPolicyScene::OnLanguageSelected));
		m_langRow.Refresh(0);

		rt->m_margin_x = 146.0f;
		rt->m_margin_y = 76.0f;

		Widget *naviBg = m_scene->FindChild(IDParam(RCO_NAVI_BASE_BG), 0);
		float naviHeight = naviBg->GetSize(0)->extract_y();
		m_edgeHelper.Attach(rt, SignupBackgroundGetWidget(),
				    IDParam(RCO_STYLE_EDGE_NAVI),
				    math::v4(0.0f, naviHeight * 0.5f, 0.0f, 0.0f),
				    *rt->GetSize(0) -
					math::v4(0.0f, naviHeight, 0.0f, 0.0f));

		scrollBar->SetParent(m_scene, NULL, 0);
		scrollBar->SetAnchor(2, scrollBar->m_anchor_y, scrollBar->m_anchor_z, NULL);
		scrollBar->SetAlign(2, scrollBar->m_align_y, scrollBar->m_align_z, NULL);
		math::v4 barPos(-24.0f, -16.0f, 0.0f, 0.0f);
		scrollBar->SetPos(barPos, NULL, Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);

		rt->SetScrollBarController(new PrivacyScrollBarController());
		rt->SetHorizontalScrollBar(NULL);

		Callback1<int32_t> *onStatus = new SignupRichTextStatusCallback<PrivacyPolicyScene>(
			this, &PrivacyPolicyScene::OnRichTextStatus);
		m_richText.Bind(rt, onStatus, busy, reloadBtn);

		m_urlBuilder.SetDocType(1);
		LoadCurrentDocument();
	}

	void OnCountrySelected(int32_t index, void *userData)
	{
		(void)userData;
		ListModel *country = &m_country;
		country->SetSelectedIndex(index);
		m_language.BindCountry(&m_country);
		m_countryRow.Refresh(0);
		m_langRow.Refresh(0);
		LoadCurrentDocument();
	}

	void OnLanguageSelected(int32_t index, void *userData)
	{
		(void)userData;
		ListModel *language = &m_language;
		language->SetSelectedIndex(index);
		m_langRow.Refresh(0);
		LoadCurrentDocument();
	}

	void OnRichTextStatus(int32_t status, void *userData)
	{
		(void)userData;
		if (status == 1) {
			Finish();
		} else if (status < 0) {
			IDParam title(static_cast<uint32_t>(0));
			SignupErrorInfo info(title, status, m_richText.m_lastHttpStatus);
			SignupErrorDialogShow(&info, m_scene, NULL);
		}
	}

	SignupTitleView m_title;
	ListSelectRow m_countryRow;
	ListSelectRow m_langRow;
	SignupRichTextController m_richText;
	NaviBar m_naviBar;
	SignupCountryModel m_country;
	SignupLanguageModel m_language;
	SignupEulaUrlBuilder m_urlBuilder;
};
PrivacyPolicyScene::PrivacyPolicyScene()
	: SignupPageScene(IDParam(RCO_PAGE_PRIVACY_POLICY)),
	  m_title(),
	  m_countryRow(),
	  m_langRow(),
	  m_richText(),
	  m_naviBar(),
	  m_country(),
	  m_language(),
	  m_urlBuilder()
{
}


/* ---- Scene factories ---- */
