/*
 * SceSettings psn_settings_plugin — PsnAutoUpdatePage
 * (0x81076090..0x81076cd0 CEX).
 */
#include "psn_settings_internal.h"
#include <std/map>
#include <widget/w_check_box.h>

namespace {

struct AutoUpdateEntry {
	const char *regKey;
	SceInt32 value;
};

static const char *const kElementNames[4] = {
	"auto_update_enable",
	"auto_update_application",
	"auto_update_trophy",
	"auto_update_save_data"
};

static const char *const kRegKeys[4] = {
	"enable",
	"application",
	"trophy",
	"save_data"
};

} /* anonymous namespace */

class PsnAutoUpdatePage : public PsnPageHandlerBase {
public:
	PsnAutoUpdatePage();
	virtual ~PsnAutoUpdatePage();

	virtual void onPageInit(void);
	virtual void onPreCreate(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual void onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual SceInt32 onEvent(void *ev);

private:
	SceInt32 setRegKey(const char *elementId, SceInt32 val);
	SceInt32 loadRegKeys(void);

	paf::map<paf::string, AutoUpdateEntry> m_entries; /* +0x40 */
	bool m_pendingEnable;                             /* +0x4c */
	bool m_needReload;                                /* +0x4d */
};

PsnAutoUpdatePage::PsnAutoUpdatePage()
	: PsnPageHandlerBase(),
	  m_pendingEnable(false),
	  m_needReload(false)
{
}

PsnAutoUpdatePage::~PsnAutoUpdatePage()
{
	psnClearSubaccountFocus();
}

void PsnAutoUpdatePage::onPageInit(void)
{
	PsnPageHandlerBase::onPageInit();
}

SceInt32 PsnAutoUpdatePage::setRegKey(const char *elementId, SceInt32 val)
{
	paf::string key(elementId);
	m_entries[key].value = val;
	return sceRegMgrSetKeyInt("/CONFIG/NP2/AUTOUPDATE", m_entries[key].regKey, val);
}

SceInt32 PsnAutoUpdatePage::loadRegKeys(void)
{
	RegMgrKeyInfo keys[4];
	sce_paf_memset(keys, 0, sizeof(keys));
	m_entries.clear();

	for (SceInt32 i = 0; i < 4; ++i) {
		paf::string key(kElementNames[i]);
		m_entries[key].regKey = kRegKeys[i];
		keys[i].size = 16;
		keys[i].name = kRegKeys[i];
		keys[i].type = 0;
		keys[i].valueSize = 4;
		keys[i].value = 0;
	}

	SceInt32 ret = sceRegMgrGetKeys("/CONFIG/NP2/AUTOUPDATE", keys, 4);
	if (ret >= 0) {
		for (SceInt32 i = 0; i < 4; ++i) {
			paf::string key(kElementNames[i]);
			m_entries[key].value = keys[i].value;
		}
	}
	return ret;
}

void PsnAutoUpdatePage::onPreCreate(void)
{
	SceInt32 ret = loadRegKeys();
	if (ret == 0) {
		if (psnAccountManagerIsAutoUpdateAvailable() && m_pendingEnable) {
			ret = setRegKey("auto_update_enable", 1);
			m_pendingEnable = false;
			m_needReload = true;
		}
		if (ret == 0 && m_needReload)
			psnReloadPage();
	}
}

SceInt32 PsnAutoUpdatePage::onCheckVisible(const char *, bool *visible)
{
	if (psnIsAccountDataReady()) {
		m_needReload = false;
		*visible = true;
	} else {
		m_needReload = true;
		*visible = false;
	}
	return 0;
}

void PsnAutoUpdatePage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	paf::string key(elementId);
	if (m_entries.find(key) == m_entries.end())
		return;

	paf::IDParam cbId(0x86D6DE69u); /* menuitem_checkbox */
	paf::ui::CheckBox *checkBox = NULL;
	paf::ui::Widget *child = widget->FindChild(cbId, 0);
	if (child != NULL && child->IsInherit(paf::ui::CheckBox::TypeName()))
		checkBox = static_cast<paf::ui::CheckBox *>(child);

	bool enabled = false;
	if (psnAccountManagerIsAutoUpdateAvailable()) {
		paf::string enableKey("auto_update_enable");
		enabled = (m_entries[enableKey].value != 0);
	}

	if (checkBox != NULL) {
		if (sce_paf_strcmp(elementId, "auto_update_enable") == 0) {
			checkBox->SetCheck(enabled, -0.1f, false);
		} else {
			bool checked = (m_entries[key].value != 0);
			checkBox->SetCheck(checked, -0.1f, false);
		}
	}

	if (sce_paf_strcmp(elementId, "auto_update_enable") != 0) {
		if (enabled)
			UIManager::enableElement(elementId);
		else
			UIManager::disableElement(elementId);
	}

	paf::IDParam titleId(0x2FBCDEAEu); /* menuitem_title */
	paf::ui::Widget *titleWidget = widget->FindChild(titleId, 0);
	if (titleWidget != NULL) {
		paf::math::v4 size = *titleWidget->GetSize(0);
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 pos = titleWidget->GetPos(0, NULL, zero);
		size.set_x(540.0f);
		if (sce_paf_strcmp(elementId, "auto_update_enable") != 0) {
			if (checkBox != NULL) {
				paf::math::v4 cbPos = checkBox->GetPos(0, NULL, zero);
				cbPos.set_x(cbPos.extract_x() - 40.0f);
				checkBox->SetPos(cbPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
			size.set_x(size.extract_x() - 40.0f);
			paf::IDParam hintId(0xF0D5FAB6u); /* menuitem_hint */
			paf::ui::Widget *hint = widget->FindChild(hintId, 0);
			if (hint != NULL) {
				paf::math::v4 hintSize = *hint->GetSize(0);
				size.set_x(size.extract_x() - (hintSize.extract_x() + 8.0f));
			}
			pos.set_x(pos.extract_x() + 40.0f);
		}
		titleWidget->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		titleWidget->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
}

SceInt32 PsnAutoUpdatePage::onPress(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	paf::string key(elementId);
	if (m_entries.find(key) == m_entries.end())
		return 0;

	SceInt32 intVal = sce_paf_atoi(value);
	bool isEnableKey = (sce_paf_strcmp(elementId, "auto_update_enable") == 0);
	if (isEnableKey && intVal != 0 && !psnAccountManagerIsAutoUpdateAvailable()) {
		psnLaunchPsStore();
		if (widget != NULL && widget->IsInherit(paf::ui::CheckBox::TypeName()))
			static_cast<paf::ui::CheckBox *>(widget)->SetCheck(false, -0.1f, false);
		return static_cast<SceInt32>(0x8010084Cu);
	}

	SceInt32 ret = setRegKey(elementId, intVal);
	if (ret != 0)
		return ret;

	if (isEnableKey) {
		paf::string enableKey("auto_update_enable");
		bool on = (m_entries[enableKey].value != 0);
		for (SceInt32 i = 1; i < 4; ++i) {
			if (on)
				UIManager::enableElement(kElementNames[i]);
			else
				UIManager::disableElement(kElementNames[i]);
		}
	}
	return static_cast<SceInt32>(0x8010084Cu);
}

SceInt32 PsnAutoUpdatePage::onEvent(void *ev)
{
	SceInt32 code = static_cast<SceInt32>(reinterpret_cast<intptr_t>(ev));
	if (code > 6) {
		if (code <= 8)
			m_pendingEnable = true;
	} else if (code == 3) {
		m_pendingEnable = false;
	}
	return 0;
}

PsnPageHandlerBase *psnCreateAutoUpdatePage(void)
{
	return new PsnAutoUpdatePage();
}
