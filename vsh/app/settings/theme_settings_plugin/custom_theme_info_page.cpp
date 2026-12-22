/*
 * CustomThemeInfoPage (0x81111124..0x811122aa).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <system/system.h>
#include "theme_settings_plugin.h"

using namespace paf;

CustomThemeInfoPage::CustomThemeInfoPage()
{
}

CustomThemeInfoPage::~CustomThemeInfoPage()
{
}

void CustomThemeInfoPage::OnStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();

	ui::Widget *title = page->FindChild(IDParam("", 0x857FDA14u), 0);
	if (title != NULL && title->IsInherit(ui::Text::TypeName())) {
		wstring str = item->GetTitle();
		title->SetString(str);
	}
}

void CustomThemeInfoPage::OnPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 1)
		m_jobSlots.CancelAll();
}

SceInt32 CustomThemeInfoPage::OnCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());
	unsigned int flags = base->GetInfoFlags();

	if (sce_paf_strcmp(elementId, "label_custom_theme_information_name") == 0) {
		if ((flags & 1) == 0)
			*visible = false;
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_provider") == 0) {
		if ((flags & 2) == 0)
			*visible = false;
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_updated") == 0) {
		if ((flags & 4) == 0)
			*visible = false;
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_size") == 0) {
		if ((flags & 8) == 0)
			*visible = false;
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_version") == 0) {
		if ((flags & 0x10) == 0)
			*visible = false;
	}
	return 0;
}

SceInt32 CustomThemeInfoPage::OnPreCreate(const char *elementId, Element *element)
{
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());

	if (sce_paf_strcmp(elementId, "label_custom_theme_information_name") == 0) {
		wstring val = base->GetTitle();
		string utf8;
		common::Utf16ToUtf8(val, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_provider") == 0) {
		wstring val = base->GetProviderText();
		string utf8;
		common::Utf16ToUtf8(val, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_updated") == 0) {
		wstring val = base->GetUpdatedText();
		string utf8;
		common::Utf16ToUtf8(val, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_size") == 0) {
		wstring val = base->GetSizeText();
		string utf8;
		common::Utf16ToUtf8(val, &utf8);
		SceAppSettings_736A13B1(element, utf8.c_str());
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_version") == 0) {
		string val = base->GetVersionText();
		SceAppSettings_736A13B1(element, val.c_str());
	}
	return 0;
}

SceInt32 CustomThemeInfoPage::OnPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "user_custom_custom_theme_information") == 0) {
		Plugin::TemplateOpenParam tplParam;
		m_plugin->TemplateOpen(widget, IDParam("", 0xB87C7A2Cu), tplParam);

		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
		common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
		ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());

		ui::Widget *homePlane = widget->FindChild(IDParam("", 0x056F2FB8u), 0);
		if (homePlane != NULL && homePlane->IsInherit(ui::Plane::TypeName())) {
			common::SharedPtr<job::JobItem> jobItem(
				new ThemeImageViewJob(m_plugin, homePlane,
						      base->GetHomePreviewPath(), base->GetId(),
						      1, 0));
			m_jobSlots.Enqueue(0, ThemeJobQueueManager::Instance()->GetQueue(1), jobItem);
		}

		ui::Widget *startPlane = widget->FindChild(IDParam("", 0xEEA9D781u), 0);
		if (startPlane != NULL && startPlane->IsInherit(ui::Plane::TypeName())) {
			if (system::Model::GetType() == 1) {
				startPlane->Hide(0.0f, 0.0f);
			} else {
				common::SharedPtr<job::JobItem> jobItem(
					new ThemeImageViewJob(m_plugin, startPlane,
							      base->GetStartPreviewPath(),
							      base->GetId(), 1, 0));
				m_jobSlots.Enqueue(1, ThemeJobQueueManager::Instance()->GetQueue(1),
						   jobItem);
			}
		}
	} else if (sce_paf_strcmp(elementId, "label_custom_theme_information_name") == 0 ||
		   sce_paf_strcmp(elementId, "label_custom_theme_information_provider") == 0 ||
		   sce_paf_strcmp(elementId, "label_custom_theme_information_updated") == 0 ||
		   sce_paf_strcmp(elementId, "label_custom_theme_information_size") == 0 ||
		   sce_paf_strcmp(elementId, "label_custom_theme_information_version") == 0) {
		ui::Widget *title = widget->FindChild(IDParam("menuitem_title"), 0);
		if (title != NULL && title->IsInherit(ui::Text::TypeName())) {
			math::v4 size = *title->GetSize(0);
			size.set_x(272.0f);
			title->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		} else {
			title = NULL;
		}

		ui::Widget *val = widget->FindChild(IDParam("menuitem_value"), 0);
		if (val != NULL && val->IsInherit(ui::Text::TypeName())) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 pos = val->GetPos(0, NULL, zero);
			pos.set_x(-108.0f);
			val->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

			math::v4 size = *val->GetSize(0);
			size.set_x(488.0f);
			val->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}

		if ((ScePafMisc_C51EF81D() & 1) != 0) {
			Locale locale = Framework::Instance()->GetLocale();
			if ((locale == 12 || locale == 16) &&
			    sce_paf_strcmp(elementId, "label_custom_theme_information_provider") == 0 &&
			    title != NULL) {
				ui::Text *t = static_cast<ui::Text *>(title);
				t->SetStyleAttribute((graph::TextStyleAttribute)14, 0, 0, false);
				t->SetLayoutAttribute((graph::TextLayoutAttribute)18, false);
			}
		}
	}
	return 0;
}
