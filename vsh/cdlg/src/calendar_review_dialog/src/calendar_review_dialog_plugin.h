/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * internal interfaces for the Calendar Review common dialog plugin, views,
 * models, visualizers, jobs, and date/color utilities.
 */
#ifndef CALENDAR_REVIEW_DIALOG_PLUGIN_H
#define CALENDAR_REVIEW_DIALOG_PLUGIN_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <common_dialog.h>
#include <plugin.h>
#include <std/string>
#include <std/vector>
#include <std/map>
#include <std/memory>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <datetime/datetime.h>
#include <graphics/surface/surface.h>
#include <job/job.h>
#include <math/using_vectormath/v4.h>
#include <allocator/heap_allocator.h>
#include <thread/thread.h>
#include <widget/core/widget.h>
#include <widget/w_text.h>
#include <widget/w_plane_button.h>
#include <widget/w_list_view.h>
#include <widget/w_file_list.h>
#include <file/httpfile.h>
#include "../../cdlg_mgr/common_dialog_mgr.h"
#include "../../cdlg_main/common_dialog_main.h"
#include "../../photoreview_dialog/src/photoreview_dialog_plugin.h"
#include "../../photoreview_dialog/src/dialog_page.h"
#include "../../photoreview_dialog/src/event_dispatcher.h"
#include "../../photoreview_dialog/src/gui_dialog.h"
#include "../../photoreview_dialog/src/input_listener.h"
#include "../../../app/shell/src/filelist/filelist_internal.h"
#include "calendar_core_types.h"

/* Plugin work-memory lock error codes (matching SceCalendarDialogPlugin) */
#define CALENDAR_REVIEW_ERROR_NO_WORK_MEMORY	(-2146399840)	/* 0x801089A0 */
#define CALENDAR_REVIEW_ERROR_API_NAME		(-2146399839)	/* 0x801089A1 */

/* Calendar review dialog result error codes */
#define CALENDAR_REVIEW_ERR_INVALID_PARAM	(-2146399997)	/* 0x80108903 */
#define CALENDAR_REVIEW_ERR_NO_CALENDAR		(-2146399996)	/* 0x80108904 */
#define CALENDAR_REVIEW_ERR_TOO_MANY_EVENTS	(-2146399995)	/* 0x80108905 */
#define CALENDAR_REVIEW_ERR_READ_ONLY		(-2146399994)	/* 0x80108906 */
#define CALENDAR_REVIEW_ERR_REGISTER_FAILED	(-2146399993)	/* 0x80108907 */

/* CalendarReviewDialogParam::dialogData[1064] payload layout */
struct CalendarReviewDialogPayload {
	char fileName[1024];
	void *workMemory;
	SceInt32 mode;
	SceUInt8 reserved[32];
};

typedef char CalendarReviewDialogPayloadSizeCheck[
	sizeof(CalendarReviewDialogPayload) == 1064 ? 1 : -1];

/* CalendarReviewView -> CalendarReviewDialog events */
enum CalendarReviewViewEvent {
	CALREV_VIEW_EVENT_RESULT = 0,
	CALREV_VIEW_EVENT_OK     = 1,
	CALREV_VIEW_EVENT_CLOSED = 2
};

/* CalendarReviewModel -> CalendarReviewView events */
enum CalendarReviewModelEvent {
	CALREV_MODEL_EVENT_PARSED     = 0,
	CALREV_MODEL_EVENT_REGISTERED = 1,
	CALREV_MODEL_EVENT_CAL_LIST   = 2
};

/* CalendarReviewView subview IDs */
enum CalendarReviewSubviewId {
	CALREV_SUBVIEW_NONE     = 0,
	CALREV_SUBVIEW_LIST     = 1,
	CALREV_SUBVIEW_DETAIL   = 2,
	CALREV_SUBVIEW_CAL_SEL  = 3
};
PAF_VECTOR_NOINLINE_RESERVE_TYPE(CalendarReviewSubviewId, paf::allocator<CalendarReviewSubviewId>)

/* ScheduleDetailView -> CalendarReviewView action events */
enum CalendarDetailActionEvent {
	CALREV_DETAIL_STORE_PRODUCT  = 0,
	CALREV_DETAIL_STORE_CATEGORY = 1,
	CALREV_DETAIL_LAUNCH_URI     = 2,
	CALREV_DETAIL_LAUNCH_MAILTO  = 3,
	CALREV_DETAIL_LAUNCH_MAP     = 4
};

struct ShellPopupListItem;

class CalendarViewBase;
class ScheduleDetailView;
class ScheduleListView;
class CalendarSelectView;

/*
 * CalendarScheduleList (20 bytes): sorted vector of CalendarSchedule backed by
 * the dialog's 2 MiB heap allocator (0x81007730..0x81008090).
 */
class CalendarScheduleList {
public:
	explicit CalendarScheduleList(paf::memory::HeapAllocator *heap)
		: m_list(CalHeapAllocator<CalendarSchedule>(heap))
	{
		m_list.clear();
	}
	virtual ~CalendarScheduleList();

	int GetCount() const;
	const CalendarSchedule *GetAt(int index) const;
	CalendarSchedule *GetMutableAt(int index)
	{
		if ((unsigned int)index >= m_list.size())
			return NULL;
		return &m_list[(unsigned int)index];
	}
	void Add(const CalendarSchedule &schedule);
	void Clear();
	void Sort();

	paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> > m_list;
};

/*
 * AvatarModel (0x4040 bytes): fetches and caches NP user avatar URLs via
 * SceNpUtility lookup service (0x81004b78..0x81004fe8).
 */
class AvatarModel {
public:
	AvatarModel();
	virtual ~AvatarModel();

	int Initialize();
	int Terminate();
	int GetAvatarUrl(const paf::string &onlineId, paf::string &outUrl);
	void Abort();

private:
	uint8_t m_npMem[0x4000];
	paf::thread::Mutex m_mutex;
	paf::map<paf::string, paf::string> m_cache;
	bool m_npLoaded;
	bool m_npUtilLoaded;
	SceInt32 m_reqId;
};

/*
 * CalendarReviewModel (0x6C bytes): owns the parsed CalendarScheduleList,
 * available CalendarList, selection indices, and background JobQueue
 * (0x81005bec..0x81007730).
 */
class CalendarReviewModel : public EventDispatcher {
public:
	CalendarReviewModel();
	virtual ~CalendarReviewModel();

	int Initialize();
	int Terminate();
	void SetSource(const paf::string &icsPath, paf::memory::HeapAllocator *heap);
	int StartParseIcs();
	int GetScheduleCount() const;
	const CalendarSchedule *GetSchedule(int index) const;
	const CalendarSchedule *GetSelectedSchedule() const
	{
		return GetSchedule(m_selectedScheduleIdx);
	}
	void SetSelectedScheduleIndex(int index)
	{
		m_selectedScheduleIdx = index;
	}
	int GetSelectedScheduleIndex() const
	{
		return m_selectedScheduleIdx;
	}
	int StartRegisterSchedule();
	int StartReadCalendarList();
	int GetCalendarCount() const;
	CalendarCollection *GetCalendar(int index) const;
	void SetSelectedCalendarIndex(int index)
	{
		m_selectedCalendarIdx = index;
	}
	int GetSelectedCalendarIndex() const
	{
		return m_selectedCalendarIdx;
	}

	void OnJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> item);
	static void JobRemovedCB(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> item,
				 void *userdata);

	paf::string m_icsPath;
	paf::memory::HeapAllocator *m_heap;
	CalendarScheduleList *m_scheduleList;
	CalendarList m_calendarList;
	int32_t m_selectedScheduleIdx;
	int32_t m_selectedCalendarIdx;
	paf::job::JobQueue *m_jobQueue;
	paf::common::JobSlots m_jobSlots;
};

/*
 * CalendarReviewModelManager singleton (0x81004fe8..0x81005bec).
 */
class CalendarReviewModelManager {
public:
	static CalendarReviewModelManager *Instance();
	static void Destroy();

	CalendarReviewModel *GetReviewModel();
	AvatarModel *GetAvatarModel();

private:
	CalendarReviewModelManager();
	virtual ~CalendarReviewModelManager();

	CalendarReviewModel *m_reviewModel;
	AvatarModel *m_avatarModel;
};

/*
 * CalendarViewBase (40 bytes): abstract base for CalendarReviewView subviews
 * (0x8100a438..0x8100a860).
 */
class CalendarViewBase : public EventDispatcher {
public:
	explicit CalendarViewBase(paf::Plugin *plugin);
	virtual ~CalendarViewBase();

	static const char *TypeName();
	virtual bool IsTypeOf(const char *name) const;
	virtual const char *GetTypeName() const;
	virtual int Create(paf::ui::Widget *parent) = 0;
	virtual int Destroy() = 0;
	virtual int Update() = 0;
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnItemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnUnused();

	int OpenTemplate(paf::ui::Widget *parent, const paf::IDParam &tmplId,
			 const paf::IDParam &rootId);
	int CloseTemplate();
	void Show(float timeMs, float delayMs);
	void Hide(float timeMs, float delayMs);
	bool IsCreated() const;
	paf::ui::Widget *GetRoot() const;
	paf::ui::Widget *FindChild(const paf::IDParam &id, int32_t opt);
	void AttachDecideHandler(paf::ui::Widget *widget);
	void AttachItemDecideHandler(paf::ui::Widget *widget);

	static void DecideCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
			     void *userdata);
	static void ItemDecideCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				 void *userdata);

	paf::Plugin *m_plugin;
	paf::ui::Widget *m_root;
};

/*
 * CalendarSelectView (40 bytes): target calendar picker list
 * (0x81008090..0x8100a438).
 */
class CalendarSelectView : public CalendarViewBase {
public:
	explicit CalendarSelectView(paf::Plugin *plugin);
	virtual ~CalendarSelectView();

	virtual int Create(paf::ui::Widget *parent);
	virtual int Destroy();
	virtual int Update();
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnItemDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	void PopulateList();
	paf::ui::ListItem *CreateCalendarItem(paf::ui::Widget *parent, int index);
};

/*
 * ScheduleDetailView (92 bytes): scrollable event detail view with 10 cell
 * sections, clickable links, and async avatar loading (0x8100a860..0x810119a8).
 */
class ScheduleDetailView : public CalendarViewBase {
public:
	explicit ScheduleDetailView(paf::Plugin *plugin);
	virtual ~ScheduleDetailView();

	virtual int Create(paf::ui::Widget *parent);
	virtual int Destroy();
	virtual int Update();
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnTextLinkPress(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);

	void CancelAvatarJobs();
	void CalcInitialCellHeights();
	paf::ui::ListView *CreateListView(paf::ui::Widget *parent);
	paf::ui::ListView *FindListView();
	paf::ui::ListItem *CreateDetailListItem(paf::ui::Widget *parent,
						paf::ui::ListView *listView, int cellIndex);
	void ApplyCellSize(paf::ui::ListView *listView, paf::ui::Widget *item, int cellIndex);
	void PopulateCell(paf::ui::ListView *listView, paf::ui::Widget *item, int cellIndex,
			  const CalendarSchedule *schedule);
	void AppendDivider(paf::ui::Widget *item);
	void SetupActionButton(paf::ui::Widget *item, int actionKind);
	void AdjustTitleTextMargin(paf::ui::Text *text, int lineKind);
	void BuildMultilineSection(paf::ui::ListView *listView, paf::ui::Widget *item,
				   const paf::wstring &label, const paf::wstring &body,
				   bool dynamicHeight, bool detectLinks);
	void BuildTwoColumnSection(paf::ui::Widget *item, const paf::wstring &label,
				   const paf::wstring &value, bool dynamicHeight, bool singleLine);
	void BuildSimpleLabelSection(paf::ui::ListView *listView, paf::ui::Widget *item,
				     const paf::wstring &label, const paf::wstring &value,
				     bool dynamicHeight, bool useShortTemplate);
	void BuildDateTimeSection(paf::ui::Widget *item, const paf::wstring &label,
				  const paf::wstring &dateText, const paf::wstring &timeText);
	void BuildFriendsSection(paf::ui::Widget *item, const paf::wstring &label,
				 const CalendarSchedule *schedule);
	paf::wstring FormatAlarmText(const CalendarSchedule *schedule);
	paf::wstring FormatRecurrenceText(const CalendarSchedule *schedule);
	paf::wstring FormatHeaderTimeText(const CalendarSchedule *schedule);
	bool PopulateHeaderCell(paf::ui::Widget *item, const CalendarSchedule *schedule);
	bool PopulateStartCell(paf::ui::Widget *item, const CalendarSchedule *schedule);
	bool PopulateEndCell(paf::ui::Widget *item, const CalendarSchedule *schedule);
	bool PopulateRecurrenceCell(paf::ui::ListView *listView, paf::ui::Widget *item,
				    const CalendarSchedule *schedule);
	bool PopulateAlarmCell(paf::ui::ListView *listView, paf::ui::Widget *item,
			       const CalendarSchedule *schedule);
	bool PopulateLocationCell(paf::ui::ListView *listView, paf::ui::Widget *item,
				  const CalendarSchedule *schedule);
	bool PopulateDescriptionCell(paf::ui::ListView *listView, paf::ui::Widget *item,
				     const CalendarSchedule *schedule);
	bool PopulateUrlCell(paf::ui::Widget *item, const CalendarSchedule *schedule);
	bool PopulateStoreCell(paf::ui::Widget *item, const CalendarSchedule *schedule);
	bool PopulateFriendsCell(paf::ui::ListView *listView, paf::ui::Widget *item,
				 int cellIndex, const CalendarSchedule *schedule);
	void OnTextSizeChanged(int32_t type, paf::ui::Handler *self);
	void OnAvatarJobRemoved(uint32_t slotIndex, paf::common::SharedPtr<paf::job::JobItem> item);

	static void TextSizeChangedCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				      void *userdata);
	static void AvatarJobRemovedCB(uint32_t slotIndex,
				       paf::common::SharedPtr<paf::job::JobItem> item,
				       void *userdata);
	static void TextLinkPressCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userdata);

	paf::common::JobSlots m_avatarJobSlots;
	paf::map<int, float> m_cellHeights;
	paf::map<paf::string, paf::intrusive_ptr<paf::graph::Surface> > m_avatarCache;
	float m_fontScale;
};

/*
 * ScheduleListView (40 bytes): multi-event FileList overview
 * (0x810119a8..0x81012ea4).
 */
class ScheduleListVisualizer;

class ScheduleListView : public CalendarViewBase {
public:
	explicit ScheduleListView(paf::Plugin *plugin);
	virtual ~ScheduleListView();

	virtual int Create(paf::ui::Widget *parent);
	virtual int Destroy();
	virtual int Update();

	paf::intrusive_ptr<paf::ui::filelist::SegmentSource> CreateSegmentSource();
	paf::ui::FileList *CreateFileList(paf::ui::Widget *parent);
	void OnVisualizerBind(ScheduleListVisualizer *visualizer);
	void OnFileListReady(int32_t type, paf::ui::Handler *self);

	static void VisualizerBindCB(ScheduleListVisualizer *visualizer, void *userdata);
	static void ItemButtonDecideCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				       void *userdata);
	static void FileListReadyCB(int32_t type, paf::ui::Handler *self, paf::ui::Event *e,
				    void *userdata);
};

/*
 * CalendarReviewView (488 bytes): main dialog page hosting subview stack,
 * wait/error dialogs, options popup menu, and URI launchers
 * (0x810020ee..0x81004b78).
 */
class CalendarReviewView : public EventDispatcher, public DialogPage,
			   public EventListener, public InputHandler {
public:
	explicit CalendarReviewView(paf::Plugin *plugin);
	virtual ~CalendarReviewView();

	int Initialize();
	virtual int OnDestroy();
	void SetBgColor(SceInt32 infobarShown, const paf::math::v4 &color);
	int SetSource(const paf::string &icsPath, paf::memory::HeapAllocator *heap);
	int OpenWithMode(SceInt32 mode);
	int CloseView();
	int StartLoad();

	virtual void OnInit(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnDecide(int32_t type, paf::ui::Handler *self, paf::ui::Event *e);
	virtual void OnHidden();
	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual void OnPadInput(const paf::inputdevice::pad::Data *data,
				const paf::inputdevice::pad::Data *pre);

private:
	paf::ui::Widget *GetContentContainer();
	void CreateSubview(int viewId);
	void DestroySubview(int viewId);
	void HideOptionButton();
	void HideBackButton();
	void ShowOptionButton();
	void ShowBackButton();
	void UpdateHeaderButtons();
	void SetTitleText(const paf::IDParam &textId);
	void UpdateTitleText();
	void RefreshCurrentView();
	void OpenOptionPopup(paf::ui::Widget *anchor);
	void OpenWaitDialog();
	void OpenErrorDialog(SceInt32 errorCode);
	void PushView(int viewId);
	void PopView();
	int LaunchStoreUri(const paf::string &id, int storeKind);
	void HandleDetailAction(int action, const paf::string *arg);
	int HandleModelEvent(int event, const SceInt32 *resultCode);

	static void OptionPopupSelectCB(int index, const ShellPopupListItem *item,
					void *userdata);

	bool m_closeOnMsgClose;
	SceInt32 m_closeResult;
	GuiWaitDialog m_waitDialog;
	GuiMessageDialog m_messageDialog;
	CalendarViewBase *m_currentView;
	ScheduleDetailView *m_detailView;
	ScheduleListView *m_listView;
	CalendarSelectView *m_selectView;
	paf::vector<CalendarReviewSubviewId> m_viewStack;
	SceInt32 m_mode;
	SceInt32 m_reserved;
	SceInt32 m_infobarShown;
	paf::math::v4 m_bgColor;
	paf::math::v4 m_pageSize;
};

/*
 * CalendarReviewDialog (1696 bytes = 0x6A0): PluginApp driving the dialog
 * lifecycle and sysmodule/heap/filelist initialization (0x81001078..0x810020ee).
 */
class CalendarReviewDialog : public EventListener, public PluginApp {
public:
	typedef void (*Callback)(const CalendarReviewDialogResult *result, void *userdata);

	explicit CalendarReviewDialog(paf::Plugin *plugin);
	virtual ~CalendarReviewDialog();

	virtual void OnEvent(EventDispatcher *sender, int32_t event, void *arg);
	virtual int Init(paf::Plugin *plugin);
	virtual int Start(paf::Plugin *plugin);
	virtual int Stop(paf::Plugin *plugin);
	virtual int Exit(paf::Plugin *plugin);

	int SetBgColor(bool infobarShown, const SceCommonDialogColor *color);
	int SetParam(const CalendarReviewDialogParam *param, Callback callback, void *userdata);

	CalendarReviewView m_view;
	CalendarReviewDialogParam m_param;
	CalendarReviewDialogResult m_result;
	Callback m_callback;
	void *m_userdata;
};

/*
 * Background JobItems (0x81015be8..0x81017c70 & 0x810199e6..0x8101ab44).
 */
class ICSParserJob : public paf::common::SlotJobItem {
public:
	ICSParserJob(const paf::string &icsPath, CalendarScheduleList *outList,
		     paf::memory::HeapAllocator *heap);
	virtual ~ICSParserJob();
	virtual int Run();
	virtual void Finish(int result);

	int OnParsedEvents(const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events,
			   CalendarScheduleList *outList);
	static int OnParsedCallback(ICSParserJob *job, int status,
				    const paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > *events);

	SceInt32 m_result;
	paf::string m_icsPath;
	CalendarScheduleList *m_scheduleList;
	paf::memory::HeapAllocator *m_heap;
};

class RegisterScheduleJob : public paf::common::SlotJobItem {
public:
	RegisterScheduleJob(CalendarScheduleList *scheduleList, uint16_t calendarId);
	RegisterScheduleJob(CalendarScheduleList *scheduleList, int32_t scheduleIndex,
			    uint16_t calendarId, paf::memory::HeapAllocator *heap);
	virtual ~RegisterScheduleJob();
	virtual int Run();
	virtual void Finish(int result);

	SceInt32 m_result;
	uint16_t m_calendarId;
	int32_t m_scheduleIndex;
	CalendarScheduleList *m_scheduleList;
	paf::memory::HeapAllocator *m_heap;
};

class ReadCalendarListJob : public paf::common::SlotJobItem {
public:
	explicit ReadCalendarListJob(CalendarList *outList);
	virtual ~ReadCalendarListJob();
	virtual int Run();
	virtual void Finish(int result);

	SceInt32 m_result;
	bool m_succeeded;
	CalendarList *m_calendarList;
};

class GetContentImageJob : public paf::common::SlotJobItem {
public:
	GetContentImageJob(paf::Plugin *plugin, const paf::string &url,
			   int32_t width, int32_t height, int64_t maxSize,
			   paf::intrusive_ptr<paf::graph::Surface> fallback);
	virtual ~GetContentImageJob();
	virtual int Run();
	virtual void Finish(int result);

	int ReadAndLoadSurface(paf::HttpFile *httpFile,
			       paf::intrusive_ptr<paf::graph::Surface> &outSurface);
	int FetchImage(const paf::string &url, int64_t maxSize,
		       paf::intrusive_ptr<paf::graph::Surface> &outSurface);
	paf::intrusive_ptr<paf::graph::Surface> GetSurface() const;

	paf::Plugin *m_plugin;
	paf::string m_url;
	paf::intrusive_ptr<paf::graph::Surface> m_surface;
	int32_t m_width;
	int32_t m_height;
	int64_t m_maxSize;
};

class GetAvatarImageJob : public GetContentImageJob {
public:
	GetAvatarImageJob(paf::Plugin *plugin, const paf::string &url,
			  int32_t width, int32_t height, int64_t maxSize,
			  paf::intrusive_ptr<paf::graph::Surface> fallback)
		: GetContentImageJob(plugin, url, width, height, maxSize, fallback),
		  m_onlineId(),
		  m_attendeeIndex(0),
		  m_avatarResult(-1)
	{
	}
	virtual ~GetAvatarImageJob();
	virtual int Run();

	paf::string m_onlineId;
	int32_t m_attendeeIndex;
	SceInt32 m_avatarResult;
};

struct ScheduleVisualizerPos {
	int32_t segment;
	int32_t cell;
};

/*
 * ScheduleListVisualizer & Factory (0x81017c70..0x810199e6).
 */
class ScheduleListVisualizer : public filelist::BasicVisualizer {
public:
	typedef void (*BindCallback)(ScheduleListVisualizer *visualizer, void *userdata);

	static const char *TypeName();

	ScheduleListVisualizer(paf::ui::Widget *parent, paf::Plugin *plugin,
			       const paf::IDParam &templateId, const paf::IDParam &itemId);
	virtual ~ScheduleListVisualizer();

	virtual bool IsInherit(const char *type) const;
	virtual const char *GetTypeName() const;
	virtual void Start();
	virtual void Stop();
	virtual void OnUpdate();

	void SetBindCallback(BindCallback cb, void *userdata);
	void SetPosition(int32_t segment, int32_t cell);
	ScheduleVisualizerPos GetPosition() const;
	void InitCachedListItem(uint32_t cacheKey, paf::ui::Widget *parent,
				const paf::IDParam &templateId, const paf::IDParam &itemId);
	void CacheListItem(uint32_t cacheKey);
	void AddChildEventListener(const paf::IDParam &id, int32_t eventId,
				   paf::ui::HandlerCB cb, void *userdata);
	void AdjustTextMargin(paf::ui::Text *text, int lineKind);
	paf::wstring FormatScheduleTime(const CalendarSchedule *schedule);
	void BindSchedule(const CalendarSchedule *schedule);

	BindCallback m_bindCb;
	void *m_bindArg;
	int32_t m_segmentIndex;
	int32_t m_cellIndex;
	paf::ui::PlaneButton *m_button;
};

class ScheduleListVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	ScheduleListVisualizerFactory(paf::Plugin *plugin, int32_t segmentIndex,
				      ScheduleListVisualizer::BindCallback bindCb,
				      void *bindArg);
	virtual ~ScheduleListVisualizerFactory();

	virtual paf::intrusive_ptr<paf::ui::filelist::Visualizer> CreateVisualizer(
		paf::ui::Widget *parent, int index);
	virtual paf::math::v4 GetItemSize();

	paf::Plugin *m_plugin;
	int32_t m_segmentIndex;
	ScheduleListVisualizer::BindCallback m_bindCb;
	void *m_bindArg;
};

#include "../../msg_dialog/msg_dialog_util.h"

/* Date/time UI formatting utilities (0x810154dc..0x81015be8) */
paf::wstring CalendarFormatDateOrDateTime(const paf::string &compactDt, bool dateOnly);
paf::wstring CalendarFormatDateStr(const paf::string &compactDt);
paf::wstring CalendarFormatRtcDate(const paf::rtc::DateTime &dt);
paf::wstring CalendarFormatTimeStr(const paf::string &compactDt);
paf::wstring CalendarFormatRtcTime(const paf::rtc::DateTime &dt);
paf::wstring CalendarFormatTimeRange(paf::Plugin *plugin, const paf::string &startDt,
				     const paf::string &endDt);
paf::wstring CalendarFormatDateRange(paf::Plugin *plugin, const paf::string &startDt,
				     const paf::string &endDt);
paf::wstring CalendarFormatDateTimeRange(paf::Plugin *plugin, const paf::string &startDt,
					 const paf::string &endDt);
int CalendarAddDays(const paf::rtc::DateTime &inDt, int days, paf::rtc::DateTime &outDt);

/* Layout checks against 3.650.011-CEX binary */
typedef char CalendarReviewViewSizeCheck[sizeof(CalendarReviewView) == 488 ? 1 : -1];
typedef char CalendarReviewDialogSizeCheck[sizeof(CalendarReviewDialog) == 1696 ? 1 : -1];
typedef char ScheduleDetailViewSizeCheck[sizeof(ScheduleDetailView) == 92 ? 1 : -1];
typedef char GetContentImageJobSizeCheck[sizeof(GetContentImageJob) == 72 ? 1 : -1];
typedef char GetAvatarImageJobSizeCheck[sizeof(GetAvatarImageJob) == 96 ? 1 : -1];
typedef char ScheduleListVisualizerSizeCheck[sizeof(ScheduleListVisualizer) == 64 ? 1 : -1];
typedef char ScheduleListVisualizerFactorySizeCheck[sizeof(ScheduleListVisualizerFactory) == 20 ? 1 : -1];

#endif /* CALENDAR_REVIEW_DIALOG_PLUGIN_H */
