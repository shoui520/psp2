/*
 * SceSaveDataDialogPlugin (vs0:sys/external/libcdlg_savedata.suprx):
 * background job queue, Vita save-data slot models, and Vita I/O jobs (TU 2).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include <std/string.h>
#include <std/string>
#include <image/image.h>
#include <file/localfile.h>
#include <graphics/surface/surface.h>
#include <timer/timer.h>
#include <widget/core/widget.h>
#include "savedata_job.h"

using namespace paf;

static PluginJobQueue *s_jobQueueInstance = NULL;
static PluginJobQueueConfig s_config;
static job::JobItem *s_activeSlotJobs[PluginJobQueue::SLOT_COUNT];

void PluginJobQueue::Initialize(const PluginJobQueueConfig *config)
{
	if (s_jobQueueInstance == NULL) {
		PluginJobQueue *instance = new PluginJobQueue();
		if (instance != NULL) {
			if (config != NULL)
				s_config = *config;
			if (s_config.surfacePool == NULL)
				s_config.surfacePool = g_saveDataDialogPlugin->m_surface_pool;
			if (s_config.jobQueue == NULL)
				s_config.jobQueue = job::JobQueue::default_queue;
		}
		s_jobQueueInstance = instance;
	}
	sce_paf_memset(s_activeSlotJobs, 0, sizeof(s_activeSlotJobs));
}

void PluginJobQueue::CancelAllJobs(void)
{
	for (SceInt32 i = 0; i < SLOT_COUNT; ++i) {
		if (s_activeSlotJobs[i] != NULL) {
			s_activeSlotJobs[i]->Cancel();
			s_activeSlotJobs[i] = NULL;
		}
	}
}

void PluginJobQueue::Finalize(void)
{
	if (s_jobQueueInstance == NULL)
		return;

	if (s_config.jobQueue != NULL && s_config.jobQueue != job::JobQueue::default_queue) {
		for (SceInt32 i = 0; i < SLOT_COUNT; ++i) {
			if (s_activeSlotJobs[i] != NULL) {
				s_activeSlotJobs[i]->Cancel();
				s_activeSlotJobs[i] = NULL;
			}
		}
		s_config.jobQueue->WaitEmpty();
		if (s_config.jobQueue != NULL)
			delete s_config.jobQueue;
	}

	if (s_jobQueueInstance != NULL)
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
	if (s_activeSlotJobs[slotIndex] != NULL) {
		s_activeSlotJobs[slotIndex]->Cancel();
		s_activeSlotJobs[slotIndex] = NULL;
	}
	if (s_config.jobQueue != NULL)
		s_config.jobQueue->Enqueue(job);
	s_activeSlotJobs[slotIndex] = job.get();
}

void PluginJobQueue::ClearSlotJob(SceInt32 slotIndex)
{
	s_activeSlotJobs[slotIndex] = NULL;
}

void PluginJobQueue::CancelSlotJob(SceInt32 slotIndex)
{
	if (s_activeSlotJobs[slotIndex] != NULL) {
		s_activeSlotJobs[slotIndex]->Cancel();
		s_activeSlotJobs[slotIndex] = NULL;
	}
}

/* --- Job_ImageDecode --- */

Job_ImageDecode::Job_ImageDecode(const common::SharedPtr<SaveDataImageRequest> &request,
	ui::Widget *targetWidget, SceInt32 partIndex,
	const intrusive_ptr<graph::Surface> &fallbackSurface,
	PluginJobQueue *queue)
	: job::JobItem("PluginJobQueue::Job_ImageDecode", NULL),
	  m_queue(queue),
	  m_request(request),
	  m_fallbackSurface(fallbackSurface),
	  m_decodedSurface(),
	  m_origWidth(0),
	  m_origHeight(0),
	  m_callback(NULL),
	  m_callbackUserData(NULL),
	  m_targetWidget(targetWidget),
	  m_textureIndex(partIndex)
{
	m_option.subRect.origin.x = 0;
	m_option.subRect.origin.y = 0;
	m_option.subRect.extent.w = 0;
	m_option.subRect.extent.h = 0;
	m_option.scale.w = 0;
	m_option.scale.h = 0;
	m_option.resizeType = 2;
}

Job_ImageDecode::~Job_ImageDecode()
{
}

void Job_ImageDecode::SetOption(const SaveDataImageDecodeOption &option)
{
	m_option = option;
}

void Job_ImageDecode::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	m_request->state = 1;
	common::SharedPtr<job::JobItem> jobPtr(this);
	PluginJobQueue::EnqueueSlotJob(PluginJobQueue::SLOT_IMAGE_DECODE, jobPtr);
}

void Job_ImageDecode::SetCallback(SaveDataImageDecodeCallback callback, void *userData)
{
	m_callback = callback;
	m_callbackUserData = userData;
}

int Job_ImageDecode::Run()
{
	return DoRun();
}

void Job_ImageDecode::Finish(int result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(PluginJobQueue::SLOT_IMAGE_DECODE);

	if (result != 0 || IsCanceled()) {
		m_request->surface = m_fallbackSurface;
		m_request->state = 3;
	} else {
		m_request->surface = m_decodedSurface;
		m_request->state = 2;
	}

	if (!IsCanceled() && m_targetWidget != NULL) {
		if (m_textureIndex >= 0) {
			intrusive_ptr<graph::Surface> surf(m_request->surface);
			m_targetWidget->SetTexture(surf, m_textureIndex, 0);
		} else {
			intrusive_ptr<graph::Surface> surf(m_request->surface);
			m_targetWidget->SetTexture(surf);
		}
		Timer *timer = new Timer(200.0f);
		m_targetWidget->SetMetaAlpha(1.0f, timer, 0x10003, 0, 0.0f, NULL, NULL);
	}

	if (!IsCanceled() && m_callback != NULL) {
		intrusive_ptr<graph::Surface> surf(m_request->surface);
		m_callback(result, this, surf, m_callbackUserData);
	}
}

bool Job_ImageDecode::IsDecodeCanceled(void *userData)
{
	Job_ImageDecode *self = static_cast<Job_ImageDecode *>(userData);
	return self->IsCanceled();
}

int Job_ImageDecode::DoRun()
{
	const char *path = m_request->path.c_str();
	const void *buf = m_request->buffer;
	SceSize bufSize = m_request->bufferSize;
	bool fromBuf = (buf != NULL && bufSize != 0);

	common::SharedPtr<image::Image> img;
	if (fromBuf) {
		img = image::Image::Open(const_cast<void *>(buf), bufSize, NULL,
			image::ImageFormat_None);
	} else {
		img = image::Image::Open(path, NULL, image::ImageFormat_None, 0, 0);
	}

	if (img.get() == NULL)
		return -1;

	image::ImageExtent ext = img->GetExtent();
	if (ext.w > 960 || ext.h > 544)
		return -1;

	if (IsCanceled())
		return SAVEDATA_DIALOG_ERROR_CANCELLED;

	common::SharedPtr<File> file;
	int32_t openErr = 0;
	if (!fromBuf) {
		file = LocalFile::Open(path, SCE_O_RDONLY, 1, &openErr);
		if (file.get() == NULL)
			return -1;
	}
	if (openErr != 0)
		return openErr;

	image::ImageFormat fmt;
	if (fromBuf)
		fmt = image::Image::DetectFormat(const_cast<void *>(buf), bufSize);
	else
		fmt = image::Image::DetectFormat(file, 0, 0);

	if (fmt != image::ImageFormat_Png)
		return -1;

	if (fromBuf) {
		if (bufSize > 0x1FE000u)
			return -1;
	} else {
		if (file->GetFileSize() > 0x1FE000)
			return -1;
	}

	graph::Surface::LoadOption opt;
	opt.decode_heap = s_config.decodeHeap;
	opt.data_load_heap = s_config.dataLoadHeap;
	opt.cancel = IsDecodeCanceled;
	opt.cancel_userdata = this;

	if (GetSaveDataSdkVersionLevel() >= 5 && m_option.resizeType == 1) {
		opt.scale = m_option.scale;
	}
	opt.sub_rect = m_option.subRect;
	opt.resize_type = (image::ImageResizeType)m_option.resizeType;

	if (IsCanceled())
		return SAVEDATA_DIALOG_ERROR_CANCELLED;

	if (fromBuf) {
		m_decodedSurface = graph::Surface::Load(s_config.surfacePool, const_cast<void *>(buf),
			(int64_t)bufSize, &opt);
	} else {
		m_decodedSurface = graph::Surface::Load(s_config.surfacePool, file, &opt);
	}

	if (m_decodedSurface.get() == NULL)
		return -1;

	m_origWidth = ext.w;
	m_origHeight = ext.h;
	return 0;
}

/* --- SaveDataSlotInfo --- */

void SaveDataSlotInfo::InitFromTargetSlot(const SceAppUtilSaveDataSlot *slot)
{
	sce_paf_memset(&m_vitaEntry, 0, sizeof(m_vitaEntry));
	if (slot != NULL)
		m_vitaEntry.slotId = slot->id;
	else
		m_vitaEntry.slotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
}

void SaveDataSlotInfo::SetSlotParam(const SceAppUtilSaveDataSlotParam *param)
{
	if (param == NULL)
		sce_paf_memset(&m_vitaEntry.slotParam, 0, sizeof(m_vitaEntry.slotParam));
	else
		m_vitaEntry.slotParam = *param;
}

void SaveDataSlotInfo::SetEmptyParam(const SceAppUtilSaveDataSlotEmptyParam *emptyParam)
{
	if (emptyParam == NULL) {
		sce_paf_memset(&m_vitaEntry.emptyParam, 0, sizeof(m_vitaEntry.emptyParam));
		m_emptyParamPtr = NULL;
		return;
	}

	sce_paf_memset(m_emptyTitleBuf, 0, 0xA8u);
	sce_paf_memset(&m_emptyParamCopy, 0, sizeof(m_emptyParamCopy));
	if (emptyParam->title != NULL) {
		sce_paf_strncpy(m_emptyTitleBuf, (const char *)emptyParam->title,
			sizeof(m_emptyTitleBuf));
		m_emptyParamCopy.title = (SceChar8 *)m_emptyTitleBuf;
	}
	if (emptyParam->iconPath != NULL) {
		sce_paf_strncpy(m_emptyIconPathBuf, (const char *)emptyParam->iconPath,
			sizeof(m_emptyIconPathBuf));
		m_emptyParamCopy.iconPath = (SceChar8 *)m_emptyIconPathBuf;
	}
	m_emptyIconBuf = emptyParam->iconBuf;
	m_emptyIconBufSize = emptyParam->iconBufSize;
	m_emptyParamCopy.iconBuf = emptyParam->iconBuf;
	m_emptyParamCopy.iconBufSize = emptyParam->iconBufSize;
	m_emptyParamPtr = &m_emptyParamCopy;
	m_vitaEntry.emptyParam = m_emptyParamCopy;
}

void SaveDataSlotInfo::SetDisplayInfo(const SaveDataSlotDisplayInfo *info)
{
	if (info != NULL) {
		m_displayInfo.slotId = info->slotId;
		m_displayInfo.title = info->title;
		m_displayInfo.subTitle = info->subTitle;
		m_displayInfo.detail = info->detail;
		m_displayInfo.dirName = info->dirName;
		m_displayInfo.iconPath = info->iconPath;
		m_displayInfo.iconBuf = info->iconBuf;
		m_displayInfo.iconBufSize = info->iconBufSize;
		m_displayInfo.status = info->status;
		m_displayInfo.userParam = info->userParam;
		m_displayInfo.modifiedTime = info->modifiedTime;
		m_displayInfo.sizeKiB = info->sizeKiB;
		m_displayInfo.existState = info->existState;
	} else {
		m_displayInfo.slotId = 0;
		m_displayInfo.title.assign((const wchar_t *)NULL, 0);
		m_displayInfo.subTitle.assign((const wchar_t *)NULL, 0);
		m_displayInfo.detail.assign((const wchar_t *)NULL, 0);
		m_displayInfo.dirName.assign((const wchar_t *)NULL, 0);
		m_displayInfo.iconPath.assign((const char *)NULL, 0);
		m_displayInfo.iconBuf = NULL;
		m_displayInfo.iconBufSize = 0;
		m_displayInfo.status = 0;
		m_displayInfo.userParam = 0;
		sce_paf_memset(&m_displayInfo.modifiedTime, 0, sizeof(m_displayInfo.modifiedTime));
		m_displayInfo.sizeKiB = 0;
		m_displayInfo.existState = 0;
	}
}

/* --- Job_GetSaveDataInfo --- */

Job_GetSaveDataInfo::Job_GetSaveDataInfo(SceInt32 mountPointId,
	SceAppUtilSaveDataSlotId slotId,
	const SceAppUtilSaveDataSlotEmptyParam *emptyParam,
	SaveDataInfoJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataInfo", NULL),
	  m_queue(queue),
	  m_unused(0),
	  m_loadState(0),
	  m_callback(callback),
	  m_callbackUserData(userData),
	  m_unusedFlag(0),
	  m_mountPointId(mountPointId),
	  m_slotId(slotId),
	  m_emptyParamPtr(NULL)
{
	if (emptyParam != NULL) {
		sce_paf_memset(m_emptyTitleBuf, 0, 0xA8u);
		sce_paf_memset(&m_emptyParamCopy, 0, sizeof(m_emptyParamCopy));
		if (emptyParam->title != NULL) {
			sce_paf_strncpy(m_emptyTitleBuf, (const char *)emptyParam->title,
				sizeof(m_emptyTitleBuf));
			m_emptyParamCopy.title = (SceChar8 *)m_emptyTitleBuf;
		}
		if (emptyParam->iconPath != NULL) {
			sce_paf_strncpy(m_emptyIconPathBuf, (const char *)emptyParam->iconPath,
				sizeof(m_emptyIconPathBuf));
			m_emptyParamCopy.iconPath = (SceChar8 *)m_emptyIconPathBuf;
		}
		m_emptyIconBuf = emptyParam->iconBuf;
		m_emptyIconBufSize = emptyParam->iconBufSize;
		m_emptyParamCopy.iconBuf = emptyParam->iconBuf;
		m_emptyParamCopy.iconBufSize = emptyParam->iconBufSize;
		m_emptyParamPtr = &m_emptyParamCopy;
	}
}

Job_GetSaveDataInfo::~Job_GetSaveDataInfo()
{
}

void Job_GetSaveDataInfo::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	m_loadState = 1;
	common::SharedPtr<job::JobItem> jobPtr(this);
	PluginJobQueue::EnqueueSlotJob(PluginJobQueue::SLOT_GET_SAVEDATA_INFO, jobPtr);
}

SceInt32 Job_GetSaveDataInfo::CopyResultToSlotInfo(
	common::SharedPtr<SaveDataSlotInfo> &outInfo)
{
	SaveDataSlotDisplayInfo displayInfo;
	SceInt32 ret = 0;
	if (outInfo.get() != NULL) {
		outInfo->m_loadState = m_loadState;
		outInfo->SetSlotParam(&m_slotParam);
		outInfo->m_vitaEntry.existState = m_existState;
		outInfo->SetEmptyParam(m_emptyParamPtr);
		ret = ConvertVitaSlotEntryToDisplayInfo(&outInfo->m_vitaEntry, &displayInfo);
		if (ret >= 0)
			outInfo->SetDisplayInfo(&displayInfo);
	}
	return ret;
}

int Job_GetSaveDataInfo::Run()
{
	return DoRun();
}

void Job_GetSaveDataInfo::Finish(int result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(PluginJobQueue::SLOT_GET_SAVEDATA_INFO);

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

int Job_GetSaveDataInfo::DoRun()
{
	if (m_unusedFlag != 0)
		return -22;

	sce_paf_memset(&m_slotParam, 0, sizeof(m_slotParam));
	if (GetVitaSlotParamFromAppMgr(m_slotId, &m_slotParam, m_mountPointId) != 0) {
		sce_paf_memset(&m_slotParam, 0, sizeof(m_slotParam));
		m_existState = (m_emptyParamPtr != NULL) ? 2 : 0;
	} else {
		m_existState = 1;
	}
	return 0;
}

/* --- SaveDataSlotList --- */

void SaveDataSlotList::SetVitaFocus(SceSaveDataDialogFocusPos focusPos,
	SceAppUtilSaveDataSlotId focusId)
{
	m_focusPos = focusPos;
	m_focusSlotId = focusId;
	m_focusDirName.assign((const char *)NULL, 0);
}

void SaveDataSlotList::SetPspFocus(SceSaveDataDialogFocusPos focusPos, const char *focusDirName)
{
	m_focusPos = focusPos;
	m_focusSlotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	size_t len = (focusDirName != NULL) ? sce_paf_strlen(focusDirName) : 0;
	m_focusDirName.assign(focusDirName, len);
}

SceUInt32 SaveDataSlotList::FindPspFocusIndex(void)
{
	SceDateTime bestTime;
	if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST)
		sce_paf_memset(&bestTime, 0, sizeof(bestTime));
	else if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST)
		sce_paf_memset(&bestTime, 0xFF, sizeof(bestTime));

	SceUInt32 result = 0;
	for (SceUInt32 i = 0; i < m_validCount; ++i) {
		switch (m_focusPos) {
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_LISTTAIL:
			return m_validCount - 1;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAHEAD:
			if (m_pspEntries[i].existState == 1)
				return i;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATATAIL:
			if (m_pspEntries[i].existState == 1)
				result = i;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST:
			if (m_pspEntries[i].existState == 1 &&
			    CompareSaveDataDateTime(&m_pspEntries[i].meta.modifiedTime, &bestTime) > 0) {
				bestTime = m_pspEntries[i].meta.modifiedTime;
				result = i;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST:
			if (m_pspEntries[i].existState == 1 &&
			    CompareSaveDataDateTime(&m_pspEntries[i].meta.modifiedTime, &bestTime) < 0) {
				bestTime = m_pspEntries[i].meta.modifiedTime;
				result = i;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_ID:
			if (sce_paf_strncmp(m_focusDirName.c_str(),
					    m_pspEntries[i].meta.dirName, 32) == 0)
				return i;
			break;
		default:
			return result;
		}
	}
	return result;
}

SceUInt32 SaveDataSlotList::FindFocusIndex(void)
{
	if (m_isPsp == 1)
		return FindPspFocusIndex();

	SceDateTime bestTime;
	if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST)
		sce_paf_memset(&bestTime, 0, sizeof(bestTime));
	else if (m_focusPos == SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST)
		sce_paf_memset(&bestTime, 0xFF, sizeof(bestTime));

	SceUInt32 result = 0;
	for (SceUInt32 i = 0; i < m_validCount; ++i) {
		switch (m_focusPos) {
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_LISTTAIL:
			return m_validCount - 1;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_EMPTYHEAD:
			if (m_vitaEntries[i].existState == 2)
				return i;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_EMPTYTAIL:
			if (m_vitaEntries[i].existState == 2)
				result = i;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAHEAD:
			if (m_vitaEntries[i].existState == 1)
				return i;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATATAIL:
			if (m_vitaEntries[i].existState == 1)
				result = i;
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATALATEST:
			if (m_vitaEntries[i].existState == 1 &&
			    CompareSaveDataDateTime(&m_vitaEntries[i].slotParam.modifiedTime,
						    &bestTime) > 0) {
				bestTime = m_vitaEntries[i].slotParam.modifiedTime;
				result = i;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_DATAOLDEST:
			if (m_vitaEntries[i].existState == 1 &&
			    CompareSaveDataDateTime(&m_vitaEntries[i].slotParam.modifiedTime,
						    &bestTime) < 0) {
				bestTime = m_vitaEntries[i].slotParam.modifiedTime;
				result = i;
			}
			break;
		case SCE_SAVEDATA_DIALOG_FOCUS_POS_ID:
			if (m_focusSlotId == m_vitaEntries[i].slotId)
				return i;
			break;
		default:
			return result;
		}
	}
	return result;
}

SceInt32 SaveDataSlotList::SetVitaSlotParam(SceUInt32 index,
	const SceAppUtilSaveDataSlotParam *param)
{
	if (m_isPsp != 0 || index >= m_validCount)
		return -1;
	if (param != NULL)
		m_vitaEntries[index].slotParam = *param;
	else
		sce_paf_memset(&m_vitaEntries[index].slotParam, 0,
			sizeof(m_vitaEntries[index].slotParam));
	return 0;
}

void SaveDataSlotList::SetSlotConfig(const SceSaveDataDialogSlotConfigParam *config)
{
	ParseSubDirConfig(config, &m_srcSubDir, &m_dstSubDir);
	ParseMountPointConfig(config, &m_mountPointId);
}

SaveDataVitaSlotEntry *SaveDataSlotList::GetVitaEntry(SceUInt32 index)
{
	if (m_isPsp != 0 || index >= m_validCount)
		return NULL;
	return &m_vitaEntries[index];
}

SceInt32 SaveDataSlotList::SetVitaExistState(SceUInt32 index, SceInt32 existState)
{
	if (index >= m_validCount || m_isPsp != 0)
		return -1;
	m_vitaEntries[index].existState = existState;
	return 0;
}

const SceAppUtilSaveDataSlotEmptyParam *SaveDataSlotList::GetInputEmptyParam(SceUInt32 index)
{
	if (index >= m_inputCount)
		return NULL;
	return m_inputVitaSlots[index].emptyParam;
}

SceUInt32 SaveDataSlotList::AppendEntryId(SceInt32 id)
{
	SceUInt32 idx = m_validCount;
	m_validCount = idx + 1;
	if (m_isPsp == 1)
		m_pspEntries[idx].index = (SceUInt32)id;
	else
		m_vitaEntries[idx].slotId = (SceAppUtilSaveDataSlotId)id;
	return m_validCount;
}

SceUInt32 SaveDataSlotList::RemoveEntryAt(SceUInt32 index)
{
	if (m_validCount == 0 || index >= m_validCount)
		return m_validCount;

	if (m_isPsp == 1) {
		sce_paf_memset(&m_pspEntries[index], 0, sizeof(SaveDataPspSlotEntry));
	} else {
		sce_paf_memset(&m_vitaEntries[index], 0, sizeof(SaveDataVitaSlotEntry));
		for (SceUInt32 next = index + 1; next < m_validCount; ++next) {
			sce_paf_memcpy(&m_vitaEntries[next - 1], &m_vitaEntries[next],
				sizeof(SaveDataVitaSlotEntry));
		}
	}
	--m_validCount;
	return m_validCount;
}

SceInt32 SaveDataSlotList::FindEntryById(SceInt32 id)
{
	for (SceUInt32 i = 0; i < m_validCount; ++i) {
		if (m_isPsp == 1) {
			if (m_pspEntries[i].index == (SceUInt32)id)
				return (SceInt32)i;
		} else {
			if (m_vitaEntries[i].slotId == (SceAppUtilSaveDataSlotId)id)
				return (SceInt32)i;
		}
	}
	return -1;
}

const char *SaveDataSlotList::GetInputPspDirName(SceUInt32 index)
{
	if (m_isPsp == 1 && index < m_inputCount)
		return (const char *)m_inputPspDirs[index].data;
	return NULL;
}

SceInt32 SaveDataSlotList::SetPspEntry(SceUInt32 index, SceInt32 existState,
	const SaveDataPspMetadata *meta)
{
	if (index >= m_validCount || m_isPsp != 1)
		return -1;
	m_pspEntries[index].index = index;
	m_pspEntries[index].existState = existState;
	if (meta != NULL)
		m_pspEntries[index].meta = *meta;
	else
		sceClibMemset(&m_pspEntries[index].meta, 0, sizeof(SaveDataPspMetadata));
	return 0;
}

SaveDataPspSlotEntry *SaveDataSlotList::GetPspEntry(SceUInt32 index)
{
	if (m_isPsp == 1 && index < m_validCount)
		return &m_pspEntries[index];
	return NULL;
}

/* --- Job_GetSaveDataList --- */

Job_GetSaveDataList::Job_GetSaveDataList(SceInt32 mountPointId,
	const common::SharedPtr<SaveDataSlotList> &list,
	SaveDataListJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataList", NULL),
	  m_queue(queue),
	  m_list(list),
	  m_callback(callback),
	  m_callbackUserData(userData),
	  m_mountPointId(mountPointId)
{
}

Job_GetSaveDataList::~Job_GetSaveDataList()
{
}

void Job_GetSaveDataList::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	m_list->m_loadState = 1;
	common::SharedPtr<job::JobItem> jobPtr(this);
	PluginJobQueue::EnqueueSlotJob(PluginJobQueue::SLOT_GET_SAVEDATA_LIST, jobPtr);
}

int Job_GetSaveDataList::Run()
{
	return DoRun();
}

void Job_GetSaveDataList::Finish(int result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(PluginJobQueue::SLOT_GET_SAVEDATA_LIST);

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

int Job_GetSaveDataList::DoRun()
{
	char mountPoint[16];
	if (m_mountPointId == 1)
		sceClibMemcpy_safe(mountPoint, "savedata1:", sizeof(mountPoint));
	else
		sceClibMemcpy_safe(mountPoint, "savedata0:", sizeof(mountPoint));

	AppmgrSaveDataSlotFileInfo fileInfo;
	sceClibMemset(&fileInfo, 0, sizeof(fileInfo));

	SceAppUtilSaveDataSlotParam slotParam;
	SceAppMgrSaveDataSlotParam rawParam;

	if (sceAppMgrSaveDataSlotFileOpen(mountPoint, &fileInfo) == 0) {
		SceUInt32 count = m_list->m_inputCount;
		for (SceUInt32 i = 0; i < count; ++i) {
			if (IsCanceled()) {
				sceAppMgrSaveDataSlotFileClose(mountPoint);
				return SAVEDATA_DIALOG_ERROR_CANCELLED;
			}
			const SceAppUtilSaveDataSlot *inputSlot =
				(i < m_list->m_inputCount) ? &m_list->m_inputVitaSlots[i] : NULL;
			if (ValidateTargetSlot(inputSlot) != 0) {
				PrintSaveDataParamError();
				sceAppMgrSaveDataSlotFileClose(mountPoint);
				return SAVEDATA_DIALOG_ERROR_PARAM;
			}

			SceAppUtilSaveDataSlotId slotId =
				(i < m_list->m_inputCount) ? m_list->m_inputVitaSlots[i].id
							   : SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
			SceUInt8 occupied = (i < m_list->m_inputCount) ? fileInfo.occupied[slotId] : 0;
			if (occupied == 1) {
				sce_paf_memset(&slotParam, 0, sizeof(slotParam));
				sce_paf_memset(&rawParam, 0, sizeof(rawParam));
				if (sceAppMgrSaveDataSlotFileGetParam(slotId, &rawParam) != 0)
					continue;
				sce_paf_memcpy(&slotParam, &rawParam, sizeof(slotParam));

				SceUInt32 outIdx = m_list->m_validCount;
				m_list->AppendEntryId((SceInt32)slotId);
				m_list->SetVitaExistState(outIdx, 1);
				m_list->SetVitaSlotParam(outIdx, &slotParam);
				const SceAppUtilSaveDataSlotEmptyParam *emptyParam =
					m_list->GetInputEmptyParam(i);
				SaveDataVitaSlotEntry *entry = m_list->GetVitaEntry(outIdx);
				if (entry != NULL) {
					if (emptyParam != NULL)
						entry->emptyParam = *emptyParam;
					else
						sce_paf_memset(&entry->emptyParam, 0,
							sizeof(entry->emptyParam));
				}
			} else if (i < m_list->m_inputCount &&
				   m_list->m_inputVitaSlots[i].emptyParam != NULL) {
				SceUInt32 outIdx = m_list->m_validCount;
				m_list->AppendEntryId((SceInt32)slotId);
				m_list->SetVitaExistState(outIdx, 2);
				m_list->SetVitaSlotParam(outIdx, NULL);
				const SceAppUtilSaveDataSlotEmptyParam *emptyParam =
					m_list->GetInputEmptyParam(i);
				SaveDataVitaSlotEntry *entry = m_list->GetVitaEntry(outIdx);
				if (entry != NULL) {
					if (emptyParam != NULL)
						entry->emptyParam = *emptyParam;
					else
						sce_paf_memset(&entry->emptyParam, 0,
							sizeof(entry->emptyParam));
				}
			}
		}
		sceAppMgrSaveDataSlotFileClose(mountPoint);
		return 0;
	}

	/* Fallback: query each slot individually via sceAppMgrSaveDataSlotGetParam */
	for (SceUInt32 i = 0; i < m_list->m_inputCount; ++i) {
		if (IsCanceled())
			return SAVEDATA_DIALOG_ERROR_CANCELLED;

		sce_paf_memset(&slotParam, 0, sizeof(slotParam));
		const SceAppUtilSaveDataSlot *inputSlot =
			(i < m_list->m_inputCount) ? &m_list->m_inputVitaSlots[i] : NULL;
		if (ValidateTargetSlot(inputSlot) != 0) {
			PrintSaveDataParamError();
			return SAVEDATA_DIALOG_ERROR_PARAM;
		}

		SceAppUtilSaveDataSlotId slotId =
			(i < m_list->m_inputCount) ? m_list->m_inputVitaSlots[i].id
						   : SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
		if (GetVitaSlotParamFromAppMgr(slotId, &slotParam, m_list->m_mountPointId) == 0) {
			SceUInt32 outIdx = m_list->m_validCount;
			m_list->AppendEntryId((SceInt32)slotId);
			m_list->SetVitaExistState(outIdx, 1);
			m_list->SetVitaSlotParam(outIdx, &slotParam);
			const SceAppUtilSaveDataSlotEmptyParam *emptyParam =
				m_list->GetInputEmptyParam(i);
			SaveDataVitaSlotEntry *entry = m_list->GetVitaEntry(outIdx);
			if (entry != NULL) {
				if (emptyParam != NULL)
					entry->emptyParam = *emptyParam;
				else
					sce_paf_memset(&entry->emptyParam, 0,
						sizeof(entry->emptyParam));
			}
		} else if (i < m_list->m_inputCount &&
			   m_list->m_inputVitaSlots[i].emptyParam != NULL) {
			SceUInt32 outIdx = m_list->m_validCount;
			m_list->AppendEntryId((SceInt32)slotId);
			m_list->SetVitaExistState(outIdx, 2);
			m_list->SetVitaSlotParam(outIdx, NULL);
			const SceAppUtilSaveDataSlotEmptyParam *emptyParam =
				m_list->GetInputEmptyParam(i);
			SaveDataVitaSlotEntry *entry = m_list->GetVitaEntry(outIdx);
			if (entry != NULL) {
				if (emptyParam != NULL)
					entry->emptyParam = *emptyParam;
				else
					sce_paf_memset(&entry->emptyParam, 0,
						sizeof(entry->emptyParam));
			}
		}
	}

	return 0;
}

/* --- Job_GetSaveDataSlotParam --- */

Job_GetSaveDataSlotParam::Job_GetSaveDataSlotParam(SceInt32 mountPointId,
	SceAppUtilSaveDataSlotId slotId,
	SaveDataSlotParamJobCallback callback, void *userData,
	PluginJobQueue *queue)
	: job::JobItem("Job_GetSaveDataSlotParam", NULL),
	  m_queue(queue),
	  m_mountPointId(mountPointId),
	  m_slotId(slotId),
	  m_callback(callback),
	  m_callbackUserData(userData)
{
	sce_paf_memset(&m_slotParam, 0, sizeof(m_slotParam));
}

Job_GetSaveDataSlotParam::~Job_GetSaveDataSlotParam()
{
}

void Job_GetSaveDataSlotParam::Enqueue(void)
{
	if (m_queue == NULL)
		return;
	common::SharedPtr<job::JobItem> jobPtr(this);
	PluginJobQueue::EnqueueSlotJob(PluginJobQueue::SLOT_GET_SAVEDATA_SLOT_PARAM, jobPtr);
}

int Job_GetSaveDataSlotParam::Run()
{
	return DoRun();
}

void Job_GetSaveDataSlotParam::Finish(int result)
{
	if (!IsCanceled())
		PluginJobQueue::ClearSlotJob(PluginJobQueue::SLOT_GET_SAVEDATA_SLOT_PARAM);

	if (m_callback != NULL) {
		if (IsCanceled())
			result = 1;
		m_callback(result, this, m_callbackUserData);
	}
}

int Job_GetSaveDataSlotParam::DoRun()
{
	SceInt32 ret = GetVitaSlotParamFromAppMgr(m_slotId, &m_slotParam, m_mountPointId);
	if (ret != 0)
		sce_paf_memset(&m_slotParam, 0, sizeof(m_slotParam));
	return ret;
}
