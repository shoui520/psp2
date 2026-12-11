/*
 * SceAvContentHandler: property values, the property table and the small parameter classes
 * of the handler's API, and the UTF-8 name helpers (0x8101BFCC..0x8101D22C). The file name is ours (PLACEHOLDER).
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/stdlib.h>
#include <datetime/datetime.h>
#include <job/job.h>
#include <kernel/iofilemgr.h>
#include <ces/libces_ucs.h>
#include <ces/error.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

/* only this file's users call the list's push_back out of line */
PAF_VECTOR_NOINLINE_PUSH_BACK(HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue>)

/* the properties the host and the handler exchange, by name; ends at a NULL name */
static HostAvchPropertyInfo s_propertyTable[] = {
	{"none", 0, 0},
	{"thumbnail", 1, 6},
	{"title", 2, 5},
	{"subtitle", 3, 5},
	{"parentalLevel", 4, 1},
	{"timeCreated", 5, 4},
	{"timeModified", 6, 4},
	{"description", 7, 0},
	{"contentSize", 8, 0},
	{"contentStatus", 9, 0},
	{"duration", 10, 0},
	{"width", 11, 0},
	{"height", 12, 0},
	{"timeStart", 13, 0},
	{"timeLimit", 14, 0},
	{"copyright", 15, 0},
	{"timeReleased", 16, 0},
	{"ohfiParent", 17, 7},
	{"orientation", 18, 0},
	{"folderTotalNumOfContents", 19, 0},
	{"folderTotalContentsSize", 20, 0},
	{"folderNumOfChildFolders", 21, 0},
	{"folderNumOfContents", 57, 1},
	{"format", 23, 0},
	{"codec", 24, 0},
	{"artist", 25, 0},
	{"album", 26, 0},
	{"genre", 27, 0},
	{"overallBitRate", 28, 0},
	{"bitRate", 29, 0},
	{"bitRateMode", 30, 0},
	{"profile", 31, 0},
	{"dispAspectRatio", 32, 0},
	{"channel", 33, 0},
	{"language", 34, 0},
	{"sampleRate", 35, 0},
	{"bitDepth", 36, 0},
	{"colorSpace", 37, 0},
	{"frameRate", 38, 0},
	{"frameRateMode", 39, 0},
	{"scanType", 40, 0},
	{"hostSpace", 42, 0},
	{"broadcastStation", 43, 0},
	{"hasLicense", 44, 0},
	{"licenseType", 45, 1},
	{"hasPlayed", 46, 0},
	{"durationAvailable", 47, 0},
	{"isTitleReplacementRequired", 48, 0},
	{"folderType", 49, 0},
	{"isDrm", 50, 3},
	{"isCopyProhibited", 51, 0},
	{"notification_requiredSpace", 52, 0},
	{"notification_conflictTargetId", 53, 0},
	{"notification_conflictSourceId", 54, 0},
	{"notification_consoleNumOfMax", 55, 0},
	{"notification_consoleNumOfCurrent", 56, 0},
	{"notification_consoleNumOfMax", 58, 0},
	{"notification_targetId", 59, 0},
	{"thumbnail_sourceType", 60, 0},
	{"thumbnail_orientation", 61, 0},
	{"thumbnail_width", 62, 0},
	{"thumbnail_height", 63, 0},
	{"thumbnail_codec", 64, 0},
	{"thumbnail_aspectRatio", 65, 0},
	{"vitaMovieProfile", 66, 5},
	{"licenseId", 68, 0},
	{"marlinId", 69, 5},
	{"host_fileName", 41, 5},
	{"avchId", 70, 7},
	{"ccFileId", 71, 7},
	{NULL, 0, 0}
};

/* the priorities of the four job queues */
static const int s_jobQueuePriority[4] = {
	0x1000010F, 0x10000114, 0x10000118, 0x10000114
};

HostAvchPropertyValue::HostAvchPropertyValue(const HostAvchPropertyValue &other)
	: m_int64(other.m_int64), m_dateTime(other.m_dateTime), m_string(other.m_string), m_binary(other.m_binary), m_id(other.m_id),
	  m_type(other.m_type)
{
}

HostAvchItemInfo::HostAvchItemInfo(int kind, SceUInt64 ohfi, SceUInt64 ohfiParent,
				   const paf::string &title)
	: m_kind(kind), m_ohfi(ohfi), m_ohfiParent(ohfiParent), m_title(title)
{
}

int HostAvchPropertyValue::Clear()
{
	m_int64 = 0;
	m_dateTime.m_parse_failed = true;
	m_string.clear();
	m_binary.clear();
	m_id = 0;
	m_type = HOST_AVCH_PROPERTY_TYPE_NONE;
	return 0;
}

HostAvchPropertyValue::HostAvchPropertyValue() : m_int64(0), m_dateTime(0, 0, 0, 0, 0, 0, 0)
{
	Clear();
}

HostAvchPropertyValue::HostAvchPropertyValue(void *heap)
	: m_int64(0), m_dateTime(0, 0, 0, 0, 0, 0, 0),
	  m_binary(dbutil::Allocator<SceUInt8>(heap))
{
	Clear();
}

HostAvchPropertyValue &HostAvchPropertyValue::operator=(const HostAvchPropertyValue &other)
{
	Clear();
	m_int64 = other.m_int64;
	m_dateTime = other.m_dateTime;
	m_string = other.m_string;
	m_binary = other.m_binary;
	m_id = other.m_id;
	m_type = other.m_type;
	return *this;
}

int HostAvchPropertyValue::GetPropertyType(int id)
{
	const HostAvchPropertyInfo *info;

	for (info = s_propertyTable; info->name != NULL; info++) {
		if (info->id == id)
			return info->type;
	}
	return HOST_AVCH_PROPERTY_TYPE_NONE;
}

int HostAvchPropertyValue::SetInt(int id, const SceInt32 *value)
{
	if (GetPropertyType(id) != HOST_AVCH_PROPERTY_TYPE_INT)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;
	m_type = HOST_AVCH_PROPERTY_TYPE_INT;
	m_int = *value;
	m_id = id;
	return 0;
}

int HostAvchPropertyList::Get(int id, HostAvchPropertyValue *value) const
{
	paf::vector<HostAvchPropertyValue, dbutil::Allocator<HostAvchPropertyValue> >::iterator it;

	for (it = m_values.ptr; it != m_values.ptr + m_values.count; ++it) {
		if (it->m_id == id) {
			if (it->m_type == HOST_AVCH_PROPERTY_TYPE_BINARY)
				*value = *it;
			else
				*value = *it;
			return 0;
		}
	}
	return SCE_AVCH_ERROR_INVALID_ARGUMENT;
}

int HostAvchPropertyList::Add(const HostAvchPropertyValue &value)
{
	int ret = 0;

	if (value.m_id == 0 || value.m_id > HOST_AVCH_PROPERTY_ID_MAX ||
	    value.m_type == HOST_AVCH_PROPERTY_TYPE_NONE)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;
	m_values.push_back(value);
	return ret;
}

HostAvchProgressInfo::HostAvchProgressInfo() : m_userdata(NULL)
{
}

int HostAvchProgressInfo::GetProperty(int id, HostAvchPropertyValue *value) const
{
	return m_properties.Get(id, value);
}

HostAvchMetadataRequest::HostAvchMetadataRequest(SceUInt64 ohfi) : m_ohfi(ohfi)
{
}

HostAvchCacheParam::HostAvchCacheParam() : m_blockSize(100), m_numBlocks(5)
{
}

HostAvchJobQueueParam::HostAvchJobQueueParam() : m_createQueues(true)
{
	sce_paf_memcpy(m_priority, s_jobQueuePriority, sizeof(m_priority));

	paf::job::JobQueue::Option option;

	m_stackSize[0] = option.stackSize;
	m_stackSize[1] = option.stackSize;
	m_stackSize[2] = option.stackSize;
	m_stackSize[3] = option.stackSize;
	m_queues[0] = NULL;
	m_queues[1] = NULL;
	m_queues[2] = NULL;
	m_queues[3] = NULL;
}

HostAvchCleanupParam::HostAvchCleanupParam(HostAvchCleanupSaveCallback saveCb, void *saveArg)
	: m_saveCb(saveCb), m_saveArg(saveArg)
{
	m_contextData[0] = 0;
}

HostAvchCleanupParam::HostAvchCleanupParam(const HostAvchCleanupParam &other)
	: m_saveCb(other.m_saveCb), m_saveArg(other.m_saveArg)
{
	if (m_contextData != NULL)
		sce_paf_memcpy(m_contextData, other.m_contextData, sizeof(m_contextData));
	else
		m_contextData[0] = 0;
}

HostAvchInitParam::HostAvchInitParam()
	: m_contentType(0), m_connection(NULL), m_loadSqlite(true), m_loadDbutil(true),
	  m_loadBxce(true), m_useMetagen(true), m_loadMtpClient(true),
	  m_loadContentOperation(true), m_loadNp(true), m_removeTempDir(true), m_runCleanup(true),
	  m_heap(NULL), m_metagenManualTx(1), m_option(0), m_cleanup(NULL, NULL)
{
}

HostAvchObjectRequest::HostAvchObjectRequest(SceUInt64 ohfi) : m_ohfi(ohfi)
{
}

HostAvchSearchQuery::HostAvchSearchQuery() : m_ohfi((SceUInt64)-1)
{
}

HostAvchFlags::HostAvchFlags() : m_bits(0)
{
}

bool HostAvchFlags::IsContentType(int type) const
{
	SceUInt32 bit;

	switch (type) {
	case 2:
		bit = m_bits & 1;
		break;
	case 3:
		bit = m_bits & 2;
		break;
	case 4:
		bit = m_bits & 4;
		break;
	default:
		return false;
	}
	return bit != 0;
}

HostAvchObjectInfo::HostAvchObjectInfo()
	: m_kind(0), m_ohfi((SceUInt64)-1), m_ohfiParent((SceUInt64)-1), m_isNew(true), m_status(0)
{
}

HostAvchObjectInfo::HostAvchObjectInfo(const HostAvchObjectInfo &other)
	: m_kind(other.m_kind), m_ohfi(other.m_ohfi), m_ohfiParent(other.m_ohfiParent),
	  m_isNew(other.m_isNew), m_status(other.m_status), m_title(other.m_title),
	  m_path(other.m_path), m_properties(other.m_properties)
{
}

int HostAvchObjectInfo::GetProperty(int id, HostAvchPropertyValue *value) const
{
	if (id == HOST_AVCH_PROPERTY_TITLE) {
		value->m_string = m_title;
		value->m_id = HOST_AVCH_PROPERTY_TITLE;
		value->m_type = HOST_AVCH_PROPERTY_TYPE_STRING;
		return 0;
	}
	return m_properties.Get(id, value);
}

bool HostAvchObjectInfo::IsTitleReplacementRequired() const
{
	if (m_kind == 1) {
		HostAvchPropertyValue value;

		if (GetProperty(HOST_AVCH_PROPERTY_IS_TITLE_REPLACEMENT_REQUIRED, &value) != 0)
			return false;
		return value.m_bool;
	}
	return false;
}

int HostAvchObjectInfo::GetFolderType() const
{
	int type = 0;

	if (m_kind == 1) {
		HostAvchPropertyValue value;

		if (GetProperty(HOST_AVCH_PROPERTY_FOLDER_TYPE, &value) != 0)
			return type;
		type = value.m_int;
	}
	return type;
}

HostAvchFlags &HostAvchFlags::SetContentType(int type)
{
	switch (type) {
	case 2:
		m_bits |= 1;
		break;
	case 3:
		m_bits |= 2;
		break;
	case 4:
		m_bits |= 4;
		break;
	}
	return *this;
}

HostAvchFlags &HostAvchFlags::Set(SceUInt32 bits)
{
	m_bits |= bits;
	return *this;
}

HostAvchFlags &HostAvchFlags::SetSkipExisting(bool enable)
{
	if (enable)
		m_bits |= 0x10000;
	else
		m_bits &= ~0x10000;
	return *this;
}

HostAvchFlags &HostAvchFlags::SetUnknownFolder(bool enable)
{
	if (enable)
		m_bits |= 0x20000;
	else
		m_bits &= ~0x20000;
	return *this;
}

HostAvchFlags &HostAvchFlags::SetRegisterOnly(bool enable)
{
	if (enable)
		m_bits |= 0x40000;
	else
		m_bits &= ~0x40000;
	return *this;
}

HostAvchFolderInfo::HostAvchFolderInfo() : m_hasFolderType(false)
{
}

bool HostAvchFolderInfo::HasFolderType() const
{
	return m_hasFolderType;
}

int HostAvchFolderInfo::SetFolderType(const int *type)
{
	HostAvchPropertyVar var;

	var.SetInt(HOST_AVCH_PROPERTY_FOLDER_TYPE, *type);
	m_properties.m_values.push_back(var.m_value);
	m_kind = 1;
	m_hasFolderType = true;
	return 0;
}

HostAvchBrowseParam::HostAvchBrowseParam()
{
	m_ohfi = 170;
	m_offset = 0;
	m_count = 50;
	m_retryCount = 5;
	m_cancelCb = NULL;
	m_cancelArg = NULL;
	m_maxCount = 1;
}

HostAvchQueryParam::HostAvchQueryParam()
	: m_ohfi((SceUInt64)-1), m_offset(0), m_count(-2), m_rawItemCb(NULL), m_itemCb(NULL),
	  m_itemArg(NULL), m_cancelCb(NULL), m_cancelArg(NULL), m_countOnly(false),
	  m_excludeFolders(false), m_refresh(false)
{
}

HostAvchQueryParam::HostAvchQueryParam(SceUInt64 ohfi, int offset, int count)
	: m_ohfi(ohfi), m_offset(offset), m_count(count), m_rawItemCb(NULL), m_itemCb(NULL),
	  m_itemArg(NULL), m_cancelCb(NULL), m_cancelArg(NULL), m_countOnly(false),
	  m_excludeFolders(false), m_refresh(false)
{
}

HostAvchBrowseParam::HostAvchBrowseParam(const HostAvchBrowseParam &other)
	: m_ohfi(other.m_ohfi), m_offset(other.m_offset), m_count(other.m_count),
	  m_retryCount(other.m_retryCount), m_cancelCb(other.m_cancelCb),
	  m_cancelArg(other.m_cancelArg), m_maxCount(other.m_maxCount),
	  m_target(other.m_target)
{
}

HostAvchQueryParam::HostAvchQueryParam(const HostAvchQueryParam &other)
	: m_ohfi(other.m_ohfi), m_offset(other.m_offset), m_count(other.m_count),
	  m_rawItemCb(other.m_rawItemCb), m_itemCb(other.m_itemCb), m_itemArg(other.m_itemArg),
	  m_cancelCb(other.m_cancelCb), m_cancelArg(other.m_cancelArg), m_browse(other.m_browse),
	  m_countOnly(other.m_countOnly), m_excludeFolders(other.m_excludeFolders),
	  m_refresh(other.m_refresh)
{
}

HostAvchFilterParam::HostAvchFilterParam(void *userdata, int stage, paf::vector<int> *propertyIds)
	: m_userdata(userdata), m_stage(stage), m_propertyIds(propertyIds)
{
}

HostAvchCallback::HostAvchCallback(void *func, void *userdata)
	: m_func(func), m_userdata(userdata)
{
}

int HostAvchFolderHandler::onFolderEntered(const HostAvchFolderPrepareInfo *info,
				     HostAvchFolderPrepareOption *option)
{
	option->m_maxItemCount = HOST_AVCH_DEFAULT_MAX_ITEM_COUNT;
	return HOST_AVCH_STATUS_SKIP;
}

int HostAvchFolderHandler::getNumOfOverallCopyItems(const HostAvchFolderCountInfo *info, int *count)
{
	return HOST_AVCH_STATUS_DEFAULT;
}

int HostAvchFolderHandler::onFolderConflictCheck(const HostAvchFolderLookupInfo *info, SceInt64 *listId)
{
	return HOST_AVCH_STATUS_OK;
}

int HostAvchFolderHandler::onContentConflictCheck(const HostAvchContentLookupInfo *info,
						   HostAvchContentConflict *conflict)
{
	return HOST_AVCH_STATUS_DEFAULT;
}

int HostAvchFolderHandler::onFolderRegister(const HostAvchFolderRegisterInfo *info, SceInt64 *listId)
{
	return HOST_AVCH_STATUS_OK;
}

int HostAvchFolderHandler::onContentRegistered(const HostAvchCopiedItemInfo *info, SceInt64 *itemId)
{
	return HOST_AVCH_STATUS_OK;
}

HostAvchBrowseParam::HostAvchBrowseParam(const HostAvchFolderInfo &target)
{
	m_ohfi = 170;
	m_offset = 0;
	m_count = 50;
	m_retryCount = 5;
	m_cancelCb = NULL;
	m_cancelArg = NULL;
	m_maxCount = 1;
	m_target = target;
}

const char *HostAvchPropertyValue::GetPropertyName(int id)
{
	const HostAvchPropertyInfo *info;

	for (info = s_propertyTable; info->name != NULL; info++) {
		if (info->id == id)
			return info->name;
	}
	return "";
}

void avchRemoveFileAndDir(const char *file, const char *dir)
{
	if (file != NULL)
		sceIoRemove(file);
	if (dir != NULL)
		sceIoRmdir(dir);
}

void avchClearObjectData(MtpClientObjectData *info)
{
	if (info != NULL)
		sce_paf_memset(info, 0, sizeof(*info));
}

int avchGetCollaboContentType(int type)
{
	switch (type) {
	case 2:
		return 1;
	case 3:
		return 2;
	case 4:
		return 3;
	}
	return 0;
}

/* name cut to fit, keeping what follows its last dot */
int avchTruncateFileName(const paf::string &name, paf::string *out, SceSize outSize,
			 SceSize maxSize)
{
	paf::string ext;
	SceUInt32 srcLen = 0;
	SceUInt32 outLen = 0;
	SceCesUcsContext ces;
	int ret;

	SceSize dot = name.find_last_of(".", name.size(), 1);

	ext = name.substr(dot, name.size() - dot);
	SceSize extSize = ext.size() + 1;
	ret = sceCesUcsContextInit(&ces);
	if (ret >= 0) {
		out->resize(outSize);
		ret = sceCesUtf8StrToCopyStr(&ces, (const uint8_t *)name.c_str(),
					     maxSize - extSize, &srcLen, (uint8_t *)&out->at(0),
					     outSize, &outLen);
		if (ret == SCE_CES_ERROR_SRC_BUFFER_END)
			ret = 0;
		if (ret >= 0) {
			out->resize(outLen);
			out->append(ext);
		}
	}
	return ret;
}

/* name cut to fit, keeping what follows its last but one dot */
int avchTruncateFileNameKeepTwoExtensions(const paf::string &name, paf::string *out,
					  SceSize outSize, SceSize maxSize)
{
	paf::string ext;
	SceUInt32 srcLen = 0;
	SceUInt32 outLen = 0;
	SceCesUcsContext ces;
	int ret;

	SceSize dot = name.find_last_of(".", name.find_last_of(".", name.size(), 1) - 1, 1);

	ext = name.substr(dot, name.size() - dot);
	SceSize extSize = ext.size() + 1;
	ret = sceCesUcsContextInit(&ces);
	if (ret >= 0) {
		out->resize(outSize);
		ret = sceCesUtf8StrToCopyStr(&ces, (const uint8_t *)name.c_str(),
					     maxSize - extSize, &srcLen, (uint8_t *)&out->at(0),
					     outSize, &outLen);
		if (ret == SCE_CES_ERROR_SRC_BUFFER_END)
			ret = 0;
		if (ret >= 0) {
			out->resize(outLen);
			out->append(ext);
		}
	}
	return ret;
}

/* the characters of str, up to maxChars; -1 for a bad sequence */
int avchGetUtf8CharCount(const paf::string &str, int maxChars, SceUInt32 *byteSize)
{
	SceSize size = str.size();
	SceSize left = size;
	SceUInt32 offset = 0;
	int count = 0;

	if (byteSize != NULL)
		*byteSize = 0;
	if (size != 0) {
		do {
			SceUInt32 codeSize = 0;

			if (sceCesUtf8CheckCode((const uint8_t *)str.c_str() + offset, left,
						&codeSize) != 0) {
				count = -1;
				break;
			}
			count++;
			offset += codeSize;
			left -= codeSize;
			if (count == maxChars) {
				if (byteSize != NULL)
					*byteSize = offset;
				break;
			}
		} while (size > offset);
	}
	return count;
}

/* the first maxChars characters of str */
int avchTruncateUtf8(const paf::string &str, paf::string *out, int maxChars)
{
	SceUInt32 srcLen = 0;
	SceUInt32 outLen = 0;
	SceCesUcsContext ces;
	SceSize size;
	SceSize left;
	SceUInt32 offset;
	int ret;

	ret = sceCesUcsContextInit(&ces);
	if (ret < 0)
		return ret;
	size = str.size();
	offset = 0;
	left = size;
	if (size != 0) {
		int count = 0;

		do {
			SceUInt32 codeSize = 0;

			if (sceCesUtf8CheckCode((const uint8_t *)str.c_str() + offset, left,
						&codeSize) != 0) {
				offset = 0;
				break;
			}
			count++;
			offset += codeSize;
			left -= codeSize;
			if (count == maxChars)
				break;
			if (size <= offset) {
				offset = 0;
				break;
			}
		} while (true);
	}
	out->resize(offset);
	ret = sceCesUtf8StrToCopyStr(&ces, (const uint8_t *)str.c_str(), offset, &srcLen,
				     (uint8_t *)&out->at(0), offset, &outLen);
	if (ret < 0) {
		if (ret != SCE_CES_ERROR_SRC_BUFFER_END)
			return ret;
		ret = 0;
	}
	out->resize(outLen);
	return ret;
}

/* src, cut to fit maxSize bytes on a character boundary */
int avchCopyUtf8(const char *src, paf::string *out, SceSize maxSize)
{
	SceUInt32 srcLen = 0;
	SceUInt32 outLen = 0;
	SceCesUcsContext ces;
	int ret = 0;

	if (sce_paf_strlen(src) < maxSize) {
		out->assign(src, src != NULL ? sce_paf_strlen(src) : 0);
		return ret;
	}
	ret = sceCesUcsContextInit(&ces);
	if (ret < 0)
		return ret;
	out->resize(maxSize);
	ret = sceCesUtf8StrToCopyStr(&ces, (const uint8_t *)src, maxSize, &srcLen,
				     (uint8_t *)&out->at(0), maxSize, &outLen);
	if (ret < 0) {
		if (ret != SCE_CES_ERROR_SRC_BUFFER_END)
			return ret;
		ret = 0;
	}
	out->resize(outLen);
	return ret;
}
