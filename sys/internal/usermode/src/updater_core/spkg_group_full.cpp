/*
 * SpkgGroupFull (Sony's spkg_group_full.cpp): full (non-differential) system package group,
 * enqueueing each non-skipped SPKG to the consumer thread and writing it with
 * sceSblUsUpdateSpackage.
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <update_mgr/update_mgr.h>
#include <updater_core/updater_core.h>
#include "updater_log.h"
#include "spkg_group.h"
#include "spkg_group_full.h"
#include "spkg_group_manager.h"

#define UPDATER_FILE_ID			0x9a9c3bd8

#define SPKG_NODE_TYPE_UPDATE		1

#define SCE_SBL_US_ERROR_INVALID_OP	((int)0x800f0210)
#define SCE_SBL_US_ERROR_UP_TO_DATE	((int)0x800f0236)

SpkgGroupFull::SpkgGroupFull()
{
	m_updatedCount = 0;
}

SpkgGroupFull::~SpkgGroupFull()
{
}

int SpkgGroupFull::EnqueueUpdate(SceUID pupFd)
{
	int count = (int)m_spkgList.GetCount();
	SpkgOperationElement *element = NULL;
	int ret = 0;
	int i;

	m_updatedCount = 0;
	m_processedSize = 0;
	for (i = 0; i < count; ++i) {
		SpkgEntry *entry = static_cast<SpkgEntry *>(m_spkgList.Get(i));

		if (entry->status == SPKG_ENTRY_STATUS_SKIPPED)
			continue;
		ret = g_spkgGroupManager->GetParallelOperation()->GetFreeChannel().Pop(
			reinterpret_cast<void **>(&element), true);
		if (ret < 0) {
			UPDATER_ERROR_FMT(85, "%x", ret);
			return ret;
		}
		entry = static_cast<SpkgEntry *>(m_spkgList.Get(i));
		ret = element->SetTask((SceSize)entry->segmentSize, SPKG_OP_UPDATE, this, i);
		if (ret < 0) {
			UPDATER_ERROR_FMT(93, "%x", ret);
			return ret;
		}
		entry = static_cast<SpkgEntry *>(m_spkgList.Get(i));
		ret = ReadSpkg(pupFd, entry, element->GetBuffer());
		if (ret != 0)
			return ret;
		ret = g_spkgGroupManager->GetParallelOperation()->GetFullChannel().Push(
			element, true);
		if (ret < 0) {
			UPDATER_ERROR_FMT(120, "%x", ret);
			return ret;
		}
	}
	return ret;
}

void SpkgGroupFull::EstimateTime(SceUpdaterEstimateTime *estimateTime)
{
	int count = (int)m_spkgList.GetCount();
	SpkgEntry *firstEntry = static_cast<SpkgEntry *>(m_spkgList.Get(0));
	float baseMs = ((float)firstEntry->segmentSize / g_spkgReadSpeed + 0.0f) +
		       (float)m_totalSize / g_spkgInspectSpeed;
	float writeSpeed;

	m_estimatedInspectMs = (SceUInt64)(baseMs + (float)count * g_spkgInspectOverheadMs);
	firstEntry = static_cast<SpkgEntry *>(m_spkgList.Get(0));
	writeSpeed = GetWriteSpeed(firstEntry);
	m_estimatedUpdateMs = (SceUInt64)((baseMs + (float)m_totalSize / writeSpeed) +
					  (float)count * (g_spkgUpdateOverheadMs +
							  g_spkgInspectOverheadMs));
	estimateTime->inspectMs = m_estimatedInspectMs;
	estimateTime->updateMs = m_estimatedUpdateMs;
}

void SpkgGroupFull::OnInspectSkipped(SpkgEntry *entry)
{
	float perSpkgOverhead = g_spkgUpdateOverheadMs + g_spkgInspectOverheadMs;
	float writeSpeed;
	SceUInt64 skippedMs;
	SceUInt64 delta;

	entry->status = SPKG_ENTRY_STATUS_SKIPPED;
	writeSpeed = GetWriteSpeed(entry);
	skippedMs = (SceUInt64)(perSpkgOverhead + (float)entry->segmentSize / writeSpeed);
	if (skippedMs > m_estimatedUpdateMs) {
		delta = m_estimatedUpdateMs;
		m_estimatedUpdateMs = 0;
	} else {
		m_estimatedUpdateMs -= skippedMs;
		delta = skippedMs;
	}
	g_spkgGroupManager->AdjustEstimatedTime(0, -(SceInt64)delta);
}

void SpkgGroupFull::SetDiffManifestSpkg(const SpkgEntry *entry)
{
	(void)entry;
}

#define SPKG_UPDATE_RESULT_CASE(pkgType, base) \
	case (pkgType): \
		switch (error) { \
		case SCE_SBL_US_ERROR_INVALID_ARGUMENT: \
			return (int)((base) + 5); \
		case SCE_SBL_US_ERROR_MISMATCH: \
			return (int)((base) + 6); \
		case SCE_SBL_US_ERROR_UP_TO_DATE: \
			return (int)((base) + 7); \
		case SCE_SBL_US_ERROR_BAD_VERSION: \
			return SCE_SBL_US_ERROR_BAD_VERSION; \
		case SCE_SBL_US_ERROR_IO: \
			return (int)((base) + 9); \
		case SCE_SBL_US_ERROR_TRY_AGAIN: \
			return (int)((base) + 10); \
		case SCE_SBL_US_ERROR_NO_MEMORY: \
			return (int)((base) + 11); \
		case SCE_SBL_US_ERROR_NOT_FOUND: \
			return (int)((base) + 12); \
		case SCE_SBL_US_ERROR_BAD_MAGIC: \
			return (int)((base) + 13); \
		case SCE_SBL_US_ERROR_PLATFORM: \
			return SCE_SBL_US_ERROR_PLATFORM; \
		default: \
			return error; \
		}

int SpkgGroupFull::convertErrorCodeUpdateResult(int packageType, int error)
{
	switch (packageType) {
	SPKG_UPDATE_RESULT_CASE(1,  0x80180300)
	SPKG_UPDATE_RESULT_CASE(8,  0x80180310)
	SPKG_UPDATE_RESULT_CASE(9,  0x80180320)
	SPKG_UPDATE_RESULT_CASE(10, 0x80180330)
	SPKG_UPDATE_RESULT_CASE(11, 0x80180340)
	SPKG_UPDATE_RESULT_CASE(12, 0x80180350)
	SPKG_UPDATE_RESULT_CASE(13, 0x80180360)
	SPKG_UPDATE_RESULT_CASE(14, 0x80180370)
	SPKG_UPDATE_RESULT_CASE(15, 0x80180380)
	SPKG_UPDATE_RESULT_CASE(16, 0x80180390)
	SPKG_UPDATE_RESULT_CASE(17, 0x801803a0)
	SPKG_UPDATE_RESULT_CASE(18, 0x801803b0)
	SPKG_UPDATE_RESULT_CASE(19, 0x801803c0)
	SPKG_UPDATE_RESULT_CASE(20, 0x801803d0)
	SPKG_UPDATE_RESULT_CASE(23, 0x80180620)
	SPKG_UPDATE_RESULT_CASE(24, 0x801807a0)
	SPKG_UPDATE_RESULT_CASE(25, 0x80180820)
	default:
		return 0;
	}
}
#undef SPKG_UPDATE_RESULT_CASE

#define SPKG_UPDATE_STATUS_CASE(pkgType, base) \
	case (pkgType): \
		switch (error) { \
		case SCE_SBL_US_ERROR_INVALID_ARGUMENT: \
			return (int)((base) + 1); \
		case SCE_SBL_US_ERROR_NOT_FOUND: \
			return (int)((base) + 2); \
		case SCE_SBL_US_ERROR_NO_MEMORY: \
			return (int)((base) + 3); \
		default: \
			return error; \
		}

int SpkgGroupFull::convertErrorCodeUpdateStatus(int packageType, int error)
{
	switch (packageType) {
	SPKG_UPDATE_STATUS_CASE(1,  0x80180300)
	SPKG_UPDATE_STATUS_CASE(8,  0x80180310)
	SPKG_UPDATE_STATUS_CASE(9,  0x80180320)
	SPKG_UPDATE_STATUS_CASE(10, 0x80180330)
	SPKG_UPDATE_STATUS_CASE(11, 0x80180340)
	SPKG_UPDATE_STATUS_CASE(12, 0x80180350)
	SPKG_UPDATE_STATUS_CASE(13, 0x80180360)
	SPKG_UPDATE_STATUS_CASE(14, 0x80180370)
	SPKG_UPDATE_STATUS_CASE(15, 0x80180380)
	SPKG_UPDATE_STATUS_CASE(16, 0x80180390)
	SPKG_UPDATE_STATUS_CASE(17, 0x801803a0)
	SPKG_UPDATE_STATUS_CASE(18, 0x801803b0)
	SPKG_UPDATE_STATUS_CASE(19, 0x801803c0)
	SPKG_UPDATE_STATUS_CASE(20, 0x801803d0)
	SPKG_UPDATE_STATUS_CASE(23, 0x80180620)
	SPKG_UPDATE_STATUS_CASE(24, 0x801807a0)
	SPKG_UPDATE_STATUS_CASE(25, 0x80180820)
	default:
		return 0;
	}
}
#undef SPKG_UPDATE_STATUS_CASE

#define SPKG_UPDATE_REQUEST_CASE(pkgType, base) \
	case (pkgType): \
		switch (error) { \
		case SCE_SBL_US_ERROR_NOT_PERMITTED: \
			return (int)((base) + 1); \
		case SCE_SBL_US_ERROR_INVALID_ARGUMENT: \
			return (int)((base) + 2); \
		case SCE_SBL_US_ERROR_INVALID_OP: \
			return (int)((base) + 3); \
		case SCE_SBL_US_ERROR_IO: \
			return (int)((base) + 4); \
		case SCE_SBL_US_ERROR_TRY_AGAIN: \
			return (int)((base) + 5); \
		case SCE_SBL_US_ERROR_NO_MEMORY: \
			return (int)((base) + 6); \
		case SCE_SBL_US_ERROR_BAD_MAGIC: \
			return (int)((base) + 7); \
		case SCE_SBL_US_ERROR_NOT_FOUND: \
			return (int)((base) + 8); \
		default: \
			return error; \
		}

int SpkgGroupFull::convertErrorCodeUpdateRequest(int packageType, int error)
{
	switch (packageType) {
	SPKG_UPDATE_REQUEST_CASE(1,  0x80180130)
	SPKG_UPDATE_REQUEST_CASE(8,  0x80180140)
	SPKG_UPDATE_REQUEST_CASE(9,  0x80180150)
	SPKG_UPDATE_REQUEST_CASE(10, 0x80180160)
	SPKG_UPDATE_REQUEST_CASE(11, 0x80180170)
	SPKG_UPDATE_REQUEST_CASE(12, 0x80180180)
	SPKG_UPDATE_REQUEST_CASE(13, 0x80180190)
	SPKG_UPDATE_REQUEST_CASE(14, 0x801801a0)
	SPKG_UPDATE_REQUEST_CASE(15, 0x801801b0)
	SPKG_UPDATE_REQUEST_CASE(16, 0x801801c0)
	SPKG_UPDATE_REQUEST_CASE(17, 0x801801d0)
	SPKG_UPDATE_REQUEST_CASE(18, 0x801801e0)
	SPKG_UPDATE_REQUEST_CASE(19, 0x801801f0)
	SPKG_UPDATE_REQUEST_CASE(20, 0x80180200)
	SPKG_UPDATE_REQUEST_CASE(23, 0x80180600)
	SPKG_UPDATE_REQUEST_CASE(24, 0x80180780)
	SPKG_UPDATE_REQUEST_CASE(25, 0x80180800)
	default:
		return 0;
	}
}
#undef SPKG_UPDATE_REQUEST_CASE

int SpkgGroupFull::UpdateSpkg(SpkgOperationElement *element)
{
	SceKernelSysClock startClock;
	SceKernelSysClock endClock;
	int packageType;
	SceUInt32 flags;
	SpkgEntry *entry;
	SceUInt32 requestId;
	int statusResult;
	int ret;

	sceKernelGetSystemTime(&startClock);
	packageType = GetUpdatePackageType(element->GetSpkgIndex());
	flags = GetUpdateFlags();
	entry = static_cast<SpkgEntry *>(m_spkgList.Get(element->GetSpkgIndex()));
	ret = sceSblUsUpdateSpackage(packageType, element->GetBuffer(),
				     (SceSize)entry->segmentSize, flags, &requestId);
	if (ret != 0) {
		UPDATER_ERROR_FMT(166, "%d %lld, %x : %x", packageType, entry->segmentSize,
				  flags, ret);
		return convertErrorCodeUpdateRequest(packageType, ret);
	}
	ret = WaitStatus(SPKG_NODE_TYPE_UPDATE, requestId, &statusResult);
	if (ret != 0)
		return convertErrorCodeUpdateStatus(packageType, ret);
	if (statusResult != 0)
		return convertErrorCodeUpdateResult(packageType, statusResult);
	entry->status = SPKG_ENTRY_STATUS_UPDATED;
	m_updatedCount++;
	sceKernelGetSystemTime(&endClock);
	{
		SceUInt64 elapsedMs = (endClock.quad - startClock.quad) / 1000;
		float inspectPart = (float)entry->segmentSize / g_spkgInspectSpeed;
		float writeSpeed = GetWriteSpeed(entry);
		float expectedMs = ((inspectPart + (float)entry->segmentSize / writeSpeed) +
				    g_spkgInspectOverheadMs) + g_spkgUpdateOverheadMs;
		float delta = (float)elapsedMs - expectedMs;

		g_spkgGroupManager->AdjustEstimatedTime(0, (SceInt64)delta);
	}
	return 0;
}
