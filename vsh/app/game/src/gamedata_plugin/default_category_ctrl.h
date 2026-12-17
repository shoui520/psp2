#ifndef VSH_APP_GAME_GAMEDATA_DEFAULT_CATEGORY_CTRL_H
#define VSH_APP_GAME_GAMEDATA_DEFAULT_CATEGORY_CTRL_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <job/job.h>
#include <widget/w_file_list.h>
#include <livespace_db/appinfo_sclient_g.h>
#include "gamedata_plugin.h"
#include "host_export_view.h"

class DeleteActionBar {
public:
	typedef void (*EventCallback)(int32_t eventId, void *userData);

	DeleteActionBar(EventCallback cb, void *userData);
	virtual ~DeleteActionBar();

	void Open();
	void Close();
	void SetDeleteButtonEnabled(bool enabled);
	void StartDelete(const paf::vector<paf::string> &ids, int32_t deleteCategory);
	void ShowPspGameRunningError();
	void CloseImmediate();
	void AttachFileList(paf::ui::FileList *fileList);

	static void OnCancelBtn(int32_t type, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userData);
	static void OnDeleteBtn(int32_t type, paf::ui::Handler *handler,
				paf::ui::Event *event, void *userData);
	static void OnConfirmDialogResult(int32_t dialogId, int32_t button, void *userData);
	static void OnErrorDialogClose(int32_t dialogId, int32_t button, void *userData);
	static void OnEmptyDialogClose(int32_t dialogId, int32_t button, void *userData);
	static void OnDeleteJobDone(int32_t result, void *userData);

	paf::ui::Widget *m_barWidget;
	EventCallback m_callback;
	void *m_userData;
	int32_t m_dialogId;
	paf::job::JobQueue *m_jobQueue;
	int32_t m_flags;
	paf::vector<paf::string> m_targetIds;
	int32_t m_deleteCategory;
};
typedef char DeleteActionBarSize[sizeof(DeleteActionBar) == 0x30 ? 1 : -1];

struct AddcontSubItemInfo {
	char title[0x104];
	paf::wstring detailTextPrimary;
	uint64_t size;
	paf::wstring detailTextSecondary;
	paf::wstring detailTextTertiary;
	paf::wstring detailTextQuaternary;
};

class DefaultCategoryController {
public:
	DefaultCategoryController();
	virtual ~DefaultCategoryController();

	void OpenCategory(int32_t mode);
	void SetSelectMode(bool selectMode, paf::ui::FileList *fileList);
	void ReloadList();

	static void UpdateLockedItem(AppDataItemVisualizer *vis, DefaultCategoryController *self);

	static void OnAddcontItemDetail(int32_t unused, const char *contentId,
					const AddcontSubItemInfo *item, void *userData);
	static void OnCheckBoxDecide(int32_t type, paf::ui::Handler *handler,
				     paf::ui::Event *event, void *userData);
	static void OnItemButtonDecide(int32_t type, paf::ui::Handler *handler,
				       paf::ui::Event *event, void *userData);
	static void OnVisualizerLoaded(AppDataItemVisualizer *vis, void *userData);
	static void OnVisualizerCreated(AppDataItemVisualizer *vis, void *userData);
	static void OnDetailDialogClose(int32_t result, int32_t button, void *userData);
	static void OnSubDetailDialogClose(int32_t result, int32_t button, void *userData);
	static void OnActionBarEvent(int32_t eventId, void *userData);
	static void OnListDestroy(int32_t type, paf::ui::Handler *handler,
				  paf::ui::Event *event, void *userData);
	static void OnTitleSlideBack();
	static void OnOptionButtonDecide(int32_t type, paf::ui::Handler *handler,
					 paf::ui::Event *event, void *userData);
	static void OnOptionPopupClose(int32_t result, void *userData);
	static void OnAppInfoTimer(int32_t type, paf::ui::Handler *handler,
				   paf::ui::Event *event, void *userData);
	static void OnQueryComplete(int32_t result, uint32_t count, void *userData);

	paf::ui::FileList *m_fileList;
	paf::string m_listId;
	ContentDetailDialog *m_detailDialog;
	ContentDetailDialog *m_subDetailDialog;
	DeleteActionBar *m_actionBar;
	bool m_selectMode;
	paf::vector<paf::string> m_selectedIds;
	int32_t m_mode;
	int32_t m_deleteCategory;
	AppDataCellSource *m_cellSource;
	AppDataItemVisualizer *m_selectedVisualizer;
	AppInfoSClientG m_appInfoClient;
};
typedef char DefaultCategoryControllerSize[sizeof(DefaultCategoryController) == 0x48 ? 1 : -1];

extern void gamedataOpenAddcontSubList(const paf::vector<paf::string> *paths, const char *contentId,
				       const char *title, bool allJobsDone,
				       DefaultCategoryController *ctrl);
extern void gamedataCloseAddcontSubList();
extern void gamedataRefreshAddcontSubList(const paf::vector<paf::string> *paths,
					  const char *contentId, const char *title,
					  DefaultCategoryController *ctrl);

#endif /* VSH_APP_GAME_GAMEDATA_DEFAULT_CATEGORY_CTRL_H */
