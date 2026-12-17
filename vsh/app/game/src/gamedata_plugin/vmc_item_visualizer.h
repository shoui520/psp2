#ifndef VSH_APP_GAME_GAMEDATA_VMC_ITEM_VISUALIZER_H
#define VSH_APP_GAME_GAMEDATA_VMC_ITEM_VISUALIZER_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/math.h>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <widget/w_file_list.h>
#include <widget/w_list_item.h>
#include <savedata_dialog/savedata_filelist.h>
#include "host_import_item_visualizer.h"
#include "gamedata_plugin.h"

class VmcItemVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*CreatedCallback)(VmcItemVisualizer *vis, void *userData);

	static const char *TypeName();

	VmcItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			  const paf::IDParam &templateId, const paf::IDParam &itemId,
			  const paf::string &dir, const paf::string &relPath,
			  CreatedCallback onCreated, void *onCreatedArg);
	virtual ~VmcItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();

	virtual void UpdateText(const HostImportDetailInfo *detail);
	virtual void UpdateIcon();

	void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);

	static void JobRemovedCallback(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userData);

	paf::math::v2 m_buttonSize;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::string m_fullPath;
	paf::string m_relPath;
	paf::string m_fallbackIconPath;
	CreatedCallback m_onCreated;
	void *m_onCreatedArg;
	paf::common::JobSlots m_itemJobSlots;
	HostImportDetailInfo m_detail;
	paf::vector<paf::string> m_subItems;
	bool m_isSizeLoaded;
	bool m_isExtraFlag;
};

typedef char VmcItemVisualizerSize[sizeof(VmcItemVisualizer) == 0x638 ? 1 : -1];

struct VmcItemVisualizerFactoryParam {
	VmcItemVisualizerFactoryParam(paf::Plugin *plugin,
				      VmcItemVisualizer::CreatedCallback onCreated,
				      void *onCreatedArg);

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 size;
	int32_t checkBoxMode;
	VmcItemVisualizer::CreatedCallback onCreated;
	void *onCreatedArg;
};

typedef char VmcItemVisualizerFactoryParamSize[sizeof(VmcItemVisualizerFactoryParam) == 0x48 ? 1 : -1];

class VmcVisualizerFactoryBase {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir,
		const paf::string &relPath) = 0;
	virtual paf::math::v4 GetVisualSize() = 0;
	virtual ~VmcVisualizerFactoryBase() {}
};

class VmcItemVisualizerFactory : public VmcVisualizerFactoryBase {
public:
	VmcItemVisualizerFactory(const VmcItemVisualizerFactoryParam &param);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir,
		const paf::string &relPath);
	virtual paf::math::v4 GetVisualSize();
	virtual ~VmcItemVisualizerFactory() {}

	VmcItemVisualizerFactoryParam m_param;
};

typedef char VmcItemVisualizerFactorySize[sizeof(VmcItemVisualizerFactory) == 0x50 ? 1 : -1];

class VmcCellSource : public paf::ui::filelist::CellSource {
public:
	typedef void (*CountCallback)(uint32_t count, void *userData);

	static const char *TypeName();

	VmcCellSource(const paf::common::SharedPtr<VmcVisualizerFactoryBase> &factory,
		      const paf::string &dir, const paf::string &subDir);
	virtual ~VmcCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();

	void StartQuery(int32_t mode);
	void SetCountCallback(CountCallback cb, void *userData);

	static void OnQueryJobRemoved(uint32_t slotIndex,
				      paf::common::SharedPtr<paf::job::JobItem> job,
				      void *userData);

	paf::common::SharedPtr<VmcVisualizerFactoryBase> m_factory;
	paf::string m_dir;
	paf::string m_subDir;
	bool m_dirty;
	paf::vector<paf::string> m_items;
	paf::vector<paf::string> m_pendingItems;
	paf::common::JobSlots m_jobSlots;
	CountCallback m_callback;
	void *m_callbackArg;
};

typedef char VmcCellSourceSize[sizeof(VmcCellSource) == 0x6C ? 1 : -1];

#endif /* VSH_APP_GAME_GAMEDATA_VMC_ITEM_VISUALIZER_H */
