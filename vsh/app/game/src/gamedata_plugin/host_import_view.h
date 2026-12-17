#ifndef VSH_APP_GAME_GAMEDATA_HOST_IMPORT_VIEW_H
#define VSH_APP_GAME_GAMEDATA_HOST_IMPORT_VIEW_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <common/shared_ptr.h>
#include <widget/w_file_list.h>
#include <livespace_db/appinfo_sclient_g.h>
#include "host_export_view.h"
#include "host_import_item_visualizer.h"

class HostImportCellSource : public paf::ui::filelist::CellSource {
public:
	typedef void (*QueryCallback)(int32_t result, uint32_t count, void *userData);

	static const char *TypeName();

	HostImportCellSource(paf::common::SharedPtr<HostImportVisualizerFactoryBase> factory,
			     int32_t category, const paf::string &dir,
			     int32_t hostCategory, uint32_t parentHandle);
	virtual ~HostImportCellSource();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual bool IsDirty();
	virtual void Update(paf::ui::filelist::CellListAccessor &accessor);
	virtual int64_t GetID(int32_t index);
	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> GetVisualizer(
		paf::ui::filelist::VisualizerBindParam &param);
	virtual paf::math::v4 GetVisualSize();

	void SetQueryCallback(QueryCallback callback, void *userData);
	void Query(bool force);

	static void OnJobRemoved(uint32_t slotIndex,
				 paf::common::SharedPtr<paf::job::JobItem> job,
				 void *userData);

	paf::common::SharedPtr<HostImportVisualizerFactoryBase> m_factory;
	paf::string m_dir;
	uint32_t m_parentHandle;
	paf::vector<paf::common::SharedPtr<HostImportItemEntry> > m_items;
	paf::vector<paf::common::SharedPtr<HostImportItemEntry> > m_pendingItems;
	paf::common::JobSlots m_slots;
	int32_t m_category;
	bool m_dirty;
	int32_t m_hostCategory;
	QueryCallback m_callback;
	void *m_callbackArg;
};

typedef char HostImportCellSourceSize[sizeof(HostImportCellSource) == 0x6C ? 1 : -1];

class HostImportView {
public:
	typedef void (*CompleteCallback)(void *userData);

	HostImportView();
	virtual ~HostImportView();

	static HostImportView *GetInstance();
	static paf::vector<paf::common::SharedPtr<HostImportItemEntry> > GetCurrentItems();

	void SetupList(int32_t category, int32_t hostCategory, uint32_t parentHandle, const char *dirPath);
	void DeselectAll();
	void ReloadList(bool reloadSource, bool addGenListener);
	void RequestClose();
	void SelectAll();
	void ShowErrorDialog(int32_t errorCode);

	static void OnDummyCallback();
	static void OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnVisualizerCreated(HostImportItemVisualizer *vis, void *userData);
	static void OnInfoButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnDetailDialogClose(int32_t result, int32_t button, void *userData);
	static void OnActionBarEvent(int32_t eventId, void *userData);
	static void OnBackButton(int32_t type, paf::ui::Handler *handler,
				 paf::ui::Event *event, void *userData);
	static void OnAppInfoTimer(int32_t type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);
	static void OnQueryComplete(int32_t result, uint32_t count, void *userData);
	static void OnErrorDialogButton(int32_t dialogId, int32_t button, void *userData);
	static void OnSubConfirmComplete(const char *destPath, bool confirmed, void *userData);
	static void OnListGenerated(int32_t type, paf::ui::Handler *handler,
				    paf::ui::Event *event, void *userData);
	static void OnWaitDialogEvent(int32_t dialogId, int32_t button, void *userData);

	paf::ui::FileList *m_fileList;
	ContentDetailDialog *m_detailDialog;
	HostExportActionBar *m_actionBar;
	bool m_hasPendingReload;
	paf::vector<HostImportSelectedItem> m_selectedItems;
	int32_t m_category;
	HostImportCellSource *m_cellSource;
	bool m_isClosing;
	bool m_isOperating;
	bool m_isSubMode;
	int32_t m_dialogId;
	paf::string m_dirPath;
	bool m_hasFreeSpace;
	CompleteCallback m_onCompleteCallback;
	void *m_onCompleteArg;
	AppInfoSClientG m_appInfoClient;
};

typedef char HostImportViewSize[sizeof(HostImportView) == 0x50 ? 1 : -1];

extern HostImportView *g_hostImportView;

#endif /* VSH_APP_GAME_GAMEDATA_HOST_IMPORT_VIEW_H */
