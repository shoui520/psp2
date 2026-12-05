/*
 * SceSaveDataDialogPlugin: SaveDataFurlView and SaveDataListView.
 */
#ifndef SAVEDATA_LIST_VIEW_H
#define SAVEDATA_LIST_VIEW_H

#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <graphics/surface/surface.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "furl_stack.h"
#include "savedata_job.h"
#include "savedata_detail_view.h"

typedef void (*SaveDataSlotSelectCallback)(SceInt32 result,
	const SaveDataSlotDisplayInfo *slotInfo, void *userData);

/*
 * Singleton FurlStack wrapper hosting the list and detail views (92 bytes, 0x5C).
 */
class SaveDataFurlView {
public:
	static void Create(paf::Plugin *plugin, paf::ui::Widget *parent);
	static void Destroy(void);
	static SaveDataFurlView *Instance(void)
	{
		return s_instance;
	}

	void PushView(paf::ui::Widget *widget);
	void PopView(void);
	paf::string MakeUniqueViewName(void);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentWidget;
	FurlStack m_furlStack;

private:
	SaveDataFurlView(paf::Plugin *plugin, paf::ui::Widget *parent)
		: m_plugin(plugin), m_parentWidget(parent), m_furlStack(false)
	{
		m_furlStack.SetUseOverlay(true);
	}

	static SaveDataFurlView *s_instance;
};

/*
 * FileList controller for the save-data slot list and detail drill-down (48 bytes, 0x30).
 */
class SaveDataListView {
public:
	SaveDataListView(paf::Plugin *plugin, paf::ui::Widget *parentPage);
	~SaveDataListView();

	void ShowList(paf::common::SharedPtr<SaveDataSlotList> slotList,
		SaveDataSlotSelectCallback selectCb, void *userData);
	void Show(void);
	void Hide(void);
	void UpdateItem(SceInt32 index);
	void DeleteItem(SceInt32 index);
	void ShiftVitaEntriesFrom(SceInt32 index);

	static void OnVitaItemEvent(paf::ui::ListItem *item, SceInt32 action,
		const SaveDataVitaSlotEntry *entry, void *userData);
	static void OnPspItemEvent(paf::ui::ListItem *item, SceInt32 action,
		const SaveDataPspSlotEntry *entry, void *userData);
	static void OnDetailClose(SceInt32 result, void *unused, void *userData);
	static void OnPspDetailInfoLoaded(SceInt32 result, Job_GetSaveDataPspInfo *job,
		void *userData);

	SceInt32 m_initialized;
	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentPage;
	paf::ui::FileList *m_fileList;
	paf::common::SharedPtr<SaveDataSlotList> m_slotList;
	const char *m_pspMountRoot;
	SaveDataDetailView *m_detailView;
	paf::intrusive_ptr<paf::graph::Surface> m_detailIconSurf;
	Job_GetSaveDataPspInfo *m_pspDetailJob;
	SaveDataSlotSelectCallback m_selectCb;
	void *m_selectUserData;
};

#endif /* SAVEDATA_LIST_VIEW_H */
