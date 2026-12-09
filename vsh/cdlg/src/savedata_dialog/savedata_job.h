/*
 * SceSaveDataDialogPlugin: background job queue, slot models, and save-data I/O jobs.
 */
#ifndef SAVEDATA_JOB_H
#define SAVEDATA_JOB_H

#include <scetypes.h>
#include <apputil.h>
#include <apputil/apputil_psp.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <std/string>
#include <std/memory>
#include <common/shared_ptr.h>
#include <graphics/surface/surface.h>
#include <image/image_region.h>
#include <job/job.h>
#include <widget/core/widget.h>
#include <appmgr/appmgr_savedata.h>
#include "savedata_dialog_plugin.h"

struct PluginJobQueueConfig {
	PluginJobQueueConfig()
		: surfacePool(NULL)
		, decodeHeap(NULL)
		, dataLoadHeap(NULL)
		, reserved(NULL)
		, jobQueue(NULL)
	{
	}

	paf::graph::SurfacePool *surfacePool;
	paf::memory::HeapAllocator *decodeHeap;
	paf::memory::HeapAllocator *dataLoadHeap;
	void *reserved;
	paf::job::JobQueue *jobQueue;
};

/*
 * Singleton job queue coordinating image-decode and save-data enumeration jobs.
 */
class PluginJobQueue {
public:
	enum SlotIndex {
		SLOT_IMAGE_DECODE = 0,
		SLOT_GET_SAVEDATA_INFO = 1,
		SLOT_GET_SAVEDATA_LIST = 2,
		SLOT_GET_SAVEDATA_SLOT_PARAM = 3,
		SLOT_GET_PSP_INFO = 4,
		SLOT_GET_PSP_INFO_LIST = 5,
		SLOT_COUNT = 6
	};

	static void Initialize(const PluginJobQueueConfig *config);
	static void CancelAllJobs(void);
	static void Finalize(void);
	static PluginJobQueue *Instance(void);

	static void EnqueueSlotJob(SceInt32 slotIndex,
		paf::common::SharedPtr<paf::job::JobItem> &job);
	static void ClearSlotJob(SceInt32 slotIndex);
	static void CancelSlotJob(SceInt32 slotIndex);

	virtual ~PluginJobQueue();

private:
	PluginJobQueue() {}
};

/*
 * Image decode target model (40 bytes).
 */
class SaveDataImageRequest {
public:
	SaveDataImageRequest()
		: path(), width(0), height(0), surface(), buffer(NULL), bufferSize(0), state(0)
	{
	}

	virtual ~SaveDataImageRequest() {}

	paf::string path;
	SceInt32 width;
	SceInt32 height;
	paf::intrusive_ptr<paf::graph::Surface> surface;
	const void *buffer;
	SceSize bufferSize;
	SceInt32 state;
};

/*
 * Decode crop/scale options (28 bytes).
 */
struct SaveDataImageDecodeOption {
	paf::image::ImageRect subRect;
	paf::image::ImageExtent scale;
	SceInt32 resizeType;
};

class Job_ImageDecode;

typedef void (*SaveDataImageDecodeCallback)(SceInt32 result,
	Job_ImageDecode *job,
	paf::intrusive_ptr<paf::graph::Surface> surface,
	void *userData);

/*
 * Asynchronous PNG icon decoder job (100 bytes).
 */
class Job_ImageDecode : public paf::job::JobItem {
public:
	Job_ImageDecode(const paf::common::SharedPtr<SaveDataImageRequest> &request,
		paf::ui::Widget *targetWidget, SceInt32 partIndex,
		const paf::intrusive_ptr<paf::graph::Surface> &fallbackSurface,
		PluginJobQueue *queue);
	virtual ~Job_ImageDecode();

	void SetOption(const SaveDataImageDecodeOption &option);
	void Enqueue(void);
	void SetCallback(SaveDataImageDecodeCallback callback, void *userData);

	virtual int Run();
	virtual void Finish(int result);
	virtual int DoRun();

	static bool IsDecodeCanceled(void *userData);

private:
	PluginJobQueue *m_queue;
	paf::common::SharedPtr<SaveDataImageRequest> m_request;
	paf::intrusive_ptr<paf::graph::Surface> m_fallbackSurface;
	SaveDataImageDecodeOption m_option;
	paf::intrusive_ptr<paf::graph::Surface> m_decodedSurface;
	SceInt32 m_origWidth;
	SceInt32 m_origHeight;
	SaveDataImageDecodeCallback m_callback;
	void *m_callbackUserData;
	paf::ui::Widget *m_targetWidget;
	SceInt32 m_textureIndex;
};

/*
 * Raw Vita slot entry stored in SaveDataSlotInfo and SaveDataSlotList (900 bytes, 0x384).
 */
struct SaveDataVitaSlotEntry {
	SceAppUtilSaveDataSlotId slotId;
	SceInt32 existState;
	SceAppUtilSaveDataSlotParam slotParam;
	SceAppUtilSaveDataSlotEmptyParam emptyParam;
};

/*
 * Raw PSP metadata built from PARAM.SFO + directory stat (444 bytes, 0x1BC).
 */
struct SaveDataPspMetadata {
	SceInt32 existFlag;
	char title[128];
	char subTitle[128];
	char dirName[32];
	char iconPath[128];
	SceInt32 parentalLev;
	SceUInt32 sizeKiB;
	SceDateTime modifiedTime;
};

/*
 * Raw PSP stat info read from directory/PARAM.SFO/ICON0.PNG (152 bytes, 0x98).
 */
struct SaveDataPspStatInfo {
	SceInt32 existFlag;
	SceUInt32 sizeKiB;
	SceDateTime modifiedTime;
	char iconPath[128];
};

/*
 * Raw PSP slot entry stored in SaveDataSlotList (452 bytes, 0x1C4).
 */
struct SaveDataPspSlotEntry {
	SceUInt32 index;
	SceInt32 existState;
	SaveDataPspMetadata meta;
};

/*
 * Single save-data slot view model (1260 bytes, 0x4EC).
 */
class SaveDataSlotInfo {
public:
	SaveDataSlotInfo(const SceAppUtilSaveDataSlot *slot)
		: m_unusedPath(),
		  m_displayInfo(),
		  m_pspDirName(),
		  m_loadState(0)
	{
		InitFromTargetSlot(slot);
		m_pspDirName.assign((const char *)NULL, 0);
	}

	SaveDataSlotInfo(const char *pspDirName)
		: m_unusedPath(),
		  m_displayInfo(),
		  m_pspDirName(),
		  m_loadState(0)
	{
		size_t len = (pspDirName != NULL) ? sce_paf_strlen(pspDirName) : 0;
		m_pspDirName.assign(pspDirName, len);
		sce_paf_memset(&m_vitaEntry, 0, sizeof(m_vitaEntry));
		m_vitaEntry.slotId = SCE_APPUTIL_SAVEDATA_SLOT_ID_INVALID;
	}

	virtual ~SaveDataSlotInfo() {}

	void InitFromTargetSlot(const SceAppUtilSaveDataSlot *slot);
	void SetSlotParam(const SceAppUtilSaveDataSlotParam *param);
	void SetEmptyParam(const SceAppUtilSaveDataSlotEmptyParam *emptyParam);
	void SetDisplayInfo(const SaveDataSlotDisplayInfo *info);

	SceAppUtilSaveDataSlotEmptyParam *m_emptyParamPtr;
	SceAppUtilSaveDataSlotEmptyParam m_emptyParamCopy;
	char m_emptyTitleBuf[64];
	char m_emptyIconPathBuf[64];
	void *m_emptyIconBuf;
	SceSize m_emptyIconBufSize;
	char m_emptyReserved[32];
	SaveDataVitaSlotEntry m_vitaEntry;
	paf::string m_unusedPath;
	SceInt32 m_unusedFlag;
	SaveDataSlotDisplayInfo m_displayInfo;
	paf::string m_pspDirName;
	SceInt32 m_loadState;
};

class Job_GetSaveDataInfo;

typedef void (*SaveDataInfoJobCallback)(SceInt32 result,
	Job_GetSaveDataInfo *job, void *userData);

/*
 * Asynchronous Vita single-slot query job (1128 bytes, 0x468).
 */
class Job_GetSaveDataInfo : public paf::job::JobItem {
public:
	Job_GetSaveDataInfo(SceInt32 mountPointId, SceAppUtilSaveDataSlotId slotId,
		const SceAppUtilSaveDataSlotEmptyParam *emptyParam,
		SaveDataInfoJobCallback callback, void *userData,
		PluginJobQueue *queue);
	virtual ~Job_GetSaveDataInfo();

	void Enqueue(void);
	SceInt32 CopyResultToSlotInfo(paf::common::SharedPtr<SaveDataSlotInfo> &outInfo);

	virtual int Run();
	virtual void Finish(int result);
	virtual int DoRun();

	PluginJobQueue *m_queue;
	SceInt32 m_unused;
	SceInt32 m_loadState;
	SaveDataInfoJobCallback m_callback;
	void *m_callbackUserData;
	SceInt32 m_unusedFlag;
	SceInt32 m_mountPointId;
	SceAppUtilSaveDataSlotId m_slotId;
	SceAppUtilSaveDataSlotEmptyParam *m_emptyParamPtr;
	SceAppUtilSaveDataSlotEmptyParam m_emptyParamCopy;
	char m_emptyTitleBuf[64];
	char m_emptyIconPathBuf[64];
	void *m_emptyIconBuf;
	SceSize m_emptyIconBufSize;
	char m_emptyReserved[32];
	SceAppUtilSaveDataSlotParam m_slotParam;
	SceInt32 m_existState;
};

/*
 * Collection of Vita or PSP save-data slots (84 bytes, 0x54).
 */
class SaveDataSlotList {
public:
	SaveDataSlotList(const SceSaveDataDialogListParam *listParam)
		: m_inputCount(listParam->slotListSize),
		  m_inputVitaSlots(listParam->slotList),
		  m_inputPspDirs(NULL),
		  m_validCount(0),
		  m_vitaEntries(NULL),
		  m_pspEntries(NULL),
		  m_focusDirName(),
		  m_itemStyle(listParam->itemStyle),
		  m_srcSubDir(""),
		  m_dstSubDir(""),
		  m_mountPointId(0),
		  m_isPsp(0),
		  m_loadState(0)
	{
		SceSize bytes = sizeof(SaveDataVitaSlotEntry) * m_inputCount;
		m_vitaEntries = static_cast<SaveDataVitaSlotEntry *>(sce_paf_malloc(bytes));
		sce_paf_memset(m_vitaEntries, 0, bytes);
	}

	SaveDataSlotList(const ScePspSaveDataDialogListParam *pspListParam)
		: m_inputCount(pspListParam->dirNameListSize),
		  m_inputVitaSlots(NULL),
		  m_inputPspDirs(pspListParam->targetDirNameList),
		  m_validCount(0),
		  m_vitaEntries(NULL),
		  m_pspEntries(NULL),
		  m_focusDirName(),
		  m_itemStyle(pspListParam->itemStyle),
		  m_srcSubDir(""),
		  m_dstSubDir(""),
		  m_mountPointId(0),
		  m_isPsp(1),
		  m_loadState(0)
	{
		SceSize bytes = sizeof(SaveDataPspSlotEntry) * m_inputCount;
		m_pspEntries = static_cast<SaveDataPspSlotEntry *>(sce_paf_malloc(bytes));
		sce_paf_memset(m_pspEntries, 0, bytes);
	}

	~SaveDataSlotList()
	{
		if (m_vitaEntries != NULL)
			sce_paf_free(m_vitaEntries);
		if (m_pspEntries != NULL)
			sce_paf_free(m_pspEntries);
	}

	void SetVitaFocus(SceSaveDataDialogFocusPos focusPos, SceAppUtilSaveDataSlotId focusId);
	void SetPspFocus(SceSaveDataDialogFocusPos focusPos, const char *focusDirName);
	SceUInt32 FindPspFocusIndex(void);
	SceUInt32 FindFocusIndex(void);
	SceInt32 SetVitaSlotParam(SceUInt32 index, const SceAppUtilSaveDataSlotParam *param);
	void SetSlotConfig(const SceSaveDataDialogSlotConfigParam *config);
	SaveDataVitaSlotEntry *GetVitaEntry(SceUInt32 index);
	SceInt32 SetVitaExistState(SceUInt32 index, SceInt32 existState);
	const SceAppUtilSaveDataSlotEmptyParam *GetInputEmptyParam(SceUInt32 index);
	SceUInt32 AppendEntryId(SceInt32 id);
	SceUInt32 RemoveEntryAt(SceUInt32 index);
	SceInt32 FindEntryById(SceInt32 id);
	const char *GetInputPspDirName(SceUInt32 index);
	SceInt32 SetPspEntry(SceUInt32 index, SceInt32 existState, const SaveDataPspMetadata *meta);
	SaveDataPspSlotEntry *GetPspEntry(SceUInt32 index);

	SceUInt32 m_inputCount;
	const SceAppUtilSaveDataSlot *m_inputVitaSlots;
	const SceAppUtilPspSaveDataDirName *m_inputPspDirs;
	SceUInt32 m_validCount;
	SaveDataVitaSlotEntry *m_vitaEntries;
	SaveDataPspSlotEntry *m_pspEntries;
	SceSaveDataDialogFocusPos m_focusPos;
	SceAppUtilSaveDataSlotId m_focusSlotId;
	paf::string m_focusDirName;
	SceInt32 m_itemStyle;
	paf::string m_srcSubDir;
	paf::string m_dstSubDir;
	SceInt32 m_mountPointId;
	SceInt32 m_isPsp;
	SceInt32 m_loadState;
};

typedef void (*SaveDataListJobCallback)(SceInt32 result,
	paf::common::SharedPtr<SaveDataSlotList> list, void *userData);

/*
 * Asynchronous Vita slot-list enumeration job (52 bytes, 0x34).
 */
class Job_GetSaveDataList : public paf::job::JobItem {
public:
	Job_GetSaveDataList(SceInt32 mountPointId,
		const paf::common::SharedPtr<SaveDataSlotList> &list,
		SaveDataListJobCallback callback, void *userData,
		PluginJobQueue *queue);
	virtual ~Job_GetSaveDataList();

	void Enqueue(void);

	virtual int Run();
	virtual void Finish(int result);
	virtual int DoRun();

private:
	PluginJobQueue *m_queue;
	paf::common::SharedPtr<SaveDataSlotList> m_list;
	SaveDataListJobCallback m_callback;
	void *m_callbackUserData;
	SceInt32 m_mountPointId;
};

class Job_GetSaveDataSlotParam;

typedef void (*SaveDataSlotParamJobCallback)(SceInt32 result,
	Job_GetSaveDataSlotParam *job, void *userData);

/*
 * Asynchronous single-slot parameter refresh job (892 bytes, 0x37C).
 */
class Job_GetSaveDataSlotParam : public paf::job::JobItem {
public:
	Job_GetSaveDataSlotParam(SceInt32 mountPointId, SceAppUtilSaveDataSlotId slotId,
		SaveDataSlotParamJobCallback callback, void *userData,
		PluginJobQueue *queue);
	virtual ~Job_GetSaveDataSlotParam();

	void Enqueue(void);

	virtual int Run();
	virtual void Finish(int result);
	virtual int DoRun();

	PluginJobQueue *m_queue;
	SceInt32 m_mountPointId;
	SceAppUtilSaveDataSlotId m_slotId;
	SceAppUtilSaveDataSlotParam m_slotParam;
	SaveDataSlotParamJobCallback m_callback;
	void *m_callbackUserData;
};

class Job_GetSaveDataPspInfo;

typedef void (*SaveDataPspInfoJobCallback)(SceInt32 result,
	Job_GetSaveDataPspInfo *job, void *userData);

/*
 * Asynchronous PSP single-slot query job (1556 bytes, 0x614).
 */
class Job_GetSaveDataPspInfo : public paf::job::JobItem {
public:
	Job_GetSaveDataPspInfo(const char *mountRoot, const char *dirName,
		SceInt32 queryFlags, SaveDataPspInfoJobCallback callback,
		void *userData, PluginJobQueue *queue);
	virtual ~Job_GetSaveDataPspInfo();

	void Enqueue(void);
	SceInt32 CopyResultToSlotInfo(paf::common::SharedPtr<SaveDataSlotInfo> &outInfo);

	virtual int Run();
	virtual void Finish(int result);
	virtual int DoRun();

	PluginJobQueue *m_queue;
	SceInt32 m_unused;
	SceInt32 m_loadState;
	SaveDataPspInfoJobCallback m_callback;
	void *m_callbackUserData;
	SceInt32 m_unusedFlag;
	SceInt32 m_existState;
	paf::string m_dirName;
	char m_mountRoot[16];
	SceInt32 m_queryFlags;
	SceAppUtilPspSaveDataParamSfo m_paramSfo;
	SaveDataPspStatInfo m_statInfo;
};

/*
 * Asynchronous PSP slot-list enumeration job (64 bytes, 0x40).
 */
class Job_GetSaveDataPspInfoList : public paf::job::JobItem {
public:
	Job_GetSaveDataPspInfoList(const paf::common::SharedPtr<SaveDataSlotList> &list,
		const char *mountRoot, SaveDataListJobCallback callback,
		void *userData, PluginJobQueue *queue);
	virtual ~Job_GetSaveDataPspInfoList();

	void Enqueue(void);

	virtual int Run();
	virtual void Finish(int result);
	virtual int DoRun();

private:
	PluginJobQueue *m_queue;
	paf::common::SharedPtr<SaveDataSlotList> m_list;
	char m_mountRoot[16];
	SaveDataListJobCallback m_callback;
	void *m_callbackUserData;
};

/* Utility functions (savedata_util.cpp & savedata_psp_job.cpp) */
void DumpSaveDataSlotDisplayInfo(const SaveDataSlotDisplayInfo *info);
void DumpSaveDataVitaSlotEntry(const SaveDataVitaSlotEntry *entry);
SceInt32 ConvertVitaSlotEntryToDisplayInfo(const SaveDataVitaSlotEntry *entry,
	SaveDataSlotDisplayInfo *outInfo);
const char *GetVitaSlotTitlePtr(const SaveDataVitaSlotEntry *entry);
void FormatModifiedTimeAndSize(paf::wstring *outText, const SceDateTime *dateTime,
	SceUInt32 sizeKiB);
SceInt32 CompareSaveDataDateTime(const SceDateTime *lhs, const SceDateTime *rhs);
bool IsMemoryCardMediaType(const char *drive);
SceInt32 GetVitaSlotParamFromAppMgr(SceAppUtilSaveDataSlotId slotId,
	SceAppUtilSaveDataSlotParam *outParam, SceInt32 mountPointId);
void ParseMountPointConfig(const SceSaveDataDialogSlotConfigParam *config,
	SceInt32 *outMountPointId);
void ParseSubDirConfig(const SceSaveDataDialogSlotConfigParam *config,
	paf::string *outSrcSubDir, paf::string *outDstSubDir);
void RewriteSaveDataIconPath(const paf::string *srcSubDir, const paf::string *dstSubDir,
	SceInt32 mountPointId, const char *iconPath, paf::string *outPath);
SceInt32 ConvertPspSlotEntryToDisplayInfo(const SaveDataPspSlotEntry *entry,
	SaveDataSlotDisplayInfo *outInfo);
SceInt32 BuildPspMetadata(const SceAppUtilPspSaveDataParamSfo *paramSfo,
	const SaveDataPspStatInfo *statInfo, SaveDataPspMetadata *outMeta);
SceInt32 ReadPspSaveDataParamSfo(const char *dirName, const char *mountRoot,
	SceAppUtilPspSaveDataParamSfo *outSfo, SceInt32 queryFlags);
SceInt32 ReadPspSaveDataStatInfo(const char *dirName, const char *mountRoot,
	SaveDataPspStatInfo *outStat, SceInt32 queryFlags);
void ReplaceNewlinesWithSpaces(paf::wstring *text);
SceInt32 CheckSaveDataSdkVersion(SceUInt32 sdkVersion);
SceInt32 GetSaveDataSdkVersionLevel(void);
void SaveDataFormatBytes64(paf::wstring *outText, SceUInt64 bytes);

#endif /* SAVEDATA_JOB_H */
