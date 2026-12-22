/*
 * StartScreenConfirmPage & StartScreenPage (0x81115b60..0x811171ab).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <kernel/sysmodule.h>
#include <widget/core/event.h>
#include "theme_settings_plugin.h"

using namespace paf;

/* --------------------------------------------------------------------------
 * StartScreenConfirmPage (0x81115b60..0x811165d3)
 * -------------------------------------------------------------------------- */
StartScreenConfirmPage::StartScreenConfirmPage()
{
}

StartScreenConfirmPage::~StartScreenConfirmPage()
{
}

void StartScreenConfirmPage::OnStartPageTransition(const char *pageId, SceInt32 type,
						   ui::Scene *page)
{
	(void)pageId;
	if (type == 0) {
		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(1);
		common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();

		ui::Widget *title = page->FindChild(IDParam("", 0x857FDA14u), 0);
		if (title != NULL && title->IsInherit(ui::Text::TypeName())) {
			wstring str = item->GetTitle();
			title->SetString(str);
		}
	}
}

void StartScreenConfirmPage::OnPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 1)
		m_jobSlots.CancelAll();
}

SceInt32 StartScreenConfirmPage::OnPostCreate(const char *elementId, ui::Widget *widget)
{
	(void)elementId;
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(1);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());

	Plugin::TemplateOpenParam tplParam;
	m_plugin->TemplateOpen(widget, IDParam("", 0x01260F21u), tplParam);

	ui::Widget *plane = widget->FindChild(IDParam("", 0x9705E3E5u), 0);
	if (plane != NULL && plane->IsInherit(ui::Plane::TypeName())) {
		common::SharedPtr<job::JobItem> jobItem(
			new ThemeImageViewJob(m_plugin, plane,
					      base->GetStartPreviewPath(), base->GetId(), 1, 0));
		m_jobSlots.Enqueue(0, ThemeJobQueueManager::Instance()->GetQueue(1), jobItem);
	}

	ui::Widget *selectBtn = widget->FindChild(IDParam("", 0xD472D16Eu), 0);
	if (selectBtn != NULL && selectBtn->IsInherit(ui::Button::TypeName())) {
		if (prov->IsCurrentItem(base))
			static_cast<ui::Button *>(selectBtn)->Disable(false);
		selectBtn->AddEventListener(0x10000008,
					    new ui::EventCBListener(OnSelectButtonCb, this), true);
	}
	return 0;
}

void StartScreenConfirmPage::OnApplyStart()
{
	ThemeDialogManager::Instance()->OpenWaitDialog(m_plugin);
}

void StartScreenConfirmPage::OnApplyFinish(int result)
{
	ThemeDialogManager::Instance()->Close();
	UIManager::backToPage("setting_list_start_screen", false);

	if (result == 0) {
		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(1);
		common::SharedPtr<ThemeItemInterface> sel = prov->GetSelectedItem();
		prov->SetCurrentItem(sel);
	} else {
		wstring msg(m_plugin->GetString(IDParam("", 0xC51AA4A4u)));
		ThemeDialogManager::Instance()->OpenMessageDialog(m_plugin, result, msg, true,
								  NULL, NULL);
	}
}

void StartScreenConfirmPage::OnSelectButtonPressed()
{
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(1);
	common::SharedPtr<ThemeItemInterface> item = prov->GetSelectedItem();
	ThemeItemBase *base = static_cast<ThemeItemBase *>(item.get());
	base->ApplyStartScreen(this);
}

void StartScreenConfirmPage::OnSelectButtonCb(int32_t eventType, ui::Handler *handler,
					      ui::Event *event, void *userData)
{
	(void)handler;
	(void)event;
	if (userData != NULL && eventType == 0x10000008)
		static_cast<StartScreenConfirmPage *>(userData)->OnSelectButtonPressed();
}

/* --------------------------------------------------------------------------
 * StartScreenPage (0x811165d4..0x811171ab)
 * -------------------------------------------------------------------------- */
StartScreenPage::StartScreenPage()
	: m_fileList(NULL)
{
}

StartScreenPage::~StartScreenPage()
{
}

int StartScreenPage::OnInit(Plugin *plugin)
{
	ThemePageBase::OnInit(plugin);
	sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);
	return 0;
}

int StartScreenPage::OnExit(Plugin *plugin)
{
	sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DB_RECOVERY_UTILITY);
	ThemePageBase::OnExit(plugin);
	return 0;
}

void StartScreenPage::OnPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	ui::Widget *lv = page->FindChild(IDParam("list_view"), 0);
	if (lv != NULL) {
		lv->SetFocus(false);
		ScePafWidget_929C3278(lv);
	}

	if (type == 1) {
		intrusive_ptr<ui::filelist::CellSource> src = m_fileList->GetCellSource(0);
		ThemeListCellSource *themeSrc = static_cast<ThemeListCellSource *>(src.get());
		themeSrc->RequestRefreshCheckmarks();

		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(1);
		unsigned int photoIdx = prov->GetItemCount() - 2;
		ui::ListItem *row = m_fileList->GetListItem(0, 0);
		if (row != NULL) {
			intrusive_ptr<ui::filelist::Visualizer> vis =
				ui::filelist::GetVisualizer(row);
			if (vis.get() != NULL)
				static_cast<ThemeListVisualizer *>(vis.get())->LoadItemThumbnail(
					photoIdx);
		}
	}
}

void StartScreenPage::OnPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0) {
		intrusive_ptr<ui::filelist::CellSource> src = m_fileList->GetCellSource(0);
		static_cast<ThemeListCellSource *>(src.get())->RequestHideCheckmarks();
	} else if (type == 1) {
		m_fileList = NULL;
	}
}

SceInt32 StartScreenPage::OnPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "user_custom_start_screen") == 0) {
		Plugin::TemplateOpenParam tplParam;
		m_plugin->TemplateOpen(widget, IDParam("", 0x583D576Au), tplParam);

		ui::Widget *fl = widget->FindChild(IDParam("", 0x0AB3C5B5u), 0);
		if (fl != NULL && fl->IsInherit(ui::FileList::TypeName()))
			m_fileList = static_cast<ui::FileList *>(fl);
		else
			m_fileList = NULL;

		math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
		math::v4 pos = m_fileList->GetPos(0, NULL, zero);
		pos.set_y(-98.0f);
		m_fileList->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);

		intrusive_ptr<filelist::BasicSegmentSource> segSrc(
			new filelist::BasicSegmentSource());
		common::SharedPtr<ThemeCellObserverHolder> obsHolder(
			new ThemeCellObserverHolder(this));
		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(1);
		intrusive_ptr<ui::filelist::CellSource> cellSrc(
			new ThemeListCellSource(obsHolder, prov, m_plugin));

		ui::filelist::SegmentListAccessor::OptionParam segParam;
		sce_paf_memset(&segParam, 0, sizeof(segParam));
		segParam.m_layout_type = (ui::ListView::LayoutType)1;
		segSrc->InsertSegment(0, cellSrc, segParam);

		m_fileList->SetSegmentSource(
			intrusive_ptr<ui::filelist::SegmentSource>(segSrc.get()));
		m_fileList->AddEventListener(0x00100008,
					     new ui::EventCBListener(OnFirstFocusCb, this), true);
	}
	return 0;
}

void StartScreenPage::OnItemSelected()
{
	UIManager::open("theme_settings.xml", "setting_list_start_screen_confirm", 0);
}

void StartScreenPage::OnApplyStart()
{
	ThemeDialogManager::Instance()->OpenWaitDialog(m_plugin);
}

void StartScreenPage::OnApplyFinish(int result)
{
	ThemeDialogManager::Instance()->Close();

	if (result == 0) {
		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(1);
		common::SharedPtr<ThemeItemInterface> sel = prov->GetSelectedItem();
		prov->SetCurrentItem(sel);

		intrusive_ptr<ui::filelist::CellSource> src = m_fileList->GetCellSource(0);
		static_cast<ThemeListCellSource *>(src.get())->RequestRefreshCheckmarks();

		unsigned int photoIdx = prov->GetItemCount() - 2;
		ui::ListItem *row = m_fileList->GetListItem(0, 0);
		if (row != NULL) {
			intrusive_ptr<ui::filelist::Visualizer> vis =
				ui::filelist::GetVisualizer(row);
			if (vis.get() != NULL)
				static_cast<ThemeListVisualizer *>(vis.get())->LoadItemThumbnail(
					photoIdx);
		}
		return;
	}

	uint32_t msgId = 0xC51AA4A4u; /* msg_error_occurred */
	bool isError = true;
	if (result == (int)0x80103511) {
		msgId = 0x37B4D36Au; /* msg_error_unsupported_file */
		isError = false;
	} else if (result == (int)0x80103512) {
		msgId = 0xC8FAD0B6u; /* msg_error_file_corrupted */
		isError = false;
	} else if (result == (int)0x80103513) {
		msgId = 0x07E31811u; /* msg_error_low_system_memory */
		isError = false;
	}

	wstring msg(m_plugin->GetString(IDParam("", msgId)));
	ThemeDialogManager::Instance()->OpenMessageDialog(m_plugin, result, msg, isError,
							  NULL, NULL);
}

void StartScreenPage::OnFirstFocus(ui::Widget *fileList)
{
	ui::ListView *lv = static_cast<ui::ListView *>(fileList);
	ui::ListItem *row = lv->GetListItem(0, 0);
	if (row != NULL) {
		ui::Widget *group = row->FindChild(IDParam("", 0xE2EA6194u), 0);
		if (group != NULL) {
			ui::Widget *btn = group->FindChild(IDParam("", 0xE5F00D8Cu), 0);
			if (btn != NULL)
				btn->SetFocus(false);
		}
	}
	fileList->DeleteEventCallback(0x00100008, OnFirstFocusCb, this);
}

void StartScreenPage::OnFirstFocusCb(int32_t eventType, ui::Handler *handler,
				     ui::Event *event, void *userData)
{
	(void)event;
	if (userData != NULL && eventType == 0x00100008)
		static_cast<StartScreenPage *>(userData)->OnFirstFocus(
			static_cast<ui::Widget *>(handler));
}
