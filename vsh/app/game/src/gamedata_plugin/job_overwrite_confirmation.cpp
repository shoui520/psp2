#include "gamedata_jobs.h"

#include <string.h>
#include <common/string_util.h>
#include <thread/mutex.h>
#include <thread/thread.h>

extern "C" {
void *sceClibMemset(void *dst, int ch, SceSize len);
char *sceClibStrncpy(char *dst, const char *src, SceSize len);
int32_t sceClibSnprintf(char *dst, SceSize maxLen, const char *fmt, ...);
SceUID sceIoOpen(const char *file, int32_t flags, SceMode mode);
SceSSize sceIoRead(SceUID fd, void *buf, SceSize nbyte);
int32_t sceIoClose(SceUID fd);
int32_t sceAppMgrWorkDirMount(int32_t mountId, const char *titleId, char *outMountPoint);
int32_t sceAppMgrUmount(const char *mountPoint);
}

/* External globals & helpers */
extern paf::Plugin *g_plugin;
extern paf::thread::RMutex g_transferSpeedMutex;

int32_t gamedataQuitAppAndWait(const char *titleId);
int32_t gamedataDeleteIfExists(const char *path);
int32_t gamedataGetAppLocationType(const char *titleId, int32_t *outType);
void gamedataLoadLocalItemInfo(const char *contentId, int32_t category,
			       GameDataItemInfo *outInfo, bool loadIcon);
int32_t gamedataLoadVmcItemInfo(void *vmcHandle, const char *saveName, GameDataItemInfo *outInfo);
int32_t gamedataFormatRfc3339(const paf::string &inStr, paf::string *outStr);
int32_t gamedataMtpGetStorageSize(uint32_t storageType, void *outInfo);
int32_t gamedataMtpGetObjectSize(uint32_t storageType, uint32_t objectHandle, uint64_t *outSize);
int32_t gamedataCalcImportItemsTotalSize(paf::vector<HostImportSelectedItem> *items,
					 uint64_t *outTotalSize);
int32_t plusGetDeviceSpace(const char *dev, uint64_t *outMax, uint64_t *outFree);
int32_t gamedataVmcGetEntryCount(void *vmcHandle, uint32_t *outMax, uint32_t *outCount);
bool gamedataIsHostMediaType(int32_t category);

struct LocalTargetSizeEntry {
	paf::string titleId;
	uint64_t size;
};
typedef char LocalTargetSizeEntrySize[sizeof(LocalTargetSizeEntry) == 0x18 ? 1 : -1];

uint64_t gamedataCalcItemsTotalSize(const paf::vector<paf::string> &ids,
				    paf::vector<GameDataSizeEntry> *outEntries,
				    int32_t category,
				    int32_t (*cancelCb)(void *), void *userData);

int32_t gamedataCheckHostItemExists(int32_t category, const char *titleId,
				    MtpObjectInfo *outInfo);
int32_t gamedataCheckLocalItemExists(int32_t category, const HostImportSelectedItem *item);
int32_t gamedataFindHostPs1SaveSize(uint32_t storageType, const char *saveName,
				    MtpObjectInfo *outInfo);

static inline int32_t gamedataCloseAppByTitleId(const char *titleId)
{
	return gamedataQuitAppAndWait(titleId);
}
static inline int32_t gamedataRemoveDirRecursive(const char *path)
{
	return gamedataDeleteIfExists(path);
}
static inline int32_t gamedataGetLocalSaveSlotType(const char *titleId, int32_t *outType)
{
	return gamedataGetAppLocationType(titleId, outType);
}
static inline void gamedataGetLocalItemDisplayInfo(const char *titleId, int32_t mediaType,
						   GameDataItemInfo *outInfo, bool loadIcon)
{
	gamedataLoadLocalItemInfo(titleId, mediaType, outInfo, loadIcon);
}
static inline void gamedataGetPs1SaveDisplayInfo(const char *vmcPath, const char *saveName,
						 GameDataItemInfo *outInfo)
{
	gamedataLoadVmcItemInfo(const_cast<char *>(vmcPath), saveName, outInfo);
}
static inline int32_t gamedataVmcGetFreeSpace(const char *vmcPath, uint32_t *outFreeBytes,
					      uint32_t *outMaxBytes)
{
	return gamedataVmcGetEntryCount(const_cast<char *>(vmcPath), outFreeBytes, outMaxBytes);
}
static inline uint64_t gamedataCalcLocalItemsTotalSize(
	const paf::vector<paf::string> *ids, paf::vector<LocalTargetSizeEntry> *outEntries,
	int32_t category, int32_t (*cancelCb)(void *), void *userData)
{
	return gamedataCalcItemsTotalSize(
		*ids, reinterpret_cast<paf::vector<GameDataSizeEntry> *>(outEntries),
		category, cancelCb, userData);
}
static inline int32_t gamedataHostQueryObjectInfo(int32_t mediaType, const char *titleId,
						  MtpObjectInfo *outInfo)
{
	return gamedataCheckHostItemExists(mediaType, titleId, outInfo);
}
static inline int32_t gamedataHostCheckLocalExists(int32_t mediaType, const char *titleId)
{
	HostImportSelectedItem tmp;
	tmp.contentId = titleId;
	return gamedataCheckLocalItemExists(mediaType, &tmp);
}
static inline int32_t gamedataHostQueryPs1SaveInfo(int32_t storageType, const char *saveName,
						   MtpObjectInfo *outInfo)
{
	return gamedataFindHostPs1SaveSize(static_cast<uint32_t>(storageType), saveName, outInfo);
}

class OverwriteTargetBase {
public:
	virtual ~OverwriteTargetBase() {}
	virtual int32_t Prepare() = 0;
	virtual uint32_t GetItemCount() const = 0;
	virtual int32_t GetSourceItemInfo(uint32_t index, OverwriteItemInfo *outInfo) = 0;
	virtual int32_t GetDestItemInfo(uint32_t index, OverwriteItemInfo *outInfo) = 0;
	virtual bool IsDestExists(int32_t destQueryResult) = 0;
	virtual void MarkSkipped(uint32_t index) = 0;
	virtual void MarkOverwrite(uint32_t index) = 0;
	virtual void ApplyDecisions() = 0;
	virtual void MakeErrorItem(uint32_t index, int32_t errorCode,
				   TransferCopyItem *outItem) = 0;
	virtual int32_t GetMediaType() const = 0;
	virtual int32_t CheckCanAutoApply(const OverwriteItemInfo *info, bool *outCanAuto) = 0;
	virtual uint64_t GetExtraRequiredSpace() const = 0;
	virtual int32_t GetDestFreeSpace(uint64_t *outFreeSpace) = 0;
	virtual bool ShouldCheckFreeSpace() const = 0;
	virtual bool HasOverwriteItems() const = 0;
	virtual bool HasSkippedItems() const = 0;
};

namespace {

static const int32_t kErrInvalidParam     = (int32_t)0x80104800;
static const int32_t kErrAllocFail        = (int32_t)0x80104802;
static const int32_t kErrAlreadyExists    = (int32_t)0x80104804;
static const int32_t kErrCanceled         = (int32_t)0x80104806;
static const int32_t kErrNotFound         = (int32_t)0x80104807;
static const int32_t kErrNoSpace          = (int32_t)0x8010480A;
static const int32_t kErrConflictC        = (int32_t)0x8010480C;
static const int32_t kErrConflictD        = (int32_t)0x8010480D;
static const int32_t kErrCorruptedRead    = (int32_t)0x80104825;

static const char *s_tempCleanupDirs[3] = {
	"ux0:temp/patch",
	"ux0:temp/license",
	"ux0:pspemu/temp/patch",
};

static const char *s_saveVerifyFiles[2] = {
	"sce_sys/param.sfo",
	"sce_sys/sdslot.dat",
};

struct DeviceLabelEntry {
	uint32_t texHash;
	uint32_t strHash;
};

static const DeviceLabelEntry kDeviceLabels[4] = {
	{ 0x02C09D98u, 0xC9B3DAC0u },
	{ 0x1C34FA15u, 0x7366C5FAu },
	{ 0xA9076561u, 0x5D025D13u },
	{ 0x46C0B5EDu, 0x1DFBAE4Eu },
};

static int32_t isOverwriteJobCanceled(void *userData)
{
	if (userData != NULL) {
		return static_cast<OverwriteConfirmationJob *>(userData)->IsCanceled();
	}
	return 0;
}

class OverwriteConfirmDialogHandler : public CommonGuiDialogHandler {
public:
	OverwriteConfirmDialogHandler(OverwriteConfirmationJob *job) : m_job(job) {}
	virtual ~OverwriteConfirmDialogHandler() {}

	virtual void operator()(SceInt32 dialogId, SceInt32 button)
	{
		if (m_job == NULL) {
			return;
		}
		gamedataCloseOverwriteConfirmDialog(dialogId);
		m_job->m_dialogButton = button;
		m_job->m_dialogId = -1;
		bool checked = false;
		gamedataGetOverwriteConfirmCheckState(dialogId, &checked);
		if (checked) {
			m_job->m_applyToAll = true;
		}
		m_job->m_dialogWaiting = false;
	}

	OverwriteConfirmationJob *m_job;
};

class LocalOverwriteTarget : public OverwriteTargetBase {
public:
	__attribute__((noinline)) LocalOverwriteTarget(const paf::vector<paf::string> *ids, int32_t category,
			     bool isOverwritePrompt, int32_t (*cancelCb)(void *), void *userData)
		: m_items(*ids),
		  m_category(category),
		  m_mediaType(-1),
		  m_isOverwritePrompt(isOverwritePrompt),
		  m_cancelCb(cancelCb),
		  m_userData(userData),
		  m_sizeEntries(),
		  m_totalSize(0),
		  m_overwriteItems(),
		  m_skippedIndices(),
		  m_skippedItems()
	{
		switch (category) {
		case 4:
			m_mediaType = 4;
			break;
		case 5:
			m_mediaType = 5;
			break;
		case 6:
			m_mediaType = 6;
			break;
		case 7:
			m_mediaType = 7;
			break;
		case 9:
			m_mediaType = 8;
			break;
		case 10:
			m_mediaType = 9;
			break;
		default:
			break;
		}
	}

	virtual ~LocalOverwriteTarget() {}

	virtual int32_t Prepare()
	{
		if (m_mediaType == -1) {
			return kErrInvalidParam;
		}
		if (m_category == 5 || m_category == 6 || m_category == 7 || m_category == 9) {
			int32_t res = gamedataCloseAppByTitleId("NPXS10015");
			if (res < 0) {
				return res;
			}
		}
		m_totalSize = gamedataCalcLocalItemsTotalSize(&m_items, &m_sizeEntries, m_category,
							      m_cancelCb, m_userData);
		return 0;
	}

	virtual uint32_t GetItemCount() const { return m_items.size(); }

	__attribute__((noinline)) int32_t VerifyMountedSaveFiles(const char *mountPoint)
	{
		for (uint32_t i = 0; i < 2; ++i) {
			char filePath[256];
			sceClibMemset(filePath, 0, sizeof(filePath));
			sceClibSnprintf(filePath, sizeof(filePath), "%s/%s", mountPoint,
					s_saveVerifyFiles[i]);
			SceUID fd = sceIoOpen(filePath, 1, 0);
			if (fd < 0) {
				return fd;
			}
			uint8_t byteBuf[4];
			SceSSize nread = sceIoRead(fd, byteBuf, 1);
			if (nread < 0) {
				sceIoClose(fd);
				return nread;
			}
			if (nread != 1) {
				sceIoClose(fd);
				return kErrCorruptedRead;
			}
			int32_t closeRes = sceIoClose(fd);
			if (closeRes < 0) {
				return closeRes;
			}
		}
		return 0;
	}

	__attribute__((noinline)) int32_t CheckSaveIntegrity(const char *titleId, OverwriteItemInfo *info)
	{
		int32_t mountId = 0;
		if (info->saveSlotType == 0) {
			mountId = 1;
		} else if (info->saveSlotType == 1) {
			mountId = 2;
		} else if (info->saveSlotType == 2) {
			mountId = 3;
		} else {
			return kErrInvalidParam;
		}

		paf::common::SharedPtr<uint8_t> workBuf(new uint8_t[0x8000]);
		if (workBuf.get() == NULL) {
			return kErrAllocFail;
		}

		char titleBuf[16];
		sceClibMemset(titleBuf, 0, sizeof(titleBuf));
		sceClibStrncpy(titleBuf, titleId, sizeof(titleBuf) - 1);

		char mountPoint[16];
		sceClibMemset(mountPoint, 0, sizeof(mountPoint));
		int32_t mRes = sceAppMgrWorkDirMount(mountId, titleBuf, mountPoint);
		if (mRes >= 0) {
			if (!info->isCorrupted && VerifyMountedSaveFiles(mountPoint) < 0) {
				info->isCorrupted = true;
			}
			sceAppMgrUmount(mountPoint);
		} else if (mRes != (int32_t)0x80010013 && mRes != (int32_t)0x80010002) {
			info->isCorrupted = true;
		}
		return 0;
	}

	virtual int32_t GetSourceItemInfo(uint32_t index, OverwriteItemInfo *outInfo)
	{
		GameDataItemInfo dispInfo;
		dispInfo.title = "";
		dispInfo.dateStr = "";
		dispInfo.icon = paf::intrusive_ptr<paf::graph::Surface>();
		gamedataGetLocalItemDisplayInfo(m_sizeEntries[index].titleId.c_str(), m_mediaType,
						&dispInfo, true);
		outInfo->src.dateStr = dispInfo.dateStr;
		outInfo->src.size = dispInfo.size;
		outInfo->icon = dispInfo.icon;
		outInfo->title = dispInfo.title;
		outInfo->saveSlotType = 3;
		if (m_mediaType == 4) {
			int32_t res = gamedataGetLocalSaveSlotType(
				m_sizeEntries[index].titleId.c_str(), &outInfo->saveSlotType);
			if (res < 0) {
				return res;
			}
		}
		outInfo->isCorrupted = false;
		if (m_mediaType == 4) {
			int32_t res = CheckSaveIntegrity(m_sizeEntries[index].titleId.c_str(),
							 outInfo);
			if (res < 0) {
				return res;
			}
		}
		return 0;
	}

	virtual int32_t GetDestItemInfo(uint32_t index, OverwriteItemInfo *outInfo)
	{
		if (m_mediaType != 4 && m_mediaType != 9 && m_mediaType != 6 && m_mediaType != 8) {
			return 1;
		}
		MtpObjectInfo qInfo;
		int32_t res = gamedataHostQueryObjectInfo(
			m_mediaType, m_sizeEntries[index].titleId.c_str(), &qInfo);
		if (IsDestExists(res)) {
			paf::string formatted;
			if (gamedataFormatRfc3339(qInfo.fullPath, &formatted) >= 0) {
				outInfo->dst.dateStr = formatted;
			}
			if (m_mediaType == 4 || m_mediaType == 5 || m_mediaType == 9) {
				uint64_t objSize = 0;
				res = gamedataMtpGetObjectSize(10, qInfo.handle, &objSize);
				if (res >= 0) {
					outInfo->dst.size = objSize;
				}
			} else {
				outInfo->dst.size = qInfo.size;
			}
		}
		return res;
	}

	virtual bool IsDestExists(int32_t destQueryResult)
	{
		if (destQueryResult == 0 || destQueryResult == kErrAlreadyExists ||
		    (destQueryResult == kErrConflictD && m_isOverwritePrompt) ||
		    (destQueryResult == kErrConflictC && m_isOverwritePrompt)) {
			return true;
		}
		return false;
	}

	virtual void MarkSkipped(uint32_t index) { m_skippedIndices.push_back(index); }

	virtual void MarkOverwrite(uint32_t index) { m_overwriteItems.push_back(m_items[index]); }

	virtual void ApplyDecisions()
	{
		paf::vector<uint32_t>::iterator skipIt = m_skippedIndices.begin();
		paf::vector<paf::string>::iterator itemIt = m_items.begin();
		for (uint32_t i = 0; skipIt != m_skippedIndices.end() && itemIt != m_items.end();
		     ++i) {
			if (*skipIt == i) {
				m_skippedItems.push_back(*itemIt);
				itemIt = m_items.erase(itemIt);
				++skipIt;
			} else {
				++itemIt;
			}
		}
	}

	virtual void MakeErrorItem(uint32_t index, int32_t errorCode, TransferCopyItem *outItem)
	{
		if (outItem != NULL) {
			outItem->flags = static_cast<uint32_t>(errorCode);
			outItem->itemType = 0;
			outItem->contentId = m_sizeEntries[index].titleId;
		}
	}

	virtual int32_t GetMediaType() const { return m_mediaType; }

	virtual int32_t CheckCanAutoApply(const OverwriteItemInfo *info, bool *outCanAuto)
	{
		bool canAuto = true;
		if (m_mediaType == 4) {
			canAuto = !info->isCorrupted;
		}
		if (outCanAuto != NULL) {
			*outCanAuto = canAuto;
		}
		return 0;
	}

	virtual uint64_t GetExtraRequiredSpace() const { return 0x300000ULL; }

	virtual int32_t GetDestFreeSpace(uint64_t *outFreeSpace)
	{
		uint32_t storageType = 10;
		switch (m_mediaType) {
		case 5:
		case 7:
			storageType = 13;
			break;
		case 6:
			storageType = 14;
			break;
		case 8:
			storageType = 17;
			break;
		default:
			break;
		}
		uint64_t storageInfo[4];
		sceClibMemset(storageInfo, 0, 0x1C);
		int32_t res = gamedataMtpGetStorageSize(storageType, storageInfo);
		if (res >= 0) {
			if (outFreeSpace != NULL) {
				*outFreeSpace = storageInfo[1];
			}
			return 0;
		}
		return res;
	}

	virtual bool ShouldCheckFreeSpace() const { return m_mediaType != 8; }
	virtual bool HasOverwriteItems() const { return !m_overwriteItems.empty(); }
	virtual bool HasSkippedItems() const { return !m_skippedItems.empty(); }

	paf::vector<paf::string> m_items;
	int32_t m_category;
	int32_t m_mediaType;
	bool m_isOverwritePrompt;
	int32_t (*m_cancelCb)(void *);
	void *m_userData;
	paf::vector<LocalTargetSizeEntry> m_sizeEntries;
	uint64_t m_totalSize;
	paf::vector<paf::string> m_overwriteItems;
	paf::vector<uint32_t> m_skippedIndices;
	paf::vector<paf::string> m_skippedItems;
};
typedef char LocalOverwriteTargetSize[sizeof(LocalOverwriteTarget) == 0x70 ? 1 : -1];

class HostOverwriteTarget : public OverwriteTargetBase {
public:
	__attribute__((noinline)) HostOverwriteTarget(const paf::vector<HostImportSelectedItem> *items,
			    const paf::string *destPath, int32_t category,
			    bool isOverwritePrompt, int32_t (*cancelCb)(void *), void *userData)
		: m_items(*items),
		  m_destPath(*destPath),
		  m_category(category),
		  m_isOverwritePrompt(isOverwritePrompt),
		  m_mediaType(0),
		  m_cancelCb(cancelCb),
		  m_userData(userData),
		  m_totalSize(0),
		  m_currentItemType(0),
		  m_overwriteItems(),
		  m_skippedIndices(),
		  m_skippedItems()
	{
		switch (category) {
		case 4:
			m_mediaType = 4;
			break;
		case 5:
			m_mediaType = 5;
			break;
		case 6:
			m_mediaType = 6;
			break;
		case 7:
			m_mediaType = 7;
			break;
		case 9:
			m_mediaType = 8;
			break;
		case 10:
			m_mediaType = 9;
			break;
		case 13:
			m_mediaType = 0;
			break;
		case 14:
			m_mediaType = 1;
			break;
		case 15:
			m_mediaType = 2;
			break;
		default:
			break;
		}
		m_skippedItems.clear();
		m_overwriteItems.clear();
	}

	virtual ~HostOverwriteTarget() {}

	virtual int32_t Prepare()
	{
		if (m_category == 5 || m_category == 6 || m_category == 14 ||
		    m_category == 7 || m_category == 9) {
			int32_t res = gamedataCloseAppByTitleId("NPXS10015");
			if (res < 0) {
				return res;
			}
		}
		int32_t res = gamedataCalcImportItemsTotalSize(&m_items, &m_totalSize);
		return (res >= 0) ? 0 : res;
	}

	virtual uint32_t GetItemCount() const { return m_items.size(); }

	virtual int32_t GetSourceItemInfo(uint32_t index, OverwriteItemInfo *outInfo)
	{
		outInfo->src.size = m_items[index].size;
		paf::string formatted;
		if (gamedataFormatRfc3339(m_items[index].dateStr, &formatted) >= 0) {
			outInfo->src.dateStr = formatted;
		}
		return 0;
	}

	virtual int32_t GetDestItemInfo(uint32_t index, OverwriteItemInfo *outInfo)
	{
		m_currentItemType = m_items[index].itemType;
		if (m_currentItemType == 8) {
			GameDataItemInfo dispInfo;
			dispInfo.title = "";
			dispInfo.dateStr = "";
			dispInfo.icon = paf::intrusive_ptr<paf::graph::Surface>();
			int32_t res = 0;
			gamedataGetPs1SaveDisplayInfo(m_destPath.c_str(),
						      m_items[index].subtitle.c_str(), &dispInfo);
			if (IsDestExists(res)) {
				outInfo->dst.size = dispInfo.size;
				outInfo->dst.dateStr = dispInfo.dateStr;
				outInfo->icon = dispInfo.icon;
				outInfo->title = dispInfo.title;
			} else if (res == (int32_t)0x80010005) {
				res = kErrNotFound;
			}
			return res;
		}
		if (m_currentItemType != 4 && m_currentItemType != 6 && m_currentItemType != 9) {
			return 0;
		}
		int32_t res = gamedataHostCheckLocalExists(m_currentItemType,
							   m_items[index].contentId.c_str());
		if (!IsDestExists(res)) {
			return res;
		}
		GameDataItemInfo dispInfo;
		dispInfo.title = "";
		dispInfo.dateStr = "";
		dispInfo.icon = paf::intrusive_ptr<paf::graph::Surface>();
		gamedataGetLocalItemDisplayInfo(m_items[index].contentId.c_str(),
						m_currentItemType, &dispInfo, true);
		outInfo->dst.size = dispInfo.size;
		outInfo->dst.dateStr = dispInfo.dateStr;
		outInfo->icon = dispInfo.icon;
		outInfo->title = dispInfo.title;
		outInfo->saveSlotType = 3;
		if (m_mediaType == 4) {
			res = gamedataGetLocalSaveSlotType(m_items[index].contentId.c_str(),
							   &outInfo->saveSlotType);
			if (res < 0) {
				return res;
			}
		}
		return res;
	}

	virtual bool IsDestExists(int32_t destQueryResult)
	{
		if (m_currentItemType != 4 && m_currentItemType != 6 &&
		    m_currentItemType != 8 && m_currentItemType != 9) {
			return false;
		}
		if (destQueryResult == 0 ||
		    (m_isOverwritePrompt &&
		     (destQueryResult == kErrConflictD || destQueryResult == kErrConflictC ||
		      destQueryResult == kErrAlreadyExists))) {
			return true;
		}
		return false;
	}

	virtual void MarkSkipped(uint32_t index) { m_skippedIndices.push_back(index); }

	virtual void MarkOverwrite(uint32_t index) { m_overwriteItems.push_back(m_items[index]); }

	virtual void ApplyDecisions()
	{
		paf::vector<uint32_t>::iterator skipIt = m_skippedIndices.begin();
		paf::vector<HostImportSelectedItem>::iterator itemIt = m_items.begin();
		for (uint32_t i = 0; skipIt != m_skippedIndices.end() && itemIt != m_items.end();
		     ++i) {
			if (*skipIt == i) {
				m_skippedItems.push_back(*itemIt);
				itemIt = m_items.erase(itemIt);
				++skipIt;
			} else {
				++itemIt;
			}
		}
	}

	virtual void MakeErrorItem(uint32_t index, int32_t errorCode, TransferCopyItem *outItem)
	{
		if (outItem != NULL) {
			outItem->flags = static_cast<uint32_t>(errorCode);
			outItem->itemType = static_cast<int32_t>(m_items[index].itemId);
			outItem->contentId = "";
		}
	}

	virtual int32_t GetMediaType() const { return m_mediaType; }

	virtual int32_t CheckCanAutoApply(const OverwriteItemInfo *info, bool *outCanAuto)
	{
		(void)info;
		if (outCanAuto != NULL) {
			*outCanAuto = true;
		}
		return 0;
	}

	virtual uint64_t GetExtraRequiredSpace() const
	{
		switch (m_mediaType) {
		case 0:
		case 1:
			return 0x2000000ULL;
		case 4:
		case 5:
		case 7:
			return 0x540000ULL;
		case 8:
			return 0ULL;
		default:
			return 0x300000ULL;
		}
	}

	virtual int32_t GetDestFreeSpace(uint64_t *outFreeSpace)
	{
		if (m_mediaType == 8) {
			uint32_t freeBytes = 0;
			uint32_t maxBytes = 0;
			int32_t res = gamedataVmcGetFreeSpace(m_destPath.c_str(), &freeBytes,
							      &maxBytes);
			if (res >= 0) {
				if (outFreeSpace != NULL) {
					*outFreeSpace = freeBytes;
				}
				return 0;
			}
			return res;
		}
		uint64_t maxSpace = 0;
		uint64_t freeSpace = 0;
		int32_t res = plusGetDeviceSpace("ux0:", &maxSpace, &freeSpace);
		if (res >= 0) {
			if (outFreeSpace != NULL) {
				*outFreeSpace = freeSpace;
			}
			return 0;
		}
		return res;
	}

	virtual bool ShouldCheckFreeSpace() const { return m_mediaType != 8; }
	virtual bool HasOverwriteItems() const { return !m_overwriteItems.empty(); }
	virtual bool HasSkippedItems() const { return !m_skippedItems.empty(); }

	paf::vector<HostImportSelectedItem> m_items;
	paf::string m_destPath;
	int32_t m_category;
	bool m_isOverwritePrompt;
	int32_t m_mediaType;
	int32_t (*m_cancelCb)(void *);
	void *m_userData;
	uint64_t m_totalSize;
	int32_t m_currentItemType;
	paf::vector<HostImportSelectedItem> m_overwriteItems;
	paf::vector<uint32_t> m_skippedIndices;
	paf::vector<HostImportSelectedItem> m_skippedItems;
};
typedef char HostOverwriteTargetSize[sizeof(HostOverwriteTarget) == 0x78 ? 1 : -1];

class Ps1SaveOverwriteTarget : public OverwriteTargetBase {
public:
	__attribute__((noinline)) Ps1SaveOverwriteTarget(const paf::vector<HostBackupItem> *items,
			       const Ps1VmcTargetInfo *targetInfo,
			       const paf::string *vmcPath,
			       int32_t (*cancelCb)(void *), void *userData)
		: m_items(*items),
		  m_targetInfo(*targetInfo),
		  m_vmcPath(*vmcPath),
		  m_mediaType(8),
		  m_cancelCb(cancelCb),
		  m_userData(userData),
		  m_totalSize(0),
		  m_overwriteItems(),
		  m_skippedIndices(),
		  m_skippedItems()
	{
		m_skippedItems.clear();
		m_overwriteItems.clear();
	}

	virtual ~Ps1SaveOverwriteTarget() {}

	virtual int32_t Prepare()
	{
		int32_t res = gamedataCloseAppByTitleId("NPXS10015");
		if (res < 0) {
			return res;
		}
		for (paf::vector<HostBackupItem>::iterator it = m_items.begin();
		     it != m_items.end(); ++it) {
			m_totalSize += static_cast<uint64_t>(it->itemType) << 13;
		}
		return 0;
	}

	virtual uint32_t GetItemCount() const { return m_items.size(); }

	virtual int32_t GetSourceItemInfo(uint32_t index, OverwriteItemInfo *outInfo)
	{
		GameDataItemInfo dispInfo;
		dispInfo.title = "";
		dispInfo.dateStr = "";
		dispInfo.icon = paf::intrusive_ptr<paf::graph::Surface>();
		gamedataGetPs1SaveDisplayInfo(m_vmcPath.c_str(),
					      m_items[index].dirName.c_str(), &dispInfo);
		outInfo->src.size = dispInfo.size;
		outInfo->icon = dispInfo.icon;
		outInfo->title = dispInfo.title;
		outInfo->isCorrupted = false;
		return 0;
	}

	virtual int32_t GetDestItemInfo(uint32_t index, OverwriteItemInfo *outInfo)
	{
		MtpObjectInfo qInfo;
		int32_t res = gamedataHostQueryPs1SaveInfo(
			m_targetInfo.storageType, m_items[index].dirName.c_str(), &qInfo);
		if (IsDestExists(res)) {
			outInfo->dst.size = qInfo.size;
		}
		return res;
	}

	virtual bool IsDestExists(int32_t destQueryResult)
	{
		return (destQueryResult == 0 || destQueryResult == kErrAlreadyExists);
	}

	virtual void MarkSkipped(uint32_t index) { m_skippedIndices.push_back(index); }

	virtual void MarkOverwrite(uint32_t index) { m_overwriteItems.push_back(m_items[index]); }

	virtual void ApplyDecisions()
	{
		paf::vector<uint32_t>::iterator skipIt = m_skippedIndices.begin();
		paf::vector<HostBackupItem>::iterator itemIt = m_items.begin();
		for (uint32_t i = 0; skipIt != m_skippedIndices.end() && itemIt != m_items.end();
		     ++i) {
			if (*skipIt == i) {
				m_skippedItems.push_back(*itemIt);
				itemIt = m_items.erase(itemIt);
				++skipIt;
			} else {
				++itemIt;
			}
		}
	}

	virtual void MakeErrorItem(uint32_t index, int32_t errorCode, TransferCopyItem *outItem)
	{
		if (outItem != NULL) {
			outItem->flags = static_cast<uint32_t>(errorCode);
			outItem->itemType = 0;
			outItem->contentId = m_items[index].dirName;
		}
	}

	virtual int32_t GetMediaType() const { return m_mediaType; }

	virtual int32_t CheckCanAutoApply(const OverwriteItemInfo *info, bool *outCanAuto)
	{
		(void)info;
		if (outCanAuto != NULL) {
			*outCanAuto = true;
		}
		return 0;
	}

	virtual uint64_t GetExtraRequiredSpace() const { return 0ULL; }

	virtual int32_t GetDestFreeSpace(uint64_t *outFreeSpace)
	{
		if (outFreeSpace != NULL) {
			*outFreeSpace = m_targetInfo.freeSpace;
		}
		return 0;
	}

	virtual bool ShouldCheckFreeSpace() const { return false; }
	virtual bool HasOverwriteItems() const { return !m_overwriteItems.empty(); }
	virtual bool HasSkippedItems() const { return !m_skippedItems.empty(); }

	paf::vector<HostBackupItem> m_items;
	Ps1VmcTargetInfo m_targetInfo;
	paf::string m_vmcPath;
	int32_t m_mediaType;
	int32_t (*m_cancelCb)(void *);
	void *m_userData;
	uint64_t m_totalSize;
	paf::vector<HostBackupItem> m_overwriteItems;
	paf::vector<uint32_t> m_skippedIndices;
	paf::vector<HostBackupItem> m_skippedItems;
};
typedef char Ps1SaveOverwriteTargetSize[sizeof(Ps1SaveOverwriteTarget) == 0x78 ? 1 : -1];

} /* anonymous namespace */

OverwriteConfirmationJob::OverwriteConfirmationJob(DoneCallback cb, int32_t category,
						   const paf::vector<paf::string> *ids,
						   bool isOverwritePrompt, void *userData)
	: paf::job::JobItem("Job_OverwriteConfirmation", NULL),
	  m_targetKind(0),
	  m_callback(cb),
	  m_userData(userData),
	  m_category(category),
	  m_target(),
	  m_shortageSize(0),
	  m_errorItems(),
	  m_dialogId(-1),
	  m_dialogButton(0),
	  m_dialogWaiting(false),
	  m_applyToAll(false)
{
	LocalOverwriteTarget *target = new LocalOverwriteTarget(
		ids, category, isOverwritePrompt, isOverwriteJobCanceled, this);
	if (target != NULL) {
		m_target = paf::common::SharedPtr<OverwriteTargetBase>(target);
	}
}

OverwriteConfirmationJob::OverwriteConfirmationJob(DoneCallback cb, int32_t category,
						   const paf::vector<HostImportSelectedItem> *items,
						   const paf::string *destPath,
						   bool isOverwritePrompt, void *userData)
	: paf::job::JobItem("Job_OverwriteConfirmation", NULL),
	  m_targetKind(1),
	  m_callback(cb),
	  m_userData(userData),
	  m_category(category),
	  m_target(),
	  m_shortageSize(0),
	  m_errorItems(),
	  m_dialogId(-1),
	  m_dialogButton(0),
	  m_dialogWaiting(false),
	  m_applyToAll(false)
{
	HostOverwriteTarget *target = new HostOverwriteTarget(
		items, destPath, category, isOverwritePrompt, isOverwriteJobCanceled, this);
	if (target != NULL) {
		m_target = paf::common::SharedPtr<OverwriteTargetBase>(target);
	}
}

OverwriteConfirmationJob::OverwriteConfirmationJob(DoneCallback cb, int32_t category,
						   const paf::vector<HostBackupItem> *items,
						   const Ps1VmcTargetInfo *targetInfo,
						   const paf::string *vmcPath, void *userData)
	: paf::job::JobItem("Job_OverwriteConfirmation", NULL),
	  m_targetKind(2),
	  m_callback(cb),
	  m_userData(userData),
	  m_category(category),
	  m_target(),
	  m_shortageSize(0),
	  m_errorItems(),
	  m_dialogId(-1),
	  m_dialogButton(0),
	  m_dialogWaiting(false),
	  m_applyToAll(false)
{
	Ps1SaveOverwriteTarget *target = new Ps1SaveOverwriteTarget(
		items, targetInfo, vmcPath, isOverwriteJobCanceled, this);
	if (target != NULL) {
		m_target = paf::common::SharedPtr<OverwriteTargetBase>(target);
	}
}

OverwriteConfirmationJob::~OverwriteConfirmationJob()
{
}

void OverwriteConfirmationJob::SwapLocalItems(paf::vector<paf::string> *outItems)
{
	if (m_targetKind == 0 && m_target.get() != NULL && outItems != NULL) {
		LocalOverwriteTarget *t = static_cast<LocalOverwriteTarget *>(m_target.get());
		outItems->swap(t->m_items);
	}
}

void OverwriteConfirmationJob::SwapHostItems(paf::vector<HostImportSelectedItem> *outItems)
{
	if (m_targetKind == 1 && m_target.get() != NULL && outItems != NULL) {
		HostOverwriteTarget *t = static_cast<HostOverwriteTarget *>(m_target.get());
		outItems->swap(t->m_items);
	}
}

void OverwriteConfirmationJob::SwapPs1Items(paf::vector<HostBackupItem> *outItems)
{
	if (m_targetKind == 2 && m_target.get() != NULL && outItems != NULL) {
		Ps1SaveOverwriteTarget *t = static_cast<Ps1SaveOverwriteTarget *>(m_target.get());
		outItems->swap(t->m_items);
	}
}

bool OverwriteConfirmationJob::HasOverwriteItems() const
{
	if (m_target.get() != NULL) {
		return m_target->HasOverwriteItems();
	}
	return false;
}

void OverwriteConfirmationJob::SwapHostOverwriteItems(paf::vector<HostImportSelectedItem> *outItems)
{
	if (m_targetKind == 1 && m_target.get() != NULL && outItems != NULL) {
		HostOverwriteTarget *t = static_cast<HostOverwriteTarget *>(m_target.get());
		outItems->swap(t->m_overwriteItems);
	}
}

void OverwriteConfirmationJob::SwapPs1OverwriteItems(paf::vector<HostBackupItem> *outItems)
{
	if (m_targetKind == 2 && m_target.get() != NULL && outItems != NULL) {
		Ps1SaveOverwriteTarget *t = static_cast<Ps1SaveOverwriteTarget *>(m_target.get());
		outItems->swap(t->m_overwriteItems);
	}
}

void OverwriteConfirmationJob::TakeErrorItems(paf::vector<TransferCopyItem> *outItems)
{
	if (outItems != NULL) {
		*outItems = m_errorItems;
		m_errorItems.clear();
	}
}

void OverwriteConfirmationJob::FormatSideDetail(const OverwriteSideInfo *side,
						paf::wstring *outText)
{
	paf::string combined;
	if (m_category != 9) {
		combined.append(side->dateStr);
		combined.append("  ");
	}
	paf::wstring wSize = gamedataFormatByteSize(side->size);
	paf::string sizeUtf8;
	paf::common::Utf16ToUtf8(wSize, &sizeUtf8);
	combined.append(sizeUtf8);

	if (outText != NULL) {
		paf::string srcStr(combined.c_str());
		paf::wstring wide;
		paf::common::Utf8ToUtf16(srcStr, &wide, 8);
		*outText = wide;
	}
}

void OverwriteConfirmationJob::GetDeviceLabel(bool isSource,
					      paf::intrusive_ptr<paf::graph::Surface> *outIcon,
					      paf::wstring *outLabel)
{
	bool isHostSide = isSource ? (gamedataGetHostDirection() == 0)
				   : (gamedataGetHostDirection() == 1);
	int32_t idx = 0;
	if (isHostSide) {
		if (gamedataIsHostTransferMode()) {
			idx = 1;
		} else {
			idx = gamedataIsHostUsbMode() ? 2 : 3;
		}
	}

	if (g_plugin == NULL) {
		return;
	}
	if (outIcon != NULL) {
		paf::IDParam texId("");
		texId.SetIDHash(kDeviceLabels[idx].texHash);
		*outIcon = g_plugin->GetTexture(texId);
	}
	if (outLabel != NULL) {
		paf::IDParam strId("");
		strId.SetIDHash(kDeviceLabels[idx].strHash);
		const wchar_t *s = g_plugin->GetString(strId);
		*outLabel = (s != NULL) ? s : L"";
	}
}

int32_t OverwriteConfirmationJob::ShowConfirmDialog(const OverwriteItemInfo *info,
						    bool *showApplyAll)
{
	m_dialogWaiting = true;

	uint32_t promptHash = 0xBE40B4E8u;
	if (m_category == 6 || m_category == 9) {
		promptHash = info->isCorrupted ? 0xA73DD8A2u : 0xBE40B4E8u;
	} else if (m_category == 4) {
		if (!info->isCorrupted || m_targetKind != 0) {
			promptHash = (info->saveSlotType == 1) ? 0x03792579u : 0x3CF18238u;
		} else {
			promptHash = (info->saveSlotType == 1) ? 0xC1DA3604u : 0x4646D6BEu;
		}
	}

	paf::string titleClean(info->title);
	if (!titleClean.empty()) {
		char *buf = const_cast<char *>(titleClean.c_str());
		for (size_t i = 0; buf[i] != '\0'; ++i) {
			if (buf[i] == '\n') {
				buf[i] = ' ';
			}
		}
	}

	int32_t dlgType = 0;
	if (gamedataIsHostMediaType(m_category)) {
		dlgType = 1;
		if (info->isCorrupted && m_targetKind == 0) {
			dlgType = 2;
		}
	} else if (m_category == 9) {
		dlgType = 3;
	}

	OverwriteConfirmDialogParam param;
	param.resourcePlugin = g_plugin;
	{
		paf::string tmpTitle(titleClean.c_str());
		paf::wstring wTitle;
		paf::common::Utf8ToUtf16(tmpTitle, &wTitle, 8);
		param.titleText = wTitle;
	}
	{
		paf::IDParam promptId("");
		promptId.SetIDHash(promptHash);
		const wchar_t *pStr = g_plugin->GetString(promptId);
		param.promptText = (pStr != NULL) ? pStr : L"";
	}
	param.checkBoxState = *showApplyAll;
	param.dialogType = dlgType;
	param.handler = new OverwriteConfirmDialogHandler(this);
	param.showCheckBox = 0;

	if (info->icon.get() != NULL) {
		param.icon = info->icon;
	} else {
		paf::IDParam defIconId("");
		defIconId.SetIDHash(0x414FAC00u);
		param.icon = g_plugin->GetTexture(defIconId);
	}

	GetDeviceLabel(true, &param.srcIcon, &param.srcLabel);
	FormatSideDetail(&info->src, &param.srcDetail);
	GetDeviceLabel(false, &param.dstIcon, &param.dstLabel);
	FormatSideDetail(&info->dst, &param.dstDetail);

	g_transferSpeedMutex.Lock();
	m_dialogId = gamedataOpenOverwriteConfirmDialog(&param);
	g_transferSpeedMutex.Unlock();

	while (m_dialogWaiting) {
		if (IsCanceled()) {
			if (m_dialogId != -1) {
				g_transferSpeedMutex.Lock();
				SceCommonGuiDialog_BC311DC0(m_dialogId);
				g_transferSpeedMutex.Unlock();
				m_dialogId = -1;
			}
			break;
		}
		paf::thread::Sleep(16);
	}
	return m_dialogButton;
}

int32_t OverwriteConfirmationJob::Run()
{
	if (IsCanceled()) {
		return kErrCanceled;
	}

	if (m_target.get() == NULL) {
		return kErrAllocFail;
	}

	for (uint32_t i = 0; i < 3; ++i) {
		if (IsCanceled()) {
			return kErrCanceled;
		}
		int32_t rmRes = gamedataRemoveDirRecursive(s_tempCleanupDirs[i]);
		if (rmRes < 0) {
			return rmRes;
		}
	}

	if (IsCanceled()) {
		return kErrCanceled;
	}

	int32_t prepRes = m_target->Prepare();
	if (prepRes < 0) {
		return prepRes;
	}

	uint32_t itemCount = m_target->GetItemCount();
	bool showApplyAll = (itemCount > 1);
	uint64_t destFreeSpace = 0;
	uint64_t extraSpace = m_target->GetExtraRequiredSpace();
	int32_t freeRes = m_target->GetDestFreeSpace(&destFreeSpace);
	if (freeRes < 0) {
		return freeRes;
	}

	uint64_t requiredDelta = 0;
	uint64_t maxOverwriteSize = 0;
	int32_t lastRes = freeRes;

	for (uint32_t i = 0; i < itemCount; ++i) {
		if (IsCanceled()) {
			return kErrCanceled;
		}

		OverwriteItemInfo info;
		lastRes = m_target->GetSourceItemInfo(i, &info);
		if (lastRes < 0) {
			TransferCopyItem errItem;
			m_target->MakeErrorItem(i, lastRes, &errItem);
			m_errorItems.push_back(errItem);
			m_target->MarkSkipped(i);
			continue;
		}

		if (IsCanceled()) {
			return kErrCanceled;
		}

		lastRes = m_target->GetDestItemInfo(i, &info);
		bool isOverwrite = false;

		if (m_target->IsDestExists(lastRes)) {
			if (IsCanceled()) {
				return kErrCanceled;
			}

			bool canAutoApply = false;
			lastRes = m_target->CheckCanAutoApply(&info, &canAutoApply);
			if (lastRes < 0) {
				TransferCopyItem errItem;
				m_target->MakeErrorItem(i, lastRes, &errItem);
				m_errorItems.push_back(errItem);
				m_target->MarkSkipped(i);
				continue;
			}

			int32_t decision = m_dialogButton;
			if (!m_applyToAll || !canAutoApply) {
				if (IsCanceled()) {
					return kErrCanceled;
				}
				decision = ShowConfirmDialog(&info, &showApplyAll);
			}

			if (decision == 12) {
				m_target->MarkSkipped(i);
				continue;
			}
			m_target->MarkOverwrite(i);
			isOverwrite = true;
		} else if (lastRes != (int32_t)0x80AF5022 && lastRes != kErrNotFound &&
			   lastRes != (int32_t)0x80540011 && lastRes != (int32_t)0x80540014 &&
			   lastRes != (int32_t)0x80540102 && lastRes < 0) {
			TransferCopyItem errItem;
			m_target->MakeErrorItem(i, lastRes, &errItem);
			m_errorItems.push_back(errItem);
			m_target->MarkSkipped(i);
			continue;
		}

		if (m_target->ShouldCheckFreeSpace()) {
			if (isOverwrite && maxOverwriteSize < info.src.size) {
				maxOverwriteSize = info.src.size;
			}
			if (info.src.size > info.dst.size) {
				requiredDelta += (info.src.size - info.dst.size);
			}
		}
	}

	if (IsCanceled()) {
		return kErrCanceled;
	}

	if (m_target->ShouldCheckFreeSpace()) {
		uint64_t totalNeeded = requiredDelta + maxOverwriteSize + extraSpace;
		if (destFreeSpace < totalNeeded) {
			m_shortageSize = totalNeeded - destFreeSpace;
			return kErrNoSpace;
		}
	}

	m_target->ApplyDecisions();
	if (m_target->GetItemCount() != 0) {
		return 0;
	}
	if (!m_errorItems.empty()) {
		return 2;
	}
	return lastRes;
}

void OverwriteConfirmationJob::Finish(int result)
{
	if (IsCanceled()) {
		result = 1;
	}
	uint32_t remaining = 0;
	if (m_target.get() != NULL) {
		remaining = m_target->GetItemCount();
	}
	if (m_callback != NULL) {
		m_callback(result, remaining, m_shortageSize, m_userData, this);
	}
}
