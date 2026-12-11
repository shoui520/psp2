/*
 * SceAvContentHandler: the handler's connection to SceMtpClient (0x81015B58..0x81016B38).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <thread/thread.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

namespace {

/* Takes the manager's lock for a call unless another call holds it. */
class TryLock {
public:
	explicit TryLock(paf::thread::Mutex *lock) : m_lock(lock)
	{
		m_result = m_lock->TryLock();
	}

	~TryLock()
	{
		if (m_result == 0)
			m_lock->Unlock();
	}

	/* 0 once held, AVCH BUSY while another call holds the lock */
	int GetResult() const
	{
		if (m_result > 0)
			return SCE_AVCH_ERROR_BUSY;
		return m_result;
	}

private:
	paf::thread::Mutex *m_lock;
	int m_result;
};

}

MtpClientManager::MtpClientManager()
	: m_client(NULL), m_lock(NULL), m_handle(-1), m_inProgress(false),
	  m_cancelRequested(false), m_observer(NULL)
{
}

int MtpClientManager::Finalize()
{
	int ret = 0;

	if (m_observer != NULL) {
		SceMtpClient_DD5400FF(m_observer);
		delete m_observer;
		m_observer = NULL;
	}
	if (m_client != NULL) {
		ret = SceMtpClient_8313A28C(m_client);
		/* delete m_client, through ~MtpClient's NID: SceMtpClient exports it by NID only */
		if (m_client != NULL)
			operator delete(SceMtpClient_90A60690(m_client));
		m_client = NULL;
	}
	if (m_lock != NULL) {
		delete m_lock;
		m_lock = NULL;
	}
	return ret;
}

MtpClientManager::~MtpClientManager()
{
	Finalize();
}

int MtpClientManager::Initialize()
{
	int ret;

	m_client = new MtpClient();
	if (m_client == NULL) {
		Finalize();
		return SCE_AVCH_ERROR_NO_MEMORY;
	}

	m_lock = new paf::thread::Mutex("SceAvchMtpClientManagerLock", 0);
	if (m_lock == NULL) {
		Finalize();
		return SCE_AVCH_ERROR_NO_MEMORY;
	}

	ret = SceMtpClient_99E4CEED(m_client);
	if (ret != 0) {
		Finalize();
		return ret;
	}

	m_observer = new MtpStatusObserver();
	if (m_observer == NULL) {
		Finalize();
		return SCE_AVCH_ERROR_NO_MEMORY;
	}

	ret = SceMtpClient_CF20935D(m_observer, m_client);
	if (ret != 0)
		Finalize();
	return ret;
}

int MtpClientManager::GetNumOfObject(int parentOhfi, int sortType)
{
	int count = 0;
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_B59EF409(m_client, parentOhfi, sortType, &m_handle);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_91EE6358(m_client, m_handle, &count);
	}
	m_inProgress = false;
	m_handle = -1;
	if (ret < 0)
		return ret;
	return count;
}

int MtpClientManager::DeleteObject(int ohfi)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_13F702BF(m_client, ohfi, &m_handle);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_F7AC9BB2(m_client, m_handle);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::CheckSameObjectExist(SceUInt64 ohfi, int *exist)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_916ABAE8(m_client, ohfi, &m_handle);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_8B80B696(m_client, m_handle, exist);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::ExportObject(SceUInt64 ohfi, int destination, int option)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_4CFAD42B(m_client, ohfi, destination, option, &m_handle, 0);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_7146806F(m_client, m_handle);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::GetHostStorageSize(int storageId, void *size)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_D637EAE2(m_client, storageId, &m_handle);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_6F043EE9(m_client, m_handle, size);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::ImportObject(int ohfi, const char *path, int pathSize,
				   SceUInt64 *importedOhfi, const char *name)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_5D58CAC8(m_client, ohfi, path, pathSize, &m_handle, name, 0);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_5A91E79A(m_client, m_handle, importedOhfi);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::NpDrmGetRtc(const void *inBuf, SceSize inSize, void *rtc,
				  int *rtcResult)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_BE451FA4(m_client, inBuf, inSize, &m_handle);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_F7DA2EA7(m_client, m_handle, rtc, rtcResult);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::PauseExportObject()
{
	int ret = SceMtpClient_38241E4E(m_client, m_handle);

	if (ret == MTP_CLIENT_ERROR_INVALID_ARGUMENT)
		return 0;
	return ret;
}

int MtpClientManager::ResumeExportObject()
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_618CB42D(m_client, &m_handle);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_661FE8F7(m_client, m_handle);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::ResumeImportObject(int ohfi, SceUInt64 offset, SceUInt64 size,
					 const char *path, SceUInt64 *importedOhfi)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_28B9EFE6(m_client, ohfi, offset, size, &m_handle, path);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_B33EF208(m_client, m_handle, importedOhfi);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::BeginGetSpecifiedMetadata(int ohfi, const void *list, SceSize count)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	m_cancelRequested = false;
	ret = SceMtpClient_0ADF80E0(m_client, ohfi, list, count, &m_handle);
	if (ret == 0)
		m_inProgress = true;
	if (ret < 0)
		m_inProgress = false;
	return ret;
}

int MtpClientManager::BeginGetTotalObjectSize(const void *list, SceSize count)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	m_cancelRequested = false;
	ret = SceMtpClient_3828F8D2(m_client, list, count, &m_handle);
	if (ret == 0)
		m_inProgress = true;
	if (ret < 0)
		m_inProgress = false;
	return ret;
}

int MtpClientManager::BeginReadObject(int ohfi, SceUInt64 offset, SceUInt64 size)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	m_cancelRequested = false;
	ret = SceMtpClient_E59BD57C(m_client, ohfi, offset, size, &m_handle);
	if (ret == 0)
		m_inProgress = true;
	if (ret < 0)
		m_inProgress = false;
	return ret;
}

int MtpClientManager::BeginGetObjectThumbnail(int ohfi, int thumbnailType)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	m_cancelRequested = false;
	ret = SceMtpClient_A1567EB4(m_client, ohfi, thumbnailType, &m_handle);
	if (ret == 0)
		m_inProgress = true;
	if (ret < 0)
		m_inProgress = false;
	return ret;
}

int MtpClientManager::BeginGetObjectMetadata(int parentOhfi, int index, int count,
					     int sortType)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	m_cancelRequested = false;
	ret = SceMtpClient_D560E789(m_client, parentOhfi, index, count, sortType, &m_handle);
	if (ret == 0)
		m_inProgress = true;
	if (ret < 0)
		m_inProgress = false;
	return ret;
}

int MtpClientManager::CancelExecution()
{
	m_cancelRequested = false;

	int ret = SceMtpClient_6AF22A07(m_client, m_handle);

	if (ret == MTP_CLIENT_ERROR_INVALID_ARGUMENT)
		return 0;
	return ret;
}

int MtpClientManager::EndGetSpecifiedMetadata()
{
	int ret = 0;
	paf::thread::MutexLock lock(m_lock);

	if (m_inProgress) {
		if (m_cancelRequested) {
			m_cancelRequested = false;
			SceMtpClient_6AF22A07(m_client, m_handle);
		}
		ret = SceMtpClient_A0607634(m_client, m_handle);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::EndGetTotalObjectSize(int *count, void *size)
{
	int ret = 0;
	paf::thread::MutexLock lock(m_lock);

	if (m_inProgress) {
		if (m_cancelRequested) {
			m_cancelRequested = false;
			SceMtpClient_6AF22A07(m_client, m_handle);
		}
		ret = SceMtpClient_7B05E3FD(m_client, m_handle, count, size);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::EndReadObject()
{
	int ret = 0;
	paf::thread::MutexLock lock(m_lock);

	if (m_inProgress) {
		if (m_cancelRequested) {
			m_cancelRequested = false;
			SceMtpClient_6AF22A07(m_client, m_handle);
		}
		ret = SceMtpClient_FD780F8B(m_client, m_handle);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::EndGetObjectThumbnail()
{
	int ret = 0;
	paf::thread::MutexLock lock(m_lock);

	if (m_inProgress) {
		if (m_cancelRequested) {
			m_cancelRequested = false;
			SceMtpClient_6AF22A07(m_client, m_handle);
		}
		ret = SceMtpClient_E8592D2B(m_client, m_handle);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::EndGetObjectMetadata()
{
	int ret = 0;
	paf::thread::MutexLock lock(m_lock);

	if (m_inProgress) {
		if (m_cancelRequested) {
			m_cancelRequested = false;
			SceMtpClient_6AF22A07(m_client, m_handle);
		}
		ret = SceMtpClient_76323C27(m_client, m_handle);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

int MtpClientManager::RecvData(void *buf, SceSize size, SceSize *received,
			       SceUInt64 *remaining)
{
	return SceMtpClient_C4CDB80A(m_client, m_handle, buf, size, received, remaining);
}

int MtpClientManager::SetDataPhaseResult(int result)
{
	return SceMtpClient_041DE727(m_client, m_handle, result);
}

int MtpClientManager::GetHostStatus(MtpClientStatus *status)
{
	return SceMtpClient_BF23FD43(m_client, status);
}

int MtpClientManager::GetObjectData(SceUInt64 ohfi, void *objectData)
{
	return SceMtpClient_566A3331(m_client, ohfi, objectData);
}

int MtpClientManager::FindObjectByPath(const char *path, void *ohfi)
{
	return SceMtpClient_2AC9277A(m_client, path, ohfi);
}

int MtpClientManager::AddObjectData(const void *objectData, void *ohfi)
{
	return SceMtpClient_0B691312(m_client, objectData, ohfi);
}

int MtpClientManager::UpdateObjectData(SceUInt64 ohfi, const void *objectData)
{
	return SceMtpClient_CE97EADE(m_client, ohfi, objectData);
}

int MtpClientManager::GetContextProgress(void *progress)
{
	if (m_handle == -1)
		return SCE_AVCH_ERROR_GENERIC_ERROR;
	return SceMtpClient_84B9E2B5(m_client, m_handle, progress);
}

int MtpClientManager::CheckHostReset(int *reset)
{
	return SceMtpClient_9C1F2B96(m_client, reset);
}

int MtpClientManager::GetHostVersion(MtpClientHostVersion *version)
{
	return SceMtpClient_B0C21E0C(m_client, version);
}

int MtpClientManager::GetCurrentInterface(int *ifMode)
{
	return SceMtpClient_77A32E52(m_client, ifMode);
}

int MtpClientManager::GetPublicStatus(int *status)
{
	return SceMtpClient_7383EC49(m_client, status);
}

int MtpClientManager::GetAssignedHost(MtpClientNetHost *host)
{
	return SceMtpClient_406E3F0E(m_client, host);
}

int MtpClientManager::ConnectToRegisteredHost(const SceUInt8 *hostId, int option)
{
	int ret;

	if (hostId == NULL) {
		ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
	} else {
		SceUInt32 count = 0;

		ret = SceMtpClient_6D71BBD2(m_client, &count);
		if (ret == 0) {
			MtpClientNetHost host;

			sce_paf_memset(&host, 0, sizeof(host));

			bool found = false;

			for (SceUInt32 i = 0; i < count; ++i) {
				if (SceMtpClient_6C381167(m_client, i, &host) == 0 &&
				    sce_paf_memcmp(hostId, host.hostId, sizeof(host.hostId)) == 0) {
					found = true;
					break;
				}
			}
			ret = SCE_AVCH_ERROR_HOST_NOT_FOUND;
			if (found)
				ret = SceMtpClient_402A9AAE(m_client, &host, option);
		}
	}
	return ret;
}

int MtpClientManager::StartInterface()
{
	int started = 0;
	int ret = SceMtpClient_EFC0794A(m_client, &started);

	if (ret != 0)
		return ret;
	if (started != 0) {
		ret = SceMtpClient_0456BF30(m_client);
		if (ret != 0)
			return ret;
	}
	return SceMtpClient_D3DE318D(m_client, 1);
}

int MtpClientManager::StopInterface()
{
	return SceMtpClient_0456BF30(m_client);
}

int MtpClientManager::Handover(const void *handover)
{
	return SceMtpClient_AA2F9599(m_client, handover);
}

int MtpClientManager::GetDeviceId(void *deviceId)
{
	return SceMtpClient_42ED91E1(m_client, deviceId);
}

int MtpClientManager::MarlinActivate(int request, int *result, int *status)
{
	return SceMtpClient_F1D7DF6A(m_client, request, result, status);
}

int MtpClientManager::MarlinDeactivate(int request, int *result, int *status)
{
	return SceMtpClient_39FD740C(m_client, request, result, status);
}

int MtpClientManager::MarlinLicenseMove(const char *path, int option, int flags, int *result)
{
	return SceMtpClient_AA493244(m_client, path, option, flags, result);
}

int MtpClientManager::MarlinLicenseCopy(const char *path, int option, int flags, int *result)
{
	return SceMtpClient_EDE2B35C(m_client, path, option, flags, result);
}

int MtpClientManager::MarlinLicenseCheck(const char *path, int option, int flags, int *result)
{
	return SceMtpClient_5D0B186B(m_client, path, option, flags, result);
}

int MtpClientManager::MarlinSharedInfoAcq(const char *path, int option, int *result)
{
	return SceMtpClient_916AB0C9(m_client, path, option, result);
}

/* what SceMtpClient answers a capability with (name ours) */
class MtpClientCapabilityValue {
public:
	MtpClientCapabilityValue() : m_int64(0), m_dateTime(0, 0, 0, 0, 0, 0, 0)
	{
		m_dateTime.m_parse_failed = true;
	}

	union {
		SceInt64 m_int64;
		SceInt32 m_int;
		bool m_bool;
	};
	paf::datetime::DateTime m_dateTime;
};

/* a capability asked per content type: its id with the type's bit */
static inline int avchCapabilityForContent(int id, int contentType)
{
	switch (contentType) {
	case 1:
		return 0x10000 | id;
	case 2:
		return 0x40000 | id;
	case 3:
		return 0x20000 | id;
	default:
		return id;
	}
}

int MtpClientManager::GetCapability(HostAvchCapability *info, int contentType)
{
	int id = 0;
	MtpClientCapabilityValue value;

	switch (info->m_id) {
	case 1:
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		id = 1;
		break;
	case 2:
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		id = 2;
		break;
	case 3:
		id = 3;
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		break;
	case 4:
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		id = 4;
		break;
	case 5:
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		id = 5;
		break;
	case 6:
		id = avchCapabilityForContent(6, contentType);
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		break;
	case 7:
		id = avchCapabilityForContent(7, contentType);
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		break;
	case 8:
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		id = 8;
		break;
	case 9:
		id = avchCapabilityForContent(9, contentType);
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		if (avchGetHostConfig()->m_settingOverride != 0) {
			info->m_bool = true;
			return 0;
		}
		break;
	case 11:
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		id = 10;
		break;
	case 12:
		info->m_type = HOST_AVCH_CAPABILITY_BOOL;
		id = 11;
		break;
	default:
		info->m_type = HOST_AVCH_CAPABILITY_NONE;
		break;
	}

	int ret = SceMtpClient_51AC1C9D(m_client, id, &value);

	if (ret == 0) {
		switch (info->m_type) {
		case HOST_AVCH_CAPABILITY_INT:
			info->m_int = value.m_int;
			break;
		case HOST_AVCH_CAPABILITY_INT64:
			info->m_int64 = value.m_int64;
			break;
		case HOST_AVCH_CAPABILITY_BOOL:
			info->m_bool = value.m_bool;
			break;
		case HOST_AVCH_CAPABILITY_DATE_TIME:
			info->m_dateTime = value.m_dateTime;
			break;
		}
	}
	return ret;
}

int MtpClientManager::SearchObject(int ohfi, const char *name, int searchFlags, int *result,
				   int *status)
{
	TryLock lock(m_lock);
	int ret = lock.GetResult();

	if (ret != 0)
		return ret;
	if (m_inProgress)
		return SCE_AVCH_ERROR_BUSY;

	ret = SceMtpClient_FDDEF602(m_client, ohfi, name, searchFlags, &m_handle);
	if (ret == 0) {
		m_inProgress = true;
		ret = SceMtpClient_8D80C937(m_client, m_handle, result, status);
	}
	m_inProgress = false;
	m_handle = -1;
	return ret;
}

void MtpClientManager::RequestCancel()
{
	m_cancelRequested = true;
}

int MtpClientManager::SetStatusCallback(void (*onConnect)(bool, const MtpClientStatus *),
					void (*onStatus)(const MtpClientStatus *))
{
	if (m_observer == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	return SceMtpClient_55E889EB(m_observer, onConnect, onStatus);
}

const char *MtpClientManager::GetErrorString(SceUInt32 error)
{
	return SceMtpClient_B31B725B(m_client, error);
}

int MtpClientManager::BeginLargeBuffer()
{
	return SceMtpClient_E3481E4D(m_client);
}

int MtpClientManager::EndLargeBuffer()
{
	return SceMtpClient_9F4CECB6(m_client);
}

int MtpClientManager::BgCopyRequestTask(const MtpBgCopyTaskReq *req, paf::string *path)
{
	return SceMtpClient_D9D5892C(m_client, req, path);
}

int MtpClientManager::BgCopyEndTask()
{
	return SceMtpClient_E7ACF409(m_client);
}

int MtpClientManager::BgCopyWriteData(const void *buf, SceSize size, int option)
{
	return SceMtpClient_B12F38B8(m_client, buf, size, option);
}

int MtpClientManager::BgCopyReadData(void *buf, int request, SceSize size, int option,
				     SceSize *read)
{
	return SceMtpClient_4FF4AB63(m_client, buf, request, size, option, read);
}

int MtpClientManager::BgCopyNotifyTask(int notification, const MtpBgCopyTaskReq *info)
{
	return SceMtpClient_513E056C(m_client, notification, info);
}

int MtpClientManager::BgCopyGetTaskInfo(MtpBgCopyTaskInfo *info)
{
	return SceMtpClient_2957D9DA(m_client, info);
}
