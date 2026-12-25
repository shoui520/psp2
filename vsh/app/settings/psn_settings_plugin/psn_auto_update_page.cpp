/*
 * SceSettings psn_settings_plugin — PsnAutoUpdatePage
 * (0x81076090..0x81076cd0 CEX).
 */
#include "psn_settings_internal.h"
#include "../common/widget_cast.h"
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
	virtual SceInt32 onPreCreate(void);
	virtual SceInt32 onCheckVisible(const char *elementId, bool *visible);
	virtual SceInt32 onPostCreate(const char *elementId, paf::ui::Widget *widget);
	virtual SceInt32 onPress(const char *elementId, const char *value, paf::ui::Widget *widget);
	virtual void onEvent(SceInt32 button);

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
	psnClosePlusDialog();
}

void PsnAutoUpdatePage::onPageInit(void)
{
	static const PsnInitStepFn kSteps[1] = {
		psnAccountManagerInitSession
	};
	initSteps(kSteps, 1);
}

SceInt32 PsnAutoUpdatePage::setRegKey(const char *elementId, SceInt32 val)
{
	m_entries[elementId].value = val;
	return sceRegMgrSetKeyInt("/CONFIG/NP2/AUTOUPDATE", m_entries[elementId].regKey, val);
}

SceInt32 PsnAutoUpdatePage::loadRegKeys(void)
{
	RegMgrKeyInfo keys[4];
	sce_paf_memset(keys, 0, sizeof(keys));
	m_entries.clear();

	for (SceInt32 i = 0; i < 4; ++i) {
		m_entries[kElementNames[i]].regKey = kRegKeys[i];
		keys[i].size = 16;
		keys[i].name = kRegKeys[i];
		keys[i].type = 0;
		keys[i].valueSize = 4;
		keys[i].value = 0;
	}

	SceInt32 ret = sceRegMgrGetKeys("/CONFIG/NP2/AUTOUPDATE", keys, 4);
	if (ret >= 0) {
		for (SceInt32 i = 0; i < 4; ++i) {
			m_entries[kElementNames[i]].value = keys[i].value;
		}
	}
	return ret;
}

SceInt32 PsnAutoUpdatePage::onPreCreate(void)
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
	return ret;
}

SceInt32 PsnAutoUpdatePage::onCheckVisible(const char *, bool *visible)
{
	if (isInitialized()) {
		m_needReload = false;
		*visible = true;
	} else {
		m_needReload = true;
		*visible = false;
	}
	return 0;
}

SceInt32 PsnAutoUpdatePage::onPostCreate(const char *elementId, paf::ui::Widget *widget)
{
	if (m_entries.find(elementId) == m_entries.end())
		return 0;

	paf::ui::CheckBox *checkBox = SETTINGS_WIDGET_CAST(paf::ui::CheckBox,
		widget->FindChild(paf::IDParam(0x86D6DE69u), 0)); /* menuitem_checkbox */

	bool enabled = psnAccountManagerIsAutoUpdateAvailable() == true &&
		       m_entries["auto_update_enable"].value != 0;

	if (checkBox != NULL) {
		if (sce_paf_strcmp(elementId, "auto_update_enable") == 0) {
			checkBox->SetCheck(enabled, -0.1f, false);
		} else {
			checkBox->SetCheck(m_entries[elementId].value > 0, -0.1f, false);
		}
	}

	if (sce_paf_strcmp(elementId, "auto_update_enable") != 0) {
		if (enabled)
			UIManager::enableElement(elementId);
		else
			UIManager::disableElement(elementId);
	}

	paf::ui::Widget *titleWidget =
		widget->FindChild(paf::IDParam(0x2FBCDEAEu), 0); /* menuitem_title */
	if (titleWidget != NULL) {
		paf::math::v4 size = *titleWidget->GetSize(0);
		paf::math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		paf::math::v4 pos = titleWidget->GetPos(0, NULL, zero);
		size.set_x(540.0f);
		if (sce_paf_strcmp(elementId, "auto_update_enable") != 0) {
			if (checkBox != NULL) {
				paf::math::v4 cbPos = checkBox->GetPos(0, NULL, zero);
				checkBox->SetPos(cbPos - paf::math::v4(40.0f, 0.0f, 0.0f, 0.0f), NULL, 0x10000, 0, 0.0f, NULL, NULL);
			}
			size = size - paf::math::v4(40.0f, 0.0f, 0.0f, 0.0f);
			paf::ui::Widget *hint =
				widget->FindChild(paf::IDParam(0xF0D5FAB6u), 0); /* menuitem_hint */
			if (hint != NULL) {
				size = size - paf::math::v4(hint->GetSize(0)->extract_x() + 8.0f, 0.0f, 0.0f, 0.0f);
			}
			pos = pos + paf::math::v4(40.0f, 0.0f, 0.0f, 0.0f);
		}
		titleWidget->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		titleWidget->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
	}
	return 0;
}

SceInt32 PsnAutoUpdatePage::onPress(const char *elementId, const char *value, paf::ui::Widget *widget)
{
	if (m_entries.find(elementId) == m_entries.end())
		return 0;

	SceInt32 intVal = sce_paf_atoi(value);
	bool isEnableKey = (sce_paf_strcmp(elementId, "auto_update_enable") == 0);
	if (isEnableKey && intVal > 0 && !psnAccountManagerIsAutoUpdateAvailable()) {
		openPlusDialog();
		if (widget != NULL && widget->IsInherit(paf::ui::CheckBox::TypeName()))
			static_cast<paf::ui::CheckBox *>(widget)->SetCheck(false, -0.1f, false);
		return static_cast<SceInt32>(0x8010084Cu);
	}

	SceInt32 ret = setRegKey(elementId, intVal);
	if (ret != 0)
		return ret;

	if (isEnableKey) {
		for (SceInt32 i = 1; i < 4; ++i) {
			if (m_entries["auto_update_enable"].value != 0)
				UIManager::enableElement(kElementNames[i]);
			else
				UIManager::disableElement(kElementNames[i]);
		}
	}
	return static_cast<SceInt32>(0x8010084Cu);
}

void PsnAutoUpdatePage::onEvent(SceInt32 button)
{
	switch (button) {
	case 7:
	case 8:
		m_pendingEnable = true;
		break;
	case 3:
		m_pendingEnable = false;
		break;
	default:
		break;
	}
}

PsnPageHandlerBase *psnCreateAutoUpdatePage(void)
{
	return new PsnAutoUpdatePage();
}
