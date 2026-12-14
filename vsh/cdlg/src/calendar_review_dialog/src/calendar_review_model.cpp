/*
 * CalendarReviewModel: manages the parsed CalendarScheduleList, writable
 * CalendarList, selection indices, and background JobQueue for ICS parsing,
 * schedule registration, and calendar list queries (0x81005bec..0x81007730).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <common/job_slots.h>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <allocator/heap_allocator.h>
#include "cal_ical_const.h"
#include "cal_core_const.h"
#include "calendar_review_dialog_plugin.h"

using namespace paf;

CalendarReviewModel::CalendarReviewModel()
	: m_heap(NULL),
	  m_scheduleList(NULL),
	  m_selectedScheduleIdx(-1),
	  m_selectedCalendarIdx(0),
	  m_jobQueue(NULL)
{
	m_jobSlots.Grow(3);
	m_jobSlots.SetRemovedFunction(JobRemovedCB, this);
}

CalendarReviewModel::~CalendarReviewModel()
{
}

int CalendarReviewModel::Initialize()
{
	m_selectedScheduleIdx = -1;
	m_selectedCalendarIdx = 0;
	m_calendarList.Clear();
	m_icsPath.clear();

	job::JobQueue::Option opt;
	opt.priority = 0x10000100;
	opt.stackSize = 60000;
	m_jobQueue = new job::JobQueue("SceCalendarReviewDialogJobQueue", &opt);
	return 0;
}

int CalendarReviewModel::Terminate()
{
	m_calendarList.Clear();
	m_icsPath.clear();

	if (m_scheduleList != NULL) {
		delete m_scheduleList;
		m_scheduleList = NULL;
	}
	m_jobSlots.CancelAll();
	if (m_jobQueue != NULL) {
		delete m_jobQueue;
		m_jobQueue = NULL;
	}
	if (m_heap != NULL) {
		delete m_heap;
		m_heap = NULL;
	}
	return 0;
}

void CalendarReviewModel::SetSource(const string &icsPath, memory::HeapAllocator *heap)
{
	m_icsPath = icsPath;
	m_heap = heap;
}

int CalendarReviewModel::StartParseIcs()
{
	if (m_jobQueue == NULL)
		return -1;

	if (m_scheduleList == NULL)
		m_scheduleList = new CalendarScheduleList(m_heap);

	common::SharedPtr<job::JobItem> item(
		new ICSParserJob(m_icsPath, m_scheduleList, m_heap));
	return m_jobSlots.Enqueue(0, m_jobQueue, item);
}

int CalendarReviewModel::GetScheduleCount() const
{
	if (m_scheduleList != NULL)
		return m_scheduleList->GetCount();
	return 0;
}

const CalendarSchedule *CalendarReviewModel::GetSchedule(int index) const
{
	if (m_scheduleList != NULL && index >= 0 && index < m_scheduleList->GetCount())
		return m_scheduleList->GetAt(index);
	return NULL;
}

int CalendarReviewModel::StartRegisterSchedule()
{
	if (m_jobQueue == NULL || m_scheduleList == NULL)
		return -1;

	uint16_t calId = 0xFFFFu;
	if (m_selectedCalendarIdx < m_calendarList.GetCount()) {
		CalendarCollection *col = m_calendarList.GetAt(m_selectedCalendarIdx);
		if (col != NULL)
			calId = col->m_calendarId;
	}

	common::SharedPtr<job::JobItem> item;
	if (m_selectedScheduleIdx < 0 ||
	    (m_scheduleList != NULL && m_scheduleList->GetCount() == 1)) {
		item = common::SharedPtr<job::JobItem>(
			new RegisterScheduleJob(m_scheduleList, calId));
	} else {
		item = common::SharedPtr<job::JobItem>(
			new RegisterScheduleJob(m_scheduleList, m_selectedScheduleIdx, calId, m_heap));
	}
	return m_jobSlots.Enqueue(1, m_jobQueue, item);
}

int CalendarReviewModel::StartReadCalendarList()
{
	if (m_jobQueue == NULL)
		return -1;

	common::SharedPtr<job::JobItem> item(
		static_cast<job::JobItem *>(new ReadCalendarListJob(&m_calendarList)));
	return m_jobSlots.Enqueue(2, m_jobQueue, item);
}

int CalendarReviewModel::GetCalendarCount() const
{
	return m_calendarList.GetCount();
}

CalendarCollection *CalendarReviewModel::GetCalendar(int index) const
{
	if (index < m_calendarList.GetCount())
		return m_calendarList.GetAt(index);
	return NULL;
}

void CalendarReviewModel::OnJobRemoved(uint32_t slotIndex,
				       common::SharedPtr<job::JobItem> item)
{
	if (slotIndex == 0) {
		ICSParserJob *job = static_cast<ICSParserJob *>(item.get());
		if (job != NULL) {
			SceInt32 res = job->m_result;
			Notify(CALREV_MODEL_EVENT_PARSED, &res);
		}
	} else if (slotIndex == 1) {
		RegisterScheduleJob *job = static_cast<RegisterScheduleJob *>(item.get());
		if (job != NULL) {
			SceInt32 res = job->m_result;
			Notify(CALREV_MODEL_EVENT_REGISTERED, &res);
		}
	} else if (slotIndex == 2) {
		ReadCalendarListJob *job = static_cast<ReadCalendarListJob *>(item.get());
		if (job != NULL) {
			if (!job->m_succeeded)
				m_calendarList.Clear();
			SceInt32 res = job->m_result;
			Notify(CALREV_MODEL_EVENT_CAL_LIST, &res);
		}
	}
}

void CalendarReviewModel::JobRemovedCB(uint32_t slotIndex,
				       common::SharedPtr<job::JobItem> item,
				       void *userdata)
{
	CalendarReviewModel *self = static_cast<CalendarReviewModel *>(userdata);
	if (self != NULL)
		self->OnJobRemoved(slotIndex, item);
}
