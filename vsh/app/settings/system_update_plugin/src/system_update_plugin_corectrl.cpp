/*
 * system_update_plugin_corectrl.cpp: updater_core wrapper & extract observer
 * Covers 0x810c6bf8..0x810c7110 (CEX).
 */
#include "system_update_plugin_corectrl.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <updater_core/updater_core.h>
#include <system_update/system_update_file.h>

static void *updaterMemalign(SceSize alignment, SceSize size)
{
	return sce_paf_memalign(alignment, size);
}

SystemUpdateCoreCtrl *SystemUpdateCoreCtrl::s_instance = NULL;

SystemUpdateCoreCtrl::SystemUpdateCoreCtrl()
	: m_workDirStr(),
	  m_updateListPath()
{
}

SystemUpdateCoreCtrl::~SystemUpdateCoreCtrl()
{
}

bool SystemUpdateCoreCtrl::Create()
{
	if (s_instance != NULL)
		return false;
	s_instance = new SystemUpdateCoreCtrl();
	return s_instance != NULL;
}

void SystemUpdateCoreCtrl::Destroy()
{
	if (s_instance != NULL) {
		delete s_instance;
		s_instance = NULL;
	}
}

void SystemUpdateCoreCtrl::onWordParsed(int kind, paf::wstring text)
{
	if (kind == 0) {
		if (m_textBufs != NULL) {
			m_textBufs->eula.append(text.c_str(), text.size());
			m_textBufs->eula.append(L"\n", sce_paf_wcslen(L"\n"));
		}
	} else if (kind == 1) {
		if (m_textBufs != NULL) {
			m_textBufs->newFeature.append(text.c_str(), text.size());
			m_textBufs->newFeature.append(L"\n", sce_paf_wcslen(L"\n"));
		}
	}
}

bool SystemUpdateCoreCtrl::Init()
{
	SceUpdaterMemoryInfo alloc;
	alloc.updaterCoreAlloc = sce_paf_malloc;
	alloc.updaterCoreFree = sce_paf_free;
	alloc.updaterCoreMemalign = updaterMemalign;

	sceUpdaterInitialize(&alloc);
	sceUpdaterSetProgressCallback(NULL, 0);

	m_analysisActive = false;
	m_terminated = false;
	m_updaterState = 0;
	m_state = 0;
	m_textBufs = NULL;

	m_updateListPath = sceUpdaterGetWorkingDirectory();
	m_updateListPath += "/";
	m_updateListPath += "UpdateList.xml";
	m_extractPercent = 0;
	return true;
}

void SystemUpdateCoreCtrl::Term()
{
	m_terminated = true;
	sceUpdaterFinalize(2);
}

SystemUpdateResult SystemUpdateCoreCtrl::SelectNewerPup(
	const char *pupPathA, const char *pupPathB, paf::string *outPath)
{
	SystemUpdateResult res = { 0, 0 };
	if (pupPathA == NULL || pupPathB == NULL || outPath == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}

	*outPath = pupPathA;
	SceUpdaterPupInformation infoA;
	SceUpdaterPupInformation infoB;
	int ret = sceUpdaterGetPupInformation(pupPathA, &infoA);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, pupPathA);
		res.detail = ret;
		return res;
	}
	ret = sceUpdaterGetPupInformation(pupPathB, &infoB);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, pupPathA);
		res.detail = ret;
		return res;
	}
	if (infoB.version >= infoA.version)
		*outPath = pupPathB;
	return res;
}

int SystemUpdateCoreCtrl::StartExtractJob(
	int mode, int flags, int option, const char *pupPath,
	paf::job::JobQueue *queue, SystemUpdateTextBuffers *textBufs,
	paf::common::JobSlots *slots, SceUInt32 slotIndex,
	paf::job::JobItem *job)
{
	(void)mode;
	(void)flags;
	(void)option;
	if (pupPath == NULL || queue == NULL || textBufs == NULL)
		return 1;

	m_textBufs = textBufs;
	m_extractPercent = 0;

	if (slots != NULL) {
		paf::common::SharedPtr<paf::job::JobItem> jobPtr(job);
		int ret = slots->Enqueue(slotIndex, queue, jobPtr);
		if (ret < 0)
			return 1;
	}
	m_state = 1;
	return 0;
}

SystemUpdateResult SystemUpdateCoreCtrl::GetSegmentSize(
	const char *pupPath, SceUInt64 *outSize)
{
	SystemUpdateResult res = { 0, 0 };
	if (pupPath == NULL || outSize == NULL) {
		res.error = (int)SYSTEM_UPDATE_ERROR;
		return res;
	}
	*outSize = 0;
	int ret = sceUpdaterGetSegmentSize(pupPath, 0x200, outSize);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, pupPath);
		res.detail = ret;
	}
	return res;
}

int SystemUpdateCoreCtrl::GetExtractProgress(int *outPercent, int *outRemainingSec)
{
	*outPercent = m_extractPercent;
	*outRemainingSec = m_extractRemainSec;
	return m_extractPercent;
}

void SystemUpdateCoreCtrl::OnExtractProgress(int percent, int remainingSec)
{
	m_extractPercent = percent;
	m_extractRemainSec = remainingSec;
}

const char *SystemUpdateCoreCtrl::GetPupPath()
{
	return systemUpdateGetPupPath();
}

const char *SystemUpdateCoreCtrl::GetPupInfoPath()
{
	return systemUpdateGetPupInfoPath();
}

SystemUpdateResult SystemUpdateCoreCtrl::OnExtractStart(void)
{
	return BeginSegmentAnalysis();
}

SystemUpdateResult SystemUpdateCoreCtrl::OnExtractData(
	const void *data, SceUInt64 size, int *outStatus)
{
	return FeedSegmentAnalysis(data, size, outStatus);
}

SystemUpdateResult SystemUpdateCoreCtrl::OnExtractError(void)
{
	return EndSegmentAnalysis();
}

SystemUpdateResult SystemUpdateCoreCtrl::BeginSegmentAnalysis()
{
	SystemUpdateResult res = { 0, 0 };
	int ret = sceUpdaterCreateSegmentAnalysisHandler(0x101, &m_segmentHandle);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, NULL);
		res.detail = ret;
	}
	return res;
}

SystemUpdateResult SystemUpdateCoreCtrl::FeedSegmentAnalysis(
	const void *data, SceUInt64 size, int *outStatus)
{
	SystemUpdateResult res = { 0, 0 };
	SceUpdaterSegmentData input;
	input.handler = m_segmentHandle;
	input.data = data;
	input.size = size;
	int ret = sceUpdaterIsSegmentAvailable(&input, outStatus);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, NULL);
		res.detail = ret;
	}
	return res;
}

SystemUpdateResult SystemUpdateCoreCtrl::EndSegmentAnalysis()
{
	SystemUpdateResult res = { 0, 0 };
	int ret = sceUpdaterDestroySegmentAnalysisHandler(m_segmentHandle);
	if (ret != 0) {
		res.error = Bgdl_81130840(ret, NULL);
		res.detail = ret;
	}
	return res;
}
