#ifndef VSH_APP_GAME_GAMEDATA_ADDCONT_SUBLIST_H
#define VSH_APP_GAME_GAMEDATA_ADDCONT_SUBLIST_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/math.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <rtc/rtc.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <savedata_dialog/savedata_filelist.h>
#include "gamedata_plugin.h"

struct AddcontItemData {
	char title[0x80];
	uint64_t startTick;
	uint64_t expTick;
	bool hasValidLicense;
	bool isSelected;
	bool isBrokenOrUnlicensed;
	uint64_t totalSize;
	paf::rtc::DateTime purchaseDate;
};
typedef char AddcontItemDataSize[sizeof(AddcontItemData) == 0xB0 ? 1 : -1];

class AddcontItemVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*CreatedCallback)(AddcontItemVisualizer *vis, void *userData);

	static const char *TypeName();

	AddcontItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      const paf::IDParam &templateId, const paf::IDParam &itemId,
			      const paf::string &contentPath,
			      CreatedCallback onCreated, void *onCreatedArg);
	virtual ~AddcontItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();
#ifdef FW_TYPE_TOOL
	void StartReloadJob();
#endif
	virtual void UpdateText(const AddcontItemData *data);

	uint64_t GetTotalSize() const;
	paf::wstring FormatStartDate() const;
	paf::wstring FormatExpireDate() const;
	int32_t FormatRtcDateTime(paf::rtc::DateTime dt, paf::wstring *outText) const;
	paf::wstring FormatPurchaseDate() const;
	paf::wstring FormatRemainingTime() const;

	static void OnJobRemoved(uint32_t slotIndex,
				 paf::common::SharedPtr<paf::job::JobItem> job,
				 void *userData);

	paf::string m_contentPath;
	CreatedCallback m_onCreated;
	void *m_onCreatedArg;
	paf::common::JobSlots m_itemJobSlots;
	AddcontItemData m_data;
};
typedef char AddcontItemVisualizerSize[sizeof(AddcontItemVisualizer) == 0x108 ? 1 : -1];

class AddcontVisualizerFactory {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &contentPath) = 0;
	virtual paf::math::v4 GetVisualSize() const = 0;
	virtual ~AddcontVisualizerFactory() {}
};

struct AddcontItemVisualizerFactoryParam {
	AddcontItemVisualizerFactoryParam(paf::Plugin *plugin,
					  AddcontItemVisualizer::CreatedCallback onCreated,
					  void *userData);
	__attribute__((noinline)) ~AddcontItemVisualizerFactoryParam() {}

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 visualSize;
	AddcontItemVisualizer::CreatedCallback onCreated;
	void *userData;
};
typedef char AddcontItemVisualizerFactoryParamSize[sizeof(AddcontItemVisualizerFactoryParam) == 0x40 ? 1 : -1];

class AddcontItemVisualizerFactory : public AddcontVisualizerFactory {
public:
	AddcontItemVisualizerFactory(const AddcontItemVisualizerFactoryParam &param);
	virtual ~AddcontItemVisualizerFactory() {}

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &contentPath);
	virtual paf::math::v4 GetVisualSize() const;

	AddcontItemVisualizerFactoryParam m_param;
};
typedef char AddcontItemVisualizerFactorySize[sizeof(AddcontItemVisualizerFactory) == 0x48 ? 1 : -1];

class AddcontCellSource : public paf::ui::filelist::CellSource {
public:
	typedef void (*QueryDoneCallback)(uint32_t count, void *userData);

	AddcontCellSource(paf::common::SharedPtr<AddcontVisualizerFactory> factory,
			  int32_t category, const paf::string &contentId,
			  const paf::vector<paf::string> &dirs,
			  const paf::string &dirPrefix);
	virtual ~AddcontCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();

	void StartQuery(int32_t flags);
	void SetQueryDoneCallback(QueryDoneCallback cb, void *userData);

	static void OnQueryRemoved(uint32_t slotIndex,
				   paf::common::SharedPtr<paf::job::JobItem> job,
				   void *userData);

	paf::common::SharedPtr<AddcontVisualizerFactory> m_factory;
	paf::vector<paf::string> m_dirs;
	paf::string m_dirPrefix;
	paf::string m_contentId;
	bool m_dirty;
	paf::vector<paf::string> m_items;
	paf::vector<paf::string> m_pendingItems;
	paf::common::JobSlots m_jobSlots;
	int32_t m_category;
	QueryDoneCallback m_onQueryDone;
	void *m_onQueryDoneArg;
};
typedef char AddcontCellSourceSize[sizeof(AddcontCellSource) == 0x80 ? 1 : -1];

#endif /* VSH_APP_GAME_GAMEDATA_ADDCONT_SUBLIST_H */
