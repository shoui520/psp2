/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * GcdReqWaiter and GcdReqManager implementations.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_common.h"

namespace gcd_dlg {

GcdReqWaiter::GcdReqWaiter()
	: m_sema("SceGameCustomDataDlgReqLock", 0, 256, 0),
	  m_waiting(true),
	  m_result(0)
{
}

GcdReqWaiter::~GcdReqWaiter()
{
}

GcdReqManager::GcdReqManager()
	: m_lock("SceGameCustomDataDlgSIManReqLock", 0),
	  m_activeReqId(-1)
{
	m_waiters.clear();
}

GcdReqManager::~GcdReqManager()
{
	for (paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		IntrusivePtr<GcdReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
	}
	m_waiters.clear();
}

IntrusivePtr<GcdReqWaiter> GcdReqManager::Register(SceInt32 reqId)
{
	if (m_waiters[reqId].Get() != NULL)
		return IntrusivePtr<GcdReqWaiter>();

	IntrusivePtr<GcdReqWaiter> waiter(new GcdReqWaiter());
	if (waiter.Get() == NULL)
		return IntrusivePtr<GcdReqWaiter>();

	m_waiters[reqId] = waiter;
	return waiter;
}

SceInt32 GcdReqManager::FindReqId(IntrusivePtr<GcdReqWaiter> waiter)
{
	for (paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.begin();
	     it != m_waiters.end(); ++it) {
		if (it->second == waiter)
			return it->first;
	}
	return -1;
}

SceInt32 GcdReqManager::Wait(IntrusivePtr<GcdReqWaiter> waiter)
{
	m_activeReqId = FindReqId(waiter);
	if (waiter->m_waiting) {
		waiter->m_waiting = true;
		waiter->m_sema.Acquire();
	}
	return waiter->m_result;
}

void GcdReqManager::NotifyResult(SceInt32 reqId, SceInt32 result)
{
	paf::map<SceInt32, IntrusivePtr<GcdReqWaiter> >::iterator it = m_waiters.find(reqId);
	if (it != m_waiters.end()) {
		IntrusivePtr<GcdReqWaiter> waiter = it->second;
		if (waiter.Get() != NULL) {
			waiter->m_result = result;
			waiter->m_sema.Release();
			waiter->m_waiting = false;
		}
		m_activeReqId = -1;
		m_waiters.erase(it);
	}
}

} /* namespace gcd_dlg */
