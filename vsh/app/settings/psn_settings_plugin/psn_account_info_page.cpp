/*
 * SceSettings psn_settings_plugin — Account Information page & PsnAddressInfo
 * (0x8107770c..0x8107a034 & 0x81088730..0x81088a96 CEX).
 */
#include "psn_settings_internal.h"
#include <element_types.h>

extern "C" {
void SceSystemSettingsCore_5EBE3059(const char *elemA, const char *elemB);
}

/* ---- PsnAddressInfo (0x81088730..0x81088a96) ---- */
namespace {

static const char *const kAddrOrderDefault[9] = {
	"address1", "address2", "address3", "addr_city", "addr_city_list",
	"addr_state", "addr_state_list", "addr_postcode", "addr_country"
};
static const char *const kAddrOrder2[8] = {
	"address1", "address2", "address3", "addr_city", "addr_city_list",
	"addr_state", "addr_state_list", "addr_country"
};
static const char *const kAddrOrder3[8] = {
	"address1", "address2", "address3", "addr_state", "addr_state_list",
	"addr_city", "addr_city_list", "addr_country"
};
static const char *const kAddrOrder4[7] = {
	"address1", "address2", "address3", "addr_city", "addr_city_list",
	"addr_postcode", "addr_country"
};
static const char *const kAddrOrder5[9] = {
	"addr_country", "addr_postcode", "addr_state", "addr_state_list",
	"addr_city", "addr_city_list", "address1", "address2", "address3"
};
static const char *const kAddrOrder6[7] = {
	"address1", "address2", "address3", "addr_postcode",
	"addr_state", "addr_state_list", "addr_country"
};
static const char *const kAddrOrder7[6] = {
	"address1", "address2", "address3", "addr_state", "addr_state_list",
	"addr_country"
};
static const char *const kAddrOrder8[5] = {
	"address1", "address2", "address3", "addr_postcode", "addr_country"
};

} /* anonymous namespace */

PsnAddressInfo::PsnAddressInfo(const char *prefix)
	: m_prefix(prefix != NULL ? prefix : ""),
	  m_fields(kAddrOrderDefault),
	  m_fieldCount(9)
{
	switch (psnAccountManagerGetAddressFormatType()) {
	case 2:
		m_fields = kAddrOrder2;
		m_fieldCount = 8;
		break;
	case 3:
		m_fields = kAddrOrder3;
		m_fieldCount = 8;
		break;
	case 4:
		m_fields = kAddrOrder4;
		m_fieldCount = 7;
		break;
	case 5:
		m_fields = kAddrOrder5;
		m_fieldCount = 9;
		break;
	case 6:
		m_fields = kAddrOrder6;
		m_fieldCount = 7;
		break;
	case 7:
		m_fields = kAddrOrder7;
		m_fieldCount = 6;
		break;
	case 8:
		m_fields = kAddrOrder8;
		m_fieldCount = 5;
		break;
	default:
		m_fields = kAddrOrderDefault;
		m_fieldCount = 9;
		break;
	}
}

bool PsnAddressInfo::isFieldVisible(const char *elementId) const
{
	if (elementId == NULL)
		return false;
	for (SceUInt32 i = 0; i < m_fieldCount; ++i) {
		paf::string full = m_prefix;
		full.append(m_fields[i], sce_paf_strlen(m_fields[i]));
		if (sce_paf_strcmp(full.c_str(), elementId) == 0) {
			bool vis = true;
			if (psnAccountManagerHasStateList()) {
				if (sce_paf_strcmp(elementId, "addr_state") == 0)
					vis = false;
			} else {
				if (sce_paf_strcmp(elementId, "addr_state_list") == 0)
					vis = false;
			}
			if (psnAccountManagerHasCityList()) {
				if (sce_paf_strcmp(elementId, "addr_city") == 0)
					vis = false;
			} else {
				if (sce_paf_strcmp(elementId, "addr_city_list") == 0)
					vis = false;
			}
			return vis;
		}
	}
	return false;
}

void PsnAddressInfo::reorderFields(void) const
{
	paf::string prev;
	for (SceUInt32 i = 0; i < m_fieldCount; ++i) {
		paf::string cur = m_prefix;
		cur.append(m_fields[i], sce_paf_strlen(m_fields[i]));
		if (!prev.empty())
			SceSystemSettingsCore_5EBE3059(cur.c_str(), prev.c_str());
		prev = cur;
	}
}

/* ---- PsnAccountInfoPage (0x81281bb0) ---- */
class PsnAccountInfoPage : public PsnFormPageBase {
public:
	PsnAccountInfoPage();
	virtual ~PsnAccountInfoPage();
	virtual void onPageInit(void);
	virtual void onPreCreate(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, Element *elem);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual SceInt32 onSend(void);

	void populateFields(void);
	void updateAddressDirty(void);
	void applyPostcodeSearchResult(void);
	void setupLanguageOptions(Element *elem);
	void setupListOptions(Element *elem, SceInt32 count, const paf::wstring *items, const paf::wstring *selected);
	void setupPostcodeSearchButton(paf::ui::Widget *parent);
	void onPostcodeSearchClick(void);
	void onPostcodeSearchComplete(SceInt32 result);
	void showEmailConfirmDialog(void);
	void showEmailSentDialog(void);
	void onEmailConfirmClosed(SceInt32 dialogId);
	void onEmailSentClosed(SceInt32 dialogId);
	void onEmailSentReauthComplete(SceInt32 result);
	void onLanguageEulaCheckComplete(SceInt32 result);
	void onLanguageEulaResult(bool accepted);
	void updateSendButtonState(void);
	void startNextSaveStep(void);
	void onSaveStepComplete(SceInt32 result);

	void savePassword(PsnAsyncCallback *cb);
	SceInt32 filterPasswordResult(SceInt32 result);
	void saveName(PsnAsyncCallback *cb);
	void saveAddress(PsnAsyncCallback *cb);
	void saveOptin(PsnAsyncCallback *cb);
	void saveLanguage(PsnAsyncCallback *cb);
	SceInt32 filterLanguageResult(SceInt32 result);
	void saveLanguageAcceptEula(PsnAsyncCallback *cb);
	SceInt32 filterLanguageAcceptResult(SceInt32 result);
	void saveSigninId(PsnAsyncCallback *cb);
	SceInt32 filterSigninIdResult(SceInt32 result);

	static void onPasswordPromptDone(SceInt32 result, void *userdata);
	static void onLanguageEulaResultStatic(bool accepted);

	PsnAddressInfo *m_addrInfo;         /* +0x4c */
	Element *m_cityListElem;            /* +0x50 */
	Element *m_languageElem;            /* +0x54 */
	Element *m_password1Elem;           /* +0x58 */
	Element *m_password2Elem;           /* +0x5c */
	paf::ui::Widget *m_signinTitle;     /* +0x60 */
	paf::ui::Widget *m_pw1Title;        /* +0x64 */
	paf::ui::Widget *m_pw2Title;        /* +0x68 */
	paf::ui::Widget *m_langValueWidget; /* +0x6c */
	paf::ui::Widget *m_postcodeWidget;  /* +0x70 */
	SceInt32 m_dialogId;                /* +0x74 */
	paf::wstring m_signinId;            /* +0x78 */
	bool m_signinDirty;                 /* +0x84 */
	bool m_signinValid;                 /* +0x85 */
	paf::wstring m_password1;           /* +0x88 */
	paf::wstring m_password2;           /* +0x94 */
	paf::vector<CommonGuiListDialogItem> m_pwItems; /* +0xa0 */
	bool m_passwordDirty;               /* +0xb0 */
	bool m_passwordValid;               /* +0xb1 */
	SceInt32 m_languageCount;           /* +0xb4 */
	paf::wstring m_language;            /* +0xb8 */
	bool m_languageDirty;               /* +0xc4 */
	paf::wstring m_firstName;           /* +0xc8 */
	paf::wstring m_lastName;            /* +0xd4 */
	bool m_nameDirty;                   /* +0xe0 */
	paf::wstring m_postcode;            /* +0xe4 */
	paf::wstring m_state;               /* +0xf0 */
	paf::wstring m_city;                /* +0xfc */
	paf::wstring m_address1;            /* +0x108 */
	paf::wstring m_address2;            /* +0x114 */
	paf::wstring m_address3;            /* +0x120 */
	bool m_addressDirty;                /* +0x12c */
	SceInt32 m_optin;                   /* +0x130 */
	SceInt32 m_optinPartner;            /* +0x134 */
	bool m_optinDirty;                  /* +0x138 */
	bool m_eulaRequired;                /* +0x139 */
	bool m_emailVerifySent;             /* +0x13a */
};

namespace {

static PsnAccountInfoPage *s_activeAccountInfoPage = NULL;
static SceInt32 s_accountSaveStep = -1;

static const PsnInitStepFn kAccountInfoInitSteps[8] = {
	psnAccountManagerInitSession,
	psnAccountManagerAuthenticate,
	psnAccountManagerFetchAccountInfo,
	psnAccountManagerFetchLanguageInfo,
	psnAccountManagerFetchNameInfo,
	psnAccountManagerFetchStateCityList,
	psnAccountManagerFetchAddressInfo,
	psnAccountManagerFetchOptinInfo,
};

struct AccountFieldDesc {
	const char *elementId;
	const wchar_t *(*getter)(void);
	paf::wstring PsnAccountInfoPage::*member;
};

static const AccountFieldDesc kAccountInfoFields[19] = {
	{ "change_signin_id", psnAccountManagerGetMasterSigninId,      &PsnAccountInfoPage::m_signinId },
	{ "password1",        psnAccountManagerGetMaskedPassword,      &PsnAccountInfoPage::m_password1 },
	{ "password2",        psnAccountManagerGetMaskedPassword,      &PsnAccountInfoPage::m_password2 },
	{ "language",         psnAccountManagerGetCurrentLanguageName, &PsnAccountInfoPage::m_language },
	{ "language_ro",      psnAccountManagerGetCurrentLanguageName, NULL },
	{ "name_first",       psnAccountManagerGetFirstName,           &PsnAccountInfoPage::m_firstName },
	{ "name_last",        psnAccountManagerGetLastName,            &PsnAccountInfoPage::m_lastName },
	{ "name_first_ro",    psnAccountManagerGetFirstName,           NULL },
	{ "name_last_ro",     psnAccountManagerGetLastName,            NULL },
	{ "gender",           psnAccountManagerGetGender,              NULL },
	{ "addr_country",     psnAccountManagerGetCountryName,         NULL },
	{ "address1",         psnAccountManagerGetAddress1,            &PsnAccountInfoPage::m_address1 },
	{ "address2",         psnAccountManagerGetAddress2,            &PsnAccountInfoPage::m_address2 },
	{ "address3",         psnAccountManagerGetAddress3,            &PsnAccountInfoPage::m_address3 },
	{ "addr_city",        psnAccountManagerGetCity,                &PsnAccountInfoPage::m_city },
	{ "addr_city_list",   psnAccountManagerGetCity,                &PsnAccountInfoPage::m_city },
	{ "addr_state",       psnAccountManagerGetState,               &PsnAccountInfoPage::m_state },
	{ "addr_state_list",  psnAccountManagerGetState,               &PsnAccountInfoPage::m_state },
	{ "addr_postcode",    psnAccountManagerGetPostcode,            &PsnAccountInfoPage::m_postcode },
};

struct AccountSaveStepDesc {
	void (PsnAccountInfoPage::*saveFn)(PsnAsyncCallback *cb);
	bool PsnAccountInfoPage::*dirtyFlag;
	SceInt32 (PsnAccountInfoPage::*filterFn)(SceInt32 result);
};

static const AccountSaveStepDesc kAccountSaveSteps[8] = {
	{ &PsnAccountInfoPage::savePassword,           &PsnAccountInfoPage::m_passwordDirty, &PsnAccountInfoPage::filterPasswordResult },
	{ &PsnAccountInfoPage::saveName,               &PsnAccountInfoPage::m_nameDirty,     NULL },
	{ &PsnAccountInfoPage::saveAddress,            &PsnAccountInfoPage::m_addressDirty,  NULL },
	{ &PsnAccountInfoPage::saveOptin,              &PsnAccountInfoPage::m_optinDirty,    NULL },
	{ &PsnAccountInfoPage::saveLanguage,           &PsnAccountInfoPage::m_languageDirty, &PsnAccountInfoPage::filterLanguageResult },
	{ &PsnAccountInfoPage::saveLanguageAcceptEula, &PsnAccountInfoPage::m_eulaRequired,  &PsnAccountInfoPage::filterLanguageAcceptResult },
	{ &PsnAccountInfoPage::saveLanguage,           &PsnAccountInfoPage::m_languageDirty, NULL },
	{ &PsnAccountInfoPage::saveSigninId,           &PsnAccountInfoPage::m_signinDirty,   &PsnAccountInfoPage::filterSigninIdResult },
};

class AccountSaveStepCallback : public PsnAsyncCallback {
public:
	explicit AccountSaveStepCallback(PsnAccountInfoPage *page) : m_page(page) {}
	virtual ~AccountSaveStepCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		if (m_page != NULL)
			m_page->onSaveStepComplete(result);
	}
	PsnAccountInfoPage *m_page;
};

class AccountPostcodeSearchCallback : public PsnAsyncCallback {
public:
	explicit AccountPostcodeSearchCallback(PsnAccountInfoPage *page) : m_page(page) {}
	virtual ~AccountPostcodeSearchCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		if (m_page != NULL)
			m_page->onPostcodeSearchComplete(result);
	}
	PsnAccountInfoPage *m_page;
};

class AccountEulaAcceptCallback : public PsnAsyncCallback {
public:
	virtual ~AccountEulaAcceptCallback() {}
	virtual void onComplete(SceInt32)
	{
		psnCloseBusyDialog();
	}
};

class AccountMethodCallback : public PsnAsyncCallback {
public:
	AccountMethodCallback(PsnAccountInfoPage *page, void (PsnAccountInfoPage::*fn)(SceInt32))
		: m_page(page), m_fn(fn) {}
	virtual ~AccountMethodCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		if (m_page != NULL && m_fn != NULL)
			(m_page->*m_fn)(result);
	}
	PsnAccountInfoPage *m_page;
	void (PsnAccountInfoPage::*m_fn)(SceInt32);
};

class AccountDialogHandler : public CommonGuiDialogHandler {
public:
	AccountDialogHandler(PsnAccountInfoPage *page, void (PsnAccountInfoPage::*fn)(SceInt32))
		: m_page(page), m_fn(fn) {}
	virtual ~AccountDialogHandler() {}
	virtual void operator()(SceInt32 dialogId, SceInt32)
	{
		if (m_page != NULL && m_fn != NULL)
			(m_page->*m_fn)(dialogId);
	}
	PsnAccountInfoPage *m_page;
	void (PsnAccountInfoPage::*m_fn)(SceInt32);
};

class PostcodeSearchClickListener : public paf::ui::EventListener {
public:
	explicit PostcodeSearchClickListener(PsnAccountInfoPage *page) : m_page(page) {}
	virtual ~PostcodeSearchClickListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *, paf::ui::Event *)
	{
		if (m_page != NULL)
			m_page->onPostcodeSearchClick();
		return 0;
	}
	PsnAccountInfoPage *m_page;
};

} /* anonymous namespace */

PsnAccountInfoPage::PsnAccountInfoPage()
	: m_addrInfo(NULL),
	  m_cityListElem(NULL),
	  m_languageElem(NULL),
	  m_password1Elem(NULL),
	  m_password2Elem(NULL),
	  m_signinTitle(NULL),
	  m_pw1Title(NULL),
	  m_pw2Title(NULL),
	  m_langValueWidget(NULL),
	  m_postcodeWidget(NULL),
	  m_dialogId(-1),
	  m_signinDirty(false),
	  m_signinValid(true),
	  m_passwordDirty(false),
	  m_passwordValid(true),
	  m_languageCount(0),
	  m_languageDirty(false),
	  m_nameDirty(false),
	  m_addressDirty(false),
	  m_optin(0),
	  m_optinPartner(0),
	  m_optinDirty(false),
	  m_eulaRequired(false),
	  m_emailVerifySent(false)
{
	s_activeAccountInfoPage = this;
}

PsnAccountInfoPage::~PsnAccountInfoPage()
{
	if (m_dialogId != -1) {
		SceCommonGuiDialog_BC311DC0(m_dialogId);
		m_dialogId = -1;
	}
	s_activeAccountInfoPage = NULL;
	delete m_addrInfo;
	m_addrInfo = NULL;
}

void PsnAccountInfoPage::populateFields(void)
{
	m_addrInfo = new PsnAddressInfo("");
	for (SceUInt32 i = 0; i < 19; ++i) {
		if (kAccountInfoFields[i].member != NULL) {
			const wchar_t *val = kAccountInfoFields[i].getter();
			(this->*kAccountInfoFields[i].member).assign(val != NULL ? val : L"");
		}
	}
	m_optin = psnAccountManagerGetOptin();
	m_optinPartner = psnAccountManagerGetOptinPartner();
	psnAccountManagerGetAvailableLanguages(&m_languageCount, NULL);
	if (psnAccountManagerGetNameOrder() == 2) {
		SceSystemSettingsCore_5EBE3059("name_first", "name_last");
		SceSystemSettingsCore_5EBE3059("name_first_ro", "name_last_ro");
	}
	if (m_addrInfo != NULL)
		m_addrInfo->reorderFields();
	psnReloadPage();
}

void PsnAccountInfoPage::onPasswordPromptDone(SceInt32 result, void *userdata)
{
	PsnAccountInfoPage *self = static_cast<PsnAccountInfoPage *>(userdata);
	if (self == NULL)
		return;
	if (result == 0) {
		self->populateFields();
		return;
	}
	psnShowErrorDialog(result, NULL);
	if (result == PSN_ERR_WRONG_PASSWORD) {
		psnOpenPasswordPrompt(&PsnAccountInfoPage::onPasswordPromptDone, self);
	} else {
		psnPopPage(self);
	}
}

void PsnAccountInfoPage::onPageInit(void)
{
	psnPageInitSteps(this, kAccountInfoInitSteps, 8);
}

void PsnAccountInfoPage::onPreCreate(void)
{
	if (psnIsCurrentPageTop())
		psnOpenPasswordPrompt(&PsnAccountInfoPage::onPasswordPromptDone, this);
	else
		populateFields();
}

void PsnAccountInfoPage::onPageClose(void)
{
	psnAccountManagerCancelRequest();
}

SceInt32 PsnAccountInfoPage::onCheckVisible(const char *elementId, bool *visible)
{
	if (!isInitialized()) {
		*visible = false;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "language") == 0) {
		*visible = (m_languageCount > 1);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "language_ro") == 0) {
		*visible = (m_languageCount <= 1);
		return 0;
	}
	if (sce_paf_strncmp(elementId, "name", 4) == 0) {
		if (psnAccountManagerIsNameReadOnly()) {
			*visible = (sce_paf_strcmp(elementId, "name_first_ro") == 0 ||
			            sce_paf_strcmp(elementId, "name_last_ro") == 0 ||
			            sce_paf_strcmp(elementId, "name_cannot_change_notice") == 0);
		} else {
			*visible = (sce_paf_strcmp(elementId, "name_first") == 0 ||
			            sce_paf_strcmp(elementId, "name_last") == 0);
		}
		return 0;
	}
	if (sce_paf_strncmp(elementId, "addr", 4) == 0) {
		*visible = (m_addrInfo != NULL) ? m_addrInfo->isFieldVisible(elementId) : false;
		return 0;
	}
	if (sce_paf_strncmp(elementId, "optin", 5) == 0) {
		if (!psnAccountManagerHasOptin()) {
			*visible = false;
			return 0;
		}
		if (sce_paf_strcmp(elementId, "optin_partner") == 0) {
			*visible = psnAccountManagerHasOptinPartner();
			return 0;
		}
	}
	*visible = true;
	return 0;
}

void PsnAccountInfoPage::setupLanguageOptions(Element *elem)
{
	if (elem == NULL)
		return;
	const SceInt32 *locales = NULL;
	psnAccountManagerGetAvailableLanguages(&m_languageCount, &locales);
	for (SceInt32 i = 0; i < m_languageCount; ++i) {
		const wchar_t *langName = psnAccountManagerGetLanguageDisplayName(locales[i]);
		Element *item = new ListItemElement(1);
		paf::common::EncodedString encBuf;
		ScePafMisc_DCBA2BD4(&encBuf, langName, 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&encBuf);
		SceAppSettings_5FD4997E(item, "title", utf8);
		SceAppSettings_5FD4997E(item, "value", utf8);
		elem->addChild(item);
		if (sce_paf_wcscmp(m_language.c_str(), langName) == 0)
			SceAppSettings_736A13B1(elem, utf8);
		ScePafMisc_B45A7521(&encBuf);
	}
}

void PsnAccountInfoPage::setupListOptions(Element *elem, SceInt32 count,
	const paf::wstring *items, const paf::wstring *selected)
{
	if (elem == NULL)
		return;
	bool matched = false;
	for (SceInt32 i = 0; i < count; ++i) {
		Element *item = new ListItemElement(1);
		paf::common::EncodedString encBuf;
		ScePafMisc_DCBA2BD4(&encBuf, items[i].c_str(), 2);
		const char *utf8 = ScePafMisc_A7C6AF5C(&encBuf);
		SceAppSettings_5FD4997E(item, "title", utf8);
		SceAppSettings_5FD4997E(item, "value", utf8);
		elem->addChild(item);
		if (selected != NULL && sce_paf_wcscmp(selected->c_str(), items[i].c_str()) == 0) {
			SceAppSettings_736A13B1(elem, utf8);
			matched = true;
		}
		ScePafMisc_B45A7521(&encBuf);
	}
	if (!matched && selected != NULL) {
		paf::common::EncodedString encBuf;
		ScePafMisc_DCBA2BD4(&encBuf, selected->c_str(), 2);
		SceAppSettings_736A13B1(elem, ScePafMisc_A7C6AF5C(&encBuf));
		ScePafMisc_B45A7521(&encBuf);
	}
}

SceInt32 PsnAccountInfoPage::onGetValue(const char *elementId, Element *elem)
{
	if (sce_paf_strcmp(elementId, "password1") == 0)
		m_password1Elem = elem;
	if (sce_paf_strcmp(elementId, "password2") == 0)
		m_password2Elem = elem;

	if (sce_paf_strcmp(elementId, "addr_state_list") == 0 && psnAccountManagerHasStateList()) {
		SceInt32 count = 0;
		const paf::wstring *list = NULL;
		psnAccountManagerGetStateList(&count, &list);
		setupListOptions(elem, count, list, &m_state);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "addr_city_list") == 0 && psnAccountManagerHasCityList()) {
		SceInt32 count = 0;
		const paf::wstring *list = NULL;
		psnAccountManagerGetCityList(&m_state, &count, &list);
		setupListOptions(elem, count, list, &m_city);
		m_cityListElem = elem;
		return 0;
	}
	if (sce_paf_strcmp(elementId, "addr_postcode") == 0) {
		const char *kbType = (psnAccountManagerGetPostcodeKeyboardType() == 1) ? "numeral" : "basic_latin";
		SceAppSettings_5FD4997E(elem, "keyboard_type", kbType);
	}
	if (sce_paf_strcmp(elementId, "language") == 0) {
		m_languageElem = elem;
		setupLanguageOptions(elem);
	}
	if (sce_paf_strcmp(elementId, "optin") == 0)
		SceAppSettings_736A13B1(elem, (m_optin == 2) ? "1" : "0");
	if (sce_paf_strcmp(elementId, "optin_partner") == 0)
		SceAppSettings_736A13B1(elem, (m_optinPartner == 2) ? "1" : "0");

	for (SceUInt32 i = 0; i < 19; ++i) {
		if (sce_paf_strcmp(elementId, kAccountInfoFields[i].elementId) == 0) {
			const wchar_t *val = (kAccountInfoFields[i].member != NULL)
				? (this->*kAccountInfoFields[i].member).c_str()
				: kAccountInfoFields[i].getter();
			paf::common::EncodedString encBuf;
			ScePafMisc_DCBA2BD4(&encBuf, val != NULL ? val : L"", 2);
			SceAppSettings_736A13B1(elem, ScePafMisc_A7C6AF5C(&encBuf));
			ScePafMisc_B45A7521(&encBuf);
			break;
		}
	}
	return 0;
}

void PsnAccountInfoPage::setupPostcodeSearchButton(paf::ui::Widget *parent)
{
	if (parent == NULL)
		return;
	paf::IDParam valId(0x4C5DFE96u);
	paf::ui::Widget *valW = parent->FindChild(valId, 0);
	if (valW == NULL)
		return;

	paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	paf::math::v4 pos = valW->GetPos(0, NULL, zero);
	const paf::math::v4 *curSize = valW->GetSize(0);
	paf::math::v4 halfSize = *curSize;
	halfSize.set_x(halfSize.extract_x() * 0.5f);
	valW->SetSize(halfSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	paf::Plugin *plugin = psnGetPlugin();
	if (plugin == NULL)
		return;
	paf::Plugin::TemplateOpenParam openParam;
	paf::IDParam tmplId(0xD7F3E0DCu);
	if (plugin->TemplateOpen(valW->m_parent, tmplId, openParam) == 0) {
		paf::IDParam btnId(0x131CE6FCu);
		paf::ui::Widget *btn = parent->FindChild(btnId, 0);
		if (btn != NULL) {
			btn->AddEventListener(0x10000008, new PostcodeSearchClickListener(this), false);
			paf::math::v4 btnPos = pos;
			btnPos.set_x(pos.extract_x() + halfSize.extract_x() + 10.0f);
			btn->SetPos(btnPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			paf::math::v4 btnSize = halfSize;
			btnSize.set_x(halfSize.extract_x() - 10.0f);
			btn->SetSize(btnSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			psnSetButtonSound(btn, 0x20413274u);
		}
	}
}

void PsnAccountInfoPage::onPostcodeSearchClick(void)
{
	if (m_postcodeWidget == NULL)
		return;
	paf::wstring postcode;
	m_postcodeWidget->GetString(postcode);
	psnAccountManagerSearchPostcode(&postcode, new AccountPostcodeSearchCallback(this));
	onTermPage();
}

void PsnAccountInfoPage::onPostcodeSearchComplete(SceInt32 result)
{
	psnCloseBusyDialog();
	if (result == 0)
		applyPostcodeSearchResult();
}

void PsnAccountInfoPage::updateAddressDirty(void)
{
	bool dirty = false;
	if (sce_paf_wcscmp(m_address1.c_str(), psnAccountManagerGetAddress1()) != 0 ||
	    sce_paf_wcscmp(m_address2.c_str(), psnAccountManagerGetAddress2()) != 0 ||
	    sce_paf_wcscmp(m_address3.c_str(), psnAccountManagerGetAddress3()) != 0 ||
	    sce_paf_wcscmp(m_city.c_str(), psnAccountManagerGetCity()) != 0 ||
	    sce_paf_wcscmp(m_state.c_str(), psnAccountManagerGetState()) != 0 ||
	    sce_paf_wcscmp(m_postcode.c_str(), psnAccountManagerGetPostcode()) != 0) {
		dirty = true;
	}
	m_addressDirty = dirty;
}

void PsnAccountInfoPage::applyPostcodeSearchResult(void)
{
	const wchar_t *addrLine1 = psnAccountManagerGetSearchAddress1();
	m_address1.assign(addrLine1 != NULL ? addrLine1 : L"");
	m_address2.assign(L"");
	m_address3.assign(L"");
	const wchar_t *city = psnAccountManagerGetSearchCity();
	m_city.assign(city != NULL ? city : L"");
	const wchar_t *state = psnAccountManagerGetSearchState();
	m_state.assign(state != NULL ? state : L"");

	UIManager::reloadElement("address1", true);
	UIManager::reloadElement("address2", true);
	UIManager::reloadElement("address3", true);
	if (psnAccountManagerHasCityList())
		UIManager::reloadElement("addr_city_list", false);
	else
		UIManager::reloadElement("addr_city", true);
	if (psnAccountManagerHasStateList())
		UIManager::reloadElement("addr_state_list", false);
	else
		UIManager::reloadElement("addr_state", true);

	updateAddressDirty();
	updateSendButtonState();
}

void PsnAccountInfoPage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	PsnFormPageBase::onPostCreate(elementId, w);
	if (w == NULL)
		return;
	paf::ui::Widget *parent = w->m_parent;

	if (sce_paf_strcmp(elementId, "change_signin_id") == 0) {
		psnSetFieldHint(this, w, 0x7BDF597Du);
		paf::IDParam titleId(0x2FBCDEAEu);
		m_signinTitle = w->FindChild(titleId, 0);
	}
	if (sce_paf_strcmp(elementId, "password1") == 0) {
		psnSetupPasswordField(this, w, &m_pwItems);
		psnSetNoticeText(this, parent, "password_notice1", 0x0D7F17E3u, 2);
		paf::IDParam titleId(0x2FBCDEAEu);
		m_pw1Title = w->FindChild(titleId, 0);
		return;
	}
	if (sce_paf_strcmp(elementId, "password2") == 0) {
		paf::IDParam titleId(0x2FBCDEAEu);
		m_pw2Title = w->FindChild(titleId, 0);
		return;
	}
	if (sce_paf_strcmp(elementId, "language") == 0) {
		paf::IDParam valId(0x4C5DFE96u);
		m_langValueWidget = w->FindChild(valId, 0);
		return;
	}
	if (sce_paf_strcmp(elementId, "name_cannot_change_notice") == 0)
		psnSetNoticeText(this, w, "kr", 0x782AD116u, 0);

	if (sce_paf_strcmp(elementId, "addr_postcode") == 0) {
		paf::IDParam valId(0x4C5DFE96u);
		m_postcodeWidget = w->FindChild(valId, 0);
		SceInt32 country = psnAccountManagerGetCountryId();
		if (country == 0x6A70 || country == 0x6B72)
			psnSetNoticeText(this, parent, "addr_no_hyphen", 0xF4DC83C7u, 2);
		if (psnAccountManagerHasPostcodeSearch())
			setupPostcodeSearchButton(parent);
		return;
	}

	if (sce_paf_strncmp(elementId, "addr_state", 10) == 0) {
		paf::IDParam titleId(0x2FBCDEAEu);
		paf::ui::Widget *titleW = w->FindChild(titleId, 0);
		if (titleW != NULL && psnGetPlugin() != NULL) {
			SceInt32 country = psnAccountManagerGetCountryId();
			SceUInt32 msgHash = 0;
			if (country == 0x686B)
				msgHash = 0xCDBA8ADEu;
			else if (country == 0x7477)
				msgHash = 0xA202F521u;
			if (msgHash != 0) {
				paf::IDParam id(msgHash);
				const wchar_t *text = psnGetPlugin()->GetString(id);
				paf::wstring label(text != NULL ? text : L"");
				titleW->SetString(label);
			}
		}
	}

	if (sce_paf_strcmp(elementId, "address2") == 0) {
		if (psnAccountManagerGetCountryId() == 0x6B72 && psnGetPlugin() != NULL) {
			paf::IDParam titleId(0x2FBCDEAEu);
			paf::ui::Widget *titleW = w->FindChild(titleId, 0);
			if (titleW != NULL) {
				paf::IDParam id(0x4DC129F7u);
				const wchar_t *text = psnGetPlugin()->GetString(id);
				paf::wstring label(text != NULL ? text : L"");
				titleW->SetString(label);
			}
		}
		return;
	}
	if (sce_paf_strcmp(elementId, "address3") == 0) {
		if (psnAccountManagerGetCountryId() == 0x6B72 && psnGetPlugin() != NULL) {
			paf::IDParam titleId(0x2FBCDEAEu);
			paf::ui::Widget *titleW = w->FindChild(titleId, 0);
			if (titleW != NULL) {
				paf::IDParam id(0xE5318E62u);
				const wchar_t *text = psnGetPlugin()->GetString(id);
				paf::wstring label(text != NULL ? text : L"");
				titleW->SetString(label);
			}
		}
		return;
	}

	if (sce_paf_strcmp(elementId, "optin_desc") == 0) {
		SceUInt32 hash = 0x5AB351D2u;
		SceInt32 region = psnAccountManagerGetRegionCode();
		if (region == 2)
			hash = 0x78109AC9u;
		else if (region == 3)
			hash = 0xFF627BE7u;
		else if (region == 5)
			hash = 0xB1425DE8u;
		psnSetNoticeText(this, w, elementId, hash, 0);
		return;
	}

	if (sce_paf_strcmp(elementId, "optin") == 0 && psnGetPlugin() != NULL) {
		paf::IDParam titleId(0x2FBCDEAEu);
		paf::ui::Widget *titleW = w->FindChild(titleId, 0);
		if (titleW != NULL && titleW->IsInherit(paf::ui::Text::TypeName())) {
			SceUInt32 hash = 0x17320F42u;
			SceInt32 region = psnAccountManagerGetRegionCode();
			SceInt32 country = psnAccountManagerGetCountryId();
			if (region == 2)
				hash = 0xC0057794u;
			else if (region == 5)
				hash = 0x07E0C05Fu;
			else if (region == 4)
				hash = 0x79A97571u;
			else if (region == 3)
				hash = 0x14E19884u;
			else if (country == 0x7573 || country == 0x6361)
				hash = 0x52FF29A9u;
			paf::IDParam id(hash);
			const wchar_t *text = psnGetPlugin()->GetString(id);
			paf::wstring label(text != NULL ? text : L"");
			titleW->SetString(label);
		}
	}

	if (sce_paf_strcmp(elementId, "optin_partner") == 0 && psnGetPlugin() != NULL) {
		paf::IDParam titleId(0x2FBCDEAEu);
		paf::ui::Widget *titleW = w->FindChild(titleId, 0);
		if (titleW != NULL && titleW->IsInherit(paf::ui::Text::TypeName())) {
			SceUInt32 hash = 0xE4A56C8Bu;
			SceInt32 region = psnAccountManagerGetRegionCode();
			if (region == 1)
				hash = 0xF77CE591u;
			else if (region == 2)
				hash = 0x5FEE70C5u;
			paf::IDParam id(hash);
			const wchar_t *text = psnGetPlugin()->GetString(id);
			paf::wstring label(text != NULL ? text : L"");
			titleW->SetString(label);
		}
	}

	if (sce_paf_strcmp(elementId, "optin_mail_send_desc") == 0) {
		psnSetNoticeText(this, w, elementId, 0xCFC45A25u, 1);
		if (psnAccountManagerGetCountryId() == 0x7573)
			psnSetNoticeText(this, w, elementId, 0x55A2615Eu, 1);
	}
}

void PsnAccountInfoPage::showEmailConfirmDialog(void)
{
	endTextFieldEdit();
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = psnGetPlugin();
	paf::wstring msg;
	if (param.resourcePlugin != NULL) {
		paf::IDParam id1(0xA1CEBB1Bu);
		const wchar_t *headerText = param.resourcePlugin->GetString(id1);
		if (headerText != NULL)
			msg.assign(headerText, sce_paf_wcslen(headerText));
		msg.append(L"\n\n", 2);
		msg.append(m_signinId.c_str(), m_signinId.size());
		msg.append(L"\n\n", 2);
		paf::IDParam id2(0xFF84CC98u);
		const wchar_t *bodyText = param.resourcePlugin->GetString(id2);
		if (bodyText != NULL)
			msg.append(bodyText, sce_paf_wcslen(bodyText));
	}
	param.text = msg;
	param.handler = new AccountDialogHandler(this, &PsnAccountInfoPage::onEmailConfirmClosed);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void PsnAccountInfoPage::showEmailSentDialog(void)
{
	endTextFieldEdit();
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = psnGetPlugin();
	if (param.resourcePlugin != NULL) {
		paf::IDParam id(0x353BC01Du);
		const wchar_t *fmt = param.resourcePlugin->GetString(id);
		paf::wstring msg(fmt != NULL ? fmt : L"");
		msg.append(L"\n", 1);
		msg.append(m_signinId.c_str(), m_signinId.size());
		param.text = msg;
	}
	param.handler = new AccountDialogHandler(this, &PsnAccountInfoPage::onEmailSentClosed);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void PsnAccountInfoPage::onEmailConfirmClosed(SceInt32 dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	m_dialogId = -1;
}

void PsnAccountInfoPage::onEmailSentClosed(SceInt32 dialogId)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	m_dialogId = -1;
	psnAccountManagerFetchSigninResult(
		new AccountMethodCallback(this, &PsnAccountInfoPage::onEmailSentReauthComplete));
}

void PsnAccountInfoPage::onEmailSentReauthComplete(SceInt32)
{
	psnAbortAllJobs();
	onSendComplete(0, true);
	psnReloadPage();
}

void PsnAccountInfoPage::onLanguageEulaResult(bool accepted)
{
	if (accepted) {
		m_languageDirty = true;
		if (m_signinValid && m_passwordValid)
			enableSendButton();
		else
			disableSendButton();
		psnOpenBusyDialog();
		SceInt32 locale = psnAccountManagerGetLocaleFromName(m_language.c_str());
		psnAccountManagerAcceptLanguageEula(locale, new AccountEulaAcceptCallback());
	} else {
		m_languageDirty = false;
		const wchar_t *curLang = psnAccountManagerGetCurrentLanguageName();
		m_language.assign(curLang != NULL ? curLang : L"");
		if (m_languageElem != NULL) {
			paf::common::EncodedString encBuf;
			ScePafMisc_DCBA2BD4(&encBuf, m_language.c_str(), 2);
			SceAppSettings_736A13B1(m_languageElem, ScePafMisc_A7C6AF5C(&encBuf));
			ScePafMisc_B45A7521(&encBuf);
		}
		if (m_langValueWidget != NULL)
			m_langValueWidget->SetString(m_language);
		UIManager::reloadElement("language", false);
	}
}

void PsnAccountInfoPage::onLanguageEulaResultStatic(bool accepted)
{
	if (s_activeAccountInfoPage != NULL)
		s_activeAccountInfoPage->onLanguageEulaResult(accepted);
}

void PsnAccountInfoPage::onLanguageEulaCheckComplete(SceInt32 result)
{
	psnCloseBusyDialog();
	if (result == 0) {
		m_languageDirty = true;
		if (m_signinValid && m_passwordValid)
			enableSendButton();
		else
			disableSendButton();
	} else if (result == static_cast<SceInt32>(0x80551067u)) {
		SceInt32 locale = psnAccountManagerGetLocaleFromName(m_language.c_str());
		psnSetEulaLocale(locale);
		psnSetEulaCallback(&PsnAccountInfoPage::onLanguageEulaResultStatic);
		psnOpenSubPage(this, "eula", 0);
	} else {
		psnShowErrorDialog(result, NULL);
		onLanguageEulaResult(false);
	}
}

void PsnAccountInfoPage::updateSendButtonState(void)
{
	if (m_signinValid && m_passwordValid &&
	    (m_signinDirty || m_passwordDirty || m_languageDirty ||
	     m_nameDirty || m_addressDirty || m_optinDirty)) {
		enableSendButton();
	} else {
		disableSendButton();
	}
}

SceInt32 PsnAccountInfoPage::onPress(const char *elementId, const char *value, paf::ui::Widget *w)
{
	SceInt32 ret = 0;
	for (SceUInt32 i = 0; i < 19; ++i) {
		if (sce_paf_strcmp(elementId, kAccountInfoFields[i].elementId) == 0) {
			if (kAccountInfoFields[i].member != NULL && value != NULL) {
				paf::common::EncodedString encBuf;
				ScePafMisc_C11CB5E4(&encBuf, value, 1);
				const wchar_t *wide = ScePafMisc_53948F03(&encBuf);
				(this->*kAccountInfoFields[i].member).assign(wide != NULL ? wide : L"");
				ScePafMisc_B45A7521(&encBuf);
			}
			break;
		}
	}

	if (sce_paf_strcmp(elementId, "change_signin_id") == 0) {
		bool valid = true;
		if (sce_paf_wcscmp(m_signinId.c_str(), psnAccountManagerGetMasterSigninId()) != 0) {
			m_signinDirty = true;
			if (validateEmail(m_signinId) != 0) {
				psnShowErrorDialog(PSN_ERR_WRONG_EMAIL, NULL);
				m_signinValid = false;
				valid = false;
				ret = static_cast<SceInt32>(0x8010084Cu);
			} else {
				m_signinValid = true;
				if (psnAccountManagerHasEmailVerifyNotice()) {
					showEmailConfirmDialog();
					ret = static_cast<SceInt32>(0x8010084Cu);
				}
			}
		} else {
			m_signinDirty = false;
			m_signinValid = true;
		}
		setLabelValidColor(m_signinTitle, valid);
	} else if (sce_paf_strcmp(elementId, "language") == 0) {
		if (sce_paf_wcscmp(m_language.c_str(), psnAccountManagerGetCurrentLanguageName()) != 0) {
			if (psnAccountManagerIsMasterAccount()) {
				psnOpenBusyDialog();
				SceInt32 locale = psnAccountManagerGetLocaleFromName(m_language.c_str());
				psnAccountManagerCheckLanguageEula(locale,
					new AccountMethodCallback(this, &PsnAccountInfoPage::onLanguageEulaCheckComplete));
			} else {
				m_languageDirty = true;
			}
		} else {
			m_languageDirty = false;
		}
	} else if (sce_paf_strcmp(elementId, "name_first") == 0 ||
	           sce_paf_strcmp(elementId, "name_last") == 0) {
		m_nameDirty = (sce_paf_wcscmp(m_firstName.c_str(), psnAccountManagerGetFirstName()) != 0 ||
		               sce_paf_wcscmp(m_lastName.c_str(), psnAccountManagerGetLastName()) != 0);
	} else if (sce_paf_strncmp(elementId, "addr", 4) == 0) {
		if (sce_paf_strcmp(elementId, "addr_state_list") == 0 && m_cityListElem != NULL) {
			m_city.assign(L"");
			SceAppSettings_736A13B1(m_cityListElem, "");
			UIManager::reloadElement("addr_city_list", false);
		}
		updateAddressDirty();
	} else if (sce_paf_strcmp(elementId, "password1") == 0) {
		bool pw1Valid = true;
		const wchar_t *maskedPw = psnAccountManagerGetMaskedPassword();
		if (sce_paf_wcscmp(m_password1.c_str(), maskedPw) != 0 ||
		    sce_paf_wcscmp(m_password2.c_str(), maskedPw) != 0) {
			m_passwordDirty = true;
			paf::wstring empty(L"");
			SceInt32 pwErr = validatePassword(m_password1, empty);
			if (pwErr != 0) {
				psnShowValidationError(pwErr);
				m_passwordValid = false;
				pw1Valid = false;
				ret = static_cast<SceInt32>(0x8010084Cu);
			} else {
				m_passwordValid = (sce_paf_wcscmp(m_password1.c_str(), m_password2.c_str()) == 0);
			}
		} else {
			m_passwordDirty = false;
			m_passwordValid = true;
		}
		setLabelValidColor(m_pw1Title, pw1Valid);
		setLabelValidColor(m_pw2Title, sce_paf_wcscmp(m_password1.c_str(), m_password2.c_str()) == 0);
		if (m_password1Elem != NULL) {
			paf::common::EncodedString encBuf;
			ScePafMisc_DCBA2BD4(&encBuf, m_password1.c_str(), 2);
			SceAppSettings_736A13B1(m_password1Elem, ScePafMisc_A7C6AF5C(&encBuf));
			ScePafMisc_B45A7521(&encBuf);
		}
	} else if (sce_paf_strcmp(elementId, "password2") == 0) {
		const wchar_t *maskedPw = psnAccountManagerGetMaskedPassword();
		if (sce_paf_wcscmp(m_password1.c_str(), maskedPw) != 0 ||
		    sce_paf_wcscmp(m_password2.c_str(), maskedPw) != 0) {
			m_passwordDirty = true;
			if (sce_paf_wcscmp(m_password1.c_str(), m_password2.c_str()) != 0) {
				psnShowErrorDialog(PSN_ERR_PW_MISMATCH, NULL);
				m_passwordValid = false;
				ret = static_cast<SceInt32>(0x8010084Cu);
			} else {
				paf::wstring empty(L"");
				m_passwordValid = (validatePassword(m_password1, empty) == 0);
			}
		} else {
			m_passwordDirty = false;
			m_passwordValid = true;
		}
		setLabelValidColor(m_pw2Title, sce_paf_wcscmp(m_password1.c_str(), m_password2.c_str()) == 0);
		if (m_password2Elem != NULL) {
			paf::common::EncodedString encBuf;
			ScePafMisc_DCBA2BD4(&encBuf, m_password2.c_str(), 2);
			SceAppSettings_736A13B1(m_password2Elem, ScePafMisc_A7C6AF5C(&encBuf));
			ScePafMisc_B45A7521(&encBuf);
		}
	} else if (sce_paf_strcmp(elementId, "optin") == 0) {
		m_optin = (value != NULL && value[0] == '1') ? 2 : 1;
		m_optinDirty = (m_optin != psnAccountManagerGetOptin() ||
		                m_optinPartner != psnAccountManagerGetOptinPartner());
	} else if (sce_paf_strcmp(elementId, "optin_partner") == 0) {
		m_optinPartner = (value != NULL && value[0] == '1') ? 2 : 1;
		m_optinDirty = (m_optin != psnAccountManagerGetOptin() ||
		                m_optinPartner != psnAccountManagerGetOptinPartner());
	}

	updateSendButtonState();
	if (ret == 0)
		ret = PsnFormPageBase::onPress(elementId, value, w);
	return ret;
}

void PsnAccountInfoPage::startNextSaveStep(void)
{
	while (s_accountSaveStep < 8) {
		if (this->*kAccountSaveSteps[s_accountSaveStep].dirtyFlag) {
			(this->*kAccountSaveSteps[s_accountSaveStep].saveFn)(new AccountSaveStepCallback(this));
			return;
		}
		++s_accountSaveStep;
	}
	if (m_emailVerifySent)
		showEmailSentDialog();
	else
		onSendComplete(0, false);
}

void PsnAccountInfoPage::onSaveStepComplete(SceInt32 result)
{
	if (kAccountSaveSteps[s_accountSaveStep].filterFn != NULL)
		result = (this->*kAccountSaveSteps[s_accountSaveStep].filterFn)(result);
	if (result != 0) {
		onSendComplete(result, false);
		return;
	}
	this->*kAccountSaveSteps[s_accountSaveStep].dirtyFlag = false;
	++s_accountSaveStep;
	startNextSaveStep();
}

SceInt32 PsnAccountInfoPage::onSend(void)
{
	psnOpenBusyDialog();
	m_eulaRequired = false;
	m_emailVerifySent = false;
	s_accountSaveStep = 0;
	startNextSaveStep();
	return 0;
}

void PsnAccountInfoPage::savePassword(PsnAsyncCallback *cb)
{
	psnAccountManagerChangeAccountPassword(&m_password1, cb);
}

SceInt32 PsnAccountInfoPage::filterPasswordResult(SceInt32 result)
{
	if (result == static_cast<SceInt32>(0x80550F93u)) {
		SceInt32 err = psnAccountManagerGetLastServerError();
		if (err != 0) {
			psnShowValidationError(err);
			return PSN_ERR_INVALID_STATE;
		}
	}
	return result;
}

void PsnAccountInfoPage::saveName(PsnAsyncCallback *cb)
{
	psnAccountManagerSetName(&m_firstName, &m_lastName, cb);
}

void PsnAccountInfoPage::saveAddress(PsnAsyncCallback *cb)
{
	psnAccountManagerSetAddress(&m_address1, &m_address2, &m_address3,
		&m_city, &m_state, &m_postcode, cb);
}

void PsnAccountInfoPage::saveOptin(PsnAsyncCallback *cb)
{
	psnAccountManagerSetOptin(m_optin, m_optinPartner, cb);
}

void PsnAccountInfoPage::saveLanguage(PsnAsyncCallback *cb)
{
	SceInt32 locale = psnAccountManagerGetLocaleFromName(m_language.c_str());
	psnAccountManagerSetLanguage(locale, cb);
}

SceInt32 PsnAccountInfoPage::filterLanguageResult(SceInt32 result)
{
	if (result == static_cast<SceInt32>(0x80551067u)) {
		m_eulaRequired = true;
		return 0;
	}
	return result;
}

void PsnAccountInfoPage::saveLanguageAcceptEula(PsnAsyncCallback *cb)
{
	SceInt32 locale = psnAccountManagerGetLocaleFromName(m_language.c_str());
	psnAccountManagerAcceptLanguageEula(locale, cb);
}

SceInt32 PsnAccountInfoPage::filterLanguageAcceptResult(SceInt32 result)
{
	if (result == 0)
		m_languageDirty = true;
	return result;
}

void PsnAccountInfoPage::saveSigninId(PsnAsyncCallback *cb)
{
	psnAccountManagerChangeSigninId(&m_signinId, cb);
}

SceInt32 PsnAccountInfoPage::filterSigninIdResult(SceInt32 result)
{
	if (result == static_cast<SceInt32>(0x80551043u))
		return 0;
	if (result == static_cast<SceInt32>(0x80550F93u))
		return static_cast<SceInt32>(0x80551044u);
	if (result == static_cast<SceInt32>(0x80551072u)) {
		m_emailVerifySent = true;
		return 0;
	}
	return result;
}

PsnPageHandlerBase *psnCreateAccountInfoPage(void)
{
	return new PsnAccountInfoPage();
}
