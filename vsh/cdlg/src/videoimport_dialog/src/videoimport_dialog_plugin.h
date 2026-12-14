/*
 * SceVideoImportDialogPlugin (vs0:sys/external/libcdlg_videoimport.suprx):
 * plugin entry, CommonDialogMain work-memory bridge, SceVideoImportDialog,
 * VideoImportMainPage, and SceVideoImportVideoGetResultJob.
 */
#ifndef VIDEOIMPORT_DIALOG_PLUGIN_H
#define VIDEOIMPORT_DIALOG_PLUGIN_H

#include <scetypes.h>
#include <common_dialog.h>
#include <videoimport_dialog.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <math/using_vectormath/v4.h>
#include <allocator/heap_allocator.h>
#include <common/job_slots.h>
#include <versatileparam/idparam.h>
#include <widget/core/widget.h>
#include <widget/w_file_list.h>
#include "../../cdlg_mgr/common_dialog_mgr.h"
#include "../../cdlg_main/common_dialog_main.h"
#include "../../photoreview_dialog/src/event_dispatcher.h"
#include "../../photoreview_dialog/src/dialog_page.h"
#include "../../photoreview_dialog/src/gui_dialog.h"
#include "../../photoreview_dialog/src/photoreview_dialog_plugin.h"
#include "../../companion_dialog/src/furl_stack.h"
#include "filelist/db_filelist.h"
#include "video_title_bar.h"
#include "video_list_base.h"
#include "video_list_view.h"
#include "video_top_view.h"
#include "video_item_view.h"
#include "video_content_view.h"

#define VIDEOIMPORT_DIALOG_ERROR_NO_WORK_MEMORY		(-2146396512)	/* 0x801096A0 */
#define VIDEOIMPORT_DIALOG_ERROR_API_NAME		(-2146396511)	/* 0x801096A1 */
#define VIDEOIMPORT_DIALOG_ERROR_NO_VIDEO		(-2146396510)	/* 0x801096A2 */
#define VIDEOIMPORT_DIALOG_ERROR_DB_EXEC		(-2146396508)	/* 0x801096A4 */
#define VIDEOIMPORT_DIALOG_ERROR_DB_QUERY		(-2146396507)	/* 0x801096A5 */
#define VIDEOIMPORT_DIALOG_ERROR_INVALID_ITEM		(-2147351425)	/* 0x8002047F */

typedef void (*VideoImportResultCallback)(const SceVideoImportDialogResult *result, void *userData);

class SceVideoImportDialog;

/* Background job resolving selected video rowids into SceVideoImportDialogItemData entries. */
class SceVideoImportVideoGetResultJob : public paf::common::SlotJobItem {
public:
	SceVideoImportVideoGetResultJob(
		paf::intrusive_ptr<filelist::BasicSelectionManager> selection,
		const SceVideoImportDialogParam *param,
		SceVideoImportDialog *dialog);
	virtual ~SceVideoImportVideoGetResultJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	paf::intrusive_ptr<filelist::BasicSelectionManager> m_selection;
	const SceVideoImportDialogParam *m_param;
	SceVideoImportDialog *m_dialog;
	SceUInt32 m_importedCount;
	SceInt32 m_jobResult;
};

/* Layout metrics and widget IDs adapted to infobar visibility (96 bytes). */
struct VideoMainPageLayout {
	VideoMainPageLayout();

	paf::math::v4 bgColor;
	paf::math::v4 listSize;
	paf::math::v4 listPos;
	paf::IDParam titleBgId;
	paf::IDParam titleItemId;
	paf::math::v4 cancelBtnPos;
};

/* Pushed view entry tracked alongside FurlStack (12 bytes). */
struct VideoViewStackEntry {
	VideoListBase *view;
	paf::ui::Widget *plane;
	paf::ui::FileList *fileList;
};

/* Main video browser page hosting FurlStack, title/select bars, and all 4 video views. */
class VideoImportMainPage : public EventDispatcher, public DialogPage, public EventListener {
public:
	explicit VideoImportMainPage(paf::Plugin *plugin);
	virtual ~VideoImportMainPage();

	virtual int Open();
	virtual int Close();
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnHidden();
	virtual void OnEmptyInfoShown(const paf::IDParam &templateId, paf::ui::Widget *widget);

	void SetCommonParam(SceInt32 infobarShown, const paf::math::v4 &bgColor);
	SceInt32 SetImportParam(SceInt32 mode, SceUInt32 visibleCategory, SceUInt32 filterType,
				const paf::vector<paf::string> &titleIdFilters);
	paf::intrusive_ptr<filelist::BasicSelectionManager> GetSelectionManager();

private:
	void HideBackShowCancel();
	void ShowBackHideCancel();
	paf::ui::FileList *GetCurrentFileList();
	void PushView(VideoListBase *view, const VideoTitleItem &titleItem);
	void PopView(FurlStack *stack, VideoImportMainPage *page);

	void PushInitialView();
	void PushAllVideosView();
	void PushFoldersView();
	void PushFolderItemsView(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	void PushContentInfoView(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	void OnTopViewEvent(int32_t event, const VideoListEvent *listEvent);
	void OnFolderViewEvent(int32_t event, const VideoListEvent *listEvent);
	void OnItemViewEvent(int32_t event, const VideoItemEvent *itemEvent);
	void OnSelectBarEvent(int32_t event, const paf::IDParam *buttonId);

	static void PopAnimEndCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
				       void *argA, void *userdata, void *argC);
	static void EmptyInfoShownCallback(const paf::IDParam &templateId, paf::ui::Widget *widget,
					   void *userdata);

	FurlStack m_furlStack;
	VideoTitleBar m_titleBar;
	VideoSelectBar m_selectBar;
	VideoTopView m_topView;
	VideoItemView m_itemView;
	VideoListView m_folderView;
	VideoContentView m_contentView;
	VideoListBase *m_currentView;
	SceInt32 m_mode;
	SceUInt32 m_visibleCategory;
	SceUInt32 m_filterType;
	char m_selfTitleId[16];
	paf::vector<paf::string> m_titleIdFilters;
	SceInt32 m_parentalLevel;
	paf::vector<VideoViewStackEntry> m_viewStack;
	paf::memory::HeapAllocator *m_heap;
	void *m_reservedPtr;
	VideoMainPageLayout m_layoutConfig;
};

/* Top-level plugin application coordinating DB mount, main page, error dialog, and result job. */
class SceVideoImportDialog : public EventListener, public PluginApp {
public:
	explicit SceVideoImportDialog(paf::Plugin *plugin);
	virtual ~SceVideoImportDialog();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual int Init(paf::Plugin *plugin);
	virtual int Start(paf::Plugin *plugin);
	virtual int Stop(paf::Plugin *plugin);
	virtual int Exit(paf::Plugin *plugin);
	virtual void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);

	SceInt32 SetCommonParam(SceInt32 infobarShown, const SceCommonDialogColor *bgColor);
	SceInt32 SetImportParam(const SceVideoImportDialogParam *param,
				VideoImportResultCallback callback, void *userData);

private:
	SceInt32 MountDatabase(paf::string *outDbPath);
	SceInt32 InitStandalone(paf::Plugin *plugin);
	void OpenErrorDialog(SceInt32 errorCode);
	SceInt32 StartGetResultJob();

	static void JobRemovedCallback(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userdata);

	bool m_standalone;
	bool m_mounted;
	char m_mountPoint[16];
	VideoImportMainPage m_mainPage;
	SceVideoImportDialogParam m_param;
	SceVideoImportDialogResult m_result;
	VideoImportResultCallback m_callback;
	void *m_callbackUserData;
	GuiMessageDialog m_msgDialog;
	paf::common::JobSlots m_jobSlots;
};

#endif /* VIDEOIMPORT_DIALOG_PLUGIN_H */
