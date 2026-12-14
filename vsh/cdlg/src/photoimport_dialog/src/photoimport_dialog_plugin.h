/*
 * ScePhotoImportDialogPlugin (vs0:sys/external/libcdlg_photoimport.suprx):
 * plugin entry, CommonDialogMain work-memory bridge, ScePhotoImportDialog,
 * PhotoImportMainPage, and ScePhotoImportPhotoGetResultJob.
 */
#ifndef PHOTOIMPORT_DIALOG_PLUGIN_H
#define PHOTOIMPORT_DIALOG_PLUGIN_H

#include <scetypes.h>
#include <common_dialog.h>
#include <photoimport_dialog.h>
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
#include "photo_title_bar.h"
#include "photo_list_base.h"
#include "photo_grid_view.h"
#include "photo_list_view.h"
#include "photo_visualizer.h"

#define PHOTOIMPORT_DIALOG_ERROR_NO_WORK_MEMORY		(-2146428000)	/* 0x80101BA0 */
#define PHOTOIMPORT_DIALOG_ERROR_API_NAME		(-2146427999)	/* 0x80101BA1 */
#define PHOTOIMPORT_DIALOG_ERROR_NO_PHOTO		(-2146427998)	/* 0x80101BA2 */
#define PHOTOIMPORT_DIALOG_ERROR_DB_EXEC		(-2146427996)	/* 0x80101BA4 */
#define PHOTOIMPORT_DIALOG_ERROR_DB_QUERY		(-2146427995)	/* 0x80101BA5 */
#define PHOTOIMPORT_DIALOG_ERROR_INVALID_ITEM		(-2147351425)	/* 0x8002047F */

typedef void (*PhotoImportResultCallback)(const ScePhotoImportDialogResult *result, void *userData);

class ScePhotoImportDialog;

/* Background job resolving selected photo rowids into ScePhotoImportDialogItemData entries. */
class ScePhotoImportPhotoGetResultJob : public paf::common::SlotJobItem {
public:
	ScePhotoImportPhotoGetResultJob(
		paf::intrusive_ptr<filelist::BasicSelectionManager> selection,
		const ScePhotoImportDialogParam *param,
		ScePhotoImportDialog *dialog);
	virtual ~ScePhotoImportPhotoGetResultJob();

	virtual SceInt32 Run();
	virtual void Finish(SceInt32 result);

	paf::intrusive_ptr<filelist::BasicSelectionManager> m_selection;
	const ScePhotoImportDialogParam *m_param;
	ScePhotoImportDialog *m_dialog;
	SceUInt32 m_importedCount;
	SceInt32 m_jobResult;
};

/* Layout metrics and widget IDs adapted to infobar visibility (96 bytes). */
struct PhotoMainPageLayout {
	PhotoMainPageLayout();

	paf::math::v4 bgColor;
	paf::math::v4 listSize;
	paf::math::v4 listPos;
	paf::IDParam titleBgId;
	paf::IDParam titleItemId;
	paf::math::v4 cancelBtnPos;
};

/* Pushed view entry tracked alongside FurlStack (12 bytes). */
struct PhotoViewStackEntry {
	PhotoListBase *view;
	paf::ui::Widget *plane;
	paf::ui::FileList *fileList;
};

/* Main photo browser page hosting FurlStack, title/select bars, and all 7 photo views. */
class PhotoImportMainPage : public EventDispatcher, public DialogPage, public EventListener {
public:
	explicit PhotoImportMainPage(paf::Plugin *plugin);
	virtual ~PhotoImportMainPage();

	virtual int Open();
	virtual int Close();
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnHidden();
	virtual void OnEmptyInfoShown(const paf::IDParam &templateId, paf::ui::Widget *widget);

	void SetCommonParam(SceInt32 infobarShown, const paf::math::v4 &bgColor);
	SceInt32 SetImportParam(SceInt32 mode, SceUInt32 visibleCategory);
	paf::intrusive_ptr<filelist::BasicSelectionManager> GetSelectionManager();

private:
	void HideBackShowCancel();
	void ShowBackHideCancel();
	paf::ui::FileList *GetCurrentFileList();
	void PushView(PhotoListBase *view, const PhotoTitleItem &titleItem);
	void PopView(FurlStack *stack, PhotoImportMainPage *page);

	void PushInitialView();
	void PushAllView();
	void PushCameraView();
	void PushScreenshotsView();
	void PushAlbumsView();
	void PushMonthsView();
	void PushYearsView();
	void PushAlbumView(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	void PushScreenshotGroupView(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	void PushMonthGroupView(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);
	void PushYearGroupView(paf::intrusive_ptr<filelist::DBRecordAccessor> accessor);

	void OnTopViewEvent(int32_t event, const PhotoListEvent *listEvent);
	void OnYearViewEvent(int32_t event, const PhotoListEvent *listEvent);
	void OnMonthViewEvent(int32_t event, const PhotoListEvent *listEvent);
	void OnScreenshotViewEvent(int32_t event, const PhotoListEvent *listEvent);
	void OnPlaylistViewEvent(int32_t event, const PhotoListEvent *listEvent);
	void OnGridEvent(int32_t event, void *arg);
	void OnSelectBarEvent(int32_t event, const paf::IDParam *buttonId);

	static void PopAnimEndCallback(paf::Timer *timer, paf::ui::AnimListener *listener,
				       void *argA, void *userdata, void *argC);
	static void EmptyInfoShownCallback(const paf::IDParam &templateId, paf::ui::Widget *widget,
					   void *userdata);

	FurlStack m_furlStack;
	PhotoTitleBar m_titleBar;
	PhotoSelectBar m_selectBar;
	PhotoTopView m_topView;
	PhotoGridView m_gridView;
	PhotoPlaylistView m_playlistView;
	PhotoPlaylistGridView m_playlistGridView;
	PhotoYearView m_yearView;
	PhotoMonthView m_monthView;
	PhotoScreenshotView m_screenshotView;
	PhotoListBase *m_currentView;
	SceInt32 m_mode;
	SceUInt32 m_visibleCategory;
	paf::vector<PhotoViewStackEntry> m_viewStack;
	paf::memory::HeapAllocator *m_heap;
	photoimport::PhotoThumbCache *m_thumbCache;
	PhotoMainPageLayout m_layoutConfig;
};

/* Top-level plugin application coordinating DB mount, main page, error dialog, and result job. */
class ScePhotoImportDialog : public EventListener, public PluginApp {
public:
	explicit ScePhotoImportDialog(paf::Plugin *plugin);
	virtual ~ScePhotoImportDialog();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual int Init(paf::Plugin *plugin);
	virtual int Start(paf::Plugin *plugin);
	virtual int Stop(paf::Plugin *plugin);
	virtual int Exit(paf::Plugin *plugin);
	virtual void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> job);

	SceInt32 SetCommonParam(SceInt32 infobarShown, const SceCommonDialogColor *bgColor);
	SceInt32 SetImportParam(const ScePhotoImportDialogParam *param,
				PhotoImportResultCallback callback, void *userData);

private:
	SceInt32 MountPhotoDb(paf::string &outDbPath);
	SceInt32 InitStandaloneParam(paf::Plugin *plugin);
	void ShowErrorDialog(SceInt32 errorCode);
	SceInt32 StartGetResultJob();

	static void JobRemovedCallback(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> job,
				       void *userdata);

	bool m_standalone;
	bool m_mounted;
	char m_mountPoint[16];
	PhotoImportMainPage m_mainPage;
	ScePhotoImportDialogParam m_param;
	ScePhotoImportDialogResult m_result;
	PhotoImportResultCallback m_callback;
	void *m_callbackUserData;
	GuiMessageDialog m_msgDialog;
	paf::common::JobSlots m_jobSlots;
};

#endif /* PHOTOIMPORT_DIALOG_PLUGIN_H */
