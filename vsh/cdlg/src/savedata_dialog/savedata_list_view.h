/*
 * SceSaveDataDialogPlugin: SaveDataItemVisualizer, SaveDataCellSource, and SaveDataListView.
 */
#ifndef SAVEDATA_LIST_VIEW_H
#define SAVEDATA_LIST_VIEW_H

#include <scetypes.h>
#include <std/memory>
#include <plugin.h>
#include <math/ngp/v2.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "../companion_dialog/src/furl_stack.h"
#include "filelist_view.h"
#include "savedata_job.h"

typedef void (*SaveDataListItemCallback)(paf::ui::ListItem *item, SceInt32 actionType,
	const SaveDataListEntry *entry, void *userData);

class SaveDataItemVisualizer : public FileListVisualizer {
public:
	SaveDataItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
		const paf::IDParam &templateId, const paf::IDParam &itemId,
		const SaveDataListEntry *entry, SceBool isPsp, SceInt32 itemStyle);
	virtual ~SaveDataItemVisualizer();

	virtual bool IsInherit(const char *typeName) const;
	virtual const char *GetTypeName(void) const;
	virtual void Stop(void);

	virtual void UpdateCellText(void);
	virtual void LoadCellIcon(void);

	void InitCellWidget(bool isPsp);
	void PositionTitleWidget(paf::ui::Widget *titleWidget, bool hasDetails);
	void UpdateVitaCell(void);
	void LoadVitaCellIcon(void);
	void UpdatePspCell(void);
	void LoadPspCellIcon(void);
	void BindVitaCellEvents(void);
	void RefreshVitaEntry(const SaveDataListEntry *entry);

	static void SetIconPathConfig(const paf::string &srcDir, const paf::string &dstDir,
		SceInt32 mountIndex);
	static const char *TypeName(void);

private:
	paf::math::v2 m_iconSize;
	const SaveDataListEntry *m_vitaEntry;
	const SaveDataListEntry *m_pspEntry;
	paf::string m_iconSrcDir;
	paf::string m_iconDstDir;
	paf::common::JobSlots m_extraJobs;
	SceInt32 m_itemStyle;
	SceBool m_isPsp;
};

class SaveDataCellSource : public BasicCellSource {
public:
	SaveDataCellSource(const paf::common::SharedPtr<SaveDataSlotList> &slotList,
		SaveDataListItemCallback callback, void *userData);
	virtual ~SaveDataCellSource();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);

	static void OnItemClicked(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);
	static void OnDetailButtonClicked(SceInt32 type, paf::ui::Handler *handler,
		paf::ui::Event *ev, void *userData);

private:
	paf::common::SharedPtr<SaveDataSlotList> m_slotList;
};

class SaveDataListView {
public:
	SaveDataListView(paf::Plugin *plugin, paf::ui::Widget *parentPage);
	~SaveDataListView();

	SceInt32 BindSlotList(const paf::common::SharedPtr<SaveDataSlotList> &slotList,
		SaveDataListItemCallback itemCb, void *userData);
	void Show(void);
	void Hide(void);
	void FocusIndex(SceInt32 index);
	void Refresh(void);
	void RefreshEntry(SceSize index);
	void PushDetailWidget(paf::ui::Widget *widget);
	void PopDetailWidget(void);
	void Close(void);

	paf::ui::Widget *GetListWidget(void) const { return m_listWidget; }

private:
	paf::string BuildViewWidgetName(void);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_parentPage;
	paf::ui::Widget *m_listWidget;
	paf::common::SharedPtr<SaveDataSlotList> m_slotList;
	paf::intrusive_ptr<BasicSegmentSource> m_segmentSource;
	paf::intrusive_ptr<SaveDataCellSource> m_cellSource;
	FurlStack m_furlStack;
	SaveDataListItemCallback m_itemCb;
	void *m_itemUserData;
	SceUInt32 m_viewSerial;
	SceBool m_initialized;
};

#endif /* SAVEDATA_LIST_VIEW_H */
