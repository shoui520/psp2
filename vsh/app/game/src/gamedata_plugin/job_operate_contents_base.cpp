#include <stdint.h>
#include <scetypes.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "gamedata_jobs.h"

extern "C" int32_t consoleInfoAddInt(int32_t key, int32_t delta, int32_t flags);

/* Wave 15-16 transfer progress helper */
void gamedataGetOperateProgress(int32_t hostDirection, int32_t category, float *outPercent);

OperateContentsJobBase::OperateContentsJobBase(const char *jobName, uint32_t totalCount,
					       int32_t category)
	: paf::job::JobItem(jobName, NULL),
	  m_category(category),
	  m_totalCount(totalCount),
	  m_currentCount(0),
	  m_currentItemPercent(0.0f),
	  m_totalBytes(0),
	  m_completedBytes(0),
	  m_currentItemSize(0),
	  m_transferredBytes(0),
	  m_isPaused(false),
	  m_isDisconnected(false),
	  m_processedCount(0),
	  m_lastTransferError(0),
	  m_currentItemName(""),
	  m_remainingBytes(0),
	  m_totalPercent(0.0f),
	  m_errorCode(0),
	  m_overwriteList(),
	  m_transferStarted(false)
{
}

OperateContentsJobBase::~OperateContentsJobBase()
{
}

void OperateContentsJobBase::GetProgressSnapshot(HostTransferProgressSnapshot *outSnapshot)
{
	if (outSnapshot == NULL)
		return;

	outSnapshot->statusType = 4;
	outSnapshot->remainingBytes = m_remainingBytes;
	outSnapshot->reserved = 0;
	outSnapshot->titleId = m_currentItemName;
	outSnapshot->percent = (uint32_t)m_totalPercent;
	outSnapshot->currentCount = (uint32_t)m_currentCount;
	outSnapshot->totalCount = (uint32_t)m_totalCount;
	outSnapshot->errorCode = m_errorCode;
}

void OperateContentsJobBase::GetProgress(uint64_t *outTotalCount, uint64_t *outCurCount,
					 float *outTotalPercent, uint64_t *outTransferredBytes,
					 uint64_t *outTotalBytes, uint64_t *outCurItemSize,
					 uint64_t *outCompletedBytes, float *outCurItemPercent)
{
	int32_t dir = gamedataGetHostDirection();
	gamedataGetOperateProgress(dir, m_category, &m_currentItemPercent);

	if (outTotalCount != NULL)
		*outTotalCount = m_totalCount;
	if (outCurCount != NULL)
		*outCurCount = m_currentCount;
	if (outTotalBytes != NULL)
		*outTotalBytes = m_totalBytes;
	if (outTotalPercent != NULL)
		*outTotalPercent = 0.0f;
	if (outCurItemPercent != NULL)
		*outCurItemPercent = m_currentItemPercent;
	if (outCurItemSize != NULL)
		*outCurItemSize = m_currentItemSize;
	if (outCompletedBytes != NULL)
		*outCompletedBytes = m_completedBytes;

	if (m_totalBytes != 0) {
		uint64_t curBytes = (uint64_t)((float)m_currentItemSize *
					       (m_currentItemPercent / 100.0f));
		m_transferredBytes = m_completedBytes + curBytes;
		if (outTransferredBytes != NULL)
			*outTransferredBytes = m_transferredBytes;

		m_remainingBytes = m_totalBytes - m_transferredBytes;
		uint64_t scaled = (uint64_t)((float)(m_completedBytes * 100ULL) +
					     (float)m_currentItemSize * m_currentItemPercent);
		m_totalPercent = (float)scaled / (float)m_totalBytes;
		if (outTotalPercent != NULL)
			*outTotalPercent = m_totalPercent;
	}
}

void OperateContentsJobBase::SetOverwriteList(const paf::vector<TransferCopyItem> &list)
{
	m_overwriteList = list;
}

void OperateContentsJobBase::RecordTransferComplete()
{
	consoleInfoAddInt(273, 1, 0);
}

void OperateContentsJobBase::SetTransferStarted(bool started)
{
	m_transferStarted = started;
}
