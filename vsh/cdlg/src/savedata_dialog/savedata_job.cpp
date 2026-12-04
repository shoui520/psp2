/*
 * SceSaveDataDialogPlugin: PluginJobQueue, image decode job, and Vita/PSP save-data I/O jobs.
 */
#include <string.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <kernel/iofilemgr.h>
#include <rtc.h>
#include <appmgr/appmgr.h>
#include <appmgr/appmgr_savedata.h>
#include <apputil/apputil_internal.h>
#include <std/stdio.h>
#include <std/string.h>
#include <common/char_encoding.h>
#include <common/encoded_string.h>
#include <graphics/surface/surface.h>
#include <image/image.h>
#include <file/localfile.h>
#include <widget/w_plane.h>
#include "../msg_dialog/msg_dialog_util.h"
#include "savedata_dialog_plugin.h"
#include "savedata_job.h"

using namespace paf;

extern "C" {
int sceAppMgrGetMediaTypeFromDrive(const char *drive, SceInt32 *mediaType);
int sceAppMgrPspSaveDataGetParams(AppmgrPspSaveDataParamSfo *param);
}

static PluginJobQueue *s_jobQueueInstance = NULL;
static PluginJobQueueConfig s_jobQueueConfig;
static job::JobItem *s_activeSlotJobs[6];

static void ConvertUtf8ToWide(const char *utf8, wstring *outWide)
{
	if (utf8 == NULL || utf8[0] == '\0') {
		outWide->clear();
		return;
	}
	common::EncodedString encoded;
	ScePafMisc_C11CB5E4(&encoded, utf8, common::EncodedString::Encoding_Utf8);
	const wchar_t *wide = ScePafMisc_53948F03(&encoded);
	if (wide != NULL)
		*outWide = wide;
	else
		outWide->clear();
	ScePafMisc_B45A7521(&encoded);
}

void PluginJobQueue::Initialize(const PluginJobQueueConfig *config)
{
	if (s_jobQueueInstance == NULL) {
		s_jobQueueInstance = new PluginJobQueue();
		if (config != NULL)
			s_jobQueueConfig = *config;
		if (s_jobQueueConfig.allocator == NULL && g_saveDataDialogPlugin != NULL)
			s_jobQueueConfig.allocator = g_saveDataDialogPlugin->m_private_heap;
		if (s_jobQueueConfig.jobQueue == NULL)
			s_jobQueueConfig.jobQueue = job::JobQueue::default_queue;
	}
	sce_paf_memset(s_activeSlotJobs, 0, sizeof(s_activeSlotJobs));
}

void PluginJobQueue::CancelAllJobs(void)
{
	for (SceInt32 idx = 0; idx < 6; ++idx) {
		if (s_activeSlotJobs[idx] != NULL) {
			s_activeSlotJobs[idx]->Cancel();
			s_activeSlotJobs[idx] = NULL;
		}
	}
}

void PluginJobQueue::Finalize(void)
{
	if (s_jobQueueInstance == NULL)
		return;
	if (s_jobQueueConfig.jobQueue != NULL &&
	    s_jobQueueConfig.jobQueue != job::JobQueue::default_queue) {
		CancelAllJobs();
		s_jobQueueConfig.jobQueue->WaitEmpty();
		delete s_jobQueueConfig.jobQueue;
		s_jobQueueConfig.jobQueue = NULL;
	}
	delete s_jobQueueInstance;
	s_jobQueueInstance = NULL;
}

PluginJobQueue *PluginJobQueue::Instance(void)
{
	return s_jobQueueInstance;
}

PluginJobQueue::~PluginJobQueue()
{
}

void PluginJobQueue::EnqueueSlotJob(SceInt32 slotIndex,
	common::SharedPtr<job::JobItem> &job)
{
	if (slotIndex < 0 || slotIndex >= 6)
		return;
	if (s_activeSlotJobs[slotIndex] != NULL) {
		s_activeSlotJobs[slotIndex]->Cancel();
		s_activeSlotJobs[slotIndex] = NULL;
	}
	if (s_jobQueueConfig.jobQueue != NULL)
		s_jobQueueConfig.jobQueue->Enqueue(job);
	s_activeSlotJobs[slotIndex] = job.get();
}

void PluginJobQueue::ClearSlotJob(SceInt32 slotIndex)
{
	if (slotIndex >= 0 && slotIndex < 6)
		s_activeSlotJobs[slotIndex] = NULL;
}

void PluginJobQueue::CancelSlotJob(SceInt32 slotIndex)
{
	if (slotIndex >= 0 && slotIndex < 6 && s_activeSlotJobs[slotIndex] != NULL) {
		s_activeSlotJobs[slotIndex]->Cancel();
		s_activeSlotJobs[slotIndex] = NULL;
	}
}

static bool JobImageDecodeIsCanceled(void *userData)
{
	const job::JobItem *item = (const job::JobItem *)userData;
	return item->IsCanceled();
}

Job_ImageDecode::Job_ImageDecode(const common::SharedPtr<SaveDataImageRequest> &request,
	ui::Widget *targetWidget, SceInt32 partIndex,
	const intrusive_ptr<graph::Surface> &fallbackSurface,
	PluginJobQueue *queue)
	: job::JobItem("PluginJobQueue::Job_ImageDecode", NULL)
	, m_queue(queue)
	, m_request(request)
	, m_fallbackSurface(fallbackSurface)
	, m_imageWidth(0)
	, m_imageHeight(0)
	, m_callback(NULL)
	, m_callbackUserData(NULL)
	, m_targetWidget(targetWidget)
	, m_partIndex(partIndex)
{
	sce_paf_memset(&m_option, 0, sizeof(m_option));
	m_option.scaleMode = 2;
}

Job_ImageDecode::~Job_ImageDecode()
{
}

void Job_ImageDecode::SetOption(const SaveDataImageDecodeOption &option)
{
	m_option = option;
}

void Job_ImageDecode::SetCallback(SaveDataImageDecodeCallback callback, void *userData)
{
	m_callback = callback;
	m_callbackUserData = userData;
}

void Job_ImageDecode::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	if (m_request.get() != NULL)
		m_request->state = 1;
	common::SharedPtr<job::JobItem> self(this);
	PluginJobQueue::EnqueueSlotJob(0, self);
}

SceInt32 Job_ImageDecode::Run(void)
{
	if (m_request.get() == NULL)
		return -1;

	const char *path = m_request->path.c_str();
	const void *buffer = m_request->buffer;
	SceSize bufferSize = m_request->bufferSize;

	common::SharedPtr<image::Image> img;
	if (buffer != NULL && bufferSize != 0) {
		img = image::Image::Open((void *)buffer, bufferSize, NULL, image::ImageFormat_None);
	} else {
		img = image::Image::Open(path, NULL, image::ImageFormat_None, 0, 0);
	}

	if (img.get() == NULL)
		return -1;

	image::ImageExtent extent = img->GetExtent();
	if (extent.w > 960 || extent.h > 544)
		return -1;

	if (IsCanceled())
		return SAVEDATA_DIALOG_ERROR_CANCELLED;

	common::SharedPtr<File> file;
	SceInt32 openErr = 0;
	if (buffer == NULL || bufferSize == 0) {
		file = LocalFile::Open(path, SCE_O_RDONLY, 1, &openErr);
		if (file.get() == NULL)
			return -1;
	}
	if (openErr != 0)
		return openErr;

	image::ImageFormat fmt;
	if (buffer != NULL && bufferSize != 0) {
		fmt = image::Image::DetectFormat((void *)buffer, bufferSize);
	} else {
		fmt = image::Image::DetectFormat(file, 0, 0);
	}
	if (fmt != image::ImageFormat_Png)
		return -1;

	if (buffer != NULL && bufferSize != 0) {
		if (bufferSize > 0x1FE000u)
			return -1;
	} else {
		if (file->GetFileSize() > 2088960LL)
			return -1;
	}

	graph::Surface::LoadOption loadOpt;
	loadOpt.decode_heap = (memory::HeapAllocator *)s_jobQueueConfig.decodePool;
	loadOpt.data_load_heap = (memory::HeapAllocator *)s_jobQueueConfig.allocator;
	loadOpt.cancel = JobImageDecodeIsCanceled;
	loadOpt.cancel_userdata = this;
	loadOpt.direct_load = true;
	loadOpt.keep_aspect = true;
	loadOpt.sub_rect.origin.x = m_option.cropX;
	loadOpt.sub_rect.origin.y = m_option.cropY;
	loadOpt.sub_rect.extent.w = m_option.cropWidth;
	loadOpt.sub_rect.extent.h = m_option.cropHeight;
	if (SaveDataGetSdkLevel() >= 5 && m_option.scaleMode == 1) {
		loadOpt.scale.w = m_option.maxWidth;
		loadOpt.scale.h = m_option.maxHeight;
	}
	loadOpt.resize_type = (image::ImageResizeType)m_option.scaleMode;

	if (IsCanceled())
		return SAVEDATA_DIALOG_ERROR_CANCELLED;

	graph::SurfacePool *pool = (graph::SurfacePool *)s_jobQueueConfig.surfacePool;
	if (buffer != NULL && bufferSize != 0) {
		m_decodedSurface = graph::Surface::Load(pool, (void *)buffer,
			(int64_t)bufferSize, &loadOpt);
	} else {
		m_decodedSurface = graph::Surface::Load(pool, file, &loadOpt);
	}

	if (m_decodedSurface.get() != NULL) {
		m_imageWidth = extent.w;
		m_imageHeight = extent.h;
		return SCE_OK;
	}
	return -1;
}

void Job_ImageDecode::Finish(SceInt32 result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(0);

	if (m_request.get() != NULL) {
		if (result != SCE_OK || IsCanceled()) {
			m_request->surface = m_fallbackSurface;
			m_request->state = 3;
		} else {
			m_request->surface = m_decodedSurface;
			m_request->state = 2;
		}
	}

	if (!IsCanceled() && m_targetWidget != NULL && m_request.get() != NULL) {
		m_targetWidget->SetTexture(m_request->surface);
	}

	if (!IsCanceled() && m_callback != NULL && m_request.get() != NULL)
		m_callback(result, this, m_request->surface, m_callbackUserData);
}

SaveDataSlotList::SaveDataSlotList()
	: m_inputSlots(NULL)
	, m_inputSlotCount(0)
	, m_focusPos(SCE_SAVEDATA_DIALOG_FOCUS_POS_LISTHEAD)
	, m_focusId(SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID)
	, m_mountIndex(0)
	, m_itemStyle(0)
	, m_isPsp(SCE_FALSE)
	, m_loadState(0)
{
}

SaveDataSlotList::~SaveDataSlotList()
{
	Clear();
}

void SaveDataSlotList::Clear(void)
{
	m_entries.clear();
	m_inputSlots = NULL;
	m_inputSlotCount = 0;
	m_loadState = 0;
}

void SaveDataSlotList::Reserve(SceSize count)
{
	m_entries.reserve(count);
}

void SaveDataSlotList::SetInputSlots(const SceAppUtilSaveDataSlot *slots, SceUInt32 count)
{
	m_inputSlots = slots;
	m_inputSlotCount = count;
}

const SceAppUtilSaveDataSlot *SaveDataSlotList::GetInputSlot(SceUInt32 index) const
{
	if (m_inputSlots == NULL || index >= m_inputSlotCount)
		return NULL;
	return &m_inputSlots[index];
}

void SaveDataSlotList::SetVitaFocus(SceSaveDataDialogFocusPos focusPos,
	SceAppUtilSaveDataSlotId focusId)
{
	m_focusPos = focusPos;
	m_focusId = focusId;
	m_focusDirName.clear();
}

void SaveDataSlotList::SetPspFocus(SceSaveDataDialogFocusPos focusPos, const char *focusDirName)
{
	m_focusPos = focusPos;
	m_focusId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	if (focusDirName != NULL)
		m_focusDirName = focusDirName;
	else
		m_focusDirName.clear();
}

void SaveDataSlotList::SetSlotConfig(const SceSaveDataDialogSlotConfigParam *config)
{
	SaveDataBuildAppSubDirPaths(config, &m_appSrcDir, &m_appDstDir);
	SaveDataResolveMountIndex(config, &m_mountIndex);
}

SceUInt32 SaveDataSlotList::FindPspFocusIndex(void) const
{
	SceDateTime bestTime;
	if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST)
		sce_paf_memset(&bestTime, 0, sizeof(bestTime));
	else if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST)
		sce_paf_memset(&bestTime, 0xFF, sizeof(bestTime));

	SceUInt32 count = (SceUInt32)m_entries.size();
	SceUInt32 bestIdx = 0;
	for (SceUInt32 idx = 0; idx < count; ++idx) {
		const SaveDataListEntry &entry = m_entries[idx];
		switch (m_focusPos) {
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_LISTTAIL:
			return count - 1;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAHEAD:
			if (entry.existState == 1)
				return idx;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATATAIL:
			if (entry.existState == 1)
				bestIdx = idx;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST:
			if (entry.existState == 1 &&
			    SaveDataCompareDateTime(entry.modifiedTime, bestTime) > 0) {
				bestTime = entry.modifiedTime;
				bestIdx = idx;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST:
			if (entry.existState == 1 &&
			    SaveDataCompareDateTime(entry.modifiedTime, bestTime) < 0) {
				bestTime = entry.modifiedTime;
				bestIdx = idx;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_ID: {
			common::EncodedString encoded;
			ScePafMisc_7709D1B2(&encoded, entry.dirName,
				common::EncodedString::Encoding_Utf16);
			const char *dirUtf8 = ScePafMisc_A7C6AF5C(&encoded);
			bool matched = (dirUtf8 != NULL &&
				sce_paf_strncmp(m_focusDirName.c_str(), dirUtf8, 32) == 0);
			ScePafMisc_B45A7521(&encoded);
			if (matched)
				return idx;
			break;
		}
		default:
			return bestIdx;
		}
	}
	return bestIdx;
}

SceUInt32 SaveDataSlotList::FindFocusIndex(void) const
{
	if (m_isPsp)
		return FindPspFocusIndex();

	SceDateTime bestTime;
	if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST)
		sce_paf_memset(&bestTime, 0, sizeof(bestTime));
	else if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST)
		sce_paf_memset(&bestTime, 0xFF, sizeof(bestTime));

	SceUInt32 count = (SceUInt32)m_entries.size();
	SceUInt32 bestIdx = 0;
	for (SceUInt32 idx = 0; idx < count; ++idx) {
		const SaveDataListEntry &entry = m_entries[idx];
		switch (m_focusPos) {
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_LISTTAIL:
			return count - 1;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_EMPTYHEAD:
			if (entry.existState == 2)
				return idx;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_EMPTYTAIL:
			if (entry.existState == 2)
				bestIdx = idx;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAHEAD:
			if (entry.existState == 1)
				return idx;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATATAIL:
			if (entry.existState == 1)
				bestIdx = idx;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST:
			if (entry.existState == 1 &&
			    SaveDataCompareDateTime(entry.modifiedTime, bestTime) > 0) {
				bestTime = entry.modifiedTime;
				bestIdx = idx;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST:
			if (entry.existState == 1 &&
			    SaveDataCompareDateTime(entry.modifiedTime, bestTime) < 0) {
				bestTime = entry.modifiedTime;
				bestIdx = idx;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_ID:
			if (entry.slotId == m_focusId)
				return idx;
			break;
		default:
			return bestIdx;
		}
	}
	return bestIdx;
}

SceUInt32 SaveDataSlotList::RemoveEntry(SceUInt32 index)
{
	SceUInt32 count = (SceUInt32)m_entries.size();
	if (count == 0 || index >= count)
		return count;
	m_entries.erase(m_entries.begin() + index);
	return (SceUInt32)m_entries.size();
}

SceInt32 SaveDataSlotList::FindSlotIndex(SceAppUtilSaveDataSlotId slotId) const
{
	SceUInt32 count = (SceUInt32)m_entries.size();
	for (SceUInt32 idx = 0; idx < count; ++idx) {
		if (m_entries[idx].slotId == slotId)
			return (SceInt32)idx;
	}
	return -1;
}

void SaveDataSlotList::AddVitaSlot(const SceAppUtilSaveDataSlot &slot)
{
	SaveDataListEntry entry;
	entry.existState = 0;
	entry.slotId = slot.id;
	entry.status = slot.status;
	entry.userParam = slot.userParam;
	entry.sizeKiB = 0;
	sce_paf_memset(&entry.modifiedTime, 0, sizeof(entry.modifiedTime));
	sce_paf_memset(&entry.rawSlotParam, 0, sizeof(entry.rawSlotParam));
	entry.iconBuf = NULL;
	entry.iconBufSize = 0;
	entry.isEmptyCustom = SCE_FALSE;

	if (slot.emptyParam != NULL) {
		entry.isEmptyCustom = SCE_TRUE;
		if (slot.emptyParam->title != NULL)
			ConvertUtf8ToWide((const char *)slot.emptyParam->title, &entry.title);
		if (slot.emptyParam->iconPath != NULL)
			entry.iconPath = (const char *)slot.emptyParam->iconPath;
		entry.iconBuf = slot.emptyParam->iconBuf;
		entry.iconBufSize = slot.emptyParam->iconBufSize;
	}
	m_entries.push_back(entry);
}

void SaveDataSlotList::AddPspDirName(const char *dirName)
{
	SaveDataListEntry entry;
	entry.existState = 0;
	entry.slotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	entry.status = 0;
	entry.userParam = 0;
	entry.sizeKiB = 0;
	sce_paf_memset(&entry.modifiedTime, 0, sizeof(entry.modifiedTime));
	sce_paf_memset(&entry.rawSlotParam, 0, sizeof(entry.rawSlotParam));
	entry.iconBuf = NULL;
	entry.iconBufSize = 0;
	entry.isEmptyCustom = SCE_FALSE;
	if (dirName != NULL)
		ConvertUtf8ToWide(dirName, &entry.dirName);
	m_entries.push_back(entry);
}

SceSize SaveDataSlotList::GetCount(void) const
{
	return m_entries.size();
}

SaveDataListEntry *SaveDataSlotList::GetEntry(SceSize index)
{
	if (index >= m_entries.size())
		return NULL;
	return &m_entries[index];
}

const SaveDataListEntry *SaveDataSlotList::GetEntry(SceSize index) const
{
	if (index >= m_entries.size())
		return NULL;
	return &m_entries[index];
}

const char *SaveDataSlotList::GetPspDirName(SceSize index) const
{
	if (index >= m_entries.size())
		return NULL;
	return m_entries[index].iconPath.c_str();
}

void SaveDataSlotList::UpdateVitaEntry(SceSize index, SceInt32 existState,
	const SceAppUtilSaveDataSlotParam &slotParam)
{
	if (index >= m_entries.size())
		return;
	SaveDataListEntry &entry = m_entries[index];
	entry.existState = existState;
	entry.rawSlotParam = slotParam;
	if (existState == 1) {
		entry.status = slotParam.status;
		entry.userParam = slotParam.userParam;
		entry.sizeKiB = slotParam.sizeKiB;
		entry.modifiedTime = slotParam.modifiedTime;
		ConvertUtf8ToWide((const char *)slotParam.title, &entry.title);
		ConvertUtf8ToWide((const char *)slotParam.subTitle, &entry.subTitle);
		ConvertUtf8ToWide((const char *)slotParam.detail, &entry.detail);
		entry.iconPath = (const char *)slotParam.iconPath;
	}
}

void SaveDataSlotList::UpdatePspEntry(SceSize index, SceInt32 existState,
	const SceAppUtilPspSaveDataParamSfo &paramSfo,
	const SceDateTime &modifiedTime, SceUInt32 sizeKiB,
	const char *iconPath)
{
	if (index >= m_entries.size())
		return;
	SaveDataListEntry &entry = m_entries[index];
	entry.existState = existState;
	if (existState == 1) {
		ConvertUtf8ToWide((const char *)paramSfo.title, &entry.title);
		ConvertUtf8ToWide((const char *)paramSfo.saveDataTitle, &entry.subTitle);
		ConvertUtf8ToWide((const char *)paramSfo.detail, &entry.detail);
		ConvertUtf8ToWide((const char *)paramSfo.saveDataDirectory, &entry.dirName);
		entry.userParam = paramSfo.parentalLev;
		entry.sizeKiB = sizeKiB;
		entry.modifiedTime = modifiedTime;
		if (iconPath != NULL)
			entry.iconPath = iconPath;
	}
}

Job_GetSaveDataInfo::Job_GetSaveDataInfo(SceAppUtilSaveDataSlotId slotId,
	const SceAppUtilMountPoint *mountPoint,
	const SceAppUtilSaveDataSlotEmptyParam *emptyParam,
	SaveDataInfoJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataInfo", NULL)
	, m_queue(queue)
	, m_slotId(slotId)
	, m_hasEmptyParam(SCE_FALSE)
	, m_callback(callback)
	, m_callbackUserData(userData)
{
	sce_paf_memset(&m_mountPoint, 0, sizeof(m_mountPoint));
	if (mountPoint != NULL)
		m_mountPoint = *mountPoint;
	else
		sce_paf_strncpy((char *)m_mountPoint.data, "savedata0:",
			sizeof(m_mountPoint.data) - 1);

	sce_paf_memset(&m_emptyParam, 0, sizeof(m_emptyParam));
	sce_paf_memset(m_emptyTitle, 0, sizeof(m_emptyTitle));
	sce_paf_memset(m_emptyIconPath, 0, sizeof(m_emptyIconPath));
	if (emptyParam != NULL) {
		m_hasEmptyParam = SCE_TRUE;
		if (emptyParam->title != NULL) {
			sce_paf_strncpy(m_emptyTitle, (const char *)emptyParam->title,
				sizeof(m_emptyTitle) - 1);
			m_emptyParam.title = (SceChar8 *)m_emptyTitle;
		}
		if (emptyParam->iconPath != NULL) {
			sce_paf_strncpy(m_emptyIconPath, (const char *)emptyParam->iconPath,
				sizeof(m_emptyIconPath) - 1);
			m_emptyParam.iconPath = (SceChar8 *)m_emptyIconPath;
		}
		m_emptyParam.iconBuf = emptyParam->iconBuf;
		m_emptyParam.iconBufSize = emptyParam->iconBufSize;
	}
	m_resultInfo.slotId = slotId;
	m_resultInfo.status = 0;
	m_resultInfo.userParam = 0;
	m_resultInfo.sizeKiB = 0;
	m_resultInfo.existState = 0;
	sce_paf_memset(&m_resultInfo.modifiedTime, 0, sizeof(m_resultInfo.modifiedTime));
}

Job_GetSaveDataInfo::~Job_GetSaveDataInfo()
{
}

void Job_GetSaveDataInfo::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	common::SharedPtr<job::JobItem> self(this);
	PluginJobQueue::EnqueueSlotJob(1, self);
}

SceInt32 Job_GetSaveDataInfo::Run(void)
{
	if (IsCanceled())
		return SAVEDATA_DIALOG_ERROR_CANCELLED;

	SceAppMgrSaveDataSlot req;
	sce_paf_memset(&req, 0, sizeof(req));
	req.size = sizeof(req);
	req.slotId = m_slotId;
	req.mountPoint = m_mountPoint;

	SceInt32 ret = sceAppMgrSaveDataSlotGetParam(&req);
	if (ret == SCE_OK) {
		m_resultInfo.existState = 1;
		m_resultInfo.status = req.slotParam.status;
		m_resultInfo.userParam = req.slotParam.userParam;
		m_resultInfo.sizeKiB = req.slotParam.sizeKiB;
		m_resultInfo.modifiedTime = req.slotParam.modifiedTime;
		ConvertUtf8ToWide(req.slotParam.title, &m_resultInfo.title);
		ConvertUtf8ToWide(req.slotParam.subTitle, &m_resultInfo.subTitle);
		ConvertUtf8ToWide(req.slotParam.detail, &m_resultInfo.detail);
		m_resultInfo.iconPath = req.slotParam.iconPath;
		return SCE_OK;
	}

	m_resultInfo.existState = 0;
	if (m_hasEmptyParam) {
		if (m_emptyParam.title != NULL)
			ConvertUtf8ToWide((const char *)m_emptyParam.title, &m_resultInfo.title);
		if (m_emptyParam.iconPath != NULL)
			m_resultInfo.iconPath = (const char *)m_emptyParam.iconPath;
	}
	return SCE_OK;
}

void Job_GetSaveDataInfo::Finish(SceInt32 result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(1);
	if (m_callback != NULL) {
		SceInt32 cbResult = IsCanceled() ? 1 : result;
		m_callback(cbResult, m_resultInfo, m_callbackUserData);
	}
}

Job_GetSaveDataList::Job_GetSaveDataList(
	const common::SharedPtr<SaveDataSlotList> &list,
	const SceAppUtilMountPoint *mountPoint,
	SaveDataListJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataList", NULL)
	, m_queue(queue)
	, m_list(list)
	, m_callback(callback)
	, m_callbackUserData(userData)
{
	sce_paf_memset(&m_mountPoint, 0, sizeof(m_mountPoint));
	if (mountPoint != NULL)
		m_mountPoint = *mountPoint;
	else
		sce_paf_strncpy((char *)m_mountPoint.data, "savedata0:",
			sizeof(m_mountPoint.data) - 1);
}

Job_GetSaveDataList::~Job_GetSaveDataList()
{
}

void Job_GetSaveDataList::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	if (m_list.get() != NULL)
		m_list->SetLoadState(1);
	common::SharedPtr<job::JobItem> self(this);
	PluginJobQueue::EnqueueSlotJob(2, self);
}

SceInt32 Job_GetSaveDataList::Run(void)
{
	if (m_list.get() == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	char mountBuf[16];
	if (sceClibStrncmp((const char *)m_mountPoint.data, "savedata1:", 10) == 0)
		sceClibMemcpy_safe(mountBuf, "savedata1:", sizeof(mountBuf));
	else
		sceClibMemcpy_safe(mountBuf, "savedata0:", sizeof(mountBuf));

	AppmgrSaveDataSlotFileInfo fileInfo;
	sceClibMemset(&fileInfo, 0, sizeof(fileInfo));
	SceInt32 openRet = sceAppMgrSaveDataSlotFileOpen(mountBuf, &fileInfo);

	SceUInt32 inputCount = m_list->GetInputSlotCount();
	SceUInt32 count = (inputCount > 0) ? inputCount : (SceUInt32)m_list->GetCount();

	if (openRet == SCE_OK) {
		for (SceUInt32 idx = 0; idx < count; ++idx) {
			if (IsCanceled()) {
				sceAppMgrSaveDataSlotFileClose(mountBuf);
				return SAVEDATA_DIALOG_ERROR_CANCELLED;
			}
			const SceAppUtilSaveDataSlot *inputSlot = m_list->GetInputSlot(idx);
			if (inputSlot != NULL && ValidateTargetSlot(inputSlot) != 0) {
				PrintSaveDataParamError();
				sceAppMgrSaveDataSlotFileClose(mountBuf);
				return SAVEDATA_DIALOG_ERROR_PARAM;
			}

			SaveDataListEntry *entry = m_list->GetEntry(idx);
			SceAppUtilSaveDataSlotId slotId = (inputSlot != NULL)
				? inputSlot->id
				: (entry != NULL ? entry->slotId : SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID);

			bool occupied = ((SceUInt32)slotId < sizeof(fileInfo.occupied) &&
					 fileInfo.occupied[slotId] == 1);
			if (occupied) {
				SceAppMgrSaveDataSlotParam mgrParam;
				sce_paf_memset(&mgrParam, 0, sizeof(mgrParam));
				if (sceAppMgrSaveDataSlotFileGetParam(slotId, &mgrParam) == SCE_OK) {
					SceAppUtilSaveDataSlotParam utilParam;
					sce_paf_memset(&utilParam, 0, sizeof(utilParam));
					utilParam.status = (SceAppUtilSaveDataSlotStatus)mgrParam.status;
					sceClibMemcpy_safe(utilParam.title, mgrParam.title,
						sizeof(utilParam.title));
					sceClibMemcpy_safe(utilParam.subTitle, mgrParam.subTitle,
						sizeof(utilParam.subTitle));
					sceClibMemcpy_safe(utilParam.detail, mgrParam.detail,
						sizeof(utilParam.detail));
					sceClibMemcpy_safe(utilParam.iconPath, mgrParam.iconPath,
						sizeof(utilParam.iconPath));
					utilParam.userParam = mgrParam.userParam;
					utilParam.sizeKiB = mgrParam.sizeKiB;
					utilParam.modifiedTime = mgrParam.modifiedTime;
					if (entry == NULL && inputSlot != NULL)
						m_list->AddVitaSlot(*inputSlot);
					m_list->UpdateVitaEntry(idx, 1, utilParam);
				}
			} else if (inputSlot != NULL && inputSlot->emptyParam != NULL) {
				SceAppUtilSaveDataSlotParam emptySlotParam;
				sce_paf_memset(&emptySlotParam, 0, sizeof(emptySlotParam));
				if (entry == NULL)
					m_list->AddVitaSlot(*inputSlot);
				m_list->UpdateVitaEntry(idx, 2, emptySlotParam);
			} else if (entry != NULL && entry->isEmptyCustom) {
				SceAppUtilSaveDataSlotParam emptySlotParam;
				sce_paf_memset(&emptySlotParam, 0, sizeof(emptySlotParam));
				m_list->UpdateVitaEntry(idx, 2, emptySlotParam);
			}
		}
		sceAppMgrSaveDataSlotFileClose(mountBuf);
		return SCE_OK;
	}

	for (SceUInt32 idx = 0; idx < count; ++idx) {
		if (IsCanceled())
			return SAVEDATA_DIALOG_ERROR_CANCELLED;

		const SceAppUtilSaveDataSlot *inputSlot = m_list->GetInputSlot(idx);
		if (inputSlot != NULL && ValidateTargetSlot(inputSlot) != 0) {
			PrintSaveDataParamError();
			return SAVEDATA_DIALOG_ERROR_PARAM;
		}

		SaveDataListEntry *entry = m_list->GetEntry(idx);
		SceAppUtilSaveDataSlotId slotId = (inputSlot != NULL)
			? inputSlot->id
			: (entry != NULL ? entry->slotId : SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID);

		SceAppMgrSaveDataSlot req;
		sce_paf_memset(&req, 0, sizeof(req));
		req.size = sizeof(req);
		req.slotId = slotId;
		req.mountPoint = m_mountPoint;
		SceInt32 ret = sceAppMgrSaveDataSlotGetParam(&req);
		if (ret == SCE_OK) {
			SceAppUtilSaveDataSlotParam utilParam;
			sce_paf_memset(&utilParam, 0, sizeof(utilParam));
			utilParam.status = (SceAppUtilSaveDataSlotStatus)req.slotParam.status;
			sceClibMemcpy_safe(utilParam.title, req.slotParam.title,
				sizeof(utilParam.title));
			sceClibMemcpy_safe(utilParam.subTitle, req.slotParam.subTitle,
				sizeof(utilParam.subTitle));
			sceClibMemcpy_safe(utilParam.detail, req.slotParam.detail,
				sizeof(utilParam.detail));
			sceClibMemcpy_safe(utilParam.iconPath, req.slotParam.iconPath,
				sizeof(utilParam.iconPath));
			utilParam.userParam = req.slotParam.userParam;
			utilParam.sizeKiB = req.slotParam.sizeKiB;
			utilParam.modifiedTime = req.slotParam.modifiedTime;
			if (entry == NULL && inputSlot != NULL)
				m_list->AddVitaSlot(*inputSlot);
			m_list->UpdateVitaEntry(idx, 1, utilParam);
		} else if (inputSlot != NULL && inputSlot->emptyParam != NULL) {
			SceAppUtilSaveDataSlotParam emptySlotParam;
			sce_paf_memset(&emptySlotParam, 0, sizeof(emptySlotParam));
			if (entry == NULL)
				m_list->AddVitaSlot(*inputSlot);
			m_list->UpdateVitaEntry(idx, 2, emptySlotParam);
		} else if (entry != NULL && entry->isEmptyCustom) {
			SceAppUtilSaveDataSlotParam emptySlotParam;
			sce_paf_memset(&emptySlotParam, 0, sizeof(emptySlotParam));
			m_list->UpdateVitaEntry(idx, 2, emptySlotParam);
		}
	}
	return SCE_OK;
}

void Job_GetSaveDataList::Finish(SceInt32 result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(2);
	if (m_list.get() != NULL)
		m_list->SetLoadState((result != SCE_OK || IsCanceled()) ? 3 : 2);
	if (m_callback != NULL) {
		SceInt32 cbResult = IsCanceled() ? 1 : result;
		m_callback(cbResult, m_list, m_callbackUserData);
	}
}

Job_GetSaveDataSlotParam::Job_GetSaveDataSlotParam(SceAppUtilSaveDataSlotId slotId,
	const SceAppUtilMountPoint *mountPoint,
	SaveDataInfoJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataSlotParam", NULL)
	, m_queue(queue)
	, m_slotId(slotId)
	, m_callback(callback)
	, m_callbackUserData(userData)
{
	sce_paf_memset(&m_mountPoint, 0, sizeof(m_mountPoint));
	if (mountPoint != NULL)
		m_mountPoint = *mountPoint;
	else
		sce_paf_strncpy((char *)m_mountPoint.data, "savedata0:",
			sizeof(m_mountPoint.data) - 1);
	m_resultInfo.slotId = slotId;
	m_resultInfo.status = 0;
	m_resultInfo.userParam = 0;
	m_resultInfo.sizeKiB = 0;
	m_resultInfo.existState = 0;
	sce_paf_memset(&m_resultInfo.modifiedTime, 0, sizeof(m_resultInfo.modifiedTime));
}

Job_GetSaveDataSlotParam::~Job_GetSaveDataSlotParam()
{
}

void Job_GetSaveDataSlotParam::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	common::SharedPtr<job::JobItem> self(this);
	PluginJobQueue::EnqueueSlotJob(3, self);
}

SceInt32 Job_GetSaveDataSlotParam::Run(void)
{
	if (IsCanceled())
		return SAVEDATA_DIALOG_ERROR_CANCELLED;

	SceAppMgrSaveDataSlot req;
	sce_paf_memset(&req, 0, sizeof(req));
	req.size = sizeof(req);
	req.slotId = m_slotId;
	req.mountPoint = m_mountPoint;

	SceInt32 ret = sceAppMgrSaveDataSlotGetParam(&req);
	if (ret == SCE_OK) {
		m_resultInfo.existState = 1;
		m_resultInfo.status = req.slotParam.status;
		m_resultInfo.userParam = req.slotParam.userParam;
		m_resultInfo.sizeKiB = req.slotParam.sizeKiB;
		m_resultInfo.modifiedTime = req.slotParam.modifiedTime;
		ConvertUtf8ToWide(req.slotParam.title, &m_resultInfo.title);
		ConvertUtf8ToWide(req.slotParam.subTitle, &m_resultInfo.subTitle);
		ConvertUtf8ToWide(req.slotParam.detail, &m_resultInfo.detail);
		m_resultInfo.iconPath = req.slotParam.iconPath;
	}
	return ret;
}

void Job_GetSaveDataSlotParam::Finish(SceInt32 result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(3);
	if (m_callback != NULL) {
		SceInt32 cbResult = IsCanceled() ? 1 : result;
		m_callback(cbResult, m_resultInfo, m_callbackUserData);
	}
}

SceBool SaveDataIsMediaAvailable(const char *mountPoint)
{
	SceInt32 mediaType = 0;
	SceInt32 ret = sceAppMgrGetMediaTypeFromDrive(mountPoint, &mediaType);
	return (ret == SCE_OK && mediaType != 0) ? SCE_TRUE : SCE_FALSE;
}

SceInt32 SaveDataReadPspParamSfo(const char *dirName, const char *mountPoint,
	SceAppUtilPspSaveDataParamSfo *outSfo, SceUInt32 queryFlags)
{
	(void)mountPoint;
	if (dirName == NULL || outSfo == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;
	if (queryFlags == 0)
		queryFlags = 0xFFu;
	if ((queryFlags & 0x8Fu) == 0)
		return SCE_OK;

	AppmgrPspSaveDataParamSfo req;
	sceClibMemset(&req, 0, sizeof(req));
	sceClibStrncpy(req.saveDataDirectory, dirName, sizeof(req.saveDataDirectory) - 1);
	SceInt32 ret = sceAppMgrPspSaveDataGetParams(&req);
	if (ret != SCE_OK)
		return ret;

	if ((queryFlags & 0x01u) != 0)
		sceClibStrncpy((char *)outSfo->title, req.title, sizeof(outSfo->title) - 1);
	if ((queryFlags & 0x02u) != 0)
		sceClibStrncpy((char *)outSfo->saveDataTitle, req.saveDataTitle,
			sizeof(outSfo->saveDataTitle) - 1);
	if ((queryFlags & 0x04u) != 0)
		sceClibStrncpy((char *)outSfo->detail, req.detail, sizeof(outSfo->detail) - 1);
	if ((queryFlags & 0x08u) != 0)
		sceClibStrncpy((char *)outSfo->saveDataDirectory, req.saveDataDirectory,
			sizeof(outSfo->saveDataDirectory) - 1);
	if ((queryFlags & 0x80u) != 0)
		outSfo->parentalLev = req.parentalLev;
	return SCE_OK;
}

SceInt32 SaveDataReadPspDirMetadata(const char *dirName, const char *mountPoint,
	SceDateTime *outModifiedTime, SceUInt32 *outSizeKiB,
	char *outIconPath, SceSize iconPathSize, SceUInt32 queryFlags)
{
	if (dirName == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;
	if (queryFlags == 0)
		queryFlags = 0xFFu;

	const char *root = (mountPoint != NULL) ? mountPoint : "";
	char pathBuf[256];

	if ((queryFlags & 0x10u) != 0 && outModifiedTime != NULL) {
		sceClibMemset(pathBuf, 0, sizeof(pathBuf));
		sceClibSnprintf(pathBuf, sizeof(pathBuf), "%s/PSP/SAVEDATA/%s/%s",
			root, dirName, "PARAM.SFO");
		SceIoStat stat;
		if (sceIoGetstat(pathBuf, &stat) == SCE_OK) {
			SceRtcTick ctick, mtick;
			sceRtcGetTick(&stat.st_ctime, &ctick);
			sceRtcGetTick(&stat.st_mtime, &mtick);
			if (sceRtcCompareTick(&ctick, &mtick) > 0)
				*outModifiedTime = stat.st_ctime;
			else
				*outModifiedTime = stat.st_mtime;
		}
	}

	if ((queryFlags & 0x40u) != 0 && outIconPath != NULL && iconPathSize > 0) {
		sceClibMemset(pathBuf, 0, sizeof(pathBuf));
		sceClibSnprintf(pathBuf, sizeof(pathBuf), "%s/PSP/SAVEDATA/%s/%s",
			root, dirName, "ICON0.PNG");
		sceClibStrncpy(outIconPath, pathBuf, iconPathSize - 1);
		outIconPath[iconPathSize - 1] = '\0';
	}

	if ((queryFlags & 0x20u) != 0 && outSizeKiB != NULL) {
		sceClibMemset(pathBuf, 0, sizeof(pathBuf));
		sceClibSnprintf(pathBuf, sizeof(pathBuf), "%s/PSP/SAVEDATA/%s/%s",
			root, dirName, "");
		SceUID dirFd = sceIoDopen(pathBuf);
		if (dirFd >= 0) {
			SceIoDirent dirent;
			SceUInt32 totalBytes = 0;
			while (sceIoDread(dirFd, &dirent) > 0)
				totalBytes += (SceUInt32)dirent.d_stat.st_size;
			sceIoDclose(dirFd);
			*outSizeKiB = totalBytes >> 10;
		}
	}

	return SCE_OK;
}

Job_GetSaveDataPspInfo::Job_GetSaveDataPspInfo(const char *dirName, const char *mountPoint,
	SceUInt32 queryFlags, SaveDataInfoJobCallback callback,
	void *userData, PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataPspInfo", NULL)
	, m_queue(queue)
	, m_queryFlags(queryFlags)
	, m_callback(callback)
	, m_callbackUserData(userData)
{
	sce_paf_memset(m_dirName, 0, sizeof(m_dirName));
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
	if (dirName != NULL)
		sce_paf_strncpy(m_dirName, dirName, sizeof(m_dirName) - 1);
	if (mountPoint != NULL)
		sce_paf_strncpy(m_mountPoint, mountPoint, sizeof(m_mountPoint) - 1);
	m_resultInfo.slotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	m_resultInfo.status = 0;
	m_resultInfo.userParam = 0;
	m_resultInfo.sizeKiB = 0;
	m_resultInfo.existState = 0;
	sce_paf_memset(&m_resultInfo.modifiedTime, 0, sizeof(m_resultInfo.modifiedTime));
}

Job_GetSaveDataPspInfo::~Job_GetSaveDataPspInfo()
{
}

void Job_GetSaveDataPspInfo::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	common::SharedPtr<job::JobItem> self(this);
	PluginJobQueue::EnqueueSlotJob(4, self);
}

SceInt32 Job_GetSaveDataPspInfo::Run(void)
{
	if (IsCanceled())
		return SAVEDATA_DIALOG_ERROR_CANCELLED;

	SceAppUtilPspSaveDataParamSfo sfo;
	sceClibMemset(&sfo, 0, sizeof(sfo));
	if (SaveDataGetSdkLevel() >= 4)
		sceClibStrncpy((char *)sfo.saveDataDirectory, m_dirName,
			sizeof(sfo.saveDataDirectory) - 1);

	SceInt32 sfoRet = SaveDataReadPspParamSfo(m_dirName, m_mountPoint, &sfo, m_queryFlags);
	SceDateTime modTime;
	sceClibMemset(&modTime, 0, sizeof(modTime));
	SceUInt32 sizeKiB = 0;
	char iconPath[64];
	sceClibMemset(iconPath, 0, sizeof(iconPath));
	SceInt32 metaRet = SaveDataReadPspDirMetadata(m_dirName, m_mountPoint,
		&modTime, &sizeKiB, iconPath, sizeof(iconPath), m_queryFlags);

	if ((sfoRet | metaRet) == 0) {
		m_resultInfo.existState = 1;
		ConvertUtf8ToWide((const char *)sfo.title, &m_resultInfo.title);
		ConvertUtf8ToWide((const char *)sfo.saveDataTitle, &m_resultInfo.subTitle);
		ConvertUtf8ToWide((const char *)sfo.detail, &m_resultInfo.detail);
		ConvertUtf8ToWide((const char *)sfo.saveDataDirectory, &m_resultInfo.dirName);
		m_resultInfo.userParam = sfo.parentalLev;
		m_resultInfo.modifiedTime = modTime;
		m_resultInfo.sizeKiB = sizeKiB;
		m_resultInfo.iconPath = iconPath;
		return SCE_OK;
	}

	m_resultInfo.existState = 0;
	ConvertUtf8ToWide(m_dirName, &m_resultInfo.dirName);
	return metaRet;
}

void Job_GetSaveDataPspInfo::Finish(SceInt32 result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(4);
	if (m_callback != NULL) {
		SceInt32 cbResult = IsCanceled() ? 1 : result;
		m_callback(cbResult, m_resultInfo, m_callbackUserData);
	}
}

Job_GetSaveDataPspInfoList::Job_GetSaveDataPspInfoList(
	const common::SharedPtr<SaveDataSlotList> &list,
	const char *mountPoint, SaveDataListJobCallback callback,
	void *userData, PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataPspInfoList", NULL)
	, m_queue(queue)
	, m_list(list)
	, m_callback(callback)
	, m_callbackUserData(userData)
{
	sce_paf_memset(m_mountPoint, 0, sizeof(m_mountPoint));
	if (mountPoint != NULL)
		sce_paf_strncpy(m_mountPoint, mountPoint, sizeof(m_mountPoint) - 1);
}

Job_GetSaveDataPspInfoList::~Job_GetSaveDataPspInfoList()
{
}

void Job_GetSaveDataPspInfoList::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	if (m_list.get() != NULL)
		m_list->SetLoadState(1);
	common::SharedPtr<job::JobItem> self(this);
	PluginJobQueue::EnqueueSlotJob(5, self);
}

SceInt32 Job_GetSaveDataPspInfoList::Run(void)
{
	if (m_list.get() == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	SceSize count = m_list->GetCount();
	for (SceSize idx = 0; idx < count; ++idx) {
		if (IsCanceled())
			return SAVEDATA_DIALOG_ERROR_CANCELLED;
		SaveDataListEntry *entry = m_list->GetEntry(idx);
		if (entry == NULL)
			continue;

		common::EncodedString dirUtf8;
		ScePafMisc_7709D1B2(&dirUtf8, entry->dirName, common::EncodedString::Encoding_Utf16);
		const char *dirName = ScePafMisc_A7C6AF5C(&dirUtf8);
		SceAppUtilPspSaveDataParamSfo sfo;
		sceClibMemset(&sfo, 0, sizeof(sfo));
		SceDateTime modTime;
		sceClibMemset(&modTime, 0, sizeof(modTime));
		SceUInt32 sizeKiB = 0;
		char iconPath[64];
		sceClibMemset(iconPath, 0, sizeof(iconPath));

		if (dirName != NULL &&
		    SaveDataReadPspParamSfo(dirName, m_mountPoint, &sfo, 0x7Bu) == SCE_OK &&
		    SaveDataReadPspDirMetadata(dirName, m_mountPoint, &modTime, &sizeKiB,
			iconPath, sizeof(iconPath), 0x7Bu) == SCE_OK) {
			m_list->UpdatePspEntry(idx, 1, sfo, modTime, sizeKiB, iconPath);
		}
		ScePafMisc_B45A7521(&dirUtf8);
	}
	return SCE_OK;
}

void Job_GetSaveDataPspInfoList::Finish(SceInt32 result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(5);
	if (m_list.get() != NULL)
		m_list->SetLoadState((result != SCE_OK || IsCanceled()) ? 3 : 2);
	if (m_callback != NULL) {
		SceInt32 cbResult = IsCanceled() ? 1 : result;
		m_callback(cbResult, m_list, m_callbackUserData);
	}
}

SceInt32 SaveDataCompareDateTime(const SceDateTime &lhs, const SceDateTime &rhs)
{
	if (lhs.year != rhs.year)
		return (lhs.year > rhs.year) ? 1 : -1;
	if (lhs.month != rhs.month)
		return (lhs.month > rhs.month) ? 1 : -1;
	if (lhs.day != rhs.day)
		return (lhs.day > rhs.day) ? 1 : -1;
	if (lhs.hour != rhs.hour)
		return (lhs.hour > rhs.hour) ? 1 : -1;
	if (lhs.minute != rhs.minute)
		return (lhs.minute > rhs.minute) ? 1 : -1;
	if (lhs.second != rhs.second)
		return (lhs.second > rhs.second) ? 1 : -1;
	if (lhs.microsecond != rhs.microsecond)
		return (lhs.microsecond > rhs.microsecond) ? 1 : -1;
	return 0;
}

void SaveDataBuildAppSubDirPaths(const SceSaveDataDialogSlotConfigParam *config,
	string *outSrcDir, string *outDstDir)
{
	if (config != NULL && config->appSubDir != NULL) {
		*outSrcDir = "app0:";
		*outSrcDir += (const char *)config->appSubDir->srcDir;
		if (!outSrcDir->empty() && (*outSrcDir)[outSrcDir->size() - 1] == '/')
			outSrcDir->erase(outSrcDir->size() - 1, 1);

		*outDstDir = "app0:";
		*outDstDir += (const char *)config->appSubDir->dstDir;
		if (!outDstDir->empty() && (*outDstDir)[outDstDir->size() - 1] == '/')
			outDstDir->erase(outDstDir->size() - 1, 1);
	} else {
		*outSrcDir = "";
		*outDstDir = "";
	}
}

void SaveDataResolveMountIndex(const SceSaveDataDialogSlotConfigParam *config,
	SceInt32 *outMountIndex)
{
	if (outMountIndex == NULL)
		return;
	*outMountIndex = 0;
	if (config != NULL && config->mountPoint != NULL) {
		const char *mp = (const char *)config->mountPoint->data;
		if (sceClibStrncmp(mp, "savedata1:", 10) == 0)
			*outMountIndex = 1;
	}
}

void SaveDataResolveIconPath(const string &srcDir, const string &dstDir,
	SceInt32 mountIndex, const char *rawPath, string *outPath)
{
	if (rawPath == NULL || outPath == NULL)
		return;
	if (rawPath[0] == 's') {
		*outPath = rawPath;
		if (mountIndex != 0 && sceClibStrncmp(rawPath, "savedata0:", 10) == 0)
			outPath->replace(8, 1, "1");
		return;
	}
	if (srcDir.empty() && dstDir.empty()) {
		*outPath = rawPath;
		return;
	}

	string normalizedPath = rawPath;
	for (;;) {
		size_t colonPos = normalizedPath.find(':');
		size_t afterColon = (colonPos != string::npos) ? (colonPos + 1) : 0;
		if (afterColon >= normalizedPath.size() || normalizedPath[afterColon] != '/')
			break;
		normalizedPath.erase(afterColon, 1);
	}

	string normalizedSrc = srcDir;
	for (;;) {
		size_t colonPos = normalizedSrc.find(':');
		size_t afterColon = (colonPos != string::npos) ? (colonPos + 1) : 0;
		if (afterColon >= normalizedSrc.size() || normalizedSrc[afterColon] != '/')
			break;
		normalizedSrc.erase(afterColon, 1);
	}

	if (sceClibStrncmp(normalizedPath.c_str(), normalizedSrc.c_str(),
			   normalizedSrc.size()) != 0) {
		*outPath = normalizedPath;
		return;
	}

	*outPath = dstDir;
	if (!outPath->empty() && (*outPath)[outPath->size() - 1] != '/')
		*outPath += "/";
	*outPath += normalizedPath.c_str() + normalizedSrc.size();
}

void SaveDataStripLineBreaks(wstring *text)
{
	if (text == NULL)
		return;
	for (size_t idx = 0; idx < text->size(); ) {
		wchar_t ch = (*text)[idx];
		if (ch == L'\r' || ch == L'\n')
			text->erase(idx, 1);
		else
			++idx;
	}
}

void SaveDataFormatBytes(wstring *outText, SceUInt64 bytes)
{
	wchar_t textBuf[16];
	if (bytes > 0x9C3C00ULL) {
		if (bytes > 0x270F00000ULL)
			sce_paf_swprintf(textBuf, 16, L"%llu GB", bytes >> 30);
		else
			sce_paf_swprintf(textBuf, 16, L"%llu MB", bytes >> 20);
	} else {
		sce_paf_swprintf(textBuf, 16, L"%llu KB", bytes >> 10);
	}
	*outText = textBuf;
}

void SaveDataFormatModifiedTime(wstring *outText, const SceDateTime &dateTime)
{
	wchar_t textBuf[32];
	sce_paf_swprintf(textBuf, 32, L"%04u/%02u/%02u %02u:%02u",
		(unsigned int)dateTime.year, (unsigned int)dateTime.month,
		(unsigned int)dateTime.day, (unsigned int)dateTime.hour,
		(unsigned int)dateTime.minute);
	*outText = textBuf;
}

SceInt32 SaveDataConvertVitaSlotResult(const SaveDataListEntry *entry,
	SaveDataDialogSlotResultInfo *outResult)
{
	if (entry == NULL || outResult == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	outResult->slotId = 0;
	outResult->title.clear();
	outResult->subTitle.clear();
	outResult->detail.clear();
	outResult->dirName.clear();
	outResult->iconPath.clear();
	outResult->status = 0;
	outResult->userParam = 0;
	outResult->sizeKiB = 0;
	sce_paf_memset(&outResult->modifiedTime, 0, sizeof(outResult->modifiedTime));

	outResult->slotId = entry->slotId;
	outResult->existState = entry->existState;

	if (entry->existState == 1) {
		ConvertUtf8ToWide((const char *)entry->rawSlotParam.title, &outResult->title);
		ConvertUtf8ToWide((const char *)entry->rawSlotParam.subTitle, &outResult->subTitle);
		ConvertUtf8ToWide((const char *)entry->rawSlotParam.detail, &outResult->detail);
		common::EncodedString iconEnc;
		ScePafMisc_C11CB5E4(&iconEnc, (const char *)entry->rawSlotParam.iconPath,
			common::EncodedString::Encoding_Utf8);
		const char *iconUtf8 = ScePafMisc_A7C6AF5C(&iconEnc);
		if (iconUtf8 != NULL)
			outResult->iconPath = iconUtf8;
		ScePafMisc_B45A7521(&iconEnc);
		outResult->status = (SceUInt32)entry->rawSlotParam.status;
		outResult->userParam = entry->rawSlotParam.userParam;
		outResult->modifiedTime = entry->rawSlotParam.modifiedTime;
		outResult->sizeKiB = entry->rawSlotParam.sizeKiB;
	} else if (entry->existState == 2) {
		if (entry->isEmptyCustom && entry->emptyParam.title != NULL) {
			ConvertUtf8ToWide((const char *)entry->emptyParam.title, &outResult->title);
		} else if (g_saveDataDialogPlugin != NULL) {
			const wchar_t *emptyStr = g_saveDataDialogPlugin->GetString(
				IDParam((uint32_t)0xB2B1575Fu));
			if (emptyStr != NULL)
				outResult->title = emptyStr;
		}
		if (entry->isEmptyCustom && entry->emptyParam.iconPath != NULL) {
			common::EncodedString iconEnc;
			ScePafMisc_C11CB5E4(&iconEnc, (const char *)entry->emptyParam.iconPath,
				common::EncodedString::Encoding_Utf8);
			const char *iconUtf8 = ScePafMisc_A7C6AF5C(&iconEnc);
			if (iconUtf8 != NULL)
				outResult->iconPath = iconUtf8;
			ScePafMisc_B45A7521(&iconEnc);
		}
	}
	return SCE_OK;
}

SceInt32 SaveDataConvertPspSlotResult(const SaveDataListEntry *entry,
	SaveDataDialogSlotResultInfo *outResult)
{
	if (entry == NULL || outResult == NULL)
		return SAVEDATA_DIALOG_ERROR_INTERNAL;

	outResult->slotId = 0;
	outResult->title.clear();
	outResult->subTitle.clear();
	outResult->detail.clear();
	outResult->dirName.clear();
	outResult->iconPath.clear();
	outResult->status = 0;
	outResult->userParam = 0;
	outResult->sizeKiB = 0;
	sce_paf_memset(&outResult->modifiedTime, 0, sizeof(outResult->modifiedTime));

	outResult->slotId = entry->slotId;
	outResult->existState = entry->existState;

	if (entry->existState == 1) {
		string utf8Title;
		common::Utf16ToUtf8(entry->title, &utf8Title);
		common::Utf8ToUtf16(utf8Title, &outResult->title, 8);

		string utf8SubTitle;
		common::Utf16ToUtf8(entry->subTitle, &utf8SubTitle);
		common::Utf8ToUtf16(utf8SubTitle, &outResult->subTitle, 8);

		string utf8Detail;
		common::Utf16ToUtf8(entry->detail, &utf8Detail);
		common::Utf8ToUtf16(utf8Detail, &outResult->detail, 8);

		string utf8Dir;
		common::Utf16ToUtf8(entry->dirName, &utf8Dir);
		common::Utf8ToUtf16(utf8Dir, &outResult->dirName, 8);

		outResult->iconPath = entry->iconPath;
		outResult->status = 0;
		outResult->userParam = entry->userParam;
		outResult->modifiedTime = entry->modifiedTime;
		outResult->sizeKiB = entry->sizeKiB;
	} else if (entry->existState == 2) {
		outResult->dirName = entry->dirName;
		outResult->iconPath = entry->iconPath;
	}
	return SCE_OK;
}
