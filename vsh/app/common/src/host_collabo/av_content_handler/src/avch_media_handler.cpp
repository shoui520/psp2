/*
 * SceAvContentHandler: what the photo, music and video handlers share. The file name is ours;
 * Sony's code for it starts at 0x81021E20.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <file/localfile.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

AvContentHandlerMedia::AvContentHandlerMedia() : AvContentHandlerBase(NULL)
{
}

AvContentHandlerMedia::~AvContentHandlerMedia()
{
}

/* the call state after a skipped item's open transaction was committed */
#define AVCH_STATE_SKIP_COMMITTED	61

/* HostAvchStatusMgr::m_state while an item's data is received */
#define AVCH_STATE_RECEIVING		9

/* the call states around the folder handler's calls for a folder copy's item */
#define AVCH_STATE_FOLDER_ITEM			27
#define AVCH_STATE_FOLDER_REGISTERING		72
#define AVCH_STATE_FOLDER_REGISTERED		73
#define AVCH_STATE_CONTENT_NOTIFYING		74
#define AVCH_STATE_CONTENT_NOTIFIED		75

/* an item whose copy had started; an item done, or failed (names ours) */
#define AVCH_STATE_COPY_STARTED			20
#define AVCH_STATE_ITEM_DONE			35
#define AVCH_STATE_ITEM_FAILED			60
#define AVCH_STATE_CONTENT_CHECKING		70
#define AVCH_STATE_CONTENT_CHECKED		71

/* what HostAvchFolderRegisterInfo::m_kind gives */
#define AVCH_FOLDER_KIND_IMPORT			1
#define AVCH_FOLDER_KIND_COPY			2

/* the content type whose imports the folder handler hears about too */
#define AVCH_CONTENT_TYPE_MUSIC			2

int AvContentHandlerMedia::notifyContentRegistered(HostAvchCopyItem *item, int kind)
{
	int ret = SCE_OK;

	if (item->m_folderState.get() != NULL) {
		HostAvchStatusMgr *status = item->m_statusMgr;
		int conflict = item->m_conflictResult;

		if (status->m_contentType == AVCH_CONTENT_TYPE_MUSIC || conflict != AVCH_CONFLICT_SKIP) {
			SceInt64 itemId = -1;
			HostAvchCopiedItemInfo info;

			info.m_srcHandle = item->m_srcHandle;
			info.m_listId = item->m_folderState->m_listId;
			info.m_ohfi = conflict == AVCH_CONFLICT_SKIP ? item->m_dstOhfi : item->m_registeredOhfi;
			info.m_kind = kind;
			status->SetState(AVCH_STATE_CONTENT_NOTIFYING, NULL);

			int answer = m_folderHandler->onContentRegistered(&info, &itemId);

			item->m_statusMgr->SetState(AVCH_STATE_CONTENT_NOTIFIED, NULL);
			if (answer == HOST_AVCH_STATUS_ERROR || answer == HOST_AVCH_STATUS_SKIP)
				ret = SCE_AVCH_ERROR_ABORTED;
		}
	}
	return ret;
}

int AvContentHandlerMedia::registerItemFolder(HostAvchCopyItem *item, int kind)
{
	HostAvchFolderState *state = item->m_folderState.get();
	int ret = SCE_OK;

	if (state != NULL && !state->m_registered) {
		SceInt64 listId = -1;
		HostAvchFolderRegisterInfo info;

		info.m_parentListId = state->m_parentListId;
		info.m_kind = kind;
		item->m_statusMgr->SetState(AVCH_STATE_FOLDER_REGISTERING, NULL);

		int answer = m_folderHandler->onFolderRegister(&info, &listId);

		item->m_statusMgr->SetState(AVCH_STATE_FOLDER_REGISTERED, NULL);
		if (answer == HOST_AVCH_STATUS_OK || answer == HOST_AVCH_STATUS_SKIP) {
			item->m_folderState->m_listId = listId;
			item->m_folderState->m_registered = true;
		} else {
			ret = SCE_AVCH_ERROR_ABORTED;
		}
	}
	return ret;
}

int AvContentHandlerMedia::importRegisterContent(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (item->m_conflictResult != AVCH_CONFLICT_SKIP) {
		ret = AvContentHandlerBase::importRegisterContent(item);
		if (ret != SCE_OK)
			return ret;
	}
	if (avchGetOhfiStorage(item->m_srcHandle) != 1 && item->m_statusMgr->m_countAll) {
		if (item->m_folderState->m_quiet) {
			ret = notifyContentRegistered(item, AVCH_FOLDER_KIND_IMPORT);
		} else {
			item->m_statusMgr->SetState(AVCH_STATE_FOLDER_ITEM, item);
			ret = notifyContentRegistered(item, AVCH_FOLDER_KIND_COPY);
		}
	}
	return ret;
}

int AvContentHandlerMedia::checkCopyResult(HostAvchCopyItem *item)
{
	HostAvchStatusMgr *status = item->m_statusMgr;
	int ret = SCE_OK;

	if (item->m_conflictResult == AVCH_CONFLICT_SKIP) {
		if (status->isInTransaction()) {
			ret = commitItemTransaction(item);
			item->m_statusMgr->SetState(AVCH_STATE_SKIP_COMMITTED, item);
		}
	} else {
		if (status->m_state == AVCH_STATE_RECEIVING)
			importFinishItem(item);
		commitItemTransaction(item);
		ret = importReceiveItem(item);
	}
	if (ret == SCE_OK && item->m_conflictOption == 0)
		ret = beginItemTransaction(item);
	if (ret != SCE_OK)
		item->m_error = ret;
	return ret;
}

/*
 * An overwrite that kept the old file while the new one never arrived puts the old file back;
 * otherwise the item's folder is registered (in a folder copy) and the item filed.
 */
int AvContentHandlerMedia::copyItem(HostAvchCopyItem *item)
{
	int ret = SCE_OK;

	if (item->m_conflictResult == AVCH_CONFLICT_OVERWRITE && item->m_hasBackup &&
	    !paf::LocalFile::IsFile(item->m_path.c_str())) {
		item->m_path = item->m_backupPath;
		item->m_backupPath.clear();
		item->m_hasBackup = false;
	} else {
		if (item->m_statusMgr->m_countAll) {
			ret = registerItemFolder(item, AVCH_FOLDER_KIND_COPY);
			if (ret != SCE_OK)
				return ret;
		}
		ret = AvContentHandlerBase::copyItem(item);
		if (ret != SCE_OK)
			item->m_error = ret;
	}
	return ret;
}

/*
 * In a folder copy the folder handler says what the item conflicts with, from the properties the
 * status reports; left to the handler, the item is checked as any other.
 */
int AvContentHandlerMedia::importPrepareItem(HostAvchCopyItem *item)
{
	int ret;

	if (item->m_statusMgr->m_countAll) {
		HostAvchContentLookupInfo info;
		HostAvchContentConflict conflict;

		info.m_srcHandle = item->m_srcHandle;
		info.m_kind = AVCH_FOLDER_KIND_COPY;

		paf::vector<int>::iterator it = item->m_statusMgr->m_itemIndices.begin();
		paf::vector<int>::iterator end = item->m_statusMgr->m_itemIndices.end();
		HostAvchPropertyValue value;

		for (; it != end; ++it) {
			if (item->m_properties.Get(*it, &value) == SCE_OK)
				info.m_properties.push_back(value);
		}
		item->m_statusMgr->SetState(AVCH_STATE_CONTENT_CHECKING, NULL);

		int answer = m_folderHandler->onContentConflictCheck(&info, &conflict);

		item->m_statusMgr->SetState(AVCH_STATE_CONTENT_CHECKED, NULL);
		if (answer == HOST_AVCH_STATUS_ERROR || answer == HOST_AVCH_STATUS_SKIP)
			return SCE_AVCH_ERROR_ABORTED;
		if (answer == HOST_AVCH_STATUS_DEFAULT) {
			ret = AvContentHandlerBase::importPrepareItem(item);
			if (item->m_dstOhfi != (SceUInt64)-1)
				item->m_registeredOhfi = item->m_dstOhfi;
			return ret;
		}
		ret = readItemSize(item);
		if (ret != SCE_OK)
			return ret;
		if (conflict.m_ohfi == (SceUInt64)-1)
			return SCE_OK;
		item->m_dstOhfi = conflict.m_ohfi;
		item->m_dstName = conflict.m_name;
		return SCE_OK;
	} else {
		ret = AvContentHandlerBase::importPrepareItem(item);
	}
	return ret;
}

/* the item's info came: the copy is checked, then made (an item the copy started is made) */
int AvContentHandlerMedia::onObjectInfoReceived(HostAvchCopyItem *item)
{
	int ret;

	if (item->m_statusMgr->m_state == AVCH_STATE_COPY_STARTED) {
		ret = copyItem(item);
	} else {
		ret = checkCopyResult(item);
		if (ret == SCE_OK && item->m_conflictOption == 0) {
			if (item->m_record.get() == NULL && isCanceled(item->m_statusMgr)) {
				m_mtpClientManager->RequestCancel();
				ret = SCE_AVCH_ERROR_ABORTED;
			} else {
				ret = copyItem(item);
			}
		}
	}
	MetagenSession::setReceivingItem(false);
	MetagenSession::setFinishingCopy(false);
	if (ret != SCE_OK)
		item->m_statusMgr->SetState(AVCH_STATE_ITEM_FAILED, item);
	else
		item->m_statusMgr->SetState(AVCH_STATE_ITEM_DONE, item);
	return ret;
}
