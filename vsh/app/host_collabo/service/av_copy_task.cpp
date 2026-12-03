/*
 * HostCollaboTask and AvCopyTask: manages module loading, MMS/AppData mounting,
 * AVContent.db opening, SceHostAvch copy execution, and progress reporting.
 */
#include <libkernel/libkernel.h>
#include "host_collabo_service.h"

HostCollaboTask::HostCollaboTask(int contentType, MtpClient *mtpClient)
	: m_contentType(contentType), m_mtpClient(mtpClient),
	  m_reserved0(0), m_reserved1(0), m_taskId(255)
{
}

HostCollaboTask::~HostCollaboTask()
{
}

int HostCollaboTask::Initialize()
{
	return 0;
}

int HostCollaboTask::Finalize()
{
	return 0;
}

int HostCollaboTask::SetBgCopyInfo(const MtpBgCopySetInfo *info)
{
	return SceMtpClient_93BF786F(m_mtpClient, info);
}

int HostCollaboTask::GetBgCopyPath(paf::string *outPath)
{
	MtpBgCopyTaskInfo info;
	int ret = SceMtpClient_2957D9DA(m_mtpClient, &info);
	if (ret != 0)
		return ret;
	*outPath = info.path;
	return 0;
}

int HostCollaboTask::ParseParam(const char *data, int size)
{
	(void)data;
	(void)size;
	return 0;
}

int AvCopyTask::Initialize()
{
	return 0;
}

int AvCopyTask::Finalize()
{
	return 0;
}

int AvCopyTask::LoadModules()
{
	int status = 0;
	SceUID modid = -1;

	modid = sceKernelLoadStartModule("vs0:vsh/common/av_content_handler.suprx",
					 0, NULL, 0, NULL, &status);
	if (modid < 0)
		return status;
	m_loadedModules.push_back(modid);

	modid = sceKernelLoadStartModule("vs0:vsh/common/mms/meta_gen.suprx",
					 0, NULL, 0, NULL, &status);
	if (modid < 0)
		return status;
	m_loadedModules.push_back(modid);

	modid = sceKernelLoadStartModule("vs0:vsh/common/content_operation.suprx",
					 0, NULL, 0, NULL, &status);
	if (modid >= 0)
		m_loadedModules.push_back(modid);
	return status;
}

void AvCopyTask::UnloadModules()
{
	int status = 0;
	while (m_loadedModules.size() != 0) {
		SceUID modid = m_loadedModules.back();
		sceKernelStopUnloadModule(modid, 0, NULL, 0, NULL, &status);
		m_loadedModules.pop_back();
	}
}

int AvCopyTask::Execute()
{
	VideoCopyHandler *videoHandler = NULL;
	MusicCopyHandler *musicHandler = NULL;
	PhotoCopyHandler *photoHandler = NULL;
	HostAvchFilterEntry *filterEntry = NULL;
	bool hasFolder = false;
	int ret = 0;

	MtpCallbackObserver *observer =
		(MtpCallbackObserver *)operator new(sizeof(MtpCallbackObserver));
	if (observer != NULL)
		observer = SceMtpClient_F13F51AF(observer);
	if (observer == NULL)
		return HOST_COLLABO_ERROR_NO_MEMORY;
	SceMtpClient_8A307D8B(observer, m_mtpClient);

	LoadModules();
	ret = MountAndOpenDb();
	if (ret == 0) {
		SceHostAvch_6A9AF66A(1);
		ret = InitAvch();
		if (ret == 0) {
			HostAvchTransferList transfer;
			ret = SceHostAvch_5D28DC20(&transfer);
			if (ret == 0) {
				if (transfer.mode == 1) {
					paf::vector<SceUInt64>::iterator it;
					for (it = transfer.hostList->begin();
					     it != transfer.hostList->end(); it++) {
						SceUInt64 ohfi = *it;
						if (SceHostAvch_303CF92B((SceUInt32)ohfi,
									 (SceUInt32)(ohfi >> 32)) != 0)
							hasFolder = true;
					}
				} else if (transfer.mode == 2) {
					paf::vector<SceUInt64>::iterator it;
					for (it = transfer.localList->begin();
					     it != transfer.localList->end(); it++) {
						SceUInt64 ohfi = *it;
						if (SceHostAvch_303CF92B((SceUInt32)ohfi,
									 (SceUInt32)(ohfi >> 32)) != 0)
							hasFolder = true;
					}
				} else {
					goto cleanup;
				}

				switch (m_contentType) {
				case HOST_COLLABO_CONTENT_VIDEO:
					filterEntry = new HostAvchFilterEntry();
					if (filterEntry != NULL)
						SceHostAvch_164C49FE(filterEntry,
								     OnVideoPropertyFilter, this);
					ret = SceHostAvch_2B38AEB4(4, filterEntry);
					if (ret != 0)
						goto cleanup;
					if (hasFolder) {
						videoHandler = new VideoCopyHandler();
						videoHandler->SetUnknownFolderName(paf::string("Unknown"));
						ret = SceHostAvch_CCCBF05D(videoHandler);
						if (ret != 0)
							goto cleanup;
					}
					break;

				case HOST_COLLABO_CONTENT_MUSIC:
					filterEntry = new HostAvchFilterEntry();
					if (filterEntry != NULL)
						SceHostAvch_164C49FE(filterEntry,
								     OnMusicPropertyFilter, this);
					ret = SceHostAvch_2B38AEB4(3, filterEntry);
					if (ret != 0)
						goto cleanup;
					if (hasFolder) {
						musicHandler = new MusicCopyHandler();
						ret = SceHostAvch_CCCBF05D(musicHandler);
						if (ret != 0)
							goto cleanup;
					}
					break;

				case HOST_COLLABO_CONTENT_PHOTO:
					filterEntry = new HostAvchFilterEntry();
					if (filterEntry != NULL)
						SceHostAvch_164C49FE(filterEntry,
								     OnPhotoPropertyFilter, this);
					ret = SceHostAvch_2B38AEB4(4, filterEntry);
					if (ret != 0)
						goto cleanup;
					if (hasFolder) {
						photoHandler = new PhotoCopyHandler();
						ret = SceHostAvch_CCCBF05D(photoHandler);
						if (ret != 0)
							goto cleanup;
					}
					break;

				default:
					ret = HOST_COLLABO_ERROR_INVALID_STATE;
					goto cleanup;
				}

				if (transfer.mode == 1) {
					HostAvchCallbackParam cb(OnProgress, this, OnDone, this);
					if (transfer.hostList != NULL &&
					    transfer.hostList->size() != 0) {
						ret = SceHostAvch_DEC95982(*transfer.hostList,
									   cb.progressCb,
									   cb.progressArg,
									   cb.doneCb, cb.doneArg);
						delete transfer.hostList;
						transfer.hostList = NULL;
					}
				} else if (transfer.mode == 2) {
					HostAvchCallbackParam cb(OnProgress, this, OnDone, this);
					if (transfer.localList->size() != 0) {
						ret = SceHostAvch_371FDBBF(*transfer.localList,
									   cb.progressCb,
									   cb.progressArg,
									   cb.doneCb, cb.doneArg);
						delete transfer.localList;
						transfer.localList = NULL;
					}
				}
			}
		}
	}

cleanup:
	if (filterEntry != NULL) {
		HostAvchFilterEntry emptyFilter;
		SceHostAvch_164C49FE(&emptyFilter, NULL, NULL);
		SceHostAvch_2B38AEB4(2, &emptyFilter);
		SceHostAvch_2B38AEB4(4, &emptyFilter);
		SceHostAvch_2B38AEB4(3, &emptyFilter);
		delete filterEntry;
	}
	if (photoHandler != NULL)
		delete photoHandler;
	if (videoHandler != NULL)
		delete videoHandler;
	if (musicHandler != NULL)
		delete musicHandler;

	TermAvch();
	CloseDbAndUnmount();
	paf::thread::Sleep(500);
	UnloadModules();

	MtpBgCopySetInfo setInfo;
	if (m_errorCode != 0) {
		setInfo.status = m_errorCode;
	} else if (ret != 0) {
		if (ret == HOST_AVCH_ERROR_CANCELED)
			setInfo.status = HOST_COLLABO_ERROR_CANCELED;
		else if (ret == HOST_AVCH_ERROR_NO_SPACE)
			setInfo.status = HOST_COLLABO_ERROR_NO_SPACE;
		else
			setInfo.status = ret;
	} else {
		setInfo.status = HOST_COLLABO_ERROR_DONE;
	}
	setInfo.path = "";
	setInfo.progress = 0;
	setInfo.copiedCount = 0;
	setInfo.totalCount = 0;
	setInfo.remainingTime = 0;
	SetBgCopyInfo(&setInfo);

	return (m_errorCode != 0) ? m_errorCode : ret;
}

int AvCopyTask::Cancel()
{
	return SceHostAvch_88597E68();
}

int AvCopyTask::Pause()
{
	return SceHostAvch_3786DEE5();
}

int AvCopyTask::MountAndOpenDb()
{
	int contentType = m_contentType;
	int ret = 0;
	int dbType = AV_CONTENT_DB_COUNT;

	switch (contentType) {
	case HOST_COLLABO_CONTENT_PHOTO:
		dbType = AV_CONTENT_DB_PHOTO;
		m_mmsMountId = 400;
		break;
	case HOST_COLLABO_CONTENT_MUSIC:
		dbType = AV_CONTENT_DB_MUSIC;
		m_mmsMountId = 401;
		break;
	case HOST_COLLABO_CONTENT_VIDEO:
		dbType = AV_CONTENT_DB_VIDEO;
		m_mmsMountId = 402;
		break;
	default:
		ret = HOST_COLLABO_ERROR_INVALID_ARG;
		break;
	}

	if (ret == 0) {
		if (contentType == HOST_COLLABO_CONTENT_MUSIC)
			sceAppMgrAppDataMount(105, m_appDataMountPoint);
		else if (contentType == HOST_COLLABO_CONTENT_PHOTO)
			sceAppMgrAppDataMount(100, m_appDataMountPoint);

		ret = sceAppMgrMmsMount(m_mmsMountId, m_mmsMountPoint);
		if (ret == 0) {
			m_db = new AvContentDb(dbType);
			if (m_db == NULL)
				return HOST_COLLABO_ERROR_NO_MEMORY;
			ret = m_db->CreateConnection();
			if (ret == 0)
				return m_db->Open();
		}
	}
	return ret;
}

int AvCopyTask::CloseDbAndUnmount()
{
	if (m_db != NULL) {
		m_db->Close();
		m_db->DestroyConnection();
		delete m_db;
		m_db = NULL;
	}
	sceAppMgrUmount(m_mmsMountPoint);
	return sceAppMgrUmount(m_appDataMountPoint);
}

int AvCopyTask::InitAvch()
{
	HostAvchInitParam param;
	SceHostAvch_99879AA8(&param);

	int avchType = 0;
	switch (m_contentType) {
	case HOST_COLLABO_CONTENT_PHOTO:
		avchType = 1;
		break;
	case HOST_COLLABO_CONTENT_MUSIC:
		avchType = 2;
		break;
	case HOST_COLLABO_CONTENT_VIDEO:
		avchType = 3;
		break;
	case HOST_COLLABO_CONTENT_MAX:
		break;
	default:
		avchType = 0;
		break;
	}

	if (avchType == 0)
		return HOST_AVCH_ERROR_INVALID_TYPE;

	param.contentType = avchType;
	param.flag0 = false;
	param.flag1 = false;
	param.flag2 = false;
	param.flag4 = false;
	param.flag5 = false;
	param.flag3 = false;
	param.reserved0 = 0;
	param.connection = m_db->GetConnection();

	int ret = SceHostAvch_770334A5(&param);
	if (ret == 0)
		m_avchInitialized = true;
	return ret;
}

int AvCopyTask::TermAvch()
{
	int ret = 0;
	if (m_avchInitialized) {
		ret = SceHostAvch_34940511();
		m_avchInitialized = false;
	}
	return ret;
}

int AvCopyTask::ParseParam(const char *data, int size)
{
	int tag = 0;
	SceSize len = 0;

	if (data == NULL || size == 0)
		return HOST_COLLABO_ERROR_INVALID_STATE;

	int contentType = 0;
	const char *ptr = data;
	sce_paf_memcpy(&tag, ptr, sizeof(tag));
	ptr += sizeof(tag);
	sce_paf_memcpy(&len, ptr, sizeof(len));
	ptr += sizeof(len);
	sce_paf_memcpy(&m_taskId, ptr, len);
	ptr += len;
	if (tag != 18)
		return HOST_COLLABO_ERROR_INVALID_STATE;

	sce_paf_memcpy(&tag, ptr, sizeof(tag));
	ptr += sizeof(tag);
	sce_paf_memcpy(&len, ptr, sizeof(len));
	ptr += sizeof(len);
	sce_paf_memcpy(&contentType, ptr, len);
	if (tag != 1)
		return HOST_COLLABO_ERROR_INVALID_STATE;

	m_contentType = contentType;
	return 0;
}

int AvCopyTask::OnProgress(int event, int arg, HostAvchProgressInfo *info)
{
	int result = HOST_AVCH_STATUS_OK;

	switch (event) {
	case 2: {
		HostAvchPropertyValue prop;
		if (SceHostAvch_5A669157(info, 58, &prop) != 0)
			result = HOST_AVCH_STATUS_ERROR;
		else if ((int)prop.intVal == 1)
			result = HOST_AVCH_STATUS_OVERWRITE;
		else
			result = HOST_AVCH_STATUS_SKIP;
		break;
	}
	case 4: {
		AvCopyTask *task = (AvCopyTask *)info->userdata;
		task->m_errorCode = arg;
		result = HOST_AVCH_STATUS_ERROR;
		break;
	}
	case 3: {
		MtpBgCopySetInfo setInfo;
		AvCopyTask *task = (AvCopyTask *)info->userdata;
		setInfo.totalCount = (int)info->stats[0];
		setInfo.copiedCount = (int)info->stats[1];
		setInfo.progress = (int)(info->stats[2] / 10ULL);
		setInfo.remainingTime = (int)info->stats[5];

		HostAvchPropertyValue titleProp;
		if (SceHostAvch_5A669157(info, 2, &titleProp) == 0)
			setInfo.path = titleProp.strVal;

		setInfo.status = 0;
		task->SetBgCopyInfo(&setInfo);
		task->MaybeUpdateMtpContents((SceInt64)info->stats[6]);
		break;
	}
	default:
		break;
	}

	return result;
}

int AvCopyTask::OnDone(void *userdata)
{
	(void)userdata;
	return 0;
}

int AvCopyTask::UpdateMtpContentsFile(const char *path, SceInt64 newSize)
{
	paf::LocalFileStat st;
	int ret = paf::LocalFile::Getstat(path, &st);
	if (ret != 0)
		return ret;
	if (newSize == st.st_size || newSize <= 0)
		return 0;

	st.st_size = newSize;
	return paf::LocalFile::Chstat(path, &st, 4);
}

int AvCopyTask::MaybeUpdateMtpContents(SceInt64 newSize)
{
	int ret = 0;
	if (++m_progressTickCount >= 10) {
		if (newSize > 0) {
			paf::string path;
			GetBgCopyPath(&path);
			path += "/";
			path += "mtp_contents.bin";
			ret = UpdateMtpContentsFile(path.c_str(), newSize);
		}
		m_progressTickCount = 0;
	}
	return ret;
}

void AvCopyTask::OnVideoPropertyFilter(HostAvchFilterCallbackArg *arg)
{
	arg->propIds->push_back(59);
}

void AvCopyTask::OnMusicPropertyFilter(HostAvchFilterCallbackArg *arg)
{
	arg->propIds->push_back(8);
}

void AvCopyTask::OnPhotoPropertyFilter(HostAvchFilterCallbackArg *arg)
{
	if (arg->stage == 4)
		arg->propIds->push_back(66);
}
