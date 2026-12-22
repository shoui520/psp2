/*
 * SceSettings psn_settings_plugin — PsnChangeSubaccountPage
 * (0x8107cd90..0x8107d408 CEX).
 */
#include "psn_settings_internal.h"
#include <generic_page/element_types.h>
#include <common/encoded_string.h>

static SceInt32 s_targetSubaccountIdx = -1;

class PsnChangeSubaccountPage : public PsnFormPageBase {
public:
	PsnChangeSubaccountPage();
	virtual ~PsnChangeSubaccountPage();

	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onGetValue(const char *elementId, Element *elem);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual SceInt32 onSend(void);

	bool m_dirty;               /* +0x4c */
	bool m_chatRestrict;        /* +0x4d */
	bool m_contentRestrict;     /* +0x4e */
	SceInt32 m_purchaseLimit;   /* +0x50 */
	SceUInt32 m_limitCount;     /* +0x54 */
	SceInt32 *m_limits;         /* +0x58 */
};

class ChangeSubaccountSendCb : public PsnAsyncCallback {
public:
	explicit ChangeSubaccountSendCb(PsnChangeSubaccountPage *page) : m_page(page) {}
	virtual ~ChangeSubaccountSendCb() {}
	virtual void onComplete(SceInt32 result);

	PsnChangeSubaccountPage *m_page;
};

PsnChangeSubaccountPage::PsnChangeSubaccountPage()
	: PsnFormPageBase(),
	  m_dirty(false),
	  m_chatRestrict(false),
	  m_contentRestrict(false),
	  m_purchaseLimit(-1),
	  m_limitCount(0),
	  m_limits(NULL)
{
	const wchar_t *signinId = psnAccountManagerGetSubaccountSigninId(s_targetSubaccountIdx);
	paf::wstring ws(signinId != NULL ? signinId : L"");
	m_titleText = ws;

	psnAccountManagerGetSubaccountControls(s_targetSubaccountIdx,
		&m_contentRestrict, &m_chatRestrict, &m_purchaseLimit);

	SceUInt32 count = 0;
	const SceInt32 *limits = NULL;
	psnAccountManagerGetPurchaseLimits(&count, &limits);
	m_limitCount = count;
	if (count != 0 && limits != NULL) {
		m_limits = new SceInt32[count];
		for (SceUInt32 i = 0; i < count; ++i)
			m_limits[i] = limits[i];
	}
}

PsnChangeSubaccountPage::~PsnChangeSubaccountPage()
{
	delete[] m_limits;
	m_limits = NULL;
}

void psnSetChangeSubaccountTarget(SceInt32 index)
{
	s_targetSubaccountIdx = index;
}

SceInt32 PsnChangeSubaccountPage::onCheckVisible(const char *elementId, bool *visible)
{
	if (sce_paf_strcmp(elementId, "content_restriction") == 0) {
		*visible = psnAccountManagerCanRestrictContent() &&
			(psnAccountManagerGetRegionCode() != 0x6A70);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "content_restriction_jp") == 0) {
		*visible = psnAccountManagerCanRestrictContent() &&
			(psnAccountManagerGetRegionCode() == 0x6A70);
		return 0;
	}
	if (sce_paf_strcmp(elementId, "purchase_limit") == 0) {
		*visible = psnAccountManagerHasPurchaseLimit() && (m_limitCount != 0);
		return 0;
	}
	*visible = true;
	return 0;
}

SceInt32 PsnChangeSubaccountPage::onGetValue(const char *elementId, Element *elem)
{
	if (sce_paf_strcmp(elementId, "chat") == 0) {
		SceAppSettings_736A13B1(elem, m_chatRestrict ? "deny" : "permit");
		return 0;
	}
	if (sce_paf_strncmp(elementId, "content_restriction", 19) == 0) {
		SceAppSettings_736A13B1(elem, m_contentRestrict ? "1" : "0");
		return 0;
	}
	if (sce_paf_strcmp(elementId, "purchase_limit") == 0) {
		ListElement *listElem = static_cast<ListElement *>(elem);
		listElem->m_items.clear();
		for (SceUInt32 i = 0; i < m_limitCount; ++i) {
			ListItemElement *item = new ListItemElement(true);
			SceInt32 val = m_limits[i];
			wchar_t fmtBuf[16];
			psnAccountManagerFormatCurrency(fmtBuf, 16, val);
			paf::common::EncodedString enc;
			ScePafMisc_DCBA2BD4(&enc, fmtBuf, 2);
			SceAppSettings_5FD4997E(item, "title", ScePafMisc_A7C6AF5C(&enc));
			char valBuf[16];
			sce_paf_snprintf(valBuf, sizeof(valBuf), "%d", val);
			SceAppSettings_5FD4997E(item, "value", valBuf);
			listElem->addChild(item);
			if (val <= m_purchaseLimit)
				SceAppSettings_736A13B1(elem, valBuf);
			ScePafMisc_B45A7521(&enc);
		}
		ListItemElement *unlimited = new ListItemElement(true);
		const wchar_t *unlimStr = NULL;
		if (g_psnPlugin != NULL) {
			paf::IDParam id(0xFEA542DDu); /* msg_unlimited */
			unlimStr = g_psnPlugin->GetString(id);
		}
		paf::common::EncodedString enc;
		ScePafMisc_DCBA2BD4(&enc, unlimStr != NULL ? unlimStr : L"", 2);
		SceAppSettings_5FD4997E(unlimited, "title", ScePafMisc_A7C6AF5C(&enc));
		SceAppSettings_5FD4997E(unlimited, "value", "nolimit");
		listElem->addChild(unlimited);
		if (m_purchaseLimit == -1)
			SceAppSettings_736A13B1(elem, "nolimit");
		ScePafMisc_B45A7521(&enc);
	}
	return 0;
}

void PsnChangeSubaccountPage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	PsnFormPageBase::onPostCreate(elementId, widget);
	if (sce_paf_strcmp(elementId, "chat_notice") == 0) {
		psnSetNoticeText(this, widget, "chat_notice_text", 0xE1264A77u, 0x10000);
	} else if (sce_paf_strcmp(elementId, "change_subaccount_password") == 0) {
		psnAdjustButtonStyle(this, elementId, widget);
	}
}

SceInt32 PsnChangeSubaccountPage::onPress(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	bool changed = false;
	if (sce_paf_strcmp(elementId, "chat") == 0) {
		bool deny = (sce_paf_strcmp(value, "deny") == 0);
		if (m_chatRestrict != deny) {
			m_chatRestrict = deny;
			changed = true;
		}
	} else if (sce_paf_strncmp(elementId, "content_restriction", 19) == 0) {
		bool restrictOn = (sce_paf_strcmp(value, "1") == 0);
		if (m_contentRestrict != restrictOn) {
			m_contentRestrict = restrictOn;
			changed = true;
		}
	} else if (sce_paf_strcmp(elementId, "purchase_limit") == 0) {
		SceInt32 limitVal = -1;
		if (sce_paf_strcmp(value, "nolimit") != 0)
			limitVal = sce_paf_atoi(value);
		if (m_purchaseLimit != limitVal) {
			m_purchaseLimit = limitVal;
			changed = true;
		}
	}

	if (changed) {
		bool origContent = false;
		bool origChat = false;
		SceInt32 origLimit = -1;
		psnAccountManagerGetSubaccountControls(s_targetSubaccountIdx,
			&origContent, &origChat, &origLimit);
		if (origContent == m_contentRestrict && origChat == m_chatRestrict &&
			origLimit == m_purchaseLimit)
			disableSendButton();
		else
			enableSendButton();
	}

	if (sce_paf_strcmp(elementId, "change_subaccount_password") == 0)
		psnSetChangePasswordTarget(s_targetSubaccountIdx + 1);

	return PsnFormPageBase::onPress(elementId, value, widget);
}

SceInt32 PsnChangeSubaccountPage::onSend(void)
{
	psnOpenBusyDialog();
	SceInt32 limitIdx = static_cast<SceInt32>(m_limitCount);
	if (m_limitCount != 0 && m_limits != NULL) {
		while (limitIdx > 0) {
			if (m_limits[limitIdx - 1] < m_purchaseLimit)
				break;
			--limitIdx;
		}
	}
	psnAccountManagerSetSubaccountControls(s_targetSubaccountIdx,
		m_chatRestrict, m_contentRestrict, limitIdx,
		new ChangeSubaccountSendCb(this));
	return 0;
}

void ChangeSubaccountSendCb::onComplete(SceInt32 result)
{
	if (m_page != NULL)
		m_page->onSendComplete(result, true);
}

PsnPageHandlerBase *psnCreateChangeSubaccountPage(void)
{
	return new PsnChangeSubaccountPage();
}
