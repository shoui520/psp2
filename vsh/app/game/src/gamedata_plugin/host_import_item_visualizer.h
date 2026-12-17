#ifndef VSH_APP_GAME_GAMEDATA_HOST_IMPORT_ITEM_VISUALIZER_H
#define VSH_APP_GAME_GAMEDATA_HOST_IMPORT_ITEM_VISUALIZER_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <plugin.h>
#include <math/math.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <savedata_dialog/savedata_filelist.h>
#include "gamedata_plugin.h"

struct HostImportItemEntry {
	HostImportItemEntry()
		: objectHandle(0), itemId(0), size(0), itemType(0), flags(0)
	{
		color[0] = 0;
		color[1] = 0;
		color[2] = 0;
		color[3] = 0;
	}

	uint32_t objectHandle;
	uint32_t itemId;
	paf::string title;
	paf::string subtitle;
	paf::string description;
	paf::string contentType;
	paf::string parentId;
	paf::string contentId;
	paf::string dateStr;
	uint64_t size;
	int32_t itemType;
	uint32_t flags;
	uint8_t color[4];
};

typedef char HostImportItemEntrySize[sizeof(HostImportItemEntry) == 0x78 ? 1 : -1];

struct HostImportDetailInfo {
	char title[0x104];
	char subtitle[0x80];
	char description[0x400];
	paf::string dateStr;
	uint64_t size;
	bool isCorrupted;
	bool isParentalRestricted;
};

typedef char HostImportDetailInfoSize[sizeof(HostImportDetailInfo) == 0x5A0 ? 1 : -1];

PAF_VECTOR_NOINLINE_CLEAR(paf::common::SharedPtr<HostImportItemEntry>,
			  paf::allocator<paf::common::SharedPtr<HostImportItemEntry> >)

class HostImportItemVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*CreatedCallback)(HostImportItemVisualizer *vis, void *userData);

	static const char *TypeName();

	HostImportItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
				 const paf::IDParam &templateId, const paf::IDParam &itemId,
				 const paf::string &dir, const HostImportItemEntry &entry,
				 int32_t index, int32_t category,
				 CreatedCallback onCreated, void *onCreatedArg);
	virtual ~HostImportItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();

	virtual void UpdateText(const HostImportDetailInfo *detail);
	virtual void UpdateIcon();

	int32_t GetIconTexture(paf::intrusive_ptr<paf::graph::Surface> &outSurface);
	void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);
	void SetAppIconSurface(paf::ui::Widget *listItem,
			       const paf::intrusive_ptr<paf::graph::Surface> &surface);

	static void JobRemovedCallback(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userData);
	static void OnItemUpdateLayout(int32_t eventType, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);

	paf::math::v2 m_buttonSize;
	int32_t m_category;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::string m_fullPath;
	paf::string m_fileName;
	paf::string m_fallbackIconPath;
	CreatedCallback m_onCreated;
	void *m_onCreatedArg;
	paf::common::JobSlots m_itemJobSlots;
	HostImportDetailInfo m_detail;
	HostImportItemEntry m_entry;
	bool m_isSizeLoaded;
	bool m_isExtraFlag;
};

typedef char HostImportItemVisualizerSize[sizeof(HostImportItemVisualizer) == 0x6A8 ? 1 : -1];

struct HostImportItemVisualizerFactoryParam {
	HostImportItemVisualizerFactoryParam(paf::Plugin *plugin, int32_t category,
					     bool isSubMode,
					     HostImportItemVisualizer::CreatedCallback onCreated,
					     void *onCreatedArg);

	paf::Plugin *plugin;
	paf::IDParam itemId;
	paf::math::v4 size;
	int32_t checkBoxMode;
	int32_t category;
	HostImportItemVisualizer::CreatedCallback onCreated;
	void *onCreatedArg;
	bool isSubMode;
};

typedef char HostImportItemVisualizerFactoryParamSize[sizeof(HostImportItemVisualizerFactoryParam) == 0x40 ? 1 : -1];

class HostImportVisualizerFactoryBase {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const HostImportItemEntry &entry,
		int32_t index, const paf::string &dir) = 0;
	virtual paf::math::v4 GetVisualSize() = 0;
	virtual ~HostImportVisualizerFactoryBase() {}
};

class HostImportItemVisualizerFactory : public HostImportVisualizerFactoryBase {
public:
	HostImportItemVisualizerFactory(const HostImportItemVisualizerFactoryParam &param);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const HostImportItemEntry &entry,
		int32_t index, const paf::string &dir);
	virtual paf::math::v4 GetVisualSize();
	virtual ~HostImportItemVisualizerFactory() {}

	HostImportItemVisualizerFactoryParam m_param;
};

typedef char HostImportItemVisualizerFactorySize[sizeof(HostImportItemVisualizerFactory) == 0x48 ? 1 : -1];

#endif /* VSH_APP_GAME_GAMEDATA_HOST_IMPORT_ITEM_VISUALIZER_H */
