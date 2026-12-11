/*
 * SceAvContentHandler: the usage counters a finished call adds to (0x8100F42C..0x8100F548).
 * The file name is ours.
 */

#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

/* counts the items the call copied against the link it used */
void HostAvchStatusMgr::recordUsage(int contentType)
{
	if (m_copiedCount != 0) {
		int id = getUsageId(contentType, avchGetLinkedHostKind());

		if (id != 0) {
			consoleInfoFileAddInt(id, m_copiedCount, 0);
			consoleInfoFileAddInt(g_avchMode != 0 ? 274 : 273, 1, 0);
		}
	}
}

/* the counters run photo, music, video from the first one of a link (name ours) */
__attribute__((noinline)) void avchAddContentOffset(int *id, int contentType)
{
	switch (contentType) {
	case 2:
		*id += 2;
		break;
	case 3:
		*id += 1;
		break;
	}
}

int HostAvchRegisterStatusMgr::getUsageId(int contentType, int hostKind)
{
	int id;

	switch (hostKind) {
	case 1:
		id = 55;
		break;
	case 2:
		id = 67;
		break;
	case 3:
		id = 79;
		break;
	case 4:
		id = 196;
		break;
	default:
		return 0;
	}
	avchAddContentOffset(&id, contentType);
	return id;
}

int HostAvchExportStatusMgr::getUsageId(int contentType, int hostKind)
{
	int id;

	switch (hostKind) {
	case 1:
		id = 103;
		break;
	case 2:
		id = 115;
		break;
	case 3:
		id = 127;
		break;
	case 4:
		id = 208;
		break;
	default:
		return 0;
	}
	avchAddContentOffset(&id, contentType);
	return id;
}

HostAvchFolderFinder::HostAvchFolderFinder(MtpClientManager *mtpClientManager,
					   AvContentHandlerBase *handler)
	: m_mtpClientManager(mtpClientManager), m_handler(handler), m_canceled(false)
{
}

int HostAvchFolderFinder::browseContents(const HostAvchQueryParam &query,
					  HostAvchObjectCallback callback)
{
	if (callback == NULL)
		sceClibPrintf("AVCH: !!assert %d:%s(): cbfunc \n", 82, "browseContents");
	m_canceled = false;

	HostAvchQueryParam param(query);
	int handle = m_handler->toMtpHandle(param.m_ohfi);
	int ret = avchGetNumOfObjects(param.m_ohfi);

	if (ret >= 0) {
		if (!m_canceled &&
		    (query.m_cancelCb == NULL || !query.m_cancelCb(query.m_cancelArg))) {
			SceUInt32 count = ret;

			if (param.m_count == -2 || count < (SceUInt32)param.m_count)
				param.m_count = count;
			onListed(count);
			ret = m_mtpClientManager->BeginGetObjectMetadata(handle, param.m_offset,
									  param.m_count, 0);
			if (ret >= 0)
				ret = m_handler->parseRecvMetadata(callback, this, NULL, param.m_ohfi);
			if (ret != 0 || m_canceled)
				m_mtpClientManager->CancelExecution();

			int end = m_mtpClientManager->EndGetObjectMetadata();

			if (end != 0 && ret == 0 && !m_canceled)
				ret = end;
			return ret;
		}
		ret = SCE_AVCH_ERROR_ABORTED;
	}
	return ret;
}

int HostAvchFolderFinder::find(const HostAvchBrowseParam &param)
{
	m_found.clear();
	m_pending.clear();
	m_browse = param;

	SceUInt64 ohfi = param.m_ohfi;
	HostAvchPropertyValue folderType;
	int ret = param.m_target.m_properties.Get(HOST_AVCH_PROPERTY_FOLDER_TYPE, &folderType);

	if (ret != 0)
		return ret;
	for (;;) {
		HostAvchQueryParam query(ohfi, param.m_offset, param.m_count);

		query.m_cancelCb = param.m_cancelCb;
		query.m_cancelArg = param.m_cancelArg;
		ret = browseContents(query, onObject);
		if (ret != 0)
			break;
		if (m_found.size() != 0)
			break;
		if (m_canceled || (query.m_cancelCb != NULL && query.m_cancelCb(query.m_cancelArg))) {
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}
		if (m_pending.size() == 0)
			break;
		ohfi = m_pending[0];
		m_pending.erase(m_pending.begin());
	}
	if (ret == 0 && m_found.size() == 0)
		ret = SCE_AVCH_INFO_EMPTY_DATA;
	return ret;
}

SceUInt64 HostAvchFolderFinder::getFound(SceUInt32 index)
{
	if (m_found.size() != 0 && index < m_found.size())
		return m_found[index];
	return (SceUInt64)-1;
}

void HostAvchFolderFinder::onObject(HostAvchObjectInfo &info, void *userdata)
{
	HostAvchFolderFinder *finder = (HostAvchFolderFinder *)userdata;

	if (info.m_kind != AVCH_KIND_FOLDER)
		return;

	HostAvchPropertyValue folderType;

	if (info.m_properties.Get(HOST_AVCH_PROPERTY_FOLDER_TYPE, &folderType) != 0)
		return;
	if (folderType.m_int == finder->m_browse.m_target.GetFolderType()) {
		finder->m_found.push_back(info.m_ohfi);
		if ((SceUInt32)finder->m_browse.m_maxCount <= finder->m_found.size())
			finder->m_canceled = true;
	} else {
		finder->m_pending.push_back(info.m_ohfi);
	}
}
