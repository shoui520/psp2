/*
 * SceCalendarDialogPlugin background jobs: ICSParserJob, RegisterScheduleJob,
 * and ReadCalendarListJob (0x81015be8..0x8101665a).
 */
#include "calendar_review_dialog_plugin.h"
#include "calendar_storage_types.h"
#include "cal_tz_const.h"
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include "cal_ics_prop_const.h"
#include <file/localfile.h>

namespace {

static const SceInt32 kCalErrInvalidArg    = (-2146400767);	/* 0x80108601 */
static const SceInt32 kCalErrFileTooLarge  = (-2146400639);	/* 0x80108681 */
static const SceInt32 kCalErrTooManyEvents = (-2146400634);	/* 0x80108686 */

static const int64_t kMaxIcsFileSizeBytes = 0x100000;		/* 1 MiB */
static const unsigned int kMaxReviewSchedules = 50u;

typedef paf::vector<IcsParsedEvent, CalHeapAllocator<IcsParsedEvent> > IcsParsedEventVec;

typedef int (*IcsParseEventFn)(ICSParserJob *job, int status,
			       const IcsParsedEventVec *events);

class IcsParseDelegate : public IcsParseCallbackBase {
public:
	IcsParseDelegate(ICSParserJob *job, IcsParseEventFn fn, void *userdata)
		: m_job(job), m_fn(fn), m_userdata(userdata)
	{
	}

	virtual ~IcsParseDelegate()
	{
	}

	virtual int OnParsed(int status, const IcsParsedEventVec *events)
	{
		if (m_fn != NULL)
			return m_fn(m_job, status, events);
		return 0;
	}

	ICSParserJob *m_job;
	IcsParseEventFn m_fn;
	void *m_userdata;
};

} /* anonymous namespace */

/* 0x81015be8 */
ICSParserJob::ICSParserJob(const paf::string &icsPath, CalendarScheduleList *outList,
			   paf::memory::HeapAllocator *heap)
	: paf::common::SlotJobItem("SceCalendarReviewDialogICSParserJob", NULL),
	  m_result(0),
	  m_icsPath(icsPath),
	  m_scheduleList(outList),
	  m_heap(heap)
{
	if (m_scheduleList != NULL)
		m_scheduleList->Clear();
}

/* 0x81015c38 / 0x81015c7a */
ICSParserJob::~ICSParserJob()
{
}

/* 0x81015cc2 */
int ICSParserJob::Run()
{
	int err = 0;
	paf::common::SharedPtr<paf::File> file =
		paf::LocalFile::Open(m_icsPath.c_str(), 1, 0, &err);

	if (err == 0 && file.get() != NULL) {
		if (file->GetFileSize() < kMaxIcsFileSizeBytes) {
			CalendarIcsParser *parser = new CalendarIcsParser(m_heap);
			IcsParseDelegate *callback =
				new IcsParseDelegate(this, &ICSParserJob::OnParsedCallback, NULL);

			err = parser->ParseFile(file.get(), callback);
			delete callback;
			delete parser;

			if (err == 0 && m_scheduleList != NULL)
				m_scheduleList->Sort();
		} else {
			err = kCalErrFileTooLarge;
		}
	}

	if (file.get() != NULL)
		file->Close();

	return err;
}

/* 0x81015e14 */
void ICSParserJob::Finish(int result)
{
	m_result = result;
	paf::common::SlotJobItem::Finish(result);
}

/* 0x81015e1e */
int ICSParserJob::OnParsedEvents(const IcsParsedEventVec *events,
				 CalendarScheduleList *outList)
{
	if (events == NULL || outList == NULL)
		return kCalErrInvalidArg;

	int ret = 0;
	for (unsigned int i = 0; i < events->size(); ++i) {
		CalendarSchedule schedule(m_heap);
		uint16_t calendarId = 1;
		CalConvertIcsEventToSchedule((*events)[i], schedule, &calendarId, 122);
		outList->Add(schedule);
		if (static_cast<unsigned int>(outList->GetCount()) > kMaxReviewSchedules) {
			ret = kCalErrTooManyEvents;
			break;
		}
	}

	return ret;
}

/* 0x81016108 */
int ICSParserJob::OnParsedCallback(ICSParserJob *job, int status,
				   const IcsParsedEventVec *events)
{
	(void)status;
	return job->OnParsedEvents(events, job->m_scheduleList);
}

/* 0x81016116 */
RegisterScheduleJob::RegisterScheduleJob(CalendarScheduleList *scheduleList, uint16_t calendarId)
	: paf::common::SlotJobItem("SceCalendarReviewDialogRegisterScheduleJob", NULL),
	  m_result(0),
	  m_calendarId(calendarId),
	  m_scheduleIndex(-1),
	  m_scheduleList(scheduleList),
	  m_heap(NULL)
{
}

/* 0x8101614e */
RegisterScheduleJob::RegisterScheduleJob(CalendarScheduleList *scheduleList, int32_t scheduleIndex,
					 uint16_t calendarId, paf::memory::HeapAllocator *heap)
	: paf::common::SlotJobItem("SceCalendarReviewDialogRegisterScheduleJob", NULL),
	  m_result(0),
	  m_calendarId(calendarId),
	  m_scheduleIndex(scheduleIndex),
	  m_scheduleList(scheduleList),
	  m_heap(heap)
{
}

/* 0x81016186 / 0x810161a2 */
RegisterScheduleJob::~RegisterScheduleJob()
{
}

/* 0x810161c2 */
int RegisterScheduleJob::Run()
{
	CalendarCore *core = CalendarCoreManager::GetCore();
	CalendarCoreInitParam initParam;
	int ret = core->Initialize(initParam);

	if (ret == 0) {
		for (unsigned int i = 0;
		     i < static_cast<unsigned int>(m_scheduleList->GetCount()); ++i) {
			CalendarSchedule *sched = m_scheduleList->GetMutableAt(i);
			if (sched != NULL)
				sched->m_calendarId = m_calendarId;
		}

		if (m_scheduleIndex >= 0) {
			typedef paf::vector<CalendarSchedule, CalHeapAllocator<CalendarSchedule> >
				ScheduleVec;
			ScheduleVec *singleList =
				new ScheduleVec(CalHeapAllocator<CalendarSchedule>(m_heap));
			CalendarSchedule *selected =
				m_scheduleList->GetMutableAt(m_scheduleIndex);
			if (selected != NULL)
				singleList->push_back(*selected);
			ret = core->ReplaceSchedules(singleList);
			delete singleList;
		} else {
			ret = core->ReplaceSchedules(&m_scheduleList->m_list);
		}
	}

	core->Terminate();
	CalendarCoreManager::Destroy();
	return ret;
}

/* 0x810163e0 */
void RegisterScheduleJob::Finish(int result)
{
	m_result = result;
	paf::common::SlotJobItem::Finish(result);
}

/* 0x810163ea */
ReadCalendarListJob::ReadCalendarListJob(CalendarList *outList)
	: paf::common::SlotJobItem("SceCalendarReviewDialogReadCalendarListJob", NULL),
	  m_result(0),
	  m_succeeded(false),
	  m_calendarList(outList)
{
	if (m_calendarList != NULL)
		m_calendarList->Clear();
}

/* 0x81016416 / 0x81016432 */
ReadCalendarListJob::~ReadCalendarListJob()
{
}

/* 0x81016452 */
int ReadCalendarListJob::Run()
{
	CalendarCore *core = CalendarCoreManager::GetCore();
	CalendarCoreInitParam initParam;
	int ret = core->Initialize(initParam);

	if (ret == 0) {
		ret = core->GetIsInitFinished(&m_succeeded);
		if (m_succeeded) {
			CalendarFilter filter(false);
			int32_t cond = 0;
			filter.AddCondition(&cond);
			cond = 6;
			filter.AddCondition(&cond);
			cond = 3;
			filter.AddCondition(&cond);
			cond = 4;
			filter.AddCondition(&cond);
			filter.m_mode = 1;
			ret = core->GetCollectionListByFilter(m_calendarList, &filter);
		}
	}

	core->Terminate();
	CalendarCoreManager::Destroy();
	return ret;
}

/* 0x81016650 */
void ReadCalendarListJob::Finish(int result)
{
	m_result = result;
	paf::common::SlotJobItem::Finish(result);
}
