/*
 * SceSettings psn_settings_plugin — Account Information page & PsnAddressInfo
 * (0x8107770c..0x8107a034 & 0x81088730..0x81088a96 CEX).
 */
#include "psn_settings_internal.h"
#include <element_types.h>
#include <vsh/app/shell/shell_text_util.h>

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
	: m_prefix(prefix)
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
	bool visible = false;
	for (SceUInt32 i = 0; i < m_fieldCount; ++i) {
		paf::string field(m_prefix + m_fields[i]);
		if (field == elementId) {
			visible = true;
			if (psnAccountManagerHasStateList()) {
				if (sce_paf_strcmp(elementId, "addr_state") == 0)
					visible = false;
			} else {
				if (sce_paf_strcmp(elementId, "addr_state_list") == 0)
					visible = false;
			}
			if (psnAccountManagerHasCityList()) {
				if (sce_paf_strcmp(elementId, "addr_city") == 0)
					visible = false;
			} else {
				if (sce_paf_strcmp(elementId, "addr_city_list") == 0)
					visible = false;
			}
			break;
		}
	}
	return visible;
}

void PsnAddressInfo::reorderFields(void) const
{
	paf::string prev;
	for (SceUInt32 i = 0; i < m_fieldCount; ++i) {
		paf::string cur(m_prefix + m_fields[i]);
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
	virtual SceInt32 onPreCreate(void);
	virtual void onPageClose(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, Element *elem);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *w);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *w);
	virtual SceInt32 onSend(void);

	void populateFields(void);
	void updateAddressDirty(void);
	void applyPostcodeSearchResult(void);
	void setupLanguageOptions(Element *elem);
	void setupListOptions(Element *elem, SceInt32 count, const paf::wstring *items, const paf::wstring *selected);
	void setupPostcodeSearchButton(paf::ui::Widget *parent);
	void onPostcodeSearchClick(void);
	void showEmailConfirmDialog(void);
	void showEmailSentDialog(void);
	void onEmailConfirmClosed(SceInt32 dialogId, SceInt32 button);
	void onEmailSentClosed(SceInt32 dialogId, SceInt32 button);
	void onEmailSentReauthComplete(SceInt32 result);
	void onLanguageEulaCheckComplete(SceInt32 result);
	void onLanguageEulaResult(bool accepted);
	void updateSendButtonState(void);
	void startNextSaveStep(void);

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

static const AccountFieldDesc *findField(const char *elementId)
{
	for (SceUInt32 i = 0; i < 19; ++i) {
		if (sce_paf_strcmp(elementId, kAccountInfoFields[i].elementId) == 0)
			return &kAccountInfoFields[i];
	}
	return NULL;
}

class AccountSaveStepCallback : public PsnAsyncCallback {
public:
	explicit AccountSaveStepCallback(PsnAccountInfoPage *page) : m_page(page) {}
	virtual ~AccountSaveStepCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		const AccountSaveStepDesc &step = kAccountSaveSteps[s_accountSaveStep];
		if (step.filterFn != NULL)
			result = (m_page->*step.filterFn)(result);
		if (result != 0) {
			m_page->onSendComplete(result, false);
			return;
		}
		m_page->*kAccountSaveSteps[s_accountSaveStep].dirtyFlag = false;
		++s_accountSaveStep;
		m_page->startNextSaveStep();
	}
	PsnAccountInfoPage *m_page;
};

class AccountPostcodeSearchCallback : public PsnAsyncCallback {
public:
	explicit AccountPostcodeSearchCallback(PsnAccountInfoPage *page) : m_page(page) {}
	virtual ~AccountPostcodeSearchCallback() {}
	virtual void onComplete(SceInt32 result)
	{
		psnCloseBusyDialog();
		if (result == 0)
			m_page->applyPostcodeSearchResult();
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

class AccountDialogHandler : public CommonGuiDialogHandler {
public:
	typedef void (PsnAccountInfoPage::*Method)(SceInt32 dialogId, SceInt32 button);

	AccountDialogHandler(PsnAccountInfoPage *page, Method fn)
		: m_page(page), m_fn(fn) {}
	virtual ~AccountDialogHandler() {}
	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (m_page != NULL && m_fn != NULL)
			(m_page->*m_fn)(dialogId, button);
	}
	PsnAccountInfoPage *m_page;
	Method m_fn;
};

class PostcodeSearchClickListener : public paf::ui::EventListener {
public:
	explicit PostcodeSearchClickListener(PsnAccountInfoPage *page) : m_page(page) {}
	virtual ~PostcodeSearchClickListener() {}
	virtual SceInt32 Do(SceInt32, paf::ui::Handler *, paf::ui::Event *)
	{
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
	  m_dialogId(-1),
	  m_signinDirty(false),
	  m_signinValid(true),
	  m_passwordDirty(false),
	  m_passwordValid(true),
	  m_languageDirty(false),
	  m_nameDirty(false),
	  m_addressDirty(false),
	  m_optinDirty(false)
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
		if (kAccountInfoFields[i].member != NULL)
			this->*kAccountInfoFields[i].member = kAccountInfoFields[i].getter();
	}
	m_optin = psnAccountManagerGetOptin();
	m_optinPartner = psnAccountManagerGetOptinPartner();
	psnAccountManagerGetAvailableLanguages(&m_languageCount, NULL);
	if (psnAccountManagerGetNameOrder() == 2) {
		SceSystemSettingsCore_5EBE3059("name_first", "name_last");
		SceSystemSettingsCore_5EBE3059("name_first_ro", "name_last_ro");
	}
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
	psnShowErrorDialogModal(result);
	if (result == PSN_ERR_WRONG_PASSWORD) {
		if (psnOpenPasswordPrompt(&PsnAccountInfoPage::onPasswordPromptDone, self) == 1)
			self->popPage();
	} else {
		self->popPage();
	}
}

void PsnAccountInfoPage::onPageInit(void)
{
	initSteps(kAccountInfoInitSteps, 8);
}

SceInt32 PsnAccountInfoPage::onPreCreate(void)
{
	if (isRootPage()) {
		if (psnOpenPasswordPrompt(&PsnAccountInfoPage::onPasswordPromptDone, this) == 1)
			popPage();
	} else {
		populateFields();
	}
	return 0;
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
		*visible = m_addrInfo->isFieldVisible(elementId);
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
	static_cast<ListElement *>(elem)->m_items.clear();
	const SceInt32 *locales;
	psnAccountManagerGetAvailableLanguages(&m_languageCount, &locales);
	for (SceInt32 i = 0; i < m_languageCount; ++i) {
		const wchar_t *name = psnAccountManagerGetLanguageDisplayName(locales[i]);
		Element *item = new ListItemElement(true);
		EncodedText text(name);
		SceAppSettings_5FD4997E(item, "title", text.utf8());
		SceAppSettings_5FD4997E(item, "value", text.utf8());
		elem->addChild(item);
		if (m_language == name)
			SceAppSettings_736A13B1(elem, text.utf8());
	}
}

void PsnAccountInfoPage::setupListOptions(Element *elem, SceInt32 count,
	const paf::wstring *items, const paf::wstring *selected)
{
	static_cast<ListElement *>(elem)->m_items.clear();
	bool found = false;
	for (SceInt32 i = 0; i < count; ++i) {
		Element *item = new ListItemElement(true);
		EncodedText text(items[i]);
		SceAppSettings_5FD4997E(item, "title", text.utf8());
		SceAppSettings_5FD4997E(item, "value", text.utf8());
		elem->addChild(item);
		if (*selected == items[i]) {
			SceAppSettings_736A13B1(elem, text.utf8());
			found = true;
		}
	}
	if (!found)
		SceAppSettings_736A13B1(elem, EncodedText(*selected).utf8());
}

SceInt32 PsnAccountInfoPage::onGetValue(const char *elementId, Element *elem)
{
	if (sce_paf_strcmp(elementId, "password1") == 0)
		m_password1Elem = elem;
	if (sce_paf_strcmp(elementId, "password2") == 0)
		m_password2Elem = elem;

	if (sce_paf_strcmp(elementId, "addr_state_list") == 0 && psnAccountManagerHasStateList()) {
		SceInt32 count;
		const paf::wstring *list;
		psnAccountManagerGetStateList(&count, &list);
		setupListOptions(elem, count, list, &m_state);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "addr_city_list") == 0 && psnAccountManagerHasCityList()) {
		SceInt32 count;
		const paf::wstring *list;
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

	const AccountFieldDesc *field = findField(elementId);
	if (field != NULL && sce_paf_strcmp(elementId, field->elementId) == 0) {
		EncodedText text;
		if (field->member == NULL) {
			if (field->getter != NULL)
				text.set(field->getter());
		} else {
			text.set(this->*field->member);
		}
		SceAppSettings_736A13B1(elem, text.utf8());
	}
	return 0;
}

void PsnAccountInfoPage::setupPostcodeSearchButton(paf::ui::Widget *parent)
{
	paf::ui::Widget *value = parent->FindChild(paf::IDParam(0x4C5DFE96u), 0);
	paf::math::v4 pos = value->GetPos(0, NULL, paf::math::v4(0.0f, 0.0f, 0.0f, 0.0f));
	paf::math::v4 size = *value->GetSize(0);
	size.set_x(size.extract_x() * 0.5f);
	value->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);

	if (g_psnPlugin->TemplateOpen(value->m_parent, paf::IDParam(0xD7F3E0DCu),
				      paf::Plugin::TemplateOpenParam()) == 0) {
		paf::ui::Widget *button = parent->FindChild(paf::IDParam(0x131CE6FCu), 0);
		if (button != NULL) {
			button->AddEventListener(0x10000008, new PostcodeSearchClickListener(this), false);
			pos.set_x(pos.extract_x() + size.extract_x() + 10.0f);
			button->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			size.set_x(size.extract_x() - 10.0f);
			button->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			psnSetButtonSound(button, 0x20413274u);
		}
	}
}

void PsnAccountInfoPage::onPostcodeSearchClick(void)
{
	paf::wstring postcode;
	m_postcodeWidget->GetString(postcode);
	psnAccountManagerSearchPostcode(&postcode, new AccountPostcodeSearchCallback(this));
	onTermPage();
}

void PsnAccountInfoPage::updateAddressDirty(void)
{
	m_addressDirty = !(m_address1 == psnAccountManagerGetAddress1()) ||
			 !(m_address2 == psnAccountManagerGetAddress2()) ||
			 !(m_address3 == psnAccountManagerGetAddress3()) ||
			 !(m_city == psnAccountManagerGetCity()) ||
			 !(m_state == psnAccountManagerGetState()) ||
			 !(m_postcode == psnAccountManagerGetPostcode());
}

void PsnAccountInfoPage::applyPostcodeSearchResult(void)
{
	m_address1 = psnAccountManagerGetSearchAddress1();
	m_address2 = L"";
	m_address3 = L"";
	m_city = psnAccountManagerGetSearchCity();
	m_state = psnAccountManagerGetSearchState();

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

/* the text of a notification choice, small and over several lines */
static inline void setOptinTitle(paf::ui::Text *title, SceUInt32 hash)
{
	title->SetString(g_psnPlugin->GetString(paf::IDParam(hash)));
	scePafWidgetSetFontSize(title, 22.0f, static_cast<paf::graph::TextStyleAttribute>(1), 0, 0);
	title->SetStyleAttribute(static_cast<paf::graph::TextStyleAttribute>(7), 0, 0, false);
}

SceInt32 PsnAccountInfoPage::onPostCreate(const char *elementId, paf::ui::Widget *w)
{
	paf::ui::Widget *parent = w->m_parent;
	setupFormWidget(elementId, w);

	if (sce_paf_strcmp(elementId, "change_signin_id") == 0) {
		setFieldHint(w, 0x7BDF597Du);
		m_signinTitle = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
	}
	if (sce_paf_strcmp(elementId, "password1") == 0) {
		setupPasswordField(w, &m_pwItems);
		setNoticeText(parent, "password_notice1", 0x0D7F17E3u, 0.0f, 0.0f, 2);
		m_pw1Title = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "password2") == 0) {
		m_pw2Title = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "language") == 0) {
		m_langValueWidget = w->FindChild(paf::IDParam(0x4C5DFE96u), 0);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "name_cannot_change_notice") == 0)
		setNoticeText(w, "kr", 0x782AD116u, 0.0f, 0.0f, 0);

	if (sce_paf_strcmp(elementId, "addr_postcode") == 0) {
		m_postcodeWidget = w->FindChild(paf::IDParam(0x4C5DFE96u), 0);
		if (psnAccountManagerGetCountryId() == PSN_COUNTRY_JP ||
		    psnAccountManagerGetCountryId() == PSN_COUNTRY_KR)
			setNoticeText(parent, "addr_no_hyphen", 0xF4DC83C7u, 0.0f, 0.0f, 2);
		if (psnAccountManagerHasPostcodeSearch())
			setupPostcodeSearchButton(parent);
		return 0;
	}

	if (sce_paf_strncmp(elementId, "addr_state", 10) == 0) {
		paf::ui::Widget *title = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
		if (title != NULL) {
			SceUInt32 hash = 0;
			SceInt32 country = psnAccountManagerGetCountryId();
			if (country == PSN_COUNTRY_HK)
				hash = 0xCDBA8ADEu;
			else if (country == PSN_COUNTRY_TW)
				hash = 0xA202F521u;
			if (hash != 0)
				title->SetString(g_psnPlugin->GetString(paf::IDParam(hash)));
		}
	}

	if (sce_paf_strcmp(elementId, "address2") == 0) {
		if (psnAccountManagerGetCountryId() == PSN_COUNTRY_KR)
			w->FindChild(paf::IDParam(0x2FBCDEAEu), 0)->SetString(
				g_psnPlugin->GetString(paf::IDParam(0x4DC129F7u)));
		return 0;
	}
	if (sce_paf_strcmp(elementId, "address3") == 0) {
		if (psnAccountManagerGetCountryId() == PSN_COUNTRY_KR)
			w->FindChild(paf::IDParam(0x2FBCDEAEu), 0)->SetString(
				g_psnPlugin->GetString(paf::IDParam(0xE5318E62u)));
		return 0;
	}

	if (sce_paf_strcmp(elementId, "optin_desc") == 0) {
		SceUInt32 hash = 0x5AB351D2u;
		if (psnAccountManagerGetRegionCode() == 2)
			hash = 0x78109AC9u;
		else if (psnAccountManagerGetRegionCode() == 3)
			hash = 0xFF627BE7u;
		else if (psnAccountManagerGetRegionCode() == 5)
			hash = 0xB1425DE8u;
		setNoticeText(w, elementId, hash, 0.0f, 0.0f, 0);
		return 0;
	}

	if (sce_paf_strcmp(elementId, "optin") == 0) {
		paf::ui::Widget *title = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
		if (title != NULL && title->IsInherit(paf::ui::Text::TypeName())) {
			SceUInt32 hash = 0x17320F42u;
			if (psnAccountManagerGetRegionCode() == 2)
				hash = 0xC0057794u;
			else if (psnAccountManagerGetRegionCode() == 5)
				hash = 0x07E0C05Fu;
			else if (psnAccountManagerGetRegionCode() == 4)
				hash = 0x79A97571u;
			else if (psnAccountManagerGetRegionCode() == 3)
				hash = 0x14E19884u;
			else if (psnAccountManagerGetCountryId() == PSN_COUNTRY_US ||
				 psnAccountManagerGetCountryId() == PSN_COUNTRY_CA)
				hash = 0x52FF29A9u;
			setOptinTitle(static_cast<paf::ui::Text *>(title), hash);
		}
	}

	if (sce_paf_strcmp(elementId, "optin_partner") == 0) {
		paf::ui::Widget *title = w->FindChild(paf::IDParam(0x2FBCDEAEu), 0);
		if (title != NULL && title->IsInherit(paf::ui::Text::TypeName())) {
			SceUInt32 hash;
			switch (psnAccountManagerGetRegionCode()) {
			case 1:
				hash = 0xF77CE591u;
				break;
			case 2:
				hash = 0x5FEE70C5u;
				break;
			case 3:
			default:
				hash = 0xE4A56C8Bu;
				break;
			}
			setOptinTitle(static_cast<paf::ui::Text *>(title), hash);
		}
	}

	if (sce_paf_strcmp(elementId, "optin_mail_send_desc") == 0) {
		setNoticeText(w, elementId, 0xCFC45A25u, 0.0f, 0.0f, 1);
		if (psnAccountManagerGetCountryId() == PSN_COUNTRY_US)
			setNoticeText(w, elementId, 0x55A2615Eu, 0.0f, 0.0f, 1);
	}
	return 0;
}

void PsnAccountInfoPage::showEmailConfirmDialog(void)
{
	endTextFieldEdit();
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_psnPlugin;
	param.priority = 90;
	param.text = g_psnPlugin->GetString(paf::IDParam(0xA1CEBB1Bu));
	param.text += L"\n\n";
	param.text.append(m_signinId);
	param.text += L"\n\n";
	param.text += g_psnPlugin->GetString(paf::IDParam(0xFF84CC98u));
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new AccountDialogHandler(this, &PsnAccountInfoPage::onEmailConfirmClosed);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void PsnAccountInfoPage::showEmailSentDialog(void)
{
	endTextFieldEdit();
	CommonGuiLayoutDialogParam param;
	param.resourcePlugin = g_psnPlugin;
	param.priority = 90;
	param.text = shellFormatText(paf::wstring(g_psnPlugin->GetString(paf::IDParam(0x353BC01Du))).c_str(),
		m_signinId.c_str());
	param.layout = SceCommonGuiDialog_AF75CA6D;
	param.handler = new AccountDialogHandler(this, &PsnAccountInfoPage::onEmailSentClosed);
	m_dialogId = SceCommonGuiDialog_CCFCD9A6(&param);
}

void PsnAccountInfoPage::onEmailConfirmClosed(SceInt32 dialogId, SceInt32)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (psnIsPageOpen(this))
		m_dialogId = -1;
}

void PsnAccountInfoPage::onEmailSentClosed(SceInt32 dialogId, SceInt32)
{
	SceCommonGuiDialog_BC311DC0(dialogId);
	if (psnIsPageOpen(this)) {
		m_dialogId = -1;
		PsnAsyncCallback *cb = new PsnMemberCallback<PsnAccountInfoPage>(
			this, &PsnAccountInfoPage::onEmailSentReauthComplete);
		psnLockInput();
		psnAccountManagerFetchSigninResult(cb);
	}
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
		m_language = psnAccountManagerGetCurrentLanguageName();
		SceAppSettings_736A13B1(m_languageElem, EncodedText(m_language).utf8());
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
		openSubPage("psn_settings.xml", "eula");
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
	const AccountFieldDesc *field = findField(elementId);
	if (field != NULL && field->member != NULL)
		this->*field->member = EncodedText(value).utf16();

	if (sce_paf_strcmp(elementId, "change_signin_id") == 0) {
		bool valid = true;
		if (!(m_signinId == psnAccountManagerGetMasterSigninId())) {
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
		if (!(m_language == psnAccountManagerGetCurrentLanguageName())) {
			if (psnAccountManagerIsMasterAccount()) {
				psnOpenBusyDialog();
				SceInt32 locale = psnAccountManagerGetLocaleFromName(m_language.c_str());
				psnAccountManagerCheckLanguageEula(locale,
					new PsnMemberCallback<PsnAccountInfoPage>(this, &PsnAccountInfoPage::onLanguageEulaCheckComplete));
			} else {
				m_languageDirty = true;
			}
		} else {
			m_languageDirty = false;
		}
	} else if (sce_paf_strcmp(elementId, "name_first") == 0 ||
	           sce_paf_strcmp(elementId, "name_last") == 0) {
		m_nameDirty = (!(m_firstName == psnAccountManagerGetFirstName()) ||
		               !(m_lastName == psnAccountManagerGetLastName()));
	} else if (sce_paf_strncmp(elementId, "addr", 4) == 0) {
		if (sce_paf_strcmp(elementId, "addr_state_list") == 0 && m_cityListElem != NULL) {
			m_city = L"";
			SceAppSettings_736A13B1(m_cityListElem, "");
			UIManager::reloadElement("addr_city_list", false);
		}
		updateAddressDirty();
	} else if (sce_paf_strcmp(elementId, "password1") == 0) {
		bool pw1Valid = true;
		if (!(m_password1 == psnAccountManagerGetMaskedPassword()) ||
		    !(m_password2 == psnAccountManagerGetMaskedPassword())) {
			m_passwordDirty = true;
			SceInt32 pwErr = validatePassword(m_password1, paf::wstring(L""));
			if (pwErr != 0) {
				psnShowValidationError(pwErr);
				m_passwordValid = false;
				pw1Valid = false;
				ret = static_cast<SceInt32>(0x8010084Cu);
			} else {
				m_passwordValid = m_password1 == m_password2;
			}
		} else {
			m_passwordDirty = false;
			m_passwordValid = true;
		}
		setLabelValidColor(m_pw1Title, pw1Valid);
		setLabelValidColor(m_pw2Title, m_password1 == m_password2);
		SceAppSettings_736A13B1(m_password1Elem, EncodedText(m_password1).utf8());
	} else if (sce_paf_strcmp(elementId, "password2") == 0) {
		if (!(m_password1 == psnAccountManagerGetMaskedPassword()) ||
		    !(m_password2 == psnAccountManagerGetMaskedPassword())) {
			m_passwordDirty = true;
			if (m_password1 != m_password2) {
				psnShowErrorDialog(PSN_ERR_PW_MISMATCH, NULL);
				m_passwordValid = false;
				ret = static_cast<SceInt32>(0x8010084Cu);
			} else {
				m_passwordValid = (validatePassword(m_password1, paf::wstring(L"")) == 0);
			}
		} else {
			m_passwordDirty = false;
			m_passwordValid = true;
		}
		setLabelValidColor(m_pw2Title, m_password1 == m_password2);
		SceAppSettings_736A13B1(m_password2Elem, EncodedText(m_password2).utf8());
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
		ret = pressFormButton(elementId);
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
	psnAccountManagerChangePassword(m_password1, cb);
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
