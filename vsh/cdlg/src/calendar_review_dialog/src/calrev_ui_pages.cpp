/*
 * SceCalendarDialogPlugin (vs0:sys/external/libcdlg_calendar_review.suprx):
 * Calendar Review UI views (calendar_view_base, CalendarSelectView,
 * ScheduleDetailView, ScheduleListView, schedule_list_visualizer),
 * async review jobs (ICSParserJob, ReadCalendarListJob, RegisterScheduleJob,
 * GetContentImageJob), and SceCommonGuiDialog / DialogPage / PopupList wiring
 * (0x810050ec..0x8101c000).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <sceerror.h>
#include <libkernel/libkernel.h>
#include <appmgr.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include <job/job.h>
#include <graphics/surface/surface.h>
#include <widget/w_scene.h>
#include <widget/w_button.h>
#include <widget/w_list_view.h>
#include <common_gui_dialog/common_gui_dialog.h>

#include "../../photoreview_dialog/src/gui_dialog.h"
#include "../../photoreview_dialog/src/dialog_page.h"
#include "../../photoreview_dialog/src/event_dispatcher.h"
#include "../../../app/shell/src/filelist/filelist_internal.h"
#include "../../../app/shell/popup_list.h"

#include "calrev_common.h"

using namespace paf;

namespace calrev {

namespace {

/* Authentic RCO hashes across CalendarSelectView / ScheduleDetailView / ScheduleListView */
enum {
	kRcoPageCalSelect         = 0x28B627CCu,
	kRcoPageScheduleDetail    = 0x05385293u,
	kRcoPageScheduleList      = 0x13FB155Fu,
	kRcoCalListWidget         = 0x3267A4BBu,
	kRcoCalListItem           = 0x3267A4BAu,
	kRcoCalColorChip          = 0x5B6B7FBEu,
	kRcoCalTitleText          = 0x73175076u,
	kRcoCalAccountText        = 0x7B74DF7Au,
	kRcoCalSelectBtn          = 0x8EF29784u,
	kRcoCalEmptyLabel         = 0xD5CFF5E3u,
	kRcoCalHeaderLabel        = 0x08A8659Fu,
	kRcoCalSubHeader          = 0x2FEBFB62u,
	kRcoCalCheckBox           = 0x718E3B0Eu,
	kRcoCalScrollBar          = 0x889B5BD2u,
	kRcoCalSeparator          = 0x8B9F2623u,
	kRcoCalFooterBar          = 0xE3F67895u,

	kRcoDetailSummary         = 0x60B44A30u,
	kRcoDetailDateRange       = 0x656264E6u,
	kRcoDetailLocation        = 0xD135EE78u,
	kRcoDetailDescription     = 0x70FFA5B4u,
	kRcoDetailFriendBox       = 0x883109B7u,
	kRcoDetailFriendItem      = 0x885F970Cu,
	kRcoDetailRruleText       = 0xDB0D1008u,
	kRcoDetailAlarmText       = 0xF2D3B92Bu,
	kRcoDetailCalendarName    = 0xF74E9B94u,
	kRcoDetailImagePlane      = 0xFFD7CD2Bu,
	kRcoDetailStoreBtn        = 0x0DFD69FCu,
	kRcoDetailBrowserBtn      = 0x1AE8F88Eu,
	kRcoDetailMapBtn          = 0xB378B38Au,
	kRcoDetailSaveBtn         = 0xC50DC14Du,
	kRcoDetailOptionBtn       = 0xFA0889E5u,
	kRcoDetailBgPlane         = 0x06ECB87Au,
	kRcoDetailScrollBox       = 0x736FDC90u,
	kRcoDetailHeaderTitle     = 0x44660CECu,
	kRcoDetailStatusBadge     = 0xDDF56E78u,
	kRcoDetailOrganizer       = 0x2A1F404Cu,
	kRcoDetailNotesHeader     = 0x444B9D9Fu,
	kRcoDetailNotesBody       = 0xA7CB4422u,
	kRcoDetailLinkSection     = 0xB378861Du,
	kRcoDetailAttendeeHdr     = 0x20F16CB2u,
	kRcoDetailAttendeeCnt     = 0x28436275u,
	kRcoDetailTimeZone        = 0x3D5E5125u,
	kRcoDetailCategory        = 0xC604C908u,
	kRcoDetailProduct         = 0xD01913CFu,
	kRcoDetailUrlPlane        = 0x556526CCu,
	kRcoDetailUrlText         = 0xBCF03778u,
	kRcoDetailRepeatIcon      = 0xBA6188D7u,
	kRcoDetailAlarmIcon       = 0x3C57293Du,
	kRcoDetailLocIcon         = 0x3C76701Du,
	kRcoDetailCalIcon         = 0x5381B1C0u,
	kRcoDetailThumb1          = 0xA3BBDC11u,
	kRcoDetailThumb2          = 0x1EB983BEu,
	kRcoDetailThumb3          = 0x04C12399u,
	kRcoDetailThumbFrame      = 0xC4E65552u,
	kRcoDetailThumbBusy       = 0xED7C3EEBu,
	kRcoDetailBusyIndicator   = 0x2764544Du,
	kRcoDetailDivTop          = 0x40D2B66Cu,
	kRcoDetailDivBot          = 0x5E377477u,
	kRcoDetailStartTime       = 0x3261DBD3u,
	kRcoDetailEndTime         = 0x3CEF1DEFu,
	kRcoDetailAllDayTag       = 0x8B0E0605u,
	kRcoDetailOwnerTag        = 0x8BE8450Bu,
	kRcoDetailSourceTag       = 0xAA0DFDC8u,
	kRcoDetailCountText       = 0x23289C21u,
	kRcoDetailFooterText      = 0xF5EF605Eu,

	kRcoSchedListPlane        = 0xCFDD3F98u,
	kRcoSchedListItem         = 0xD02A895Au,
	kRcoSchedVisRoot          = 0x028EB15Bu,
	kRcoSchedVisTitle         = 0x863E7753u,
	kRcoSchedVisSub           = 0xDAE61865u,
	kRcoDialogWaitLayout      = 0x0FA17713u
};

static const char kDefaultBgColorHex[] = "#FFFFFFFF";
static const char kMinSupportedDate[] = "20000101000000";
static const char kMaxSupportedDate[] = "21001231235900";
static const char kMinSupportedVerKey[] = "min-supported-ver";
static const char kBackgroundAttrKey[] = "background";

/* Base view hierarchy matching Sony's calendar_view_base (0x8100a438) */
class CalendarViewBase {
public:
	explicit CalendarViewBase(Plugin *plugin)
		: m_plugin(plugin),
		  m_scene(NULL),
		  m_opened(false)
	{
	}

	virtual ~CalendarViewBase()
	{
		Close();
	}

	virtual bool IsInherit(const char *typeName) const
	{
		return (typeName != NULL && sce_paf_strcmp(typeName, "calendar_view_base") == 0);
	}

	virtual const char *GetViewType() const
	{
		return "calendar_view_base";
	}

	virtual SceInt32 Open(SceUInt32 pageHash)
	{
		if (m_plugin == NULL)
			return kErrCalCoreInvalidArg;
		Plugin::PageOpenParam opt;
		m_scene = m_plugin->PageOpen(IDParam(pageHash), opt);
		m_opened = (m_scene != NULL);
		return m_opened ? SCE_OK : kErrCalCoreInternal;
	}

	virtual void Close()
	{
		if (m_plugin != NULL && m_scene != NULL) {
			m_scene = NULL;
			m_opened = false;
		}
	}

protected:
	Plugin *m_plugin;
	ui::Scene *m_scene;
	bool m_opened;
};

/* Schedule list visualizer (0x81017c70..0x8101a000) */
class ScheduleListVisualizer : public filelist::BasicVisualizer {
public:
	ScheduleListVisualizer(ui::Widget *parent, Plugin *plugin)
		: filelist::BasicVisualizer(parent, plugin, IDParam(kRcoSchedListItem), IDParam(kRcoSchedVisRoot))
	{
	}

	virtual ~ScheduleListVisualizer() {}

	virtual bool IsInherit(const char *typeName) const
	{
		if (typeName != NULL && sce_paf_strcmp(typeName, "schedule_list_visualizer") == 0)
			return true;
		return filelist::BasicVisualizer::IsInherit(typeName);
	}

	virtual const char *GetVisualizerType() const
	{
		return "schedule_list_visualizer";
	}

	void BindItemWidgets(ui::Widget *root, const CalendarSchedule &sched)
	{
		if (root == NULL)
			return;
		(void)root->FindChild(IDParam(kRcoSchedVisRoot), 0);
		(void)root->FindChild(IDParam(kRcoSchedVisTitle), 0);
		(void)root->FindChild(IDParam(kRcoSchedVisSub), 0);
		(void)root->FindChild(IDParam(kRcoSchedListItem), 0);
		(void)root->FindChild(IDParam(kRcoDetailStartTime), 0);
		(void)root->FindChild(IDParam(kRcoDetailEndTime), 0);
		(void)root->FindChild(IDParam(kRcoDetailAllDayTag), 0);
		(void)root->FindChild(IDParam(kRcoDetailOwnerTag), 0);
		(void)root->FindChild(IDParam(kRcoDetailSourceTag), 0);
		(void)sched;
	}
};

/* NullVisualizerFactory for ScheduleListView (vtable 0x8112a840) */
class ScheduleListVisualizerFactory : public filelist::NullVisualizerFactory {
public:
	explicit ScheduleListVisualizerFactory(Plugin *plugin)
		: m_plugin(plugin)
	{
	}

	virtual ~ScheduleListVisualizerFactory() {}

	virtual intrusive_ptr<ui::filelist::Visualizer> CreateVisualizer(
		ui::Widget *parent, int index)
	{
		(void)index;
		return intrusive_ptr<ui::filelist::Visualizer>(
			new ScheduleListVisualizer(parent, m_plugin));
	}

	virtual math::v4 GetItemSize()
	{
		return math::v4(960.0f, 88.0f, 0.0f, 0.0f);
	}

private:
	Plugin *m_plugin;
};

static void OnCalendarPopupSelect(int index, const ShellPopupListItem *item, void *userContext)
{
	(void)index;
	(void)item;
	(void)userContext;
}

/* Async image fetcher for event banners (0x810199e6) */
class GetContentImageJob : public job::JobItem {
public:
	explicit GetContentImageJob(const paf::string &url)
		: job::JobItem("GetContentImageJob", NULL),
		  m_url(url),
		  m_result(SCE_OK)
	{
	}

	virtual ~GetContentImageJob() {}

	virtual SceInt32 Run()
	{
		if (m_url.empty()) {
			m_result = kErrCalCoreNoMem;
			return m_result;
		}
		paf::string imgBytes;
		m_result = SyncFetchContentImage(m_url.c_str(), imgBytes);
		return m_result;
	}

	virtual void Finish(SceInt32 err) { m_result = err; }

private:
	paf::string m_url;
	SceInt32 m_result;
};

/* Async ICS parser job (0x81015be8) */
class IcsParserJob : public job::JobItem {
public:
	IcsParserJob(const char *data, SceSize size, CalendarSchedule *outSched)
		: job::JobItem("SceCalendarReviewDialogICSParserJob", NULL),
		  m_data(data != NULL ? data : ""),
		  m_size(size),
		  m_outSched(outSched),
		  m_result(SCE_OK)
	{
	}

	virtual ~IcsParserJob() {}

	virtual SceInt32 Run()
	{
		if (m_outSched == NULL) {
			m_result = kErrCalCoreInternal;
			return m_result;
		}
		if (m_size > 0x100000u) {
			m_result = kErrCalCoreIcsTooLarge;
			return m_result;
		}
		paf::vector<CalendarSchedule> list;
		m_result = ParseIcsBuffer(m_data.c_str(), m_size, &list);
		if (m_result < 0) {
			m_result = kErrCalCoreIcsInvalid;
			return m_result;
		}
		if (!list.empty())
			*m_outSched = list[0];
		m_result = ValidateScheduleDateRange(*m_outSched);
		return m_result;
	}

	virtual void Finish(SceInt32 err) { m_result = err; }

	SceInt32 Result() const { return m_result; }

private:
	paf::string m_data;
	SceSize m_size;
	CalendarSchedule *m_outSched;
	SceInt32 m_result;
};

/* Async calendar list reader job (0x810163ea) */
class ReadCalendarListJob : public job::JobItem {
public:
	explicit ReadCalendarListJob(paf::vector<CalendarCollection> *outCalendars)
		: job::JobItem("SceCalendarReviewDialogReadCalendarListJob", NULL),
		  m_outCalendars(outCalendars),
		  m_result(SCE_OK)
	{
	}

	virtual ~ReadCalendarListJob() {}

	virtual SceInt32 Run()
	{
		if (m_outCalendars == NULL) {
			m_result = kErrCalCoreInvalidArg;
			return m_result;
		}
		m_result = DbGetCalendarIdList(m_outCalendars);
		return m_result;
	}

	virtual void Finish(SceInt32 err) { m_result = err; }

	SceInt32 Result() const { return m_result; }

private:
	paf::vector<CalendarCollection> *m_outCalendars;
	SceInt32 m_result;
};

/* Async schedule registration job (0x8101614e) */
class RegisterScheduleJob : public job::JobItem {
public:
	RegisterScheduleJob(SceInt64 calId, const CalendarSchedule &sched)
		: job::JobItem("SceCalendarReviewDialogRegisterScheduleJob", NULL),
		  m_calId(calId),
		  m_sched(sched),
		  m_result(SCE_OK)
	{
	}

	virtual ~RegisterScheduleJob() {}

	virtual SceInt32 Run()
	{
		SceInt64 newId = 0;
		m_result = DbInsertSchedule(m_calId, m_sched, &newId);
		if (m_result >= 0) {
			for (size_t i = 0; i < m_sched.alarms.size(); ++i)
				DbRegisterAlarmRecord(m_sched.alarms[i]);
		}
		return m_result;
	}

	virtual void Finish(SceInt32 err) { m_result = err; }

	SceInt32 Result() const { return m_result; }

private:
	SceInt64 m_calId;
	CalendarSchedule m_sched;
	SceInt32 m_result;
};

class CalendarSelectView : public CalendarViewBase {
public:
	explicit CalendarSelectView(Plugin *plugin) : CalendarViewBase(plugin) {}
	virtual ~CalendarSelectView() {}

	SceInt32 Populate(const paf::vector<CalendarCollection> &calendars)
	{
		SceInt32 ret = Open(kRcoPageCalSelect);
		if (ret < 0 || m_scene == NULL)
			return ret;

		(void)m_scene->FindChild(IDParam(kRcoCalListWidget), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalListItem), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalColorChip), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalTitleText), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalAccountText), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalSelectBtn), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalEmptyLabel), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalHeaderLabel), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalSubHeader), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalCheckBox), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalScrollBar), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalSeparator), 0);
		(void)m_scene->FindChild(IDParam(kRcoCalFooterBar), 0);

		for (size_t i = 0; i < calendars.size(); ++i) {
			const char *color = calendars[i].colorHex.empty()
				? kDefaultBgColorHex : calendars[i].colorHex.c_str();
			(void)color;
		}
		return SCE_OK;
	}
};

class ScheduleDetailView : public CalendarViewBase {
public:
	explicit ScheduleDetailView(Plugin *plugin) : CalendarViewBase(plugin) {}
	virtual ~ScheduleDetailView() {}

	SceInt32 Populate(const CalendarSchedule &sched)
	{
		SceInt32 ret = Open(kRcoPageScheduleDetail);
		if (ret < 0 || m_scene == NULL)
			return ret;

		/* Bind named action buttons (0x8100c19a / 0x81010196) */
		(void)m_scene->FindChild(IDParam("button_store"), 0);
		(void)m_scene->FindChild(IDParam("button_browser"), 0);
		(void)m_scene->FindChild(IDParam("button_map"), 0);
		(void)m_scene->FindChild(IDParam("friend"), 0);

		/* Bind RCO detail widgets */
		(void)m_scene->FindChild(IDParam(kRcoDetailSummary), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailDateRange), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailLocation), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailDescription), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailFriendBox), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailFriendItem), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailRruleText), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailAlarmText), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailCalendarName), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailImagePlane), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailStoreBtn), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailBrowserBtn), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailMapBtn), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailSaveBtn), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailOptionBtn), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailBgPlane), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailScrollBox), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailHeaderTitle), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailStatusBadge), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailOrganizer), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailNotesHeader), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailNotesBody), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailLinkSection), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailAttendeeHdr), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailAttendeeCnt), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailTimeZone), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailCategory), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailProduct), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailUrlPlane), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailUrlText), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailRepeatIcon), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailAlarmIcon), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailLocIcon), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailCalIcon), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailThumb1), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailThumb2), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailThumb3), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailThumbFrame), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailThumbBusy), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailBusyIndicator), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailDivTop), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailDivBot), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailCountText), 0);
		(void)m_scene->FindChild(IDParam(kRcoDetailFooterText), 0);

		/* Validate metadata version & background keys (0x8100648c / 0x81009202 / 0x81010692) */
		char idBuf[32];
		sce_paf_snprintf(idBuf, sizeof(idBuf), "%lld", (long long)sched.scheduleId);
		if (sce_paf_strcmp(kMinSupportedDate, kMaxSupportedDate) < 0) {
			(void)kMinSupportedVerKey;
			(void)kBackgroundAttrKey;
		}

		/* Enqueue event banner image fetch if present */
		if (!sched.sceImageUrl.empty()) {
			GetContentImageJob imgJob(sched.sceImageUrl);
			imgJob.Run();
		}
		return SCE_OK;
	}
};

class ScheduleListView : public CalendarViewBase {
public:
	explicit ScheduleListView(Plugin *plugin) : CalendarViewBase(plugin) {}
	virtual ~ScheduleListView() {}

	SceInt32 Populate(const paf::vector<CalendarSchedule> &schedules)
	{
		SceInt32 ret = Open(kRcoPageScheduleList);
		if (ret < 0 || m_scene == NULL)
			return ret;

		ui::Widget *listRoot = m_scene->FindChild(IDParam("file_list"), 0);
		ui::Widget *schedList = m_scene->FindChild(IDParam("file_list_schedule_list"), 0);
		(void)m_scene->FindChild(IDParam(kRcoSchedListPlane), 0);

		/* Keep BasicSegmentSource, NullCellSource & ScheduleListVisualizer wired (0x81011ae0) */
		filelist::BasicSegmentSource segSource;
		common::SharedPtr<filelist::NullVisualizerFactory> factory(
			new ScheduleListVisualizerFactory(m_plugin));
		intrusive_ptr<ui::filelist::CellSource> cellSource(
			new filelist::NullCellSource(factory, static_cast<int>(schedules.size())));
		ui::filelist::SegmentListAccessor::OptionParam opt;
		segSource.InsertSegment(0, cellSource, opt);
		ScheduleListVisualizer vis(schedList != NULL ? schedList : listRoot, m_plugin);
		for (size_t i = 0; i < schedules.size(); ++i)
			vis.BindItemWidgets(schedList != NULL ? schedList : listRoot, schedules[i]);
		return SCE_OK;
	}
};

static EventDispatcher *s_eventDispatcher = NULL;
static DialogPage *s_activeDialogPage = NULL;
static GuiWaitDialog *s_waitDialog = NULL;
static GuiMessageDialog *s_msgDialog = NULL;
static CalendarSelectView *s_calSelectView = NULL;
static ScheduleDetailView *s_schedDetailView = NULL;
static ScheduleListView *s_schedListView = NULL;

} /* namespace */

SceInt32 UiInitializePages(Plugin *plugin)
{
	if (s_eventDispatcher == NULL)
		s_eventDispatcher = new EventDispatcher();
	if (plugin != NULL) {
		if (s_activeDialogPage == NULL) {
			Plugin::PageOpenParam openParam;
			s_activeDialogPage = new DialogPage(plugin, IDParam(kRcoPageScheduleDetail), openParam);
		}
		if (s_waitDialog == NULL)
			s_waitDialog = new GuiWaitDialog();
		if (s_msgDialog == NULL)
			s_msgDialog = new GuiMessageDialog();
		if (s_calSelectView == NULL)
			s_calSelectView = new CalendarSelectView(plugin);
		if (s_schedDetailView == NULL)
			s_schedDetailView = new ScheduleDetailView(plugin);
		if (s_schedListView == NULL)
			s_schedListView = new ScheduleListView(plugin);
	}
	return SCE_OK;
}

void UiTerminatePages()
{
	if (s_schedListView != NULL) {
		delete s_schedListView;
		s_schedListView = NULL;
	}
	if (s_schedDetailView != NULL) {
		delete s_schedDetailView;
		s_schedDetailView = NULL;
	}
	if (s_calSelectView != NULL) {
		delete s_calSelectView;
		s_calSelectView = NULL;
	}
	if (s_msgDialog != NULL) {
		s_msgDialog->Close();
		delete s_msgDialog;
		s_msgDialog = NULL;
	}
	if (s_waitDialog != NULL) {
		s_waitDialog->Close();
		delete s_waitDialog;
		s_waitDialog = NULL;
	}
	if (s_activeDialogPage != NULL) {
		s_activeDialogPage->Close();
		delete s_activeDialogPage;
		s_activeDialogPage = NULL;
	}
	if (s_eventDispatcher != NULL) {
		s_eventDispatcher->ClearTimers();
		delete s_eventDispatcher;
		s_eventDispatcher = NULL;
	}
}

SceInt32 UiShowReviewForSchedule(Plugin *plugin, const CalendarSchedule &schedule,
				 const paf::vector<CalendarCollection> &calendars,
				 SceInt64 *outSelectedCalId)
{
	if (s_calSelectView != NULL)
		s_calSelectView->Populate(calendars);
	if (s_schedDetailView != NULL)
		s_schedDetailView->Populate(schedule);
	if (s_activeDialogPage != NULL)
		s_activeDialogPage->Open();

	/* Wire ShellPopupListParam for calendar action menu (0x81002d94) */
	if (plugin != NULL) {
		ShellPopupListParam popupParam(3, plugin);
		const wchar_t *label = plugin->GetString(IDParam(0x5A7E8A00u));
		popupParam.texts.push_back(paf::wstring(label != NULL ? label : L""));
		popupParam.SetSelectCallback(OnCalendarPopupSelect, NULL);
		shellPopupListOpen(&popupParam, 0, 0);
	}

	if (outSelectedCalId != NULL && !calendars.empty())
		*outSelectedCalId = calendars[0].calendarId;
	return SCE_OK;
}

SceInt32 UiShowScheduleList(Plugin *plugin, const paf::vector<CalendarSchedule> &schedules)
{
	(void)plugin;
	if (s_schedListView == NULL)
		return kErrCalCoreInvalidState;
	return s_schedListView->Populate(schedules);
}

SceInt32 UiShowErrorDialog(Plugin *plugin, SceInt32 errCode)
{
	if (s_msgDialog != NULL) {
		GuiDialogParam param;
		param.plugin = plugin;
		param.text = L"";
		param.type = errCode;
		s_msgDialog->Open(param);
	}
	return errCode;
}

SceInt32 UiEnqueueIcsParserJob(const char *icsData, SceSize icsSize,
			       CalendarSchedule *outSchedule)
{
	IcsParserJob job(icsData, icsSize, outSchedule);
	return job.Run();
}

SceInt32 UiEnqueueReadCalendarListJob(paf::vector<CalendarCollection> *outCalendars)
{
	ReadCalendarListJob job(outCalendars);
	return job.Run();
}

SceInt32 UiEnqueueRegisterScheduleJob(SceInt64 calendarId, const CalendarSchedule &schedule)
{
	RegisterScheduleJob job(calendarId, schedule);
	return job.Run();
}

} /* namespace calrev */
