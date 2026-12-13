/*
 * tel_message_thread.cpp: TelMessageQueue and TelMessageThread
 * (3.650.011-CEX: 0x813DF9B8..0x813DFDF7, 0x81454104..0x814544FF).
 */
#include <stddef.h>
#include <scetypes.h>
#include <common/string_util.h>
#include "../tel_common.h"

PAF_VECTOR_NOINLINE_PUSH_BACK(paf::common::SharedPtr<telephony::TelEventInfo>, paf::allocator<paf::common::SharedPtr<telephony::TelEventInfo> >)
PAF_VECTOR_NOINLINE_CLEAR(paf::common::SharedPtr<telephony::TelEventInfo>, paf::allocator<paf::common::SharedPtr<telephony::TelEventInfo> >)

namespace telephony {

/* 0x814539C0 (SceTelReg 0x8104C8A4) */
paf::common::SharedPtr<TelObject> TelEventInfo::Clone() const
{
	return paf::common::SharedPtr<TelObject>(
		static_cast<TelObject *>(new (telGetAllocator()) TelEventInfo(*this)));
}

/* 0x81454104 */
TelMessageQueue::TelMessageQueue(const char *name, SceSize maxCount)
	: m_maxCount(maxCount), m_active(false),
	  m_mutex(name, 0),
	  m_notFullCond(m_mutex, paf::common::FormatString("%sFull", name).c_str(), 0),
	  m_notEmptyCond(m_mutex, paf::common::FormatString("%sEmpty", name).c_str(), 0)
{
	for (int priority = 0; priority < 2; ++priority) {
		if (m_queues[priority].capacity() < m_maxCount)
			m_queues[priority].reserve(m_maxCount);
	}
}

inline __attribute__((always_inline)) TelMessageQueue::~TelMessageQueue()
{
}

inline __attribute__((always_inline)) TelephonyResult TelMessageQueue::Activate()
{
	TelephonyResult ret;
	paf::thread::MutexLock lock(&m_mutex);

	m_active = true;
	return ret;
}

inline __attribute__((always_inline)) TelephonyResult TelMessageQueue::Deactivate()
{
	TelephonyResult ret;
	paf::thread::MutexLock lock(&m_mutex);

	m_active = false;
	m_queues[0].clear();
	m_queues[1].clear();
	m_notFullCond.Notify();
	m_notEmptyCond.Notify();
	return ret;
}

/* 0x81454390 */
TelephonyResult TelMessageQueue::Push(const TelEventInfo &event, int priority)
{
	TelephonyResult ret;
	paf::thread::MutexLock lock(&m_mutex);

	while (m_maxCount == m_queues[priority].size() && m_active)
		m_notFullCond.Wait(0);
	if (!m_active)
		return ret.SetCode(TEL_ERR_NOT_SUPPORTED);

	paf::common::SharedPtr<TelEventInfo> copy =
		paf::common::static_pointer_cast<TelEventInfo>(event.Clone());
	m_queues[priority].push_back(copy);
	m_notEmptyCond.Notify();
	return ret;
}

/* 0x814542F0 */
__attribute__((noinline)) TelephonyResult TelMessageQueue::WaitForMessage()
{
	TelephonyResult ret;
	paf::thread::MutexLock lock(&m_mutex);

	while (m_active) {
		for (int priority = 0; priority < 2; ++priority) {
			if (m_queues[priority].size() != 0)
				return ret;
		}
		m_notEmptyCond.Wait(0);
	}
	return ret.SetCode(TEL_ERR_NOT_SUPPORTED);
}

/* 0x814541F0 */
bool TelMessageQueue::Pop(paf::common::SharedPtr<TelEventInfo> *outEvent, int priority)
{
	m_mutex.Lock();
	if (m_queues[priority].size() == 0) {
		m_mutex.Unlock();
		return false;
	}

	*outEvent = m_queues[priority][0];
	m_queues[priority].erase(m_queues[priority].begin());
	m_notFullCond.Notify();
	m_mutex.Unlock();
	return true;
}

/* 0x813DF9B8 */
TelMessageThread::TelMessageThread(const char *name, int priority, SceSize stackSize)
	: TelThread(name, priority, stackSize), m_queue(NULL)
{
}

/* 0x813DF9DC */
TelMessageThread::~TelMessageThread()
{
}

/* 0x813DFA36 */
TelephonyResult TelMessageThread::StartThread(void *userArg)
{
	TelephonyResult ret;

	m_queue = new (telGetAllocator()) TelMessageQueue("SceTelCmnMsgThrQ", 128);
	if (m_queue != NULL) {
		m_queue->Activate();
		ret = TelThread::StartThread(userArg);
		if (ret.GetCode() == TEL_OK)
			PostMessage(TelEventInfo(TEL_EVENT_THREAD_START, -1, -1));
	}
	return ret;
}

/* 0x813DFB02 */
TelephonyResult TelMessageThread::StopThread()
{
	TelephonyResult ret;

	PostMessage(TelEventInfo(TEL_EVENT_THREAD_STOP, -1, -1));
	JoinThread();
	if (m_queue != NULL) {
		m_queue->Deactivate();
		delete m_queue;
	}
	return ret;
}

/* 0x813DFBE8 */
TelephonyResult TelMessageThread::DispatchEvent(const TelEventInfo &event)
{
	TelephonyResult ret;

	OnHandleEvent(event);
	return ret;
}

/* 0x813DFBFE */
TelephonyResult TelMessageThread::PostMessage(const TelEventInfo &event)
{
	TelephonyResult ret;

	m_queue->Push(event, 1);
	return ret;
}

/* 0x813DFC3C */
TelephonyResult TelMessageThread::PostUrgentMessage(const TelEventInfo &event)
{
	TelephonyResult ret;

	m_queue->Push(event, 0);
	return ret;
}

/* 0x813DFC7C */
void TelMessageThread::OnStop()
{
	CancelThread();
}

/* 0x813DFC86 */
int TelMessageThread::Run(void *userArg)
{
	TelephonyResult ret;

	(void)userArg;
	while (IsThreadCanceled() != true) {
		ret = m_queue->WaitForMessage();
		if (ret.GetCode() == TEL_ERR_NOT_SUPPORTED)
			break;

		for (SceUInt32 priority = 0; priority < 2; ++priority) {
			paf::common::SharedPtr<TelEventInfo> event;

			if (m_queue->Pop(&event, priority) && event.get() != NULL) {
				if (event->GetEventId() == TEL_EVENT_THREAD_START)
					TelMessageThread::OnStart();
				OnHandleEvent(*event);
				if (event->GetEventId() == TEL_EVENT_THREAD_STOP)
					TelMessageThread::OnStop();
			}
		}
	}
	return 0;
}

} /* namespace telephony */
