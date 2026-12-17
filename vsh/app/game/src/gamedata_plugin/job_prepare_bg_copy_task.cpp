#include <stdint.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <livespace_db/lsdb_keys.h>

#include "gamedata_plugin.h"
#include "host_export_view.h"
#include "gamedata_jobs.h"

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
char *sceClibStrncpy(char *dst, const char *src, SceSize len);
}

int32_t gamedataMediaTypeToHostType(int32_t mediaType);
int32_t gamedataHostTypeToMediaType(int32_t hostType);
int32_t gamedataMtpGetSystemSetting(uint32_t settingId, paf::string *outVal);
int32_t gamedataMtpSetSystemSetting(uint32_t settingId, uint32_t settingVal);
int32_t gamedataMtpFlushSettings(void);

struct BgCopyHeader {
	char magic[4];
	uint32_t version;
	uint32_t direction;
	uint32_t contentType;
	uint32_t overwriteFlag;
	uint32_t itemCount;
	uint64_t totalBytes;
	uint64_t copiedBytes;
	char destPath[64];
	int32_t vmcStorageType;
	uint8_t reserved[20];
};
typedef char BgCopyHeaderSize[sizeof(BgCopyHeader) == 0x80 ? 1 : -1];

struct BgCopyItemEntry {
	char contentId[64];
	char title[128];
	uint64_t size;
	uint8_t metaPadding[20];
	uint32_t state;
	int32_t errorCode;
	uint32_t objectHandle;
	uint8_t tailPadding[24];
};
typedef char BgCopyItemEntrySize[sizeof(BgCopyItemEntry) == 0x100 ? 1 : -1];

HostTransferRetryJob::HostTransferRetryJob(DoneCallback cb, void *userData, int32_t mediaType,
					   bool isOverwrite,
					   const paf::vector<HostImportSelectedItem> *items,
					   const paf::string *destPath,
					   const paf::vector<TransferCopyItem> *errorItems)
	: paf::job::JobItem("Job_PrepareBgCopyTask", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_mode(0),
	  m_isOverwrite(isOverwrite),
	  m_hostItems(*items),
	  m_localIds(),
	  m_vmcItems(),
	  m_destPath(*destPath),
	  m_errorItems(*errorItems),
	  m_requiredSize(0),
	  m_sessionInfo(),
	  m_transferCount0(0)
{
	m_hostType = gamedataMediaTypeToHostType(mediaType);
}

HostTransferRetryJob::HostTransferRetryJob(DoneCallback cb, void *userData, int32_t mediaType,
					   bool isOverwrite,
					   const paf::vector<paf::string> *ids,
					   const paf::vector<TransferCopyItem> *errorItems)
	: paf::job::JobItem("Job_PrepareBgCopyTask", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_mode(1),
	  m_isOverwrite(isOverwrite),
	  m_hostItems(),
	  m_localIds(*ids),
	  m_vmcItems(),
	  m_destPath(""),
	  m_errorItems(*errorItems),
	  m_requiredSize(0),
	  m_sessionInfo(),
	  m_transferCount0(0)
{
	m_hostType = gamedataMediaTypeToHostType(mediaType);
}

HostTransferRetryJob::HostTransferRetryJob(DoneCallback cb, void *userData,
					   const paf::vector<HostBackupItem> *items,
					   const Ps1VmcTargetInfo *targetInfo,
					   const paf::string *destPath,
					   const paf::vector<TransferCopyItem> *errorItems)
	: paf::job::JobItem("Job_PrepareBgCopyTask", NULL),
	  m_callback(cb),
	  m_userData(userData),
	  m_mode(2),
	  m_hostType(8),
	  m_isOverwrite(false),
	  m_hostItems(),
	  m_localIds(),
	  m_vmcItems(*items),
	  m_targetInfo(*targetInfo),
	  m_destPath(*destPath),
	  m_errorItems(*errorItems),
	  m_requiredSize(0),
	  m_sessionInfo(),
	  m_transferCount0(0),
	  m_transferCount1(0),
	  m_progressBytes0(0),
	  m_progressBytes1(0)
{
}

HostTransferRetryJob::~HostTransferRetryJob()
{
}

void HostTransferRetryJob::SetProgressSnapshot(const HostTransferProgressSnapshot &snapshot)
{
	m_sessionInfo.statusType = snapshot.statusType;
	m_sessionInfo.remainingBytes = snapshot.remainingBytes;
	m_sessionInfo.reserved = snapshot.reserved;
	m_sessionInfo.titleId = snapshot.titleId;
	m_sessionInfo.percent = snapshot.percent;
	m_sessionInfo.currentCount = snapshot.currentCount;
	m_sessionInfo.totalCount = snapshot.totalCount;
	m_sessionInfo.errorCode = snapshot.errorCode;
}

int32_t HostTransferRetryJob::FindItemError(uint32_t index, int32_t *outError)
{
	int32_t errCode = 0;
	paf::string key("");
	uint32_t itemId = 0;

	if (m_mode == 0) {
		itemId = m_hostItems[index].itemId;
	} else if (m_mode == 1) {
		key = m_localIds[index];
	} else {
		key = m_vmcItems[index].dirName;
	}

	if (!m_errorItems.empty()) {
		for (uint32_t i = 0; i < m_errorItems.size(); ++i) {
			if (static_cast<int32_t>(itemId) == m_errorItems[i].itemType &&
			    key == m_errorItems[i].contentId) {
				errCode = static_cast<int32_t>(m_errorItems[i].flags);
				break;
			}
		}
	}

	if (outError != NULL)
		*outError = errCode;
	return 0;
}

int32_t HostTransferRetryJob::FillBgCopyItem(uint32_t index, void *outItem)
{
	int32_t res = 0;
	if (outItem == NULL)
		return 0;

	BgCopyItemEntry *entry = static_cast<BgCopyItemEntry *>(outItem);

	if (m_mode == 0) {
		GameDataItemInfo info;
		gamedataLoadHostItemInfo(m_hostItems[index].itemId,
					 m_hostItems[index].contentId.c_str(),
					 m_hostType, &info);
		entry->objectHandle = m_hostItems[index].itemId;
		if (m_hostType == 8) {
			sceClibStrncpy(entry->contentId,
				       m_hostItems[index].subtitle.c_str(),
				       sizeof(entry->contentId));
			sceClibStrncpy(entry->title, info.title.c_str(), sizeof(entry->title));
		} else {
			sceClibStrncpy(entry->contentId,
				       m_hostItems[index].contentId.c_str(),
				       sizeof(entry->contentId));
		}
		entry->title[sizeof(entry->title) - 1] = '\0';
		entry->size = m_hostItems[index].size;
	} else if (m_mode == 1) {
		GameDataItemInfo info;
		gamedataLoadLocalItemInfo(m_localIds[index].c_str(), m_hostType, &info, true);
		sceClibStrncpy(entry->contentId, m_localIds[index].c_str(),
			       sizeof(entry->contentId));
		entry->contentId[sizeof(entry->contentId) - 1] = '\0';
		sceClibStrncpy(entry->title, info.title.c_str(), sizeof(entry->title));
		entry->title[sizeof(entry->title) - 1] = '\0';

		uint64_t itemSize = 0;
		int32_t mediaType = gamedataHostTypeToMediaType(m_hostType);
		res = gamedataCalcItemSize(m_localIds[index], mediaType, &itemSize,
					   IsCanceledCb, this);
		if (res >= 0)
			entry->size = itemSize;
	} else if (m_mode == 2) {
		GameDataItemInfo info;
		gamedataLoadVmcItemInfo((void *)m_destPath.c_str(),
					m_vmcItems[index].dirName.c_str(), &info);
		sceClibStrncpy(entry->contentId, m_vmcItems[index].dirName.c_str(),
			       sizeof(entry->contentId));
		entry->contentId[sizeof(entry->contentId) - 1] = '\0';
		sceClibStrncpy(entry->title, info.title.c_str(), sizeof(entry->title));
		entry->title[sizeof(entry->title) - 1] = '\0';
		entry->size = m_vmcItems[index].itemType;
	}

	return res;
}

__attribute__((noinline))
int32_t HostTransferRetryJob::HostTypeToBgType(int32_t hostType)
{
	int32_t bgType = 1;
	switch (hostType) {
	case 1:
	case 5:
		bgType = 2;
		break;
	case 6:
		bgType = 5;
		break;
	case 7:
		bgType = 3;
		break;
	case 8:
		bgType = 6;
		break;
	case 9:
		bgType = 4;
		break;
	default:
		break;
	}
	return bgType;
}

int32_t HostTransferRetryJob::WriteBgCopyHeader()
{
	BgCopyHeader hdr;
	sceClibMemset(&hdr, 0, sizeof(hdr));

	const char magic[4] = { 'B', 'G', 'C', 'P' };
	hdr.magic[0] = magic[0];
	hdr.magic[1] = magic[1];
	hdr.magic[2] = magic[2];
	hdr.magic[3] = magic[3];
	hdr.version = 1;

	uint32_t dir = 1;
	if (m_mode == 0) {
		dir = 2;
		if (m_hostType == 0 && m_hostType == 1)
			dir = 3;
	}
	hdr.direction = dir;
	hdr.contentType = HostTypeToBgType(m_hostType);
	hdr.overwriteFlag = m_isOverwrite ? 1 : 0;
	hdr.totalBytes = m_progressBytes0;
	hdr.copiedBytes = m_progressBytes1;

	uint32_t count = 0;
	if (m_mode == 0)
		count = m_hostItems.size();
	else if (m_mode == 1)
		count = m_localIds.size();
	else if (m_mode == 2)
		count = m_vmcItems.size();
	hdr.itemCount = count;

	if (m_mode == 2) {
		sceClibStrncpy(hdr.destPath, m_destPath.c_str(), sizeof(hdr.destPath));
		hdr.destPath[sizeof(hdr.destPath) - 1] = '\0';
	}
	if (m_mode == 2)
		hdr.vmcStorageType = m_targetInfo.storageType;

	return gamedataMtpSetSystemSetting(reinterpret_cast<uint32_t>(&hdr), sizeof(hdr));
}

int32_t HostTransferRetryJob::Run()
{
	int32_t res = 0;
	{
		paf::string settingVal("");
		res = gamedataMtpGetSystemSetting(
			reinterpret_cast<uint32_t>(&m_sessionInfo), &settingVal);
		if (res >= 0)
			res = 0;
	}
	if (res < 0)
		return res;

	res = WriteBgCopyHeader();
	if (res < 0) {
		gamedataMtpFlushSettings();
		return res;
	}

	for (uint32_t i = 0; ; ++i) {
		uint32_t count = 0;
		if (m_mode == 0)
			count = m_hostItems.size();
		else if (m_mode == 1)
			count = m_localIds.size();
		else if (m_mode == 2)
			count = m_vmcItems.size();

		if (i >= count)
			break;

		BgCopyItemEntry entry;
		sceClibMemset(&entry, 0, sizeof(entry));
		res = FillBgCopyItem(i, &entry);
		if (res >= 0) {
			if (i < m_transferCount0) {
				int32_t errCode = 0;
				res = FindItemError(i, &errCode);
				if (res >= 0) {
					entry.state = 9;
					entry.errorCode = errCode;
					res = gamedataMtpSetSystemSetting(
						reinterpret_cast<uint32_t>(&entry), sizeof(entry));
				}
			} else {
				if (i == m_transferCount0)
					entry.state = m_transferCount1;
				res = gamedataMtpSetSystemSetting(
					reinterpret_cast<uint32_t>(&entry), sizeof(entry));
			}
		}

		if (res < 0) {
			gamedataMtpFlushSettings();
			return res;
		}
	}

	res = gamedataMtpFlushSettings();
	if (res < 0)
		return res;

	return 0;
}

void HostTransferRetryJob::Finish(int result)
{
	if (IsCanceled())
		result = 1;

	if (m_callback != NULL)
		m_callback(result, m_requiredSize, m_errorItems, m_userData);
}

int32_t HostTransferRetryJob::IsCanceledCb(void *userData)
{
	if (userData != NULL)
		return static_cast<HostTransferRetryJob *>(userData)->IsCanceled();
	return 0;
}
