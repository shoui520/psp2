/*
 * SceSaveDataDialogPlugin: SaveDataItemVisualizer and SaveDataVisualizerFactory.
 */
#ifndef SAVEDATA_ITEM_VISUALIZER_H
#define SAVEDATA_ITEM_VISUALIZER_H

#include <scetypes.h>
#include <std/string>
#include <math/using_vectormath/v2.h>
#include <common/shared_ptr.h>
#include <plugin.h>
#include <widget/core/widget.h>
#include "savedata_filelist.h"
#include "savedata_job.h"

typedef void (*SaveDataVitaItemEventCallback)(paf::ui::ListItem *item, SceInt32 action,
	const SaveDataVitaSlotEntry *entry, void *userData);
typedef void (*SaveDataPspItemEventCallback)(paf::ui::ListItem *item, SceInt32 action,
	const SaveDataPspSlotEntry *entry, void *userData);

/*
 * FileList visualizer for a single Vita or PSP save-data slot row (120 bytes, 0x78).
 */
class SaveDataItemVisualizer : public filelist::BasicVisualizer {
public:
	static const char *TypeName(void);

	SaveDataItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
		const paf::IDParam &templateId, const paf::IDParam &itemId,
		const SaveDataVitaSlotEntry *vitaEntry,
		const SaveDataPspSlotEntry *pspEntry,
		SceInt32 itemStyle);
	virtual ~SaveDataItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName(void) const;
	virtual void Stop();

	virtual void SetupIconAndAutoScroll(bool isPsp);
	virtual void LoadVitaIcon(void);
	virtual void UpdateVitaText(void);
	virtual void LoadPspIcon(void);
	virtual void UpdatePspText(void);

	void PositionTitleWidget(paf::ui::Widget *titleWidget, bool hasDetails);
	void RefreshVitaItem(void);
	void SetVitaEntryAndRefresh(const SaveDataVitaSlotEntry *entry);

	static void SetGlobalPathConfig(const paf::string &srcSubDir,
		const paf::string &dstSubDir, SceInt32 mountPointId);

	static void OnItemSelectDecide(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);
	static void OnItemInfoDecide(SceInt32 eventId, paf::ui::Handler *handler,
		paf::ui::Event *event, void *userData);

	paf::math::v2 m_iconSize;
	const SaveDataVitaSlotEntry *m_vitaEntry;
	const SaveDataPspSlotEntry *m_pspEntry;
	paf::string m_unusedStr1;
	paf::string m_unusedStr2;
	paf::common::JobSlots m_extraJobSlots;
	SceInt32 m_itemStyle;
	SceInt32 m_reserved;
};

/*
 * Visualizer factory producing SaveDataItemVisualizer cells from a SaveDataSlotList (12 bytes).
 */
class SaveDataVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	SaveDataVisualizerFactory(const paf::common::SharedPtr<SaveDataSlotList> &slotList,
		SaveDataVitaItemEventCallback vitaCb, void *userData);

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, SceInt32 index);
	virtual paf::math::v4 GetCellSize(void)
	{
		return paf::math::v4(90.0f, 90.0f, 90.0f, 90.0f);
	}
	virtual ~SaveDataVisualizerFactory() {}
	virtual void SetPspCallback(SaveDataPspItemEventCallback pspCb)
	{
		s_pspCallback = pspCb;
	}

	paf::common::SharedPtr<SaveDataSlotList> m_slotList;

	static SaveDataPspItemEventCallback s_pspCallback;
};

#endif /* SAVEDATA_ITEM_VISUALIZER_H */
