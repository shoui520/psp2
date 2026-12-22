/*
 * ThemeMainPage & HomeScreenPage (0x8110e624..0x8110ee5c, 0x81112f04..0x8111353c).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <system/system.h>
#include <widget/core/event.h>
#include "theme_settings_plugin.h"

using namespace paf;

/* --------------------------------------------------------------------------
 * ThemeMainPage (0x8110e624..0x8110ee5c)
 * -------------------------------------------------------------------------- */
ThemeMainPage::ThemeMainPage()
	: m_customThemeValueText(NULL)
{
}

ThemeMainPage::~ThemeMainPage()
{
}

void ThemeMainPage::RefreshCurrentThemeName()
{
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetCurrentItem();
	wstring title = item->GetTitle();
	m_customThemeValueText->SetString(title);
}

void ThemeMainPage::OnPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	(void)page;
	RefreshCurrentThemeName();
}

void ThemeMainPage::OnPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0) {
		wstring empty(L"");
		m_customThemeValueText->SetString(empty);
	}
}

SceInt32 ThemeMainPage::OnCheckVisible(const char *elementId, bool *visible)
{
	*visible = true;
	if (sce_paf_strcmp(elementId, "setting_list_start_screen") == 0 &&
	    system::Model::GetType() == 1) {
		*visible = false;
	}
	return 0;
}

void ThemeMainPage::AdjustMenuItemTitleLayout(const string &itemId)
{
	Plugin *plugin = Plugin::Find("theme_settings_plugin");
	ui::Scene *root = plugin->PageRoot(IDParam("theme_settings"));
	if (root == NULL)
		return;

	ui::Widget *item = root->FindChild(IDParam(itemId), 0);
	if (item == NULL)
		return;

	ui::Widget *title = item->FindChild(IDParam("", 0x2FBCDEAEu), 0);
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 pos = title->GetPos(0, NULL, zero);
	float deltaX = pos.extract_x() - (-240.0f);
	math::v4 newPos(-240.0f, pos.extract_y(), pos.extract_z(), 0.0f);
	title->SetPos(newPos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

	math::v4 size = *title->GetSize(0);
	math::v4 newSize(size.extract_x() + deltaX, size.extract_y(), size.extract_z(), 0.0f);
	title->SetSize(newSize, NULL, 0x10004, 0, 0.0f, NULL, NULL);
}

SceInt32 ThemeMainPage::OnPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "setting_list_start_screen") == 0 ||
	    sce_paf_strcmp(elementId, "setting_list_home_screen") == 0) {
		AdjustMenuItemTitleLayout(string(elementId));
		ui::Widget *tri = widget->FindChild(IDParam("", 0xDD31503Bu), 0);
		if (tri != NULL)
			ScePafWidget_FF5BC957(tri, NULL, 2, 0.0f, NULL);
	} else if (sce_paf_strcmp(elementId, "setting_list_custom_themes") == 0) {
		ui::Widget *title = widget->FindChild(IDParam("", 0x2FBCDEAEu), 0);
		if (title != NULL) {
			math::v4 size = *title->GetSize(0);
			size.set_x(306.0f);
			title->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
		}

		ui::Widget *val = widget->FindChild(IDParam("", 0x4C5DFE96u), 0);
		if (val != NULL && val->IsInherit(ui::Text::TypeName()))
			m_customThemeValueText = static_cast<ui::Text *>(val);
		else
			m_customThemeValueText = NULL;

		if (m_customThemeValueText != NULL) {
			math::v4 size = *m_customThemeValueText->GetSize(0);
			size.set_x(264.0f);
			m_customThemeValueText->SetSize(size, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			m_customThemeValueText->SetLayoutAttribute(
				(graph::TextLayoutAttribute)13, true);
			m_customThemeValueText->SetLayoutAttribute(
				(graph::TextLayoutAttribute)3, 2);
			m_customThemeValueText->SetLayoutAttribute(
				(graph::TextLayoutAttribute)5, 0.0f);
			m_customThemeValueText->SetLayoutAttribute(
				(graph::TextLayoutAttribute)2, 0);
		}
	}
	return 0;
}

void ThemeMainPage::OnTerm(SceInt32 *event)
{
	if (*event == 0x10000003) {
		StartScreenProvider *prov =
			static_cast<StartScreenProvider *>(ThemeModel::Instance()->GetProvider(1));
		prov->RequestUpdate(NULL, NULL);
	}
}

/* --------------------------------------------------------------------------
 * HomeScreenPage (0x81112f04..0x8111353c)
 * -------------------------------------------------------------------------- */
HomeScreenPage::HomeScreenPage()
{
}

HomeScreenPage::~HomeScreenPage()
{
}

SceInt32 HomeScreenPage::OnPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "user_custom_home_screen") == 0) {
		Plugin::TemplateOpenParam tplParam;
		m_plugin->TemplateOpen(widget, IDParam("", 0xD7E925AEu), tplParam);

		ui::Widget *btn = widget->FindChild(IDParam("", 0xEE106CB3u), 0);
		if (btn != NULL && btn->IsInherit(ui::Button::TypeName())) {
			btn->AddEventListener(0x10000008,
					      new ui::EventCBListener(OnButtonPressedCb, this), true);
		}

		ui::Widget *text = widget->FindChild(IDParam("", 0xC11E2E85u), 0);
		if (text != NULL && text->IsInherit(ui::Text::TypeName())) {
			text->AddEventListener(0x00100004,
					       new ui::EventCBListener(OnTextLayoutCb, this), true);
		}
	}
	return 0;
}

void HomeScreenPage::OnButtonPressedCb(int32_t eventType, ui::Handler *handler,
				       ui::Event *event, void *userData)
{
	(void)handler;
	(void)event;
	if (userData != NULL && eventType == 0x10000008)
		SceShellUtil_71C21A8C();
}

void HomeScreenPage::AdjustTextLayout(ui::Widget *textWidget)
{
	uint32_t lineCount = 0;
	static_cast<ui::Text *>(textWidget)->GetLineCount(lineCount);
	if (lineCount >= 3) {
		ui::Widget *group = textWidget->FindChild(IDParam("", 0xB4937E96u), 0);
		if (group != NULL) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 pos = group->GetPos(0, NULL, zero);
			pos.set_y(-33.0f);
			group->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
		ui::Widget *btn = group->FindChild(IDParam("", 0xEE106CB3u), 0);
		if (btn != NULL) {
			math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
			math::v4 pos = btn->GetPos(0, NULL, zero);
			pos.set_y(-25.0f);
			btn->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
		}
	}
	textWidget->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
}

void HomeScreenPage::OnTextLayoutCb(int32_t eventType, ui::Handler *handler,
				    ui::Event *event, void *userData)
{
	(void)event;
	if (userData != NULL && eventType == 0x00100004)
		static_cast<HomeScreenPage *>(userData)->AdjustTextLayout(
			static_cast<ui::Widget *>(handler));
}
