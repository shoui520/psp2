/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * SiReqWaiter and SiReqManager (0x81026e44..0x8102733e).
 */
#include <stddef.h>
#include <scetypes.h>
#include "si_common.h"

namespace si_dlg {

SiReqWaiter::SiReqWaiter()
	: m_sema("SceSessionInvitationDlgRequestMutex", 0, 256, 0),
	  m_waiting(true),
	  m_result(0)
{
}

SiReqWaiter::~SiReqWaiter()
{
}

SiReqManager::SiReqManager()
	: m_lock("SceSessionInvitationDlgReqManagerMutex", 0),
	  m_activeReqId(-1)
{
	m_waiters.clear();
}

SiReqManager::~SiReqManager()
{
	for (paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		IntrusivePtr<SiReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
	}
	m_waiters.clear();
}

IntrusivePtr<SiReqWaiter> SiReqManager::Register(SceInt32 reqId)
{
	if (m_waiters[reqId].Get() != NULL)
		return IntrusivePtr<SiReqWaiter>();

	IntrusivePtr<SiReqWaiter> waiter(new SiReqWaiter());
	if (waiter.Get() == NULL)
		return IntrusivePtr<SiReqWaiter>();

	m_waiters[reqId] = waiter;
	return waiter;
}

SceInt32 SiReqManager::FindReqId(const IntrusivePtr<SiReqWaiter> &waiter)
{
	for (paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second == waiter)
			return it->first;
	}
	return -1;
}

SceInt32 SiReqManager::Wait(IntrusivePtr<SiReqWaiter> waiter)
{
	{
		IntrusivePtr<SiReqWaiter> lookup(waiter);
		m_activeReqId = FindReqId(lookup);
	}
	if (waiter->m_waiting) {
		waiter->m_waiting = true;
		waiter->m_sema.Acquire();
	}
	return waiter->m_result;
}

void SiReqManager::NotifyResult(SceInt32 reqId, SceInt32 result)
{
	paf::map<SceInt32, IntrusivePtr<SiReqWaiter> >::iterator it = m_waiters.find(reqId);
	if (it != m_waiters.end()) {
		IntrusivePtr<SiReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_result = result;
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
		m_activeReqId = -1;
		m_waiters.erase(it);
	}
}

} /* namespace si_dlg */
