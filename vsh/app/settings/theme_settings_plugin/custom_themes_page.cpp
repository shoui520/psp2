/*
 * CustomThemesPage, ThemeListCellSource & ThemeListVisualizer (0x81117228..0x8111975f).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <std/math.h>
#include <widget/core/event.h>
#include "theme_settings_plugin.h"

using namespace paf;

namespace {

class InitializeThemeInfoJob : public job::JobItem {
public:
	InitializeThemeInfoJob(CustomThemesPage *page)
		: job::JobItem("SceCustomSettingsInitializeThemeInfoJob", NULL),
		  m_page(page)
	{
	}

	virtual ~InitializeThemeInfoJob() {}

	virtual int Run()
	{
		CustomThemeProvider *prov =
			static_cast<CustomThemeProvider *>(ThemeModel::Instance()->GetProvider(0));
		return prov->ReloadList(true);
	}

	virtual void Finish(int result)
	{
		m_page->OnThemeInfoInitialized(result);
	}

	CustomThemesPage *m_page;
};

} /* namespace */

/* --------------------------------------------------------------------------
 * CustomThemesPage (0x81117228..0x811181ef)
 * -------------------------------------------------------------------------- */
CustomThemesPage::CustomThemesPage()
	: m_fileList(NULL),
	  m_savedCellIndex(0),
	  m_savedGroupHash(0),
	  m_focusedCellIndex(0),
	  m_focusedSubIndex(0),
	  m_needResetFocus(false)
{
}

CustomThemesPage::~CustomThemesPage()
{
}

int CustomThemesPage::OnInit(Plugin *plugin)
{
	ThemePageBase::OnInit(plugin);
	ThemeNsxAccessor::Instance()->SetCallback(OnStoreLinkUpdatedCb, this);
	ThemeNsxAccessor::Instance()->SetNetMode(false);
	ThemeNsxAccessor::Instance()->RequestFetch();
	return 0;
}

int CustomThemesPage::OnExit(Plugin *plugin)
{
	ThemeNsxAccessor::Instance()->SetCallback(NULL, NULL);
	ThemeNsxAccessor::Instance()->SetNetMode(true);
	ThemePageBase::OnExit(plugin);
	return 0;
}

void CustomThemesPage::OnPageActivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	ui::Widget *lv = page->FindChild(IDParam("list_view"), 0);
	if (lv != NULL) {
		lv->SetFocus(false);
		ScePafWidget_929C3278(lv);
	}

	if (type == 1) {
		intrusive_ptr<ui::filelist::CellSource> src = m_fileList->GetCellSource(0);
		static_cast<ThemeListCellSource *>(src.get())->RequestRefreshCheckmarks();
	}
}

void CustomThemesPage::OnPageDeactivate(const char *pageId, SceInt32 type, ui::Scene *page)
{
	(void)pageId;
	(void)page;
	if (type == 0) {
		intrusive_ptr<ui::filelist::CellSource> src = m_fileList->GetCellSource(0);
		static_cast<ThemeListCellSource *>(src.get())->RequestHideCheckmarks();
	} else if (type == 1) {
		m_fileList = NULL;
		m_focusedCellIndex = 0;
		m_focusedSubIndex = 0;
	}
}

void CustomThemesPage::UpdateListPosition(unsigned int rowCount)
{
	math::v4 zero(0.0f, 0.0f, 0.0f, 0.0f);
	math::v4 pos = m_fileList->GetPos(0, NULL, zero);
	pos.set_y(rowCount == 1 ? -98.0f : 0.0f);
	m_fileList->SetPos(pos, NULL, 0x10000, 0, 0.0f, NULL, NULL);
}

SceInt32 CustomThemesPage::OnPostCreate(const char *elementId, ui::Widget *widget)
{
	if (sce_paf_strcmp(elementId, "user_custom_custom_themes") == 0) {
		Plugin::TemplateOpenParam tplParam;
		m_plugin->TemplateOpen(widget, IDParam("", 0x583D576Au), tplParam);

		ui::Widget *fl = widget->FindChild(IDParam("", 0x0AB3C5B5u), 0);
		if (fl != NULL && fl->IsInherit(ui::FileList::TypeName()))
			m_fileList = static_cast<ui::FileList *>(fl);
		else
			m_fileList = NULL;

		ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
		unsigned int rows = (unsigned int)sce_paf_ceilf((float)prov->GetItemCount() / 3.0f);
		UpdateListPosition(rows);

		intrusive_ptr<filelist::BasicSegmentSource> segSrc(
			new filelist::BasicSegmentSource());
		common::SharedPtr<ThemeCellObserverHolder> obsHolder(
			new ThemeCellObserverHolder(this));
		intrusive_ptr<ui::filelist::CellSource> cellSrc(
			new ThemeListCellSource(obsHolder, prov, m_plugin));

		ui::filelist::SegmentListAccessor::OptionParam segParam;
		sce_paf_memset(&segParam, 0, sizeof(segParam));
		segParam.m_layout_type = (ui::ListView::LayoutType)1;
		segSrc->InsertSegment(0, cellSrc, segParam);

		m_fileList->SetSegmentSource(
			intrusive_ptr<ui::filelist::SegmentSource>(segSrc.get()));
		m_savedCellIndex = 0;
		m_savedGroupHash = 0xE2EA6194u;
		m_fileList->AddEventListener(0x00100008,
					     new ui::EventCBListener(OnRestoreFocusCb, this), true);
	}
	return 0;
}

void CustomThemesPage::EnqueueInitializeThemeInfoJob()
{
	common::SharedPtr<job::JobItem> item(new InitializeThemeInfoJob(this));
	ThemeJobQueueManager::Instance()->GetQueue(1)->Enqueue(item);
}

void CustomThemesPage::OnTerm(SceInt32 *event)
{
	if (*event == 0x10000003) {
		_Z9lockInputPi(SceSystemSettingsCore_5666E5C5());
		ThemeJobQueueManager::Instance()->GetQueue(0)->CancelAllItems();
		ThemeJobQueueManager::Instance()->GetQueue(1)->CancelAllItems();

		if (m_fileList != NULL) {
			ui::Widget *focused = ui::GetRootFocus(m_fileList);
			if (focused != NULL) {
				ui::Widget *parent = focused->m_parent;
				if (parent != NULL) {
					ui::Widget *group = parent->m_parent;
					if (group != NULL) {
						ui::Widget *row = group->m_parent;
						if (row != NULL) {
							ui::Widget *listItem = row->m_parent;
							if (listItem != NULL &&
							    listItem->IsInherit(
								    ui::ListItem::TypeName())) {
								m_savedCellIndex =
									static_cast<ui::ListItem *>(
										listItem)
										->GetCellIndex();
								m_savedGroupHash =
									group->m_name.GetIDHash();
							}
						}
					}
				}
			}
		}
		EnqueueInitializeThemeInfoJob();
	}
}

void CustomThemesPage::OnItemSelected()
{
	UIManager::open("theme_settings.xml", "setting_list_custom_theme_detail", 0);
}

void CustomThemesPage::OnItemFocused(ui::Widget *widget, int cellIndex, int subIndex)
{
	if (widget != NULL) {
		ui::Widget *group = widget->m_parent;
		if (group != NULL)
			group = group->m_parent;
		if (group != NULL) {
			ui::Widget *row = group->m_parent;
			if (row != NULL)
				row = row->m_parent;
			if (row != NULL && row->IsInherit(ui::ListItem::TypeName())) {
				if (m_focusedCellIndex != cellIndex || m_needResetFocus) {
					if (m_focusedSubIndex != subIndex) {
						ThemeInfoProviderBase *prov =
							ThemeModel::Instance()->GetProvider(0);
						unsigned int rows = (unsigned int)sce_paf_ceilf(
							(float)prov->GetItemCount() / 3.0f);
						if ((int)rows != m_focusedCellIndex + 1 ||
						    m_needResetFocus) {
							char buf[64];
							sce_paf_memset(buf, 0, sizeof(buf));
							sce_paf_snprintf(buf, sizeof(buf),
									 "group_theme_list_item_%d",
									 m_focusedSubIndex);
							ui::Widget *oldGroup =
								row->FindChild(IDParam(buf), 0);
							if (oldGroup != NULL) {
								ui::Widget *btn =
									oldGroup->FindChild(
										IDParam("",
											0xE5F00D8Cu),
										0);
								if (btn != NULL)
									btn->SetFocus(false);
							}
						}
					}
					m_needResetFocus = false;
				}
			}
		}
	}
	m_focusedCellIndex = cellIndex;
	m_focusedSubIndex = subIndex;
}

void CustomThemesPage::ReloadFileList()
{
	m_needResetFocus = true;
	ThemeInfoProviderBase *prov = ThemeModel::Instance()->GetProvider(0);
	unsigned int rows = (unsigned int)sce_paf_ceilf((float)prov->GetItemCount() / 3.0f);
	UpdateListPosition(rows);

	ThemeListCellSource *src =
		static_cast<ThemeListCellSource *>(m_fileList->GetCellSource(0).get());
	src->RequestReload();
}

void CustomThemesPage::RestoreFocus(ui::Widget *fileList)
{
	ui::ListView *lv = static_cast<ui::ListView *>(fileList);
	ui::ListItem *row = lv->GetListItem(0, m_savedCellIndex);
	if (row != NULL) {
		ui::Widget *group = row->FindChild(IDParam("", m_savedGroupHash), 0);
		if (group != NULL) {
			ui::Widget *btn = group->FindChild(IDParam("", 0xE5F00D8Cu), 0);
			if (btn != NULL && btn->m_meta_alpha >= 0.02f) {
				btn->SetFocus(false);
				m_savedCellIndex = 0;
				m_savedGroupHash = 0;
				fileList->DeleteEventCallback(0x00100008, OnRestoreFocusCb, this);
				return;
			}
		}
	}
	m_savedCellIndex = 0;
	m_savedGroupHash = 0xE2EA6194u;
	lv->SetFocus(0, 0, (ui::ListView::FocusAlignType)0, NULL);
}

void CustomThemesPage::OnRestoreFocusCb(int32_t eventType, ui::Handler *handler,
					ui::Event *event, void *userData)
{
	(void)event;
	if (userData != NULL && eventType == 0x00100008)
		static_cast<CustomThemesPage *>(userData)->RestoreFocus(
			static_cast<ui::Widget *>(handler));
}

void CustomThemesPage::OnStoreLinkUpdated(bool changed, bool enabled)
{
	if (!changed)
		return;

	CustomThemeProvider *prov =
		static_cast<CustomThemeProvider *>(ThemeModel::Instance()->GetProvider(0));
	if (enabled)
		prov->AddThemeIdIfMissing(string("ps_store"));
	else
		prov->RemoveThemeId(string("ps_store"));

	if (m_fileList != NULL)
		ReloadFileList();
}

void CustomThemesPage::OnStoreLinkUpdatedCb(bool changed, bool enabled, void *userData)
{
	if (userData != NULL)
		static_cast<CustomThemesPage *>(userData)->OnStoreLinkUpdated(changed, enabled);
}

void CustomThemesPage::OnThemeInfoInitialized(int result)
{
	if (result == 0) {
		ReloadFileList();
		m_fileList->AddEventListener(0x00100008,
					     new ui::EventCBListener(OnRestoreFocusCb, this), true);
	}
	_Z11unlockInputPi(SceSystemSettingsCore_5666E5C5());
}

/* --------------------------------------------------------------------------
 * ThemeListCellSource (0x811181f0..0x811184cf)
 * -------------------------------------------------------------------------- */
ThemeListCellSource::ThemeListCellSource(common::SharedPtr<ThemeCellObserverHolder> observer,
					 ThemeInfoProviderBase *provider, Plugin *plugin)
	: m_observer(observer),
	  m_provider(provider),
	  m_plugin(plugin),
	  m_dirty(true),
	  m_updateMode(0)
{
}

ThemeListCellSource::~ThemeListCellSource()
{
}

bool ThemeListCellSource::IsInherit(const char *typeName) const
{
	if (typeName == "theme_list_cell_source")
		return true;
	return ui::filelist::CellSource::IsInherit(typeName);
}

const char *ThemeListCellSource::GetTypeName() const
{
	return "theme_list_cell_source";
}

bool ThemeListCellSource::IsDirty()
{
	return m_dirty;
}

void ThemeListCellSource::RequestReload()
{
	m_updateMode = 0;
	m_dirty = true;
}

void ThemeListCellSource::RequestRefreshCheckmarks()
{
	m_dirty = true;
	m_updateMode = 1;
}

void ThemeListCellSource::RequestHideCheckmarks()
{
	m_updateMode = 2;
	m_dirty = true;
}

void ThemeListCellSource::Update(ui::filelist::CellListAccessor &accessor)
{
	int mode = m_updateMode;
	m_dirty = false;
	if (mode == 0) {
		uint32_t count = accessor.GetNum();
		accessor.Delete(0, count);
		unsigned int rows =
			(unsigned int)sce_paf_ceilf((float)m_provider->GetItemCount() / 3.0f);
		accessor.Insert(0, rows);
	} else if (mode == 1) {
		vector<ui::filelist::IDPair> cells;
		accessor.GetExists(cells);
		for (unsigned int i = 0; i < cells.size(); i++) {
			ui::ListItem *item = accessor.ScePafWidget_95A143BF(cells[i].m_index);
			intrusive_ptr<ui::filelist::Visualizer> vis =
				ui::filelist::GetVisualizer(item);
			ThemeListVisualizer *tv = static_cast<ThemeListVisualizer *>(vis.get());
			tv->UpdateCheckmarks();
			tv->ClearLastButton();
		}
	} else if (mode == 2) {
		vector<ui::filelist::IDPair> cells;
		accessor.GetExists(cells);
		for (unsigned int i = 0; i < cells.size(); i++) {
			ui::ListItem *item = accessor.ScePafWidget_95A143BF(cells[i].m_index);
			intrusive_ptr<ui::filelist::Visualizer> vis =
				ui::filelist::GetVisualizer(item);
			static_cast<ThemeListVisualizer *>(vis.get())->HideCheckmarks();
		}
	}
	m_updateMode = -1;
}

intrusive_ptr<ui::filelist::Visualizer>
ThemeListCellSource::GetVisualizer(ui::filelist::VisualizerBindParam &param)
{
	if (m_observer.get() == NULL)
		return ui::filelist::CellSource::GetVisualizer(param);
	return intrusive_ptr<ui::filelist::Visualizer>(
		new ThemeListVisualizer(static_cast<ui::ListItem *>(param.m_parent), m_plugin,
					param.m_index, m_provider, m_observer->observer));
}

math::v4 ThemeListCellSource::GetVisualSize()
{
	if (m_observer.get() == NULL)
		return ui::filelist::CellSource::GetVisualSize();
	return math::v4(220.0f, 220.0f, 220.0f, 220.0f);
}

/* --------------------------------------------------------------------------
 * ThemeListVisualizer (0x811184d0..0x8111975f)
 * -------------------------------------------------------------------------- */
ThemeListVisualizer::ThemeListVisualizer(ui::ListItem *listItem, Plugin *plugin, int cellIndex,
					 ThemeInfoProviderBase *provider,
					 ThemeModelObserver *observer)
	: filelist::BasicVisualizer(listItem, plugin, IDParam("", 0xD546D56Fu),
				    IDParam("", 0x90DF5B19u)),
	  m_cellIndex(cellIndex),
	  m_provider(provider),
	  m_observer(observer),
	  m_lastPressedBtn(NULL)
{
	unsigned int total = m_provider->GetItemCount();
	unsigned int visibleCount = 3;
	if ((unsigned int)(3 * cellIndex + 3) > total)
		visibleCount = total - (unsigned int)(3 * cellIndex);

	vector<ui::Widget *> groups;
	groups.push_back(m_listItem->FindChild(IDParam("", 0xE2EA6194u), 0));
	groups.push_back(m_listItem->FindChild(IDParam("", 0x2B2523BCu), 0));
	groups.push_back(m_listItem->FindChild(IDParam("", 0xC32B1955u), 0));

	for (unsigned int i = 0; i < groups.size(); i++) {
		ui::Widget *group = groups[i];
		if (group != NULL) {
			group->m_user_data[0] = (void *)(uintptr_t)i;
			ui::Widget *btn = group->FindChild(IDParam("", 0xE5F00D8Cu), 0);
			if (btn == NULL || !btn->IsInherit(ui::Button::TypeName()))
				btn = NULL;

			if (i < visibleCount) {
				btn->AddEventListener(0x40001,
						      new ui::EventCBListener(OnButtonEventCb, this),
						      true);
			} else {
				group->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
				if (btn != NULL)
					ScePafWidget_4588699E(btn, NULL, 2, 0.0f, NULL);
			}
		}
	}

	m_jobSlots.SetRemovedFunction(OnSlotRemovedCb, this);
	common::SharedPtr<job::JobItem> jobItem(
		new GetThemeInfoJob(m_provider, &m_rowItems, (unsigned int)m_cellIndex));
	m_jobSlots.Enqueue(3, ThemeJobQueueManager::Instance()->GetQueue(1), jobItem);
}

ThemeListVisualizer::~ThemeListVisualizer()
{
	m_jobSlots.CancelAll();
	m_rowItems.clear();
}

bool ThemeListVisualizer::IsInherit(const char *typeName) const
{
	if (typeName == "theme_list_visualizer")
		return true;
	return filelist::BasicVisualizer::IsInherit(typeName);
}

const char *ThemeListVisualizer::GetTypeName() const
{
	return "theme_list_visualizer";
}

void ThemeListVisualizer::ClearLastButton()
{
	if (m_lastPressedBtn != NULL) {
		m_lastPressedBtn->SetFocus(false);
		m_lastPressedBtn = NULL;
	}
}

ui::Widget *ThemeListVisualizer::FindItemGroup(int subIndex)
{
	char buf[64] = { 0 };
	sce_paf_snprintf(buf, sizeof(buf), "group_theme_list_item_%d", subIndex);
	return m_listItem->FindChild(IDParam(buf), 0);
}

void ThemeListVisualizer::UpdateCheckmarks()
{
	for (unsigned int i = 0; i < m_rowItems.size(); i++) {
		ThemeItemInterface *item = m_rowItems[i].get();
		ui::Widget *group = FindItemGroup((int)i);
		if (group != NULL) {
			ui::Widget *check = group->FindChild(IDParam("", 0xCB07092Bu), 0);
			if (check != NULL) {
				bool isCur = m_provider->IsCurrentItem(item);
				check->SetMetaAlpha(isCur ? 1.0f : 0.0f, NULL, 0x10003, 0, 0.0f,
						    NULL, NULL);
			}
		}
	}
}

void ThemeListVisualizer::HideCheckmarks()
{
	for (unsigned int i = 0; i < m_rowItems.size(); i++) {
		ui::Widget *group = FindItemGroup((int)i);
		if (group != NULL) {
			ui::Widget *check = group->FindChild(IDParam("", 0xCB07092Bu), 0);
			if (check != NULL)
				check->SetMetaAlpha(0.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		}
	}
}

void ThemeListVisualizer::LoadItemThumbnail(unsigned int subIndex)
{
	ThemeItemInterface *item = m_rowItems[subIndex].get();
	if (item == NULL)
		return;

	ui::Widget *group = FindItemGroup((int)subIndex);
	if (group == NULL)
		return;

	ui::Widget *thumb = group->FindChild(IDParam("", 0xD4D9295Cu), 0);
	if (thumb == NULL)
		return;

	string pkgPath = item->GetPackageImagePath();
	if (pkgPath.size() != 0) {
		common::SharedPtr<job::JobItem> jobItem(
			new ThemeImageViewJob(m_plugin, thumb, pkgPath, item->GetId(), 0, 1));
		m_jobSlots.Enqueue(subIndex, ThemeJobQueueManager::Instance()->GetQueue(0),
				   jobItem);
	} else {
		intrusive_ptr<graph::Surface> icon = item->GetIconSurface();
		if (icon.get() != NULL) {
			math::v4 sz((float)icon->GetWidth(), (float)icon->GetHeight(), 0.0f, 0.0f);
			thumb->SetSize(sz, NULL, 0x10004, 0, 0.0f, NULL, NULL);
			thumb->SetTexture(icon, 0, 1);
			thumb->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);
		} else {
			item->SetupThumbnail(group, &m_jobSlots, (int)subIndex);
		}
	}
}

void ThemeListVisualizer::OnButtonFocused(ui::Widget *btn)
{
	ui::Widget *group = btn->m_parent;
	if (group != NULL)
		group = group->m_parent;
	if (group != NULL) {
		ui::Widget *row = group->m_parent;
		if (row != NULL)
			row = row->m_parent;
		if (row != NULL && row->IsInherit(ui::ListItem::TypeName())) {
			int cellIdx = static_cast<ui::ListItem *>(row)->GetCellIndex();
			int subIdx = (int)(uintptr_t)group->m_user_data[0];
			m_observer->OnItemFocused(btn, cellIdx, subIdx);
		}
	}
}

void ThemeListVisualizer::OnButtonPressed(ui::Widget *btn)
{
	m_lastPressedBtn = btn;
	common::SharedPtr<ThemeItemInterface> *itemPtr =
		static_cast<common::SharedPtr<ThemeItemInterface> *>(btn->m_user_data[0]);
	if (itemPtr != NULL) {
		m_provider->SetSelectedItem(*itemPtr);
		(*itemPtr)->OnSelect(m_observer);
	}
}

void ThemeListVisualizer::OnButtonEventCb(int32_t eventType, ui::Handler *handler,
					  ui::Event *event, void *userData)
{
	(void)event;
	if (userData == NULL)
		return;
	ThemeListVisualizer *self = static_cast<ThemeListVisualizer *>(userData);
	switch (eventType) {
	case 0x10000008:
		self->OnButtonPressed(static_cast<ui::Widget *>(handler));
		break;
	case 0x40001:
		self->OnButtonFocused(static_cast<ui::Widget *>(handler));
		break;
	default:
		break;
	}
}

void ThemeListVisualizer::OnRowItemsLoaded(int result)
{
	if (result != 0) {
		wstring msg(m_plugin->GetString(IDParam("", 0xC51AA4A4u)));
		ThemeDialogManager::Instance()->OpenMessageDialog(m_plugin, result, msg, true,
								  NULL, NULL);
		return;
	}

	for (unsigned int i = 0; i < m_rowItems.size(); i++) {
		ThemeItemInterface *item = m_rowItems[i].get();
		if (item != NULL) {
			ui::Widget *group = FindItemGroup((int)i);
			if (group != NULL) {
				group->SetMetaAlpha(1.0f, NULL, 0x10003, 0, 0.0f, NULL, NULL);

				ui::Widget *btn = group->FindChild(IDParam("", 0xE5F00D8Cu), 0);
				if (btn != NULL) {
					btn->AddEventListener(
						0x10000008,
						new ui::EventCBListener(OnButtonEventCb, this),
						true);
					ScePafWidget_FF5BC957(btn, NULL, 2, 0.0f, NULL);
					btn->m_user_data[0] = &m_rowItems[i];
				}

				ui::Widget *text = group->FindChild(IDParam("", 0x9CCA1A2Fu), 0);
				if (text != NULL && text->IsInherit(ui::Text::TypeName())) {
					wstring title = item->GetTitle();
					text->SetString(title);

					if (item->GetId() == "ps_store") {
						int lang = 0;
						char keyBuf[256];
						sce_paf_memset(keyBuf, 0, sizeof(keyBuf));
						sce_paf_snprintf(keyBuf, sizeof(keyBuf), "%s/%s",
								 "/CONFIG/SYSTEM", "language");
						SceSystemSettingsCore_51A8F9FA()->getInt(keyBuf,
											 &lang);
						if (lang == 12 || lang == 11 || lang == 10)
							scePafWidgetSetFontSize(
								text, 20.0f,
								graph::TextStyleAttribute_Point,
								0, 0);
					}
				}
			}
		}
		LoadItemThumbnail(i);
	}
	UpdateCheckmarks();
}

void ThemeListVisualizer::OnSlotRemovedCb(uint32_t slot, common::SharedPtr<job::JobItem> item,
					  void *userData)
{
	if (userData == NULL)
		return;
	if (slot == 3) {
		GetThemeInfoJob *job = static_cast<GetThemeInfoJob *>(item.get());
		static_cast<ThemeListVisualizer *>(userData)->OnRowItemsLoaded(job->m_result);
	}
}
