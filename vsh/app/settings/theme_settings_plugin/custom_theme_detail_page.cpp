/*
 * CustomThemeDetailPage (0x8110ee5c..0x81111124).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <system/system.h>
#include <widget/core/event.h>
#include <vsh/app/shell/popup_list.h>
#include "theme_settings_plugin.h"

using namespace paf;

static math::v4 s_optionButtonColor(0.0f, 0.82352942f, 0.039215688f, 0.94999999f);

CustomThemeDetailPage::CustomThemeDetailPage()
	: m_scene(NULL)
{
}

CustomThemeDetailPage::~CustomThemeDetailPage()
{
}

void CustomThemeDetailPage::OnStartPageTransition(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	if (type == 0) {
		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
		common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();

		ui::Widget *title = page->FindChild(IDParam("", 0x857FDA14u), 0);
		if (title != NULL && title->IsInherit(ui::Text::TypeName())) {
			wstring str = item->GetTitle();
			title->SetString(str);
		}
		m_scene = page;
	}
}

void CustomThemeDetailPage::OnPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)type;
	ui::Widget *optBtn = page->FindChild(IDParam("", 0x95110B01u), 0);
	if (optBtn != NULL && optBtn->IsInherit(ui::CornerButton::TypeName()))
		optBtn->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
}

void CustomThemeDetailPage::OnPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	if (type == 0) {
		ui::Widget *optBtn = page->FindChild(IDParam("", 0x95110B01u), 0);
		if (optBtn != NULL && optBtn->IsInherit(ui::CornerButton::TypeName()))
			optBtn->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
	} else if (type == 1) {
		m_jobSlots.CancelAll();
	}
}

SceInt32 CustomThemeDetailPage::OnPostCreate(const char *elementId, ui::Widget *widget)
{
	(void)elementId;
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());

	Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(widget, IDParam("", 0x0CF82630u), tplParam);

	ui::Widget *homePlane = widget->FindChild(IDParam("", 0x175B6886u), 0);
	if (homePlane != NULL && homePlane->IsInherit(ui::Plane::TypeName())) {
		common::SharedPtr<job::JobItem> jobItem(
			new ThemeImageViewJob(m_plugin, homePlane,
					      base->GetHomePreviewPath(), base->GetId(), 1, 0));
		m_jobSlots.Enqueue(0, ThemeJobQueueManager::Instance()->GetQueue(1), jobItem);
	}

	ui::Widget *startPlane = widget->FindChild(IDParam("", 0xE5F9448Eu), 0);
	if (startPlane != NULL && startPlane->IsInherit(ui::Plane::TypeName())) {
		if (system::Model::GetType() == 1) {
			startPlane->Hide(0.0f, 0.0f);
		} else {
			common::SharedPtr<job::JobItem> jobItem(
				new ThemeImageViewJob(m_plugin, startPlane,
						      base->GetStartPreviewPath(), base->GetId(),
						      1, 0));
			m_jobSlots.Enqueue(1, ThemeJobQueueManager::Instance()->GetQueue(1),
					   jobItem);
		}
	}

	ui::Widget *selectBtn = widget->FindChild(IDParam("", 0x67198B0Eu), 0);
	if (selectBtn != NULL && selectBtn->IsInherit(ui::Button::TypeName())) {
		if (prov->IsCurrentItem(base)) {
			ui::Button *btn = static_cast<ui::Button *>(selectBtn);
			btn->Disable(false);
		}
		selectBtn->AddEventListener(0x10000008,
					    new ui::EventCBListener(OnSelectButtonCb, this), true);
	}

	if ((base->GetOptionFlags() & 0x80000000u) == 0) {
		Plugin::TemplateOpenParam optTplParam;
		m_plugin->TemplateOpen(m_scene, IDParam("", 0x2EF44D83u), optTplParam);

		ui::Widget *optBtn = m_scene->FindChild(IDParam("", 0x95110B01u), 0);
		if (optBtn != NULL && optBtn->IsInherit(ui::CornerButton::TypeName())) {
			graph::DrawObj *drawObj = optBtn->GetDrawObj(0);
			if (drawObj != NULL)
				drawObj->SetColor(s_optionButtonColor);
			optBtn->AddEventListener(0x10000008,
						 new ui::EventCBListener(OnOptionButtonCb, this),
						 true);
		}
	}
	return 0;
}

void CustomThemeDetailPage::OnApplyStart()
{
	ThemeDialogManager::Instance()->OpenWaitDialog(m_plugin);
}

void CustomThemeDetailPage::OnApplyFinish(int result)
{
	ThemeDialogManager::Instance()->Close();
	UIManager::backToPage("setting_list_custom_themes", false);

	if (result == 0) {
		CustomThemeProvider *prov =
			static_cast<CustomThemeProvider *>(ThemeModel::Instance()->GetProvider(0));
		common::SharedPtr<ThemeItemInterface> sel = prov->GetSelectedItem();
		prov->SetCurrentItem(sel);

		ThemeInfoProviderBase *startProv = ThemeModel::Instance()->GetProvider(1);
		startProv->SetCurrentItem(prov->GetSelectedItem());

		ThemeWallpaperState::Instance()->SetValues(0, 0, 0);

		if (prov->HasTempTheme()) {
			prov->RemoveTempTheme();
			CustomThemesPage *listPage = static_cast<CustomThemesPage *>(
				ThemeSettingsPlugin::Instance()->GetActivePage());
			listPage->ReloadFileList();
		}
		return;
	}

	uint32_t msgId = 0xC51AA4A4u; /* msg_error_occurred */
	switch (result) {
	case (int)0x80870006:
	case (int)0x80870007:
	case (int)0x80870009:
		msgId = 0xBB3E6D51u;
		break;
	case (int)0x80870008:
		msgId = 0x72D8731Du;
		break;
	case (int)0x80800004:
	case (int)0x80800010:
	case (int)0x80870003:
	case (int)0x80870004:
	case (int)0x80870005:
		msgId = 0xE7A0E5B6u; /* msg_copyright_protection_information_invalid */
		break;
	default:
		break;
	}

	wstring msg(m_plugin->GetString(IDParam("", msgId)));
	ThemeDialogManager::Instance()->OpenMessageDialog(m_plugin, result, msg, true, NULL, NULL);
}

void CustomThemeDetailPage::OnDeleteStart()
{
	ThemeDialogManager::Instance()->OpenWaitDialog(m_plugin);
}

void CustomThemeDetailPage::OnDeleteFinish(int result)
{
	ThemeDialogManager::Instance()->Close();
	UIManager::backToPage("setting_list_custom_themes", false);

	if (result != 0) {
		wstring msg(m_plugin->GetString(IDParam("", 0xC51AA4A4u)));
		ThemeDialogManager::Instance()->OpenMessageDialog(m_plugin, result, msg, true,
								  NULL, NULL);
		return;
	}

	CustomThemeProvider *prov =
		static_cast<CustomThemeProvider *>(ThemeModel::Instance()->GetProvider(0));
	common::SharedPtr<ThemeItemInterface> sel = prov->GetSelectedItem();
	if (prov->IsCurrentItem(sel.get())) {
		ThemeInfoProviderBase *startProv = ThemeModel::Instance()->GetProvider(1);
		if (prov->HasPreinstalledTheme()) {
			common::SharedPtr<ThemeItemInterface> pre = prov->GetPreinstalledItem();
			prov->SetCurrentItem(pre);
			startProv->SetCurrentItem(prov->GetCurrentItem());
		} else {
			common::SharedPtr<ThemeItemInterface> def = prov->GetDefaultItem();
			prov->SetCurrentItem(def);
			startProv->SetCurrentItem(prov->GetCurrentItem());
			ThemeWallpaperState::Instance()->SetValues(0, 0, 0);
		}
	}

	prov->RemoveThemeId(prov->GetSelectedItem()->GetId());

	CustomThemesPage *listPage = static_cast<CustomThemesPage *>(
		ThemeSettingsPlugin::Instance()->GetActivePage());
	listPage->ReloadFileList();
}

void CustomThemeDetailPage::OnSelectButtonPressed()
{
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	item->Apply(this);
}

void CustomThemeDetailPage::OnSelectButtonCb(int32_t eventType, ui::Handler *handler,
					     ui::Event *event, void *userData)
{
	(void)handler;
	(void)event;
	if (userData != NULL && eventType == 0x10000008)
		static_cast<CustomThemeDetailPage *>(userData)->OnSelectButtonPressed();
}

void CustomThemeDetailPage::OnOptionButtonPressed(ui::Widget *optBtn)
{
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());
	if (base == NULL)
		return;

	vector<wstring> labels;
	unsigned int flags = base->GetOptionFlags();
	if ((flags & 1) != 0)
		labels.push_back(wstring(m_plugin->GetString(IDParam("", 0x87A898A2u))));
	if ((flags & 2) != 0)
		labels.push_back(wstring(m_plugin->GetString(IDParam("", 0xF1811D32u))));

	ShellPopupListParam param(0, m_plugin);
	param.anchor = optBtn;
	math::v4 btnSize = *optBtn->GetSize(0);
	param.anchorOffset[0] = 100.0f - (btnSize.extract_x() * 0.5f);
	param.SetCloseCallback(OnOptionMenuClosedCb, this);
	param.texts = labels;
	shellPopupListOpen(&param, 0, 0);
}

void CustomThemeDetailPage::OnOptionButtonCb(int32_t eventType, ui::Handler *handler,
					     ui::Event *event, void *userData)
{
	(void)event;
	if (userData != NULL && eventType == 0x10000008)
		static_cast<CustomThemeDetailPage *>(userData)->OnOptionButtonPressed(
			static_cast<ui::Widget *>(handler));
}

void CustomThemeDetailPage::OnOptionMenuClosed(int selectedIndex)
{
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());
	if (base == NULL)
		return;

	int action = base->GetOptionActionAt((unsigned int)selectedIndex);
	if (action == 0) {
		UIManager::open("theme_settings.xml", "setting_list_custom_theme_information", 0);
	} else if (action == 1) {
		_Z9lockInputPi(SceSystemSettingsCore_5666E5C5());
		common::SharedPtr<job::JobItem> jobItem(
			new ThemeImageViewJob(m_plugin, base->GetPackageImagePath(),
					      base->GetId(), 0, OnDeletePreviewLoadedCb, this));
		m_jobSlots.Enqueue(2, ThemeJobQueueManager::Instance()->GetQueue(1), jobItem);
	}
}

void CustomThemeDetailPage::OnOptionMenuClosedCb(int selectedIndex, void *userData)
{
	if (userData != NULL)
		static_cast<CustomThemeDetailPage *>(userData)->OnOptionMenuClosed(selectedIndex);
}

void CustomThemeDetailPage::OnDeletePreviewLoaded(intrusive_ptr<graph::Surface> &surf)
{
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	if (item.get() == NULL)
		return;

	wstring title = item->GetTitle();
	wstring msg(m_plugin->GetString(IDParam("", 0xF45047E9u)));
	ThemeDialogManager::Instance()->OpenThemePreviewDialog(
		m_plugin, surf, title, msg, OnDeleteDialogResultCb, this);
	_Z11unlockInputPi(SceSystemSettingsCore_5666E5C5());
}

void CustomThemeDetailPage::OnDeletePreviewLoadedCb(intrusive_ptr<graph::Surface> &surf,
						    void *userData)
{
	if (userData != NULL)
		static_cast<CustomThemeDetailPage *>(userData)->OnDeletePreviewLoaded(surf);
}

void CustomThemeDetailPage::OnDeleteDialogResult(int result, int eventType)
{
	(void)result;
	ThemeDialogManager::Instance()->Close();
	if (eventType == 2) {
		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
		common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
		ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());
		if (base != NULL)
			base->Delete(this);
	}
}

void CustomThemeDetailPage::OnDeleteDialogResultCb(int result, int eventType, void *userData)
{
	if (userData != NULL)
		static_cast<CustomThemeDetailPage *>(userData)->OnDeleteDialogResult(
			result, eventType);
}
