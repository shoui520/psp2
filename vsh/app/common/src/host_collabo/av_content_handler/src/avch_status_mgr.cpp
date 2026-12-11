/*
 * SceAvContentHandler: the status of a running call (HostAvchStatusMgr). The file name is ours;
 * Sony's code for it lies between 0x810190AE and 0x8101BFC8. It estimates the time each step
 * of a call takes, works the call's progress out from it and tells the caller. The class,
 * member and table names are ours.
 */

#include <stddef.h>
#include <scetypes.h>
#include <rtc.h>
#include <kernel/threadmgr.h>
#include <std/string>
#include <std/algorithm>
#include "avch_internal.h"

/*
 * The steps of each kind of call and what each costs. A step with a count of 0 is done once
 * for the call, the rest once for each item.
 */
static const HostAvchStepCost s_registerSteps[] = {
	{0, 2, 0}, {1, 60, 0}, {2, 60, 0}, {8, 10, 1}, {10, 10, 1}, {11, 100, 1}, {13, 20, 1},
	{15, 60, 1}, {17, 0, 1}, {59, 200, 1}, {19, 6000, 1}, {23, 100, 2}, {62, 60, 1},
	{30, 40, 0}, {31, 60, 0}, {AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_copySteps[] = {
	{0, 10, 0}, {1, 1000, 0}, {8, 300, 1}, {19, 6000, 1}, {23, 200, 2}, {30, 10, 0},
	{AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_videoRegisterSteps[] = {
	{0, 1, 0}, {1, 30, 0}, {2, 10, 0}, {8, 50, 1}, {10, 50, 1}, {11, 100, 1}, {13, 80, 1},
	{15, 30, 1}, {17, 60, 1}, {19, 6000, 1}, {23, 1000, 1}, {62, 600, 1}, {59, 1000, 1},
	{30, 40, 0}, {31, 60, 0}, {AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_videoCopySteps[] = {
	{0, 10, 0}, {1, 1500, 0}, {2, 10, 0}, {8, 200, 1}, {10, 150, 1}, {11, 300, 1}, {13, 200, 1},
	{15, 60, 1}, {17, 90, 1}, {19, 6000, 1}, {23, 1000, 1}, {48, 100, 1}, {30, 10, 0},
	{AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_photoRegisterSteps[] = {
	{0, 20, 0}, {1, 80, 0}, {2, 0, 0}, {8, 10, 1}, {10, 10, 1}, {11, 0, 1}, {13, 200, 1},
	{15, 200, 1}, {16, 100, 1}, {58, 300, 1}, {59, 200, 1}, {19, 6000, 1}, {20, 600, 1},
	{23, 4000, 1}, {24, 1000, 1}, {62, 50, 1}, {63, 300, 1}, {30, 40, 0}, {31, 60, 0},
	{50, 80, 0}, {54, 80, 0}, {AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_photoCopySteps[] = {
	{0, 20, 0}, {1, 200, 0}, {8, 10, 1}, {19, 6000, 1}, {20, 600, 1}, {23, 4000, 1},
	{24, 10, 1}, {30, 10, 0}, {AVCH_STEP_END, 0, 0}
};

/* the listing of the other side's objects */
static const HostAvchStepCost s_listSteps[] = {
	{33, 15000, 1}, {35, 15000, 1}, {37, 30, 2}, {38, 100, 1}, {39, 5000, 1}, {41, 500, 1},
	{43, 120, 1}, {36, 1050, 1}, {AVCH_STEP_END, 0, 0}
};

/* the same over a link to this console's own host */
static const HostAvchStepCost s_localListSteps[] = {
	{1, 30, 0}, {8, 50, 1}, {33, 0, 1}, {35, 0, 1}, {37, 10, 2}, {38, 100, 1}, {39, 100, 1},
	{41, 100, 1}, {43, 0, 1}, {30, 40, 0}, {AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_importSteps[] = {
	{0, 100, 0}, {1, 100, 0}, {19, 6000, 0}, {30, 200, 0}, {AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_registerImportedSteps[] = {
	{1, 100, 0}, {8, 1000, 0}, {21, 1000, 0}, {23, 7000, 0}, {30, 200, 0},
	{AVCH_STEP_END, 0, 0}
};

static const HostAvchStepCost s_folderSteps[] = {
	{30, 200, 0}, {44, 400, 0}, {45, 3000, 0}, {46, 100, 0}, {47, 800, 0},
	{AVCH_STEP_END, 0, 0}
};

SceUInt64 g_avchRates[2][9];
static SceUInt32 s_tickResolution;

/*
 * The job that polls the transfer and tells the caller its progress while a call runs
 * (vtable 0x8103F538). The class and member names are ours.
 */
class HostAvchStatusNotifier : public paf::common::SlotJobItem {
public:
	typedef void (*FinishedCallback)(paf::common::SlotJobItem *job, void *userdata);

	HostAvchStatusNotifier(HostAvchStatusMgr *statusMgr, AvContentHandlerBase *handler)
		: paf::common::SlotJobItem("AvchNotifier", NULL),
		  m_statusMgr(statusMgr),
		  m_handler(handler),
		  m_lock("SceHostAvchStatusNotifierSync", 0),
		  m_cond(m_lock, "SceHostAvchStatusNotifierSync", 0),
		  m_stop(false),
		  m_active(false),
		  m_interval(g_avchMode == 0 ? 100 : 1000),
		  m_lastTick(0)
	{
	}

	virtual ~HostAvchStatusNotifier()
	{
	}

	virtual int Run()
	{
		while (!m_stop) {
			if (m_active)
				poll();
			if (m_stop)
				break;
			if (m_active)
				notify();

			SceRtcTick tick;

			if (sceRtcGetCurrentTick(&tick) == 0)
				m_lastTick = tick.tick;
			m_lock.Lock();
			m_cond.Wait(m_interval);
			m_lock.Unlock();
		}
		return 0;
	}

	virtual void Finish(int result)
	{
		if (m_finishedCb != NULL)
			m_finishedCb(this, m_finishedArg);
		paf::common::SlotJobItem::Finish(result);
	}

	virtual void Cancel()
	{
		m_stop = true;
		m_active = false;
		m_cond.Notify();
		paf::job::JobItem::Cancel();
	}

#line 520
	void poll()
	{
		AVCH_ASSERT(m_statusMgr);
		m_lock.Lock();
		if (!m_stop) {
			SceUInt64 done;
			SceUInt64 total;

			if (m_handler->getTransferProgress(&done, &total) != 0) {
				total = 0;
				done = 0;
			} else {
				m_statusMgr->m_hostProgress = total - done;
			}
			m_statusMgr->m_lock.Lock();
			m_statusMgr->onTransferProgress(m_statusMgr->m_currentItem, done, total);
			m_statusMgr->m_lock.Unlock();
		}
		m_lock.Unlock();
	}

#line 561
	void notify()
	{
		AVCH_ASSERT(m_statusMgr);
		m_lock.Lock();
		if (!m_stop)
			m_statusMgr->notifyProgress();
		m_lock.Unlock();
	}

	HostAvchStatusMgr *m_statusMgr;
	AvContentHandlerBase *m_handler;
	paf::thread::Mutex m_lock;
	paf::thread::Cond m_cond;
	bool m_stop;
	bool m_active;		/* a transfer runs: poll it and tell the caller */
	int m_interval;		/* ms between polls */
	SceUInt64 m_lastTick;
	FinishedCallback m_finishedCb;
	void *m_finishedArg;
};

HostAvchStatusMgr::HostAvchStatusMgr(const HostAvchCallbackParam &callback, int contentType)
	: m_totalCount(0),
	  m_itemCount(0),
	  m_type(0),
	  m_updateMode(0),
	  m_state(0),
	  m_prevState(0),
	  m_registerCount(1),
	  m_doneCount(0),
	  m_beginTransaction(false),
	  m_commitTransaction(false),
	  m_inTransaction(false),
	  m_countAll(false),
	  m_itemReceived(false),
	  m_quiet(false),
	  m_progress(0),
	  m_copiedCount(0),
	  m_childCount(0),
	  m_unusedCount(0),
	  m_receiveProgress(0),
	  m_totalCost(0),
	  m_stepBase(0),
	  m_stepEnd(0),
	  m_callback(callback),
	  m_multiple(false),
	  m_files(NULL),
	  m_stateTick(0),
	  m_transferTick(0),
	  m_totalSize(0),
	  m_startTick(0),
	  m_receiveTick(0),
	  m_timer(-1),
	  m_receiveTime(0),
	  m_conflictAnswer(0),
	  m_errorAnswer(0),
	  m_notifyLock("SceHostAvchStatusSync", 0),
	  m_lock("SceHostAvchStatusSync", 0),
	  m_notifierDone(NULL),
	  m_canceled(false),
	  m_receiving(0),
	  m_rate(1000),
	  m_received(0),
	  m_rateUnit(1),
	  m_currentItem(NULL),
	  m_unusedStep(0),
	  m_costCb(NULL),
	  m_costArg(NULL),
	  m_hostIndex(0),
	  m_linkKind(0),
	  m_contentType(contentType),
	  m_groupOhfi((SceUInt64)-1),
	  m_atLastObject(false),
	  m_baseCount(0),
	  m_estimateTime(5),
	  m_timeLeft(0)
{
	SceRtcTick tick;

	s_tickResolution = sceRtcGetTickResolution();
	if (sceRtcGetCurrentTick(&tick) == 0) {
		m_stateTick = tick.tick;
		m_startTick = tick.tick;
	}
	for (int i = 0; i < 5; i++)
		m_itemCost[i] = 0;
	for (int i = 0; i < AVCH_STEP_END; i++) {
		m_stepTimes[i].time = 0;
		m_stepTimes[i].count = 0;
	}
	if (m_progressInfo.m_stats.capacity() < 7)
		m_progressInfo.m_stats.reserve(7);
	m_progressInfo.m_stats.resize(7);
	m_notifierDone = new paf::thread::Cond(m_lock, "SceHostAvchStatusSync", 0);
}

bool HostAvchStatusMgr::isValidRate(SceUInt64 rate)
{
	bool valid = false;

	if (rate > 1000)
		valid = rate < 100 * 1024 * 1024;
	return valid;
}

/* keeps the rate the transfer of this call reached for the next call of its type */
void HostAvchStatusMgr::saveRate()
{
	SceRtcTick tick;

	sceRtcGetCurrentTick(&tick);
	SceUInt64 time = m_stepTimes[19].time;

	if (time != 0) {
		float seconds = ((float)time - (float)(800 * m_itemCount)) / (float)s_tickResolution;
		SceUInt64 rate = (SceUInt64)((float)m_received / seconds);

		if (m_type <= 8 && m_hostIndex <= 1 && isValidRate(rate))
			g_avchRates[m_hostIndex][m_type] = rate;
	}
}

HostAvchStatusMgr::~HostAvchStatusMgr()
{
	if (m_timer >= 0) {
		sceKernelDeleteTimer(m_timer);
		m_timer = -1;
	}
	m_notifier.CancelAll();
	saveRate();
	if (m_notifierDone != NULL) {
		delete m_notifierDone;
		m_notifierDone = NULL;
	}
}

/* the transfer started: the notifier polls it from now on */
void HostAvchStatusMgr::wakeNotifier()
{
	paf::thread::RMutexLock lock(&m_notifyLock);
	paf::common::SharedPtr<paf::job::JobItem> job = m_notifier.Get(0);

	if (job) {
		HostAvchStatusNotifier *notifier = static_cast<HostAvchStatusNotifier *>(job.get());

		notifier->m_lock.Lock();
		notifier->m_active = true;
		notifier->m_cond.Notify();
		notifier->m_lock.Unlock();
	}
}

/* the call reached event: moves to the step it starts and tells the caller */
int HostAvchStatusMgr::SetState(int event, HostAvchItem *item)
{
	paf::thread::MutexLock lock(&m_lock);
	int prev = m_state;
	int ret = 0;
	int state;
	bool notify = true;

	m_currentItem = item;
	state = prev;
	switch (event) {
	case 1:
	case 4:
		state = 1;
		break;
	case 3:
		state = 2;
		break;
	case 5:
		state = 3;
		break;
	case 6:
		state = 4;
		break;
	case 7:
		state = 5;
		break;
	case 8:
	case 10:
		m_receiving = 1;
		state = 7;
		m_receiveProgress = m_progress;
		wakeNotifier();
		if (m_timer >= 0) {
			m_receiveTime = sceKernelGetTimerTimeWide(m_timer);
			if (sceKernelStartTimer(m_timer) < 0) {
				sceKernelDeleteTimer(m_timer);
				m_timer = -1;
			}
		}
		if (m_timer < 0) {
			SceRtcTick tick;

			ret = sceRtcGetCurrentTick(&tick);
			m_receiveTick = tick.tick;
		}
		notify = false;
		break;
	case 9:
		state = 6;
		break;
	case 11:
		state = 8;
		break;
	case 12:
		state = 9;
		break;
	case 13:
		state = 10;
		break;
	case 14:
	case 16:
		state = 12;
		break;
	case 15:
		state = 11;
		break;
	case 17:
		state = 13;
		break;
	case 18:
		state = 14;
		break;
	case 19:
		state = 15;
		break;
	case 20:
		state = 16;
		break;
	case 21:
		state = 17;
		break;
	case 22:
		state = 18;
		break;
	case 23:
		state = 19;
		break;
	case 24:
		state = 20;
		if (item != NULL && item->m_conflictResult != 1)
			m_received += item->m_size;
		break;
	case 25:
		state = 23;
		break;
	case 26:
		state = 24;
		break;
	case 27:
		state = 25;
		break;
	case 28:
		state = 26;
		break;
	case 29:
		state = 28;
		break;
	case 30:
		state = 29;
		break;
	case 31:
	case 34:
		state = 30;
		break;
	case 33:
		state = 31;
		break;
	case 35:
	case 36:
		if ((m_countAll && m_doneCount < m_totalCount) ||
		    (!m_countAll && m_doneCount < m_itemCount)) {
			m_doneCount++;
			if (item != NULL && item->m_error == 0 && item->m_conflictResult != 1 &&
			    item->m_conflictOption == 0)
				m_copiedCount++;
		}
		if (event == 35)
			state = 7;
		break;
	case 37:
		state = 7;
		break;
	case 38:
		if (m_doneCount < m_totalCount) {
			m_doneCount++;
			m_copiedCount++;
		}
		prev = 20;
		state = 23;
		break;
	case 39:
		state = 32;
		break;
	case 40:
		state = 33;
		break;
	case 41:
		state = 34;
		break;
	case 42:
		state = 35;
		break;
	case 43:
		state = 36;
		break;
	case 44:
		state = 39;
		break;
	case 45:
		state = 40;
		break;
	case 46:
		state = 41;
		break;
	case 47:
		state = 42;
		break;
	case 50:
		state = 43;
		break;
	case 51:
	case 52:
	case 53:
		state = 37;
		break;
	case 54:
		state = 48;
		break;
	case 55:
		state = 49;
		break;
	case 56:
		state = 21;
		break;
	case 57:
		state = 22;
		break;
	case 58:
		state = 45;
		break;
	case 59:
		if (m_doneCount < m_totalCount) {
			m_doneCount += avchGetNumOfObjects(item->m_parentOhfi);
			m_childCount = avchGetNumOfObjects(item->m_parentOhfi);
			m_copiedCount += m_childCount;
		}
		prev = 45;
		state = 46;
		break;
	case 60:
		if (m_doneCount < m_itemCount)
			m_doneCount++;
		state = 64;
		break;
	case 61:
		state = 47;
		break;
	case 62:
		state = 50;
		break;
	case 63:
		state = 51;
		break;
	case 64:
		state = 52;
		break;
	case 65:
		state = 53;
		break;
	case 66:
		state = 54;
		break;
	case 67:
		state = 55;
		break;
	case 68:
		state = 56;
		break;
	case 69:
		state = 57;
		break;
	case 70:
		state = 58;
		break;
	case 71:
		state = 59;
		break;
	case 72:
		state = 60;
		break;
	case 73:
		state = 61;
		break;
	case 74:
		state = 62;
		break;
	case 75:
		state = 63;
		break;
	default:
		break;
	}
	if (item != NULL && item->m_state == event)
		item->m_state = 0;
	if (state != prev) {
		SceRtcTick tick;

		ret = sceRtcGetCurrentTick(&tick);
		if (ret == 0) {
			SceUInt64 last;

			m_stepTimes[prev].count++;
			last = m_stateTick;
			m_stateTick = tick.tick;
			m_stepTimes[prev].time += tick.tick - last;
		}
		m_state = state;
		m_prevState = prev;
		updateProgress(item);
	}
	if (notify)
		notifyProgress();
	return ret;
}

int HostAvchStatusMgr::start(void *heap)
{
	int hostIndex;

	m_doneCount = 0;
	m_registerCount = 1;
	if (avchGetConnectionType() == 2) {
		m_rateUnit = 8;
		hostIndex = 1;
	} else {
		m_rateUnit = 1;
		hostIndex = 0;
	}
	m_hostIndex = hostIndex;
	if (avchGetHostLinkKind() == 1)
		m_linkKind = 1;
	m_timer = sceKernelCreateTimer("SceHostAvchStatusTimer", 256, NULL);
	SetState(1, NULL);
	if (heap != NULL)
		m_groupProperties.reset(new HostAvchPropertyList(
			dbutil::Allocator<HostAvchPropertyValue>(heap)));
	else
		m_groupProperties.reset(new HostAvchPropertyList());
	return 0;
}

void HostAvchStatusMgr::setCurrentItemName(HostAvchItem *item)
{
	HostAvchPropertyValue value;

	if (item->m_properties.Get(2, &value) == 0)
		m_currentItemName = value.m_string;
}

/* in thousandths; never goes back */
SceUInt64 HostAvchStatusMgr::getProgress()
{
	SceUInt64 progress = 0;
	SceUInt64 last = m_progressInfo.m_stats[2];

	if (m_totalCost != 0)
		progress = (SceUInt64)m_progress * 1000 / m_totalCost;
	if (m_state == 32 || progress > 1000)
		progress = 1000;
	if (progress < last)
		progress = last;
	m_progressInfo.m_stats[2] = progress;
	return progress;
}

void HostAvchStatusMgr::notifyProgress()
{
	static int s_lastState = 0;
	static SceUInt64 s_lastProgress = 0;
	paf::thread::RMutexLock lock(&m_notifyLock);

	if (m_callback.m_progressCb != NULL && !m_quiet) {
		switch (m_state) {
		case 33:
		case 34:
		case 35:
		case 36:
		case 37:
		case 38:
		case 39:
		case 41:
		case 43:
			if (m_progress < m_stepEnd)
				m_progress += 50;
			break;
		default:
			break;
		}

		HostAvchProgressInfo info;

		info.m_userdata = m_callback.m_progressArg;
		if (info.m_stats.capacity() < 7)
			info.m_stats.reserve(7);
		info.m_stats.resize(7);
		if (m_countAll) {
			SceUInt32 done = m_doneCount;

			info.m_stats[0] = m_totalCount;
			if (done >= m_totalCount)
				done = m_totalCount - 1;
			info.m_stats[1] = done;
		} else {
			SceUInt32 done = m_doneCount;

			info.m_stats[0] = m_itemCount;
			if (done >= m_itemCount)
				done = m_itemCount - 1;
			info.m_stats[1] = done;
		}

		SceUInt64 progress = getProgress();

		info.m_stats[2] = progress;
		info.m_stats[3] = m_receiving;

		HostAvchPropertyVar var;

		var.SetString(2, m_currentItemName);
		info.m_properties.m_values.push_back(var.m_value);
		if (s_lastState != m_state || s_lastProgress != progress) {
			s_lastState = m_state;
			s_lastProgress = progress;
		}
		info.m_stats[5] = getRemainingTime();
		info.m_stats[6] = m_hostProgress;
		m_callback.m_progressCb(3, 0, &info);
	}
}

void HostAvchStatusMgr::fillProgressInfo(HostAvchProgressInfo *info)
{
	info->m_userdata = m_callback.m_progressArg;
	if (info->m_stats.capacity() < 7)
		info->m_stats.reserve(7);
	info->m_stats.resize(7);
	if (m_countAll)
		info->m_stats[0] = m_totalCount;
	else
		info->m_stats[0] = m_itemCount;
	info->m_stats[1] = m_doneCount;
	info->m_stats[2] = getProgress();
	info->m_stats[3] = m_receiving;
}

int HostAvchStatusMgr::reportError(int reserved, SceUInt64 ohfi, SceUInt64 parent, int error,
				   void *detail, HostAvchObjectRef object)
{
	paf::thread::MutexLock lock(&m_lock);
	int answer;

	avchConvertError(&error, 1);
	if (error == SCE_AVCH_ERROR_ABORTED)
		return 4;
	if (m_callback.m_progressCb == NULL)
		return 0;

	HostAvchProgressInfo info;

	fillProgressInfo(&info);
	if (error == SCE_AVCH_ERROR_NO_FREE_SPACE) {
		SceUInt64 needed = 4096;

		if (detail != NULL)
			needed = *static_cast<SceUInt64 *>(detail);

		HostAvchPropertyVar var;

		var.SetInt64(52, needed);
		info.m_properties.m_values.push_back(var.m_value);
	} else if (error == SCE_AVCH_ERROR_HOST_REGISTERED_CONSOLE_LIMIT_EXCEEDED ||
		   error == SCE_AVCH_ERROR_LOCAL_REGISTERED_CONSOLE_LIMIT_EXCEEDED) {
		if (detail != NULL)
			paf::swap(*static_cast<HostAvchPropertyValueList *>(detail),
				  info.m_properties.m_values);
	}
	if (m_errorAnswer != 0) {
		answer = m_errorAnswer;
	} else {
		answer = m_callback.m_progressCb(4, error, &info);
		if ((answer & 0x100) != 0)
			m_errorAnswer = answer;
	}
	switch (answer & 0xff) {
	case 1:
	case 4:
		break;
	default:
		avchWarnInvalidValue();
		break;
	}
	return answer;
}

int HostAvchStatusMgr::reportConflict(int reserved, SceUInt64 ohfi, int error,
				      HostAvchItem *ctx)
{
	paf::thread::MutexLock lock(&m_lock);
	int answer;

	if (m_callback.m_progressCb == NULL)
		return 0;
#line 1328
	AVCH_ASSERT(ctx);

	HostAvchProgressInfo info;

	fillProgressInfo(&info);
	switch (ctx->m_type) {
	case 1: {
		HostAvchPropertyVar var;

		var.SetUInt64(53, static_cast<const HostAvchCopyItem *>(ctx)->m_dstOhfi);
		info.m_properties.m_values.push_back(var.m_value);
		var.Clear();
		var.SetOhfi(54, static_cast<const HostAvchCopyItem *>(ctx)->m_srcHandle);
		info.m_properties.m_values.push_back(var.m_value);
		break;
	}
	case 2: {
		HostAvchPropertyVar var;

		var.SetOhfi(53, static_cast<const HostAvchExportItem *>(ctx)->m_dstOhfi);
		info.m_properties.m_values.push_back(var.m_value);
		var.Clear();
		var.SetUInt64(54, static_cast<const HostAvchExportItem *>(ctx)->m_ohfi);
		info.m_properties.m_values.push_back(var.m_value);
		break;
	}
	default:
		break;
	}

	HostAvchPropertyVar storage;

	/* an export item keeps its object where a copy item keeps its source: either is read */
	storage.SetInt(58, avchGetOhfiStorage(static_cast<const HostAvchCopyItem *>(ctx)->m_srcHandle));
	info.m_properties.m_values.push_back(storage.m_value);
	info.m_stats[4] = m_countAll;
	if (m_conflictAnswer != 0) {
		answer = m_conflictAnswer;
	} else {
		avchConvertError(&error, 0);
		answer = m_callback.m_progressCb(2, error, &info);
		if ((answer & 0x100) != 0)
			m_conflictAnswer = answer;
	}
	switch (answer & 0xff) {
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
		break;
	default:
		avchWarnInvalidValue();
		break;
	}
	return answer;
}

int HostAvchStatusMgr::reportEnd(int result)
{
	paf::thread::MutexLock lock(&m_lock);
	SceUInt32 done;

	if (m_countAll) {
		done = 0;
		if (m_totalCount != 0) {
			done = m_doneCount;
			if (done >= m_totalCount)
				done = m_totalCount - 1;
		}
	} else {
		done = 0;
		if (m_itemCount != 0) {
			done = m_doneCount;
			if (done >= m_itemCount)
				done = m_itemCount - 1;
		}
	}
	m_doneCount = done;
	if (m_callback.m_progressCb == NULL)
		return 0;

	HostAvchProgressInfo info;

	fillProgressInfo(&info);

	int answer = m_callback.m_progressCb(5, 0, &info);

	switch (answer & 0xff) {
	case 1:
	case 4:
		break;
	default:
		avchWarnInvalidValue();
		break;
	}
	return answer;
}

int HostAvchStatusMgr::requestCopyDetermination(HostAvchCopyItem *ctx)
{
	paf::thread::MutexLock lock(&m_lock);

	if (m_callback.m_progressCb == NULL)
		return 0;
#line 1462
	AVCH_ASSERT(ctx);

	HostAvchProgressInfo info;

	fillProgressInfo(&info);
	if (ctx->m_type == 1) {
		HostAvchPropertyVar var;

		var.SetOhfi(59, ctx->m_srcHandle);
		info.m_properties.m_values.push_back(var.m_value);
	}

	paf::vector<int> &ids = m_propertyIds[ctx->m_storageIndex];

	for (paf::vector<int>::iterator it = ids.begin(); it != ids.end(); ++it) {
		HostAvchPropertyValue value;

		if (ctx->m_properties.Get(*it, &value) == 0)
			info.m_properties.m_values.push_back(value);
	}

	int answer = m_callback.m_progressCb(6, 0, &info);

	switch (answer & 0xff) {
	case 1:
	case 4:
	case 5:
		break;
	default:
		avchWarnInvalidValue();
		break;
	}
	return answer;
}

int HostAvchStatusMgr::isCanceled()
{
	int locked = m_notifyLock.TryLock();
	int ret;
	int canceled = 0;

	if (locked != 0) {
		ret = locked;
		if (locked > 0)
			ret = SCE_AVCH_ERROR_BUSY;
	} else {
		ret = 0;
	}
	if (ret == 0 && m_updateMode != 1) {
		if (m_canceled)
			canceled = 1;
		else if (m_callback.m_cancelCb != NULL)
			canceled = m_callback.m_cancelCb(m_callback.m_cancelArg);
	}
	if (locked == 0)
		m_notifyLock.Unlock();
	return canceled;
}

const HostAvchStepCost *HostAvchStatusMgr::getStepTable()
{
	switch (m_contentType) {
	case 1:
		if (m_type == 4)
			return s_photoRegisterSteps;
		return s_photoCopySteps;
	case 3:
		if (m_type == 4)
			return s_videoRegisterSteps;
		return s_videoCopySteps;
	default:
		if (m_type == 4)
			return s_registerSteps;
		return s_copySteps;
	}
}

/* what one item of kind costs, all of it and its transfer alone */
void HostAvchStatusMgr::computeItemCost(int kind)
{
	const HostAvchStepCost *step;
	SceUInt32 cost = 0;
	SceUInt32 transferCost = 0;

	switch (kind) {
	case 1:
		if (m_linkKind == 1)
			step = s_localListSteps;
		else
			step = s_listSteps;
		break;
	case 2:
		step = s_importSteps;
		break;
	case 3:
		step = s_registerImportedSteps;
		break;
	case 4:
		step = s_folderSteps;
		break;
	default:
		step = getStepTable();
		break;
	}
	for (; step->state != AVCH_STEP_END; step++) {
		switch (step->state) {
		case 19:
			break;
		case 58:
		case 59:
			if (m_countAll)
				cost += step->cost * step->count;
			break;
		default:
			if (step->count != 0) {
				cost += step->cost * step->count;
				if (step->state != 11 && step->state != 13 && step->state != 17)
					transferCost += step->cost * step->count;
			}
			break;
		}
	}
	m_itemCost[kind] = cost;
	m_itemTransferCost[kind] = transferCost;
}

SceUInt32 HostAvchStatusMgr::computeTotalCost()
{
	int kind = 0;
	const HostAvchStepCost *step;
	SceUInt32 cost = 0;

	switch (m_type) {
	case 7:
		m_steps = s_importSteps;
		kind = 2;
		break;
	case 8:
		m_steps = s_registerImportedSteps;
		kind = 3;
		break;
	default:
		m_steps = getStepTable();
		break;
	}
	if (m_itemCost[kind] == 0)
		computeItemCost(kind);
	for (step = m_steps; step->state != AVCH_STEP_END; step++) {
		switch (step->state) {
		case 19:
			if (m_totalSize != 0)
				cost += m_totalSize * 1000 / m_rate + 800 * m_itemCount;
			else
				cost += (getStepCost(19, NULL) + 800) * m_itemCount;
			break;
		case 23:
			cost += step->cost;
			break;
		case 44:
			cost += getStepCost(44, NULL) * m_totalCount;
			break;
		case 45:
			cost += getStepCost(45, NULL) * m_childCount;
			break;
		case 58:
		case 59:
		case 62:
			if (m_countAll)
				cost += step->cost;
			break;
		default:
			if (step->count == 0)
				cost += step->cost;
			break;
		}
	}
	cost += m_itemCost[kind] * m_totalCount;

	SceUInt32 count = m_totalCount;
	SceUInt32 total = m_totalCost;

	if (m_type == 4) {
		switch (m_contentType) {
		case 1:
			for (SceUInt32 i = 0; i < count; i++) {
				SceUInt32 n = m_baseCount + i;

				if (n < 300)
					cost += n;
				else if (n < 400)
					cost += 17 * n - 4800;
				else if (n < 500)
					cost += 10 * n - 2000;
				else
					cost += 3000;
			}
			break;
		case 2:
			for (SceUInt32 i = 0; i < count; i++) {
				SceUInt32 n = m_baseCount + i;

				if (m_countAll)
					cost += 3 * n + 2 * n;
				if (n < 100) {
					cost += 8 * n;
				} else if (n < 200) {
					cost += 16 * n - 800;
					if (m_countAll)
						cost += ((n - 100) ^ 2) / 10;
				} else if (n < 300) {
					cost += 8 * n + 150;
					if (m_countAll)
						cost += 4 * n + 200;
				} else if (n <= 600) {
					cost += 3500;
					if (m_countAll)
						cost += 2600;
				} else {
					cost += 3 * n + 1650;
					if (m_countAll)
						cost += 4 * n + 200;
				}
			}
			break;
		case 3:
			for (SceUInt32 i = 0; i < count; i++) {
				SceUInt32 n = m_baseCount + i;

				if (n > 150) {
					if (n > 300)
						cost += 3000;
					else
						cost += (3000 * n - 450000) / 150;
				}
			}
			break;
		}
	}
	m_totalCost = total + cost;
	return total + cost;
}

SceUInt32 HostAvchStatusMgr::setItemCount(SceUInt32 count, SceUInt64 totalSize)
{
	m_totalSize = totalSize;
	m_itemCount = count;
	m_totalCount = count;
	return computeTotalCost();
}

void HostAvchStatusMgr::setTotalCount(SceUInt32 count)
{
	m_totalCount = count;
}

void HostAvchStatusMgr::startNotifier(AvContentHandlerBase *handler)
{
	paf::thread::MutexLock lock(&m_lock);
	HostAvchStatusNotifier *notifier = new HostAvchStatusNotifier(this, handler);

	notifier->m_finishedArg = this;
	notifier->m_finishedCb = cbJobFinishedLocal;

	paf::common::SharedPtr<paf::job::JobItem> job(notifier);

	m_notifier.Enqueue(0, AvContentHandlerBase::getJobQueue(3), job);
}

void HostAvchStatusMgr::stopNotifier()
{
	paf::thread::MutexLock lock(&m_lock);
	paf::common::SharedPtr<paf::job::JobItem> job = m_notifier.Get(0);

	if (job) {
		m_notifier.Cancel(0);
		if (m_notifierDone != NULL)
			m_notifierDone->Wait(3000);
	}
}

SceUInt32 HostAvchStatusMgr::addItemCost(int kind)
{
	if (m_itemCost[kind] == 0)
		computeItemCost(kind);
	m_totalCost += m_itemCost[kind];
	return m_totalCost;
}

void HostAvchStatusMgr::setPropertyIds(int kind, const paf::vector<int> &ids)
{
	m_propertyIds[kind] = ids;
}

/* adds the ids of src that dst lacks to dst */
static void avchMergeIds(paf::vector<int> &src, paf::vector<int> *dst)
{
	for (paf::vector<int>::iterator it = src.begin(); it != src.end(); ++it) {
		if (paf::find(dst->begin(), dst->end(), *it) == dst->end())
			dst->push_back(*it);
	}
}

void HostAvchStatusMgr::addPropertyIds(int kind, paf::vector<int> *ids)
{
	avchMergeIds(m_propertyIds[kind], ids);
}

void HostAvchStatusMgr::addItemIndices(paf::vector<int> *indices)
{
	avchMergeIds(m_itemIndices, indices);
}

/* how many items the next register step (state 25) covers */
void HostAvchStatusMgr::setRegisterCount(int count)
{
	m_registerCount = count;
}

void HostAvchStatusMgr::setBeginTransaction(bool on)
{
	if (on == true)
		m_beginTransaction = true;
	else
		m_beginTransaction = false;
}

bool HostAvchStatusMgr::isBeginTransaction()
{
	return m_beginTransaction;
}

void HostAvchStatusMgr::setCommitTransaction(bool on)
{
	if (on == true)
		m_commitTransaction = true;
	else
		m_commitTransaction = false;
}

bool HostAvchStatusMgr::isCommitTransaction()
{
	return m_commitTransaction;
}

void HostAvchStatusMgr::setInTransaction(bool on)
{
	if (on == true)
		m_inTransaction = true;
	else
		m_inTransaction = false;
}

bool HostAvchStatusMgr::isInTransaction()
{
	return m_inTransaction;
}

/* more items were found: the cost of the new ones is added */
SceUInt32 HostAvchStatusMgr::growTotalCount(SceUInt32 count)
{
	SceUInt32 added = count - m_totalCount;
	int kind = 0;
	const HostAvchStepCost *step;
	SceUInt32 cost = 0;

	switch (m_type) {
	case 7:
		m_steps = s_importSteps;
		kind = 2;
		break;
	case 8:
		m_steps = s_registerImportedSteps;
		kind = 3;
		break;
	default:
		m_steps = getStepTable();
		break;
	}
	if (m_itemCost[kind] == 0)
		computeItemCost(kind);
	for (step = m_steps; step->state != AVCH_STEP_END; step++) {
		switch (step->state) {
		case 19:
			if (m_totalSize != 0)
				cost += m_totalSize * 1000 / m_rate + 800 * added;
			else
				cost += (getStepCost(19, NULL) + 800) * added;
			break;
		case 23:
			break;
		case 44:
			cost += getStepCost(44, NULL) * added;
			break;
		case 59:
		case 62:
			if (m_countAll)
				cost += step->cost;
			break;
		default:
			if (step->count == 0)
				cost += step->cost;
			break;
		}
	}
	cost += m_itemCost[kind] * (added != 0 ? count - m_totalCount : m_totalCount);
	if (m_type == 4 && m_contentType == 2) {
		for (SceUInt32 i = 0; i < added; i++) {
			SceUInt32 n = m_baseCount + i;

			if (m_countAll)
				cost += 3 * n + 2 * n;
			if (n < 100) {
				cost += 8 * n;
			} else if (n < 200) {
				if (m_countAll)
					cost += ((n - 100) ^ 2) / 10;
			} else if (n < 300) {
				if (m_countAll)
					cost += 4 * n + 200;
			} else if (n <= 600) {
				if (m_countAll)
					cost += 2600;
			} else {
				if (m_countAll)
					cost += 4 * n + 200;
			}
		}
	}
	m_totalCost += cost;
	m_totalCount = count;
	return count;
}

SceUInt32 HostAvchStatusMgr::Serialize(HostAvchSerialBuffer *buffer, SceUInt32 offset) const
{
	SceUInt32 size = buffer->capacity() + 21;

	if (buffer->capacity() < size)
		buffer->reserve(size);
	buffer->resize(size);
	sce_paf_memcpy(&buffer->at(offset), &m_state, 4);
	sce_paf_memcpy(&buffer->at(offset + 4), &m_prevState, 4);
	sce_paf_memcpy(&buffer->at(offset + 8), &m_itemCount, 4);
	sce_paf_memcpy(&buffer->at(offset + 12), &m_itemCount, 4);
	sce_paf_memcpy(&buffer->at(offset + 16), &m_doneCount, 4);
	sce_paf_memcpy(&buffer->at(offset + 20), &m_countAll, 1);
	return offset + 21;
}

SceUInt32 HostAvchStatusMgr::Deserialize(const HostAvchSerialBuffer &buffer, SceUInt32 offset)
{
	sce_paf_memcpy(&m_state, &buffer.at(offset), 4);
	sce_paf_memcpy(&m_prevState, &buffer.at(offset + 4), 4);
	sce_paf_memcpy(&m_itemCount, &buffer.at(offset + 8), 4);
	sce_paf_memcpy(&m_itemCount, &buffer.at(offset + 12), 4);
	sce_paf_memcpy(&m_doneCount, &buffer.at(offset + 16), 4);
	sce_paf_memcpy(&m_countAll, &buffer.at(offset + 20), 1);
	if (m_state == 64)
		m_state = m_prevState;
	return offset + 21;
}

/* in ms, rounded up to 5 s and worked out again every 5 s; -1 while unknown */
SceUInt64 HostAvchStatusMgr::getRemainingTime()
{
	SceUInt64 timerTime = 0;
	SceUInt64 tickTime = 0;
	SceUInt64 elapsed;
	SceUInt32 resolution;

	if (m_progress == 0)
		return m_timeLeft;
	if (m_receiving != 1)
		return (SceUInt64)-1;
	if (m_timer < 0) {
		SceRtcTick tick;

		if (sceRtcGetCurrentTick(&tick) != 0)
			return (SceUInt64)-1;
		resolution = s_tickResolution;
		elapsed = tick.tick - m_receiveTick;
		tickTime = elapsed;
	} else {
		elapsed = sceKernelGetTimerTimeWide(m_timer) - m_receiveTime;
		timerTime = elapsed;
		resolution = 1000000;
	}

	SceUInt64 seconds = elapsed / resolution;

	if (seconds < 10)
		return (SceUInt64)-1;
	if (seconds < m_estimateTime + 5)
		return m_timeLeft;

	SceUInt64 left;

	if (m_totalCost <= m_progress) {
		left = 5000;
	} else {
		if (m_progress == m_receiveProgress)
			return (SceUInt64)-1;

		SceUInt32 remaining = m_totalCost - m_receiveProgress;
		SceUInt32 done = m_progress - m_receiveProgress;

		if (m_timer < 0)
			left = (tickTime * remaining / done - tickTime) * 1000 / s_tickResolution;
		else
			left = (timerTime * remaining / done - timerTime) * 1000 / 1000000;
		left = 5000 * (left / 5000 + 1);
	}
	m_timeLeft = left;
	m_estimateTime = 5 * (seconds / 5);
	return left;
}

/* the call moved on from m_prevState to m_state: the progress jumps to the new step */
SceUInt32 HostAvchStatusMgr::updateProgress(HostAvchItem *item)
{
	SceUInt32 done;
	SceUInt32 next;

	if (m_state == 6 && m_costCb != NULL) {
		SceUInt32 total = m_costCb(this, m_costArg);

		if (total != 0)
			m_totalCost = total;
	}
	if (m_state == 64) {
		done = getItemStepsCost(m_prevState, item);
		m_stepEnd += done;
		next = getStepCost(m_state, item);
	} else {
		done = getStepCost(m_prevState, item);
		next = getStepCost(m_state, item);
	}

	SceUInt32 end = m_stepEnd;
	SceUInt32 total = m_totalCost;

	if (end != 0) {
		done += m_stepBase;
		if (done >= end) {
			m_progress = end;
			done = end;
		} else {
			m_progress = done;
		}
	} else {
		m_progress = done;
	}
	m_stepBase = done;
	m_stepEnd = done + next;
	if (total < done + next)
		m_stepEnd = total;
	return done + next;
}

/* the progress of the step under way: the transfer's bytes, else the time it took */
void HostAvchStatusMgr::onTransferProgress(HostAvchItem *item, SceUInt64 done, SceUInt64 total)
{
	static int s_lastState = 0;
	SceRtcTick tick;
	SceUInt64 elapsed = 0;
	int state = m_state;
	SceUInt32 cost = 0;

	if (sceRtcGetCurrentTick(&tick) == 0) {
		if (m_transferTick != 0)
			elapsed = tick.tick - m_transferTick;
		m_transferTick = tick.tick;
	}

	SceUInt64 ms = elapsed * 1000 / s_tickResolution;

	if (state == 19) {
		if (item != NULL) {
			if (total == (SceUInt64)-1 && item->m_size != 0) {
				SceUInt32 itemCost =
					(SceUInt32)((double)item->m_size * 1000.0 / (double)m_rate + 800.0);
				SceUInt32 progress = done * itemCost / item->m_size;

				if (m_stepEnd != 0) {
					progress += m_stepBase;
					if (progress >= m_stepEnd)
						m_progress = m_stepEnd;
					else
						m_progress = progress;
				} else {
					m_progress = progress;
				}
				return;
			}
			if (total != 0) {
				SceUInt32 itemCost =
					(SceUInt32)((double)item->m_size * 1000.0 / (double)m_rate + 800.0);
				SceUInt32 progress = done * itemCost / total;

				if (m_stepEnd != 0) {
					progress += m_stepBase;
					if (progress >= m_stepEnd)
						m_progress = m_stepEnd;
					else
						m_progress = progress;
				} else {
					m_progress = progress;
				}
				return;
			}

			SceUInt32 step = getStepCost(state, item);

			state = m_state;
			cost = ms >= step ? step : (SceUInt32)ms;
		}
	} else {
		SceUInt32 step = getStepCost(state, item);

		state = m_state;
		cost = ms >= step ? step : (SceUInt32)ms;
	}
	if (s_lastState != state || cost != 0)
		s_lastState = state;
	if (m_stepEnd != 0) {
		SceUInt32 progress = cost + m_progress;

		if (progress >= m_stepEnd)
			m_progress = m_stepEnd;
		else
			m_progress = progress;
	}
}

/* the music register's time for listing the n-th item, n counted from m_baseCount */
SceUInt32 HostAvchStatusMgr::getListCost()
{
	SceUInt32 n = m_baseCount + m_doneCount;

	if (m_contentType == 2 && n >= 100) {
		if (n < 200)
			return ((n - 100) ^ 2) / 10;
		if (n < 300)
			return 4 * n + 200;
		if (n <= 600)
			return 2600;
		return 4 * n + 200;
	}
	return 0;
}

/* the time the database takes to register the n-th item */
SceUInt32 HostAvchStatusMgr::getRegisterCost()
{
	if (m_type == 5)
		return 0;

	SceUInt32 n = m_baseCount + m_doneCount;

	switch (m_contentType) {
	case 1:
		if (n >= 300) {
			if (n >= 400) {
				if (n >= 500)
					return 3000;
				return 10 * n - 2000;
			}
			return 17 * n - 4800;
		}
		return n;
	case 2:
		if (n < 100)
			return 8 * n;
		if (n < 200)
			return 16 * n - 800;
		if (n < 300)
			return 8 * n + 150;
		if (n <= 600)
			return 3500;
		return 3 * n + 1650;
	case 3:
		if (n > 150) {
			if (n > 300)
				return 3000;
			return (3000 * n - 450000) / 150;
		}
		break;
	}
	return 0;
}

SceUInt32 HostAvchStatusMgr::getStepCost(int state, HostAvchItem *item)
{
	const HostAvchStepCost *step;
	SceUInt32 cost;

	switch (state) {
	case 33:
	case 34:
	case 35:
	case 36:
	case 37:
	case 38:
	case 39:
	case 41:
	case 43:
		if (m_linkKind == 1)
			step = s_localListSteps;
		else
			step = s_listSteps;
		break;
	case 44:
	case 45:
	case 46:
		step = s_folderSteps;
		break;
	default:
		switch (m_type) {
		case 7:
			step = s_importSteps;
			break;
		case 8:
			step = s_registerImportedSteps;
			break;
		default:
			step = getStepTable();
			break;
		}
		break;
	}
	cost = 0;
	if (item != NULL && m_rate != 0) {
		if (state == 19)
			return item->m_size * 1000 / m_rate + 800;
		if (state == 47)
			return m_itemTransferCost[0] + item->m_size * 1000 / m_rate + 800 +
			       getRegisterCost();
	}
	for (; step->state != AVCH_STEP_END; step++) {
		if (step->state != state)
			continue;
		switch (state) {
		case 11:
			if (m_contentType == 2)
				return getListCost() + 100;
			return step->cost;
		case 23:
			cost = getRegisterCost();
			switch (m_contentType) {
			case 1:
				return cost + 4000;
			case 2:
				return cost + 100;
			case 3:
				return cost + 1000;
			}
			break;
		case 45:
			return step->cost * avchGetNumOfObjects(item->m_parentOhfi);
		case 59:
			if (m_contentType == 2)
				return 3 * (m_baseCount + m_doneCount) + 100;
			return step->cost;
		case 62:
			if (m_contentType == 2)
				return 2 * (m_baseCount + m_doneCount) + 100;
			return step->cost;
		default:
			return step->cost;
		}
		break;
	}
	return cost;
}

/* the cost of the steps an item still goes through from state on */
SceUInt32 HostAvchStatusMgr::getItemStepsCost(int state, HostAvchItem *item)
{
	const HostAvchStepCost *step;
	SceUInt32 cost;

	switch (state) {
	case 33:
	case 34:
	case 35:
	case 36:
	case 37:
	case 38:
	case 39:
	case 41:
	case 43:
		if (m_linkKind == 1)
			step = s_localListSteps;
		else
			step = s_listSteps;
		break;
	case 44:
	case 45:
	case 46:
		step = s_folderSteps;
		break;
	default:
		switch (m_type) {
		case 7:
			step = s_importSteps;
			break;
		case 8:
			step = s_registerImportedSteps;
			break;
		default:
			step = getStepTable();
			break;
		}
		break;
	}
	for (; step->state != AVCH_STEP_END; step++) {
		if (step->state == state)
			break;
	}
	cost = 0;
	for (; step->state != AVCH_STEP_END; step++) {
		if (step->count == 0)
			continue;
		if (step->state == 19 && item != NULL && m_rate != 0) {
			cost += item->m_size * 1000 / m_rate + 800;
		} else if (step->state == 59 || step->state == 62 || step->state == 58) {
			if (m_countAll)
				cost += step->cost;
		} else {
			cost += step->cost;
		}
	}
	return cost;
}

void HostAvchStatusMgr::updateRate()
{
	SceUInt64 rate = g_avchRates[m_hostIndex][m_type];

	if (isValidRate(rate))
		m_rate = rate;
	else
		m_rate = AVCH_DEFAULT_RATE / m_rateUnit;
}

#line 2889
void HostAvchStatusMgr::cbJobFinishedLocal(paf::common::SlotJobItem *job, void *userdata)
{
	AVCH_ASSERT(userdata);
	if (userdata != NULL) {
		HostAvchStatusMgr *status = static_cast<HostAvchStatusMgr *>(userdata);

		if (status->m_notifierDone != NULL)
			status->m_notifierDone->Notify();
	}
}

int HostAvchStatusMgr::getUsageId(int contentType, int hostKind)
{
	return 0;
}
