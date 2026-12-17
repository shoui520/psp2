#ifndef VSH_APP_GAME_GAMEDATA_VMC_VIEWS_H
#define VSH_APP_GAME_GAMEDATA_VMC_VIEWS_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <widget/w_file_list.h>
#include <livespace_db/appinfo_sclient_g.h>
#include "host_export_view.h"
#include "host_import_view.h"
#include "vmc_item_visualizer.h"

struct VmcSlotEntry {
	uint8_t slotType;
	char title[64];
	char dirName[32];
};
typedef char VmcSlotEntrySize[sizeof(VmcSlotEntry) == 0x61 ? 1 : -1];

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<VmcSlotEntry>,
			      paf::allocator<paf::common::SharedPtr<VmcSlotEntry> >)
PAF_VECTOR_NOINLINE_CLEAR(paf::common::SharedPtr<VmcSlotEntry>,
			  paf::allocator<paf::common::SharedPtr<VmcSlotEntry> >)

class VmcSlotItemVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*CreatedCallback)(VmcSlotItemVisualizer *vis, void *userData);

	static const char *TypeName();

	VmcSlotItemVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			      const paf::IDParam &templateId, const paf::IDParam &itemId,
			      const paf::string &dir, const VmcSlotEntry &entry,
			      CreatedCallback onCreated, void *onCreatedArg);
	virtual ~VmcSlotItemVisualizer() {}

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Stop();

	virtual void UpdateText(const VmcSlotEntry *entry);
	virtual void UpdateIcon();

	static void JobRemovedCallback(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userData);

	paf::math::v2 m_buttonSize;
	paf::intrusive_ptr<paf::graph::Surface> m_icon;
	paf::string m_dirPath;
	paf::string m_relPath;
	VmcSlotEntry m_entry;
	CreatedCallback m_onCreated;
	void *m_onCreatedArg;
	paf::common::JobSlots m_itemJobSlots;
};
typedef char VmcSlotItemVisualizerSize[sizeof(VmcSlotItemVisualizer) == 0xD8 ? 1 : -1];

struct VmcSlotVisualizerFactoryParam {
	VmcSlotVisualizerFactoryParam(paf::Plugin *plugin,
				      VmcSlotItemVisualizer::CreatedCallback onCreated,
				      void *onCreatedArg);

	paf::Plugin *plugin;
	paf::IDParam templateId;
	paf::IDParam itemId;
	paf::math::v4 size;
	int32_t checkBoxMode;
	VmcSlotItemVisualizer::CreatedCallback onCreated;
	void *onCreatedArg;
};
typedef char VmcSlotVisualizerFactoryParamSize[sizeof(VmcSlotVisualizerFactoryParam) == 0x48 ? 1 : -1];

class VmcSlotVisualizerFactoryBase {
public:
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir, const VmcSlotEntry &entry) = 0;
	virtual paf::math::v4 GetVisualSize() = 0;
	virtual ~VmcSlotVisualizerFactoryBase() {}
};

class VmcSlotVisualizerFactory : public VmcSlotVisualizerFactoryBase {
public:
	VmcSlotVisualizerFactory(const VmcSlotVisualizerFactoryParam &param);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> Create(
		paf::ui::Widget *parent, const paf::string &dir, const VmcSlotEntry &entry);
	virtual paf::math::v4 GetVisualSize();
	virtual ~VmcSlotVisualizerFactory() {}

	void SetCheckBoxEnabled(int32_t enabled);

	VmcSlotVisualizerFactoryParam m_param;
};
typedef char VmcSlotVisualizerFactorySize[sizeof(VmcSlotVisualizerFactory) == 0x50 ? 1 : -1];

class VmcSlotCellSource : public paf::ui::filelist::CellSource {
public:
	typedef void (*CountCallback)(uint32_t count, void *userData);

	static const char *TypeName();

	VmcSlotCellSource(const paf::common::SharedPtr<VmcSlotVisualizerFactoryBase> &factory,
			  const paf::string &dir, const paf::string &subDir);
	virtual ~VmcSlotCellSource();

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

	paf::common::SharedPtr<VmcSlotVisualizerFactoryBase> m_factory;
	paf::string m_dir;
	paf::string m_subDir;
	bool m_dirty;
	paf::vector<paf::common::SharedPtr<VmcSlotEntry> > m_entries;
	paf::vector<paf::common::SharedPtr<VmcSlotEntry> > m_pendingEntries;
	paf::common::JobSlots m_slots;
	CountCallback m_callback;
	void *m_callbackArg;
};
typedef char VmcSlotCellSourceSize[sizeof(VmcSlotCellSource) == 0x6C ? 1 : -1];

class VmcSlotView {
public:
	typedef void (*CloseCallback)(void *userData);

	__attribute__((noinline)) VmcSlotView();
	virtual ~VmcSlotView();

	static VmcSlotView *GetInstance();

	void Open(const char *title, const char *dirPath);
	void DeselectAll();
	void ReloadList(bool addGenListener);
	void RequestClose();
	void RefreshIfIdle();
	void SelectAll();

	static void OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnVisualizerCreated(VmcSlotItemVisualizer *vis, void *userData);
	static void OnActionBarEvent(int32_t eventId, void *userData);
	static void OnBackButton(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);
	static void OnAppInfoTimer(int32_t type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);
	static void OnQueryCount(uint32_t count, void *userData);
	static void OnGroupSelected(const void *groupResult, bool selected, void *userData);
	static void OnListGenerated(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);

	paf::ui::FileList *m_fileList;
	ContentDetailDialog *m_detailDialog;
	HostExportActionBar *m_actionBar;
	bool m_hasPendingReload;
	paf::vector<HostBackupItem> m_selectedItems;
	int32_t m_category;
	VmcSlotCellSource *m_cellSource;
	bool m_isClosing;
	bool m_isOperating;
	paf::string m_dirPath;
	paf::string m_title;
	CloseCallback m_closeCallback;
	void *m_closeCallbackArg;
	AppInfoSClientG m_appInfoClient;
};
typedef char VmcSlotViewSize[sizeof(VmcSlotView) == 0x54 ? 1 : -1];

class VmcListView {
public:
	typedef void (*SelectCallback)(const char *dirPath, bool selected, void *userData);

	VmcListView()
		: m_fileList(NULL),
		  m_cellSource(NULL),
		  m_hasBackHandler(false)
	{
	}
	virtual ~VmcListView();

	static VmcListView *GetInstance();

	void ReloadList();
	void Open(bool pickerMode, SelectCallback cb, void *userData);
	void ReloadAndNotify();

	static void OnSlotViewClosed(void *userData);
	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnVisualizerCreated(VmcItemVisualizer *vis, void *userData);
	static void OnBackButton(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);
	static void OnQueryCount(uint32_t count, void *userData);

	paf::ui::FileList *m_fileList;
	paf::string m_widgetName;
	bool m_isPickerMode;
	SelectCallback m_selectCallback;
	void *m_selectCallbackArg;
	VmcCellSource *m_cellSource;
	bool m_hasBackHandler;
};
typedef char VmcListViewSize[sizeof(VmcListView) == 0x28 ? 1 : -1];

struct HostImportGroupSelection {
	uint32_t objectHandle;
	uint32_t reserved;
	uint64_t size;
};
typedef char HostImportGroupSelectionSize[sizeof(HostImportGroupSelection) == 0x10 ? 1 : -1];

class HostImportGroupView {
public:
	typedef void (*SelectCallback)(const HostImportGroupSelection *sel, bool selected,
				       void *userData);

	HostImportGroupView()
		: m_fileList(NULL),
		  m_cellSource(NULL),
		  m_isClosing(false),
		  m_dialogId(-1),
		  m_hasBackHandler(false)
	{
	}
	virtual ~HostImportGroupView();

	static HostImportGroupView *GetInstance();

	void Open(bool pickerMode, SelectCallback cb, void *userData);
	void ReloadList(bool forceReload);
	void NotifyHostCategory();
	void ShowErrorDialog(int32_t errorCode);

	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnVisualizerCreated(HostImportItemVisualizer *vis, void *userData);
	static void OnBackButton(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);
	static void OnImportViewClosed(void *userData);
	static void OnQueryComplete(int32_t result, uint32_t count, void *userData);
	static void OnErrorDialogButton(int32_t dialogId, int32_t button, void *userData);
	static void OnWaitDialogEvent(int32_t dialogId, int32_t button, void *userData);

	paf::ui::FileList *m_fileList;
	paf::string m_widgetName;
	HostImportCellSource *m_cellSource;
	bool m_isClosing;
	int32_t m_dialogId;
	bool m_isPickerMode;
	SelectCallback m_selectCallback;
	void *m_selectCallbackArg;
	bool m_hasBackHandler;
	AppInfoSClientG m_appInfoClient;
};
typedef char HostImportGroupViewSize[sizeof(HostImportGroupView) == 0x34 ? 1 : -1];

extern VmcSlotView *g_vmcSlotView;
extern VmcListView *g_vmcListView;
extern HostImportGroupView *g_hostImportGroupView;

#endif /* VSH_APP_GAME_GAMEDATA_VMC_VIEWS_H */
