/*
 * SceNpMatching2NpAdapter: what the library needs from NP (the environment, a ticket for the
 * matching server) behind one lock, with the ticket request abortable from another thread.
 */

#include <libkernel/libkernel.h>
#include <vsh/app/common/include/np_common/np_common.h>
#include "np_matching2_internal.h"

static NpAdapter *s_npAdapter = NULL;

NpAdapter::NpAdapter(void) : m_ticketRequestId(-1), m_aborted(0)
{
	sceClibMemset(m_reserved, 0, sizeof(m_reserved));
}

NpAdapter::~NpAdapter()
{
}

NpAdapter *NpAdapter::create(void)
{
	if (s_npAdapter == NULL) {
		s_npAdapter = new NpAdapter();
		if (s_npAdapter == NULL)
			return NULL;
		if (s_npAdapter->m_mutex.create("SceNpMatching2NpAdapter",
				SCE_KERNEL_LW_MUTEX_ATTR_RECURSIVE) < 0) {
			delete s_npAdapter;
			s_npAdapter = NULL;
			return NULL;
		}
	}
	return s_npAdapter;
}

void NpAdapter::destroy(void)
{
	if (s_npAdapter != NULL) {
		s_npAdapter->m_mutex.destroy();
		delete s_npAdapter;
		s_npAdapter = NULL;
	}
}

int NpAdapter::updateEnvironment(void)
{
	int ret;

	m_mutex.lock();
	ret = sceNpCommonGetNpEnviroment(m_environment);
	if (ret >= 0)
		sceAtomicExchange32AcqRel(&m_aborted, 0);
	m_mutex.unlock();
	return ret;
}

void NpAdapter::abort(void)
{
	sceAtomicExchange32AcqRel(&m_aborted, 1);
	sceAtomicMemoryBarrier();
	if (m_ticketRequestId != -1)
		SceNpManager_29C9B8A5(m_ticketRequestId, 1);
}

int NpAdapter::getTicket(const char *serviceId, void *buffer, SceSize *size)
{
	int ret;

	m_mutex.lock();
	ret = SceNpManager_8D7981D4();
	if (ret >= 0) {
		sceAtomicExchange32AcqRel(&m_ticketRequestId, ret);
		sceAtomicMemoryBarrier();
		if (m_aborted != 0) {
			ret = SCE_NP_MATCHING2_ERROR_ABORTED;
			sceAtomicExchange32AcqRel(&m_aborted, 0);
		} else {
			ret = SceNpManager_7CE94530(m_ticketRequestId, buffer, size);
		}
	}
	if (m_ticketRequestId != -1) {
		SceNpManager_80036A44(m_ticketRequestId);
		sceAtomicExchange32AcqRel(&m_ticketRequestId, -1);
		sceAtomicExchange32AcqRel(&m_aborted, 0);
	}
	m_mutex.unlock();
	return ret;
}
