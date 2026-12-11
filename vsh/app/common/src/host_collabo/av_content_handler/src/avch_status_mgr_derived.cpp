/*
 * SceAvContentHandler: the status managers of the register, import, browse and
 * register-imported calls (0x81018D04..0x810190AE). The file name is ours; Sony's file starts
 * with the export call's (0x81018AE8), not written yet.
 */

#include <stddef.h>
#include <scetypes.h>
#include "avch_internal.h"

void HostAvchRegisterStatusMgr::updateRate()
{
	SceUInt64 rate = g_avchRates[m_hostIndex][m_type];

	if (isValidRate(rate))
		m_rate = rate;
	else
		m_rate = AVCH_DEFAULT_RATE / m_rateUnit;
}

HostAvchRegisterStatusMgr::HostAvchRegisterStatusMgr(const HostAvchCallbackParam &callback,
						     int contentType)
	: HostAvchStatusMgr(callback, contentType)
{
	m_type = 4;
	updateRate();
}

int HostAvchRegisterStatusMgr::start(const HostAvchOhfiList &list)
{
	SceUInt32 cost = 0;

	for (const HostAvchStepCost *step = m_steps; step->state != AVCH_STEP_END; step++)
		cost += step->cost;
	m_totalCost = cost;
	m_itemCount = list.m_count;
	if (list.m_count > 1)
		m_multiple = true;
	return HostAvchStatusMgr::start(NULL);
}

SceUInt64 HostAvchRegisterStatusMgr::getObjectSize(const SceUInt64 *ohfi)
{
	SceUInt64 size = 0;

	if (m_files != NULL && *ohfi != (SceUInt64)-1) {
		paf::map<SceUInt64, HostAvchFileRecord>::iterator it = m_files->find(*ohfi);

		if (it != m_files->end())
			size = it->second.m_size;
	}
	return size;
}

SceUInt32 HostAvchRegisterStatusMgr::setItemCount(SceUInt32 count, SceUInt64 totalSize)
{
	return HostAvchStatusMgr::setItemCount(count, totalSize);
}

HostAvchImportStatusMgr::HostAvchImportStatusMgr(const HostAvchCallbackParam &callback,
						 int contentType)
	: HostAvchRegisterStatusMgr(callback, contentType)
{
	m_type = 7;
	updateRate();
}

HostAvchBrowseStatusMgr::HostAvchBrowseStatusMgr(const HostAvchCallbackParam &callback,
						 int contentType)
	: HostAvchRegisterStatusMgr(callback, contentType)
{
	m_type = 6;
	updateRate();
}

HostAvchRegisterImportedStatusMgr::HostAvchRegisterImportedStatusMgr(
	const HostAvchCallbackParam &callback, int contentType)
	: HostAvchRegisterStatusMgr(callback, contentType)
{
	m_type = 8;
	updateRate();
}

