/*
 * SceSaveDataDialogPlugin: SaveDataListView and SaveDataFurlView (0x8100D2F2..0x8100E420).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/string.h>
#include <math/math.h>
#include <timer/timer.h>
#include <versatileparam/idparam.h>
#include <widget/w_image_button.h>
#include <widget/w_scene.h>
#include "savedata_filelist.h"
#include "savedata_list_view.h"
#include "savedata_item_visualizer.h"

using namespace paf;

static const SceUInt32 kListContainerHash = 0x6062F24Bu;
static const SceUInt32 kListBehindWidgetHash = 0xE72FDD61u;
static const SceUInt32 kListItemIconButtonHash = 0x7C7AC910u;
static const SceInt32 kPspDetailQueryFlags = 0x77;

SaveDataFurlView *SaveDataFurlView::s_instance = NULL;

/* --- SaveDataListView --- */

SaveDataListView::SaveDataListView(Plugin *plugin, ui::Widget *parentPage)
	: m_initialized(0),
	  m_plugin(plugin),
	  m_parentPage(parentPage),
	  m_fileList(NULL),
	  m_slotList(),
	  m_pspMountRoot(NULL),
	  m_detailView(NULL),
	  m_detailIconSurf(),
	  m_pspDetailJob(NULL),
	  m_selectCb(NULL),
	  m_selectUserData(NULL)
{
}

SaveDataListView::~SaveDataListView()
{
	if (m_initialized != 0) {
		SaveDataFurlView::Destroy();
		m_initialized = 0;
	}
}

void SaveDataListView::ShowList(common::SharedPtr<SaveDataSlotList> slotList,
	SaveDataSlotSelectCallback selectCb, void *userData)
{
	if (m_initialized == 0) {
		SaveDataFurlView::Create(m_plugin, m_parentPage);
		if (SaveDataFurlView::Instance() != NULL)
			m_initialized = 1;
	}

	m_slotList = slotList;
	m_selectCb = selectCb;
	m_selectUserData = userData;

	if (m_fileList != NULL)
		return;

	SaveDataFurlView *furlView = SaveDataFurlView::Instance();
	if (furlView == NULL)
		return;

	intrusive_ptr<filelist::BasicSegmentSource> segSource(new filelist::BasicSegmentSource());
	if (segSource.get() == NULL)
		return;

	common::SharedPtr<SaveDataVisualizerFactory> factory(
		new SaveDataVisualizerFactory(slotList, OnVitaItemEvent, this));
	if (factory.get() == NULL)
		return;

	if (m_slotList->m_isPsp == 1)
		factory->SetPspCallback(OnPspItemEvent);

	common::SharedPtr<filelist::NullVisualizerFactory> baseFactory(factory);
	intrusive_ptr<filelist::NullCellSource> cellSource(
		new filelist::NullCellSource(baseFactory, (SceInt32)slotList->m_validCount));
	if (cellSource.get() == NULL)
		return;

	cellSource->SetFocus((SceInt32)slotList->FindFocusIndex(), 3);

	ui::filelist::SegmentListAccessor::OptionParam opt;
	sce_paf_memset(&opt, 0, sizeof(opt));
	opt.m_header_floating = false;
	opt.m_header_disappearance = true;
	opt.m_column_num = 0;
	opt.m_min_size = math::v2(0.0f, 0.0f);
	opt.m_joined = false;
	intrusive_ptr<ui::filelist::CellSource> baseCellSource(cellSource.get());
	segSource->InsertSegment(0, baseCellSource, opt);

	SaveDataItemVisualizer::SetGlobalPathConfig(m_slotList->m_srcSubDir,
		m_slotList->m_dstSubDir, m_slotList->m_mountPointId);

	ui::Widget *container = furlView->m_parentWidget->FindChild(
		IDParam(kListContainerHash), 0);
	if (container != NULL) {
		container->SetSize(math::v4(960.0f, 448.0f, 0.0f, 0.0f), NULL,
			ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
		container->SetPos(math::v4(0.0f, -48.0f, 0.0f, 0.0f), NULL,
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
		container->m_clip_children = true;
	} else {
		container = furlView->m_parentWidget;
	}

	paf::string viewName = furlView->MakeUniqueViewName();
	m_fileList = static_cast<ui::FileList *>(furlView->m_plugin->CreateWidget(
		container, "file_list", IDParam(viewName), IDParam("")));

	ui::Widget *sceneContainer = m_fileList->m_scene->FindChild(
		IDParam(kListContainerHash), 0);
	if (sceneContainer != NULL) {
		ui::Widget *behindWidget = furlView->m_parentWidget->FindChild(
			IDParam(kListBehindWidgetHash), 0);
		if (behindWidget != NULL)
			m_fileList->SetBehind(behindWidget);
		m_fileList->SetPos(math::v4(0.0f, 0.0f, 0.0f, 0.0f), NULL,
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	} else {
		m_fileList->SetPos(math::v4(0.0f, -48.0f, 0.0f, 0.0f), NULL,
			ui::Widget::ANIM_MOVE, 0, 0.0f, NULL, NULL);
	}

	m_fileList->SetSize(math::v4(960.0f, 448.0f, 0.0f, 0.0f), NULL,
		ui::Widget::ANIM_SIZE, 0, 0.0f, NULL, NULL);
	m_fileList->SetColor(math::v4(1.0f, 1.0f, 1.0f, 1.0f), NULL,
		ui::Widget::ANIM_COLOR, 0, 0.0f, NULL, NULL);

	intrusive_ptr<ui::filelist::SegmentSource> baseSegSource(segSource.get());
	m_fileList->SetSegmentSource(baseSegSource);
	furlView->PushView(m_fileList);
}

void SaveDataListView::Show(void)
{
	if (m_initialized != 0 && m_fileList != NULL)
		m_fileList->Show(0xff, new Timer(200.0f), NULL, 0.0f);
}

void SaveDataListView::Hide(void)
{
	if (m_initialized != 0 && m_fileList != NULL)
		m_fileList->Hide(0xff, new Timer(200.0f), NULL, 0.0f);
}

void SaveDataListView::UpdateItem(SceInt32 index)
{
	ui::ListItem *item = m_fileList->GetListItem(0, index);
	if (item == NULL)
		return;

	intrusive_ptr<ui::filelist::Visualizer> vis = ui::filelist::GetVisualizer(item);
	if (vis.get() != NULL)
		static_cast<SaveDataItemVisualizer *>(vis.get())->RefreshVitaItem();
}

void SaveDataListView::DeleteItem(SceInt32 index)
{
	if (m_fileList != NULL)
		m_fileList->DeleteCell(0, index, 1);
}

void SaveDataListView::ShiftVitaEntriesFrom(SceInt32 index)
{
	if (m_slotList->m_isPsp != 0 || m_fileList == NULL)
		return;

	for (;; ++index) {
		ui::ListItem *item = m_fileList->GetListItem(0, index);
		if (item == NULL)
			break;

		intrusive_ptr<ui::filelist::Visualizer> vis = ui::filelist::GetVisualizer(item);
		if (vis.get() != NULL) {
			SaveDataVitaSlotEntry *entry = m_slotList->GetVitaEntry((SceUInt32)index);
			static_cast<SaveDataItemVisualizer *>(vis.get())->SetVitaEntryAndRefresh(entry);
		}
	}
}

void SaveDataListView::OnVitaItemEvent(ui::ListItem *item, SceInt32 action,
	const SaveDataVitaSlotEntry *entry, void *userData)
{
	SaveDataListView *self = static_cast<SaveDataListView *>(userData);

	if (action == 0) {
		SaveDataSlotDisplayInfo displayInfo;
		SceInt32 ret = ConvertVitaSlotEntryToDisplayInfo(entry, &displayInfo);
		if (self->m_selectCb != NULL)
			self->m_selectCb(ret, &displayInfo, self->m_selectUserData);
	} else if (action == 1) {
		intrusive_ptr<graph::Surface> iconSurf;
		if (item != NULL) {
			item->GetSegmentIndex();
			ui::Widget *iconBtn = item->FindChild(IDParam(kListItemIconButtonHash), 0);
			if (iconBtn != NULL && iconBtn->IsInherit(ui::ImageButton::TypeName()))
				iconBtn->GetTexture(iconSurf, 3, 0);
		}

		self->m_detailView = new SaveDataDetailView(self->m_plugin, NULL,
			OnDetailClose, self);
		if (self->m_detailView != NULL) {
			self->m_detailView->SetVitaSlot(0, entry);
			self->m_detailView->SetIconSurface(iconSurf,
				(const char *)entry->slotParam.iconPath);
			SaveDataFurlView *furlView = SaveDataFurlView::Instance();
			if (furlView != NULL)
				furlView->PushView(self->m_detailView->Show());
		}
	}
}

void SaveDataListView::OnPspItemEvent(ui::ListItem *item, SceInt32 action,
	const SaveDataPspSlotEntry *entry, void *userData)
{
	SaveDataListView *self = static_cast<SaveDataListView *>(userData);

	if (action == 0) {
		SaveDataSlotDisplayInfo displayInfo;
		SceInt32 ret = ConvertPspSlotEntryToDisplayInfo(entry, &displayInfo);
		if (self->m_selectCb != NULL)
			self->m_selectCb(ret, &displayInfo, self->m_selectUserData);
	} else if (action == 1) {
		self->m_detailIconSurf.clear();
		if (item != NULL) {
			ui::Widget *iconBtn = item->FindChild(IDParam(kListItemIconButtonHash), 0);
			if (iconBtn != NULL)
				iconBtn->GetTexture(self->m_detailIconSurf, 3, 0);
		}

		Job_GetSaveDataPspInfo *job = new Job_GetSaveDataPspInfo(
			self->m_pspMountRoot, entry->meta.dirName, kPspDetailQueryFlags,
			OnPspDetailInfoLoaded, self, PluginJobQueue::Instance());
		if (job != NULL) {
			self->m_pspDetailJob = job;
			job->Enqueue();
		} else {
			self->m_detailIconSurf.clear();
		}
	}
}

void SaveDataListView::OnDetailClose(SceInt32 result, void *unused, void *userData)
{
	(void)unused;
	SaveDataListView *self = static_cast<SaveDataListView *>(userData);
	if (result != 0)
		return;

	if (self->m_slotList->m_isPsp == 1 && self->m_pspDetailJob != NULL) {
		self->m_pspDetailJob->Cancel();
		self->m_pspDetailJob = NULL;
	}

	self->m_detailView->Close();
	delete self->m_detailView;
	self->m_detailView = NULL;

	if (SaveDataFurlView::Instance() != NULL)
		SaveDataFurlView::Instance()->PopView();
}

void SaveDataListView::OnPspDetailInfoLoaded(SceInt32 result, Job_GetSaveDataPspInfo *job,
	void *userData)
{
	(void)result;
	SaveDataListView *self = static_cast<SaveDataListView *>(userData);

	self->m_detailView = new SaveDataDetailView(self->m_plugin, NULL, OnDetailClose, self);
	if (self->m_detailView != NULL) {
		self->m_detailView->SetPspSlot(0, &job->m_paramSfo, &job->m_statInfo);
		self->m_detailView->SetIconSurface(self->m_detailIconSurf,
			job->m_statInfo.iconPath);
		SaveDataFurlView *furlView = SaveDataFurlView::Instance();
		if (furlView != NULL)
			furlView->PushView(self->m_detailView->Show());
	}

	self->m_detailIconSurf.clear();
	self->m_pspDetailJob = NULL;
}

/* --- SaveDataFurlView --- */

void SaveDataFurlView::PushView(ui::Widget *widget)
{
	widget->SetMetaAlpha(0.0f, NULL, ui::Widget::ANIM_META_ALPHA, 0, 0.0f, NULL, NULL);
	widget->SetMetaAlpha(1.0f, new Timer(200.0f), ui::Widget::ANIM_META_ALPHA,
		0, 0.0f, NULL, NULL);
	m_furlStack.Push(widget);
}

void SaveDataFurlView::PopView(void)
{
	ui::Widget *popped = m_furlStack.Pop();
	if (popped != NULL)
		popped->SetMetaAlpha(0.0f, new Timer(200.0f), ui::Widget::ANIM_META_ALPHA,
			0, 0.0f, NULL, NULL);
}

__attribute__((noinline)) paf::string SaveDataFurlView::MakeUniqueViewName(void)
{
	char buf[128];
	sce_paf_snprintf(buf, sizeof(buf), "view_%p_%p_%p_%u",
		m_plugin, m_parentWidget, this, m_furlStack.GetCount());
	return paf::string(buf);
}

__attribute__((noinline)) void SaveDataFurlView::Create(Plugin *plugin, ui::Widget *parent)
{
	if (s_instance == NULL)
		s_instance = new SaveDataFurlView(plugin, parent);
}

__attribute__((noinline)) void SaveDataFurlView::Destroy(void)
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}
