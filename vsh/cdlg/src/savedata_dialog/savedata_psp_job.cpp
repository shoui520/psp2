/*
 * SceSaveDataDialogPlugin (vs0:sys/external/libcdlg_savedata.suprx):
 * PSP save-data query jobs and 64-bit byte-size formatting (TU 5).
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/char_encoding.h>
#include <common/string_util.h>
#include "savedata_job.h"

using namespace paf;

/* --- Job_GetSaveDataPspInfo --- */

Job_GetSaveDataPspInfo::Job_GetSaveDataPspInfo(const char *mountRoot,
	const char *dirName, SceInt32 queryFlags,
	SaveDataPspInfoJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataPspInfo", NULL),
	  m_queue(queue),
	  m_unused(0),
	  m_loadState(0),
	  m_callback(callback),
	  m_callbackUserData(userData),
	  m_unusedFlag(0),
	  m_existState(0),
	  m_dirName(),
	  m_queryFlags(queryFlags)
{
	size_t len = (dirName != NULL) ? sce_paf_strlen(dirName) : 0;
	m_dirName.assign(dirName, len);
	sceClibMemcpy_safe(m_mountRoot, mountRoot, sizeof(m_mountRoot));
	sceClibMemset(&m_paramSfo, 0, sizeof(m_paramSfo));
	sceClibMemset(&m_statInfo, 0, sizeof(m_statInfo));
}

Job_GetSaveDataPspInfo::~Job_GetSaveDataPspInfo()
{
}

void Job_GetSaveDataPspInfo::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	m_loadState = 1;
	common::SharedPtr<job::JobItem> jobPtr(this);
	PluginJobQueue::EnqueueSlotJob(PluginJobQueue::SLOT_GET_PSP_INFO, jobPtr);
}

SceInt32 Job_GetSaveDataPspInfo::CopyResultToSlotInfo(
	common::SharedPtr<SaveDataSlotInfo> &outInfo)
{
	if (outInfo.get() == NULL)
		return 0;

	outInfo->m_loadState = m_loadState;
	outInfo->m_vitaEntry.existState = m_existState;

	SaveDataSlotDisplayInfo displayInfo;
	SaveDataPspMetadata meta;
	SaveDataPspSlotEntry pspEntry;

	BuildPspMetadata(&m_paramSfo, &m_statInfo, &meta);
	sceClibMemcpy_safe(&pspEntry.meta, &meta, sizeof(pspEntry.meta));
	pspEntry.index = (SceUInt32)outInfo->m_vitaEntry.slotId;
	pspEntry.existState = m_existState;

	SceInt32 ret = ConvertPspSlotEntryToDisplayInfo(&pspEntry, &displayInfo);

	paf::string detailUtf8((const char *)m_paramSfo.detail);
	paf::wstring detailUtf16;
	common::Utf8ToUtf16(detailUtf8, &detailUtf16, 8);
	displayInfo.detail = detailUtf16;

	if (ret == 0) {
		DumpSaveDataSlotDisplayInfo(&displayInfo);
		outInfo->SetDisplayInfo(&displayInfo);
	}

	return ret;
}

int Job_GetSaveDataPspInfo::Run()
{
	return DoRun();
}

void Job_GetSaveDataPspInfo::Finish(int result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(PluginJobQueue::SLOT_GET_PSP_INFO);

	if (result != 0 || IsCanceled())
		m_loadState = 3;
	else
		m_loadState = 2;

	if (m_callback != NULL) {
		if (IsCanceled())
			result = 1;
		m_callback(result, this, m_callbackUserData);
	}
}

int Job_GetSaveDataPspInfo::DoRun()
{
	if (m_unusedFlag != 0)
		return -22;

	if (GetSaveDataSdkVersionLevel() >= 4) {
		sceClibStrncpy((char *)m_paramSfo.saveDataDirectory, m_dirName.c_str(),
			sizeof(m_paramSfo.saveDataDirectory) - 1);
	}

	SceInt32 sfoRet = ReadPspSaveDataParamSfo(m_dirName.c_str(), m_mountRoot,
		&m_paramSfo, m_queryFlags);
	SceInt32 statRet = ReadPspSaveDataStatInfo(m_dirName.c_str(), m_mountRoot,
		&m_statInfo, m_queryFlags);

	if ((sfoRet | statRet) != 0) {
		m_existState = 0;
		return statRet;
	}
	m_existState = 1;
	return 0;
}

/* --- Job_GetSaveDataPspInfoList --- */

Job_GetSaveDataPspInfoList::Job_GetSaveDataPspInfoList(
	const common::SharedPtr<SaveDataSlotList> &list,
	const char *mountRoot,
	SaveDataListJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataPspInfoList", NULL),
	  m_queue(queue),
	  m_list(list),
	  m_callback(callback),
	  m_callbackUserData(userData)
{
	sceClibMemcpy_safe(m_mountRoot, mountRoot, sizeof(m_mountRoot));
}

Job_GetSaveDataPspInfoList::~Job_GetSaveDataPspInfoList()
{
}

void Job_GetSaveDataPspInfoList::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	m_list->m_loadState = 1;
	common::SharedPtr<job::JobItem> jobPtr(this);
	PluginJobQueue::EnqueueSlotJob(PluginJobQueue::SLOT_GET_PSP_INFO_LIST, jobPtr);
}

int Job_GetSaveDataPspInfoList::Run()
{
	return DoRun();
}

void Job_GetSaveDataPspInfoList::Finish(int result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(PluginJobQueue::SLOT_GET_PSP_INFO_LIST);

	if (result != 0 || IsCanceled())
		m_list->m_loadState = 3;
	else
		m_list->m_loadState = 2;

	if (m_callback != NULL) {
		if (IsCanceled())
			result = 1;
		common::SharedPtr<SaveDataSlotList> listRef(m_list);
		m_callback(result, listRef, m_callbackUserData);
	}
}

int Job_GetSaveDataPspInfoList::DoRun()
{
	SceUInt32 outIdx = 0;
	SceUInt32 count = m_list->m_inputCount;

	for (SceUInt32 i = 0; i < count; ++i) {
		if (IsCanceled())
			return SAVEDATA_DIALOG_ERROR_CANCELLED;

		const char *dirName = m_list->GetInputPspDirName(i);
		SceAppUtilPspSaveDataParamSfo paramSfo;
		SaveDataPspStatInfo statInfo;
		SaveDataPspMetadata meta;

		if (ReadPspSaveDataParamSfo(dirName, m_mountRoot, &paramSfo, 123) != 0)
			continue;
		if (ReadPspSaveDataStatInfo(dirName, m_mountRoot, &statInfo, 123) != 0)
			continue;

		statInfo.existFlag = 1;
		sceClibMemset(&meta, 0, sizeof(meta));
		BuildPspMetadata(&paramSfo, &statInfo, &meta);
		m_list->AppendEntryId((SceInt32)outIdx);
		m_list->SetPspEntry(outIdx, meta.existFlag, &meta);
		++outIdx;
		if (outIdx >= count)
			break;
	}

	return 0;
}

/* --- SaveDataFormatBytes64 --- */

void SaveDataFormatBytes64(paf::wstring *outText, SceUInt64 bytes)
{
	wchar_t buf[16];
	if (bytes <= 9999ULL * 1024ULL) {
		sce_paf_swprintf(buf, 16, L"%llu KB", (bytes + 0x3FFULL) >> 10);
	} else if (bytes <= 9999ULL * 1024ULL * 1024ULL) {
		sce_paf_swprintf(buf, 16, L"%llu MB", (bytes + 0xFFFFFULL) >> 20);
	} else {
		sce_paf_swprintf(buf, 16, L"%llu GB", (bytes + 0x3FFFFFFFULL) >> 30);
	}
	outText->assign(buf, sce_paf_wcslen(buf));
}
