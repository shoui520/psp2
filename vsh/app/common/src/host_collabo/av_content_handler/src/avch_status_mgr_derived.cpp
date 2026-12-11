/*
 * SceAvContentHandler: the status managers of the export, register, import, browse and
 * register-imported calls (0x81018AE8..0x810190AE). The file name is ours.
 */

#include <stddef.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include "avch_internal.h"

/* the rate an export starts from with no saved one, in bytes a millisecond */
#define AVCH_EXPORT_DEFAULT_RATE	0x500000ULL

HostAvchExportStatusMgr::HostAvchExportStatusMgr(const HostAvchCallbackParam &callback,
						 int contentType)
	: HostAvchStatusMgr(callback, contentType)
{
	m_type = 5;

	/* the saved rate, else an export's own default */
	SceUInt64 rate = g_avchRates[m_hostIndex][m_type];

	if (isValidRate(rate))
		m_rate = rate;
	else
		m_rate = AVCH_EXPORT_DEFAULT_RATE / m_rateUnit;
}

int HostAvchExportStatusMgr::start(const HostAvchOhfiList &list, HostAvchContentDb *db)
{
	HostAvchContentRecord record;
	SceUInt64 totalSize = 0;
	int ret = SCE_OK;

	HostAvchOhfiList::iterator last(list.ptr + list.count);

	for (HostAvchOhfiList::iterator it(list.ptr); it != last; ++it) {
		if (isCanceled()) {
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}
		ret = db->getContentPath(*it, &record);

		SceIoStat stat;

		if (ret == SCE_OK && sceIoGetstat(record.m_contentPath.c_str(), &stat) == SCE_OK &&
		    stat.st_size != 0)
			totalSize += stat.st_size;
	}
	if (ret != SCE_OK)
		return ret;
	m_itemCount = list.count;
	m_totalSize = totalSize;
	if (list.count > 1)
		m_multiple = true;
	computeTotalCost();
	return HostAvchStatusMgr::start(NULL);
}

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
	m_itemCount = list.count;
	if (list.count > 1)
		m_multiple = true;
	return HostAvchStatusMgr::start(NULL);
}

SceUInt64 HostAvchRegisterStatusMgr::getObjectSize(const HostAvchObjectRef *object)
{
	SceUInt64 size = 0;

	if (m_files != NULL && object->m_ohfi != (SceUInt64)-1) {
		paf::map<SceUInt64, HostAvchFileRecord>::iterator it = m_files->find(object->m_ohfi);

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

