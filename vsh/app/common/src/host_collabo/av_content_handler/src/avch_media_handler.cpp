/*
 * SceAvContentHandler: what the photo, music and video handlers share. The file name is ours;
 * Sony's code for it starts at 0x81021E20.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <file/localfile.h>
#include <common/string_util.h>
#include <kernel/iofilemgr.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"
#include <content_operation/content_operation.h>

/* the copies of a folder state and a property request call the copy constructors out of line */
PAF_VECTOR_NOINLINE_COPY(SceUInt64)
PAF_VECTOR_NOINLINE_COPY(int)

AvContentHandlerMedia::AvContentHandlerMedia() : AvContentHandlerBase(NULL)
{
}

AvContentHandlerMedia::~AvContentHandlerMedia()
{
}

/* a commit of metagen's transaction (names ours) */
#define AVCH_STATE_METAGEN_COMMITTING		15
#define AVCH_STATE_METAGEN_COMMITTED		16

/* the folder handler's calls for a folder a copy goes into (names ours) */
#define AVCH_STATE_FOLDER_SKIPPED		59
#define AVCH_STATE_FOLDER_ENTERING		64
#define AVCH_STATE_FOLDER_ENTERED		65
#define AVCH_STATE_FOLDER_CHECKING		68
#define AVCH_STATE_FOLDER_CHECKED		69

/* what avchGetOhfiStorage() says of an object a folder copy meets (names ours) */
#define AVCH_OHFI_STORAGE_FOLDER	1
#define AVCH_OHFI_STORAGE_GROUPED	2

/*
 * copyObjects() for the objects of one folder of a folder copy: each item files under state's
 * folder, and *listId follows the list the folder handler gives the folder. A paused background
 * copy resumes in the folder it stopped in.
 */
int AvContentHandlerMedia::copyFolderObjects(const HostAvchOhfiList *objects,
					     HostAvchStatusMgr *status, HostAvchFolderState *state,
					     SceUInt64 *listId)
{
	int ret = SCE_OK;
	paf::vector<paf::common::SharedPtr<HostAvchItem> > items;

	items.reserve(AVCH_COPY_ITEM_RING);
	items.resize(AVCH_COPY_ITEM_RING);
	m_registerItems.clear();

	HostAvchOhfiList::iterator it(objects->ptr);
	HostAvchOhfiList::iterator end(objects->ptr + objects->count);
	paf::vector<paf::common::SharedPtr<HostAvchItem> >::iterator slot = items.begin();

	status->m_groupOhfi = (SceUInt64)-1;
	status->m_groupProperties->m_values.clear();
	if (g_avchMode == 1) {
		slot->reset(new HostAvchCopyItem(status, (SceUInt64)-1));
		m_hostConnection->readItem(*slot);
	}
	if (g_avchMode == 1 && *listId != (SceUInt64)-1 && slot->get() != NULL &&
	    copyItemOf(*slot)->m_folderState->m_listId == *listId) {
		for (; slot != items.end(); ++slot) {
			int error = (*slot)->m_error;

			avchConvertError(&error, NULL);
			if (error == SCE_AVCH_ERROR_PAUSED)
				break;
		}
		if (slot == items.end())
			ret = SCE_AVCH_ERROR_INTERNAL_ERROR;
		for (; it != HostAvchOhfiList::iterator(objects->ptr + objects->count); ++it) {
			if (*it == copyItemOf(*slot)->m_srcHandle)
				break;
		}
	}
	status->m_atLastObject = false;

	SceUInt64 last = (SceUInt64)-1;

	if (objects->size() != 0)
		last = (*objects)[objects->size() - 1];

	SceUInt32 count = 0;

	if (it != end) {
		do {
			status->SetState(AVCH_STATE_COPY_OBJECT, NULL);

			SceUInt64 ohfi = *it;

			if (ohfi == last)
				status->m_atLastObject = true;
			if (status->m_groupOhfi != (SceUInt64)-1) {
				ohfi = status->m_groupOhfi;
				status->m_groupOhfi = (SceUInt64)-1;
			}

			int error;

			if (slot->get() != NULL && (error = (*slot)->m_error,
						    avchConvertError(&error, NULL),
						    error == SCE_AVCH_ERROR_PAUSED) &&
			    *listId != (SceUInt64)-1 &&
			    copyItemOf(*slot)->m_folderState->m_listId == *listId) {
				(*slot)->m_error = SCE_OK;
			} else {
				slot->reset(new HostAvchCopyItem(status, ohfi));

				HostAvchFolderState *folder = new HostAvchFolderState();

				*folder = *state;
				copyItemOf(*slot)->m_folderState.reset(folder);
				copyItemOf(*slot)->m_folderState->m_listId = *listId;
			}

			/* metagen commits every m_metagenManualTx objects */
			if (m_initParam.m_metagenManualTx != 0 &&
			    count % m_initParam.m_metagenManualTx == 0) {
				if ((*slot)->m_statusMgr->isInTransaction() && m_metagen != NULL)
					(*slot)->m_statusMgr->setCommitTransaction(true);
				if (m_metagen != NULL)
					(*slot)->m_statusMgr->setBeginTransaction(true);
			}
			ret = receiveObjectInfo(copyItemOf(*slot)), count++;
			*state = *copyItemOf(*slot)->m_folderState;
			if (m_paused) {
				(*slot)->m_error = SCE_AVCH_ERROR_PAUSED;
				m_hostConnection->writeItem(*slot);
				ret = SCE_AVCH_ERROR_PAUSED;
				break;
			}
			if (ret != SCE_OK) {
				if ((SceUInt8)status->reportError(0, ohfi, (SceUInt64)-1, ret, NULL,
								  HostAvchObjectRef(ohfi)) ==
				    HOST_AVCH_STATUS_ERROR) {
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
				if ((*slot)->m_path.find(".part") != paf::string::npos)
					avchRemoveFileAndDir((*slot)->m_path.c_str(), NULL);
				ret = SCE_OK;
			}
			if (copyItemOf(*slot)->m_folderState->m_listId != *listId)
				*listId = copyItemOf(*slot)->m_folderState->m_listId;
			if ((*slot)->m_conflictOption == 4)
				break;
			if ((*slot)->m_conflictResult != AVCH_CONFLICT_SKIP)
				++slot;
			/* the group's object is copied before the list's next */
			if (status->m_groupOhfi != (SceUInt64)-1)
				--it;
			if (slot == items.end())
				slot = items.begin();
			++it;
		} while (it != end);
	}

	int error = ret;

	avchConvertError(&error, NULL);
	if (error == SCE_AVCH_ERROR_ABORTED) {
		paf::vector<paf::common::SharedPtr<HostAvchItem> >::iterator item = items.begin();

		commitItemTransaction(copyItemOf(*item));
		for (; item != items.end(); ++item) {
			HostAvchCopyItem *copy = copyItemOf(*item);

			if (copy == NULL)
				break;
			if (copy->m_conflictResult == AVCH_CONFLICT_OVERWRITE && copy->m_hasBackup) {
				paf::string path = copyItemOf(*item)->m_dir + '/' +
						    paf::common::StripFilename(
							    copyItemOf(*item)->m_backupPath, "FE");

				avchRemoveFileAndDir(path.c_str(), NULL);
				copyItemOf(*item)->m_backupPath.assign(NULL, 0);
				copyItemOf(*item)->m_hasBackup = false;
			}

			int itemError = (*item)->m_error;

			avchConvertError(&itemError, NULL);
			if (itemError == SCE_AVCH_ERROR_ABORTED) {
				if (copyItemOf(*item)->m_conflictResult != AVCH_CONFLICT_OVERWRITE)
					exportFinishItem(copyItemOf(*item));
				if ((*item)->m_statusMgr->isInTransaction() && m_metagen != NULL) {
					(*item)->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTING, NULL);
					m_metagen->endTransaction(METAGEN_SESSION_ROLLBACK);
					(*item)->m_statusMgr->SetState(AVCH_STATE_METAGEN_COMMITTED, NULL);
					(*item)->m_statusMgr->setInTransaction(false);
				}
			}
		}
	}
	for (paf::vector<paf::common::SharedPtr<HostAvchItem> >::iterator item = items.begin();
	     item != items.end(); ++item)
		item->reset();
	return ret;
}

/* a folder query's object callback: takes the objects other than folders, up to the limit */
static void collectFolderObject(const HostAvchObjectInfo &object, void *userdata)
{
	HostAvchFolderPath *path = static_cast<HostAvchFolderPath *>(userdata);

	if (avchGetOhfiStorage(object.m_ohfi) == AVCH_OHFI_STORAGE_FOLDER)
		return;
	if (path->m_limit > path->m_count) {
		path->m_ohfis.push_back(object.m_ohfi);
		path->m_count++;
	}
}

/*
 * Where a folder copy goes into folder ohfi: the folder handler is asked for the list the
 * folder's items go to and, unless the caller skips or keeps the folder, told it is entered.
 * objects gets what is copied: the folder itself when the handler takes it whole, else its
 * objects other than folders, up to the handler's maximum.
 */
int AvContentHandlerMedia::enterFolder(HostAvchFolderState *state, SceUInt64 ohfi,
				       SceUInt64 *listId, HostAvchStatusMgr *status,
				       HostAvchOhfiList *objects)
{
	state->m_parentListId = ohfi;

	HostAvchMetadataRequest request(ohfi);

	request.m_propertyIds = status->m_folderIndices;

	HostAvchPropertyList list;
	int ret = getSpecifiedMetadata(request, &list, status);

	if (ret != SCE_OK)
		return ret;

	HostAvchFolderLookupInfo lookup;
	SceInt64 folderListId = -1;

	lookup.m_ohfi = ohfi;
	lookup.m_kind = 1;
	lookup.m_properties = list.m_values;
	status->SetState(AVCH_STATE_FOLDER_CHECKING, NULL);

	int answer = m_folderHandler->onFolderConflictCheck(&lookup, &folderListId);

	status->SetState(AVCH_STATE_FOLDER_CHECKED, NULL);
	if (answer == HOST_AVCH_STATUS_ERROR)
		return SCE_AVCH_ERROR_ABORTED;
	if (folderListId != -1) {
		state->m_folderOhfi = folderListId;
		*listId = folderListId;

		HostAvchCopyItem item(status, ohfi);

		item.m_folderState.reset(new HostAvchFolderState(*state));
		item.m_dstOhfi = state->m_folderOhfi;
		answer = (SceUInt8)status->reportConflict(0, (SceUInt64)-1, ret, &item);
		state->m_folderStatus = answer;
		item.m_folderState->m_folderStatus = answer;
		if (answer == HOST_AVCH_STATUS_OK) {
			item.m_parentOhfi = ohfi;
			status->SetState(AVCH_STATE_FOLDER_SKIPPED, &item);
			return SCE_OK;
		}
		if (state->m_folderStatus == HOST_AVCH_STATUS_ERROR)
			return SCE_AVCH_ERROR_ABORTED;
		if (state->m_folderStatus != AVCH_CONFLICT_OVERWRITE &&
		    state->m_folderStatus != AVCH_CONFLICT_RENAME)
			return SCE_OK;
	}

	SceUInt32 count = avchGetNumOfObjects(ohfi);

	if (count == 0)
		return SCE_AVCH_INFO_EMPTY_DATA;

	HostAvchFolderPrepareInfo prepare;
	HostAvchFolderPrepareOption option;

	prepare.m_itemCount = count;
	prepare.m_ohfi = ohfi;
	answer = m_folderHandler->onFolderEntered(&prepare, &option);
	if (answer != HOST_AVCH_STATUS_OK && answer != HOST_AVCH_STATUS_SKIP)
		return SCE_AVCH_ERROR_ABORTED;
	state->m_path.m_limit = count < option.m_maxItemCount ? count : option.m_maxItemCount;
	status->SetState(AVCH_STATE_FOLDER_ENTERING, NULL);
	state->m_quiet = option.m_whole;
	status->SetState(AVCH_STATE_FOLDER_ENTERED, NULL);
	if (state->m_quiet) {
		HostAvchOhfiList folder;

		folder.push_back(ohfi);
		ret = importExpandIds(&folder, objects, status);
		if (ret != SCE_OK)
			return ret;
	} else {
		state->m_path.m_ohfis.clear();

		HostAvchQueryParam query(ohfi, 0, AVCH_QUERY_COUNT_ALL);

		query.m_itemCb = collectFolderObject;
		query.m_itemArg = &state->m_path;
		ret = queryObjects(query, 0, NULL, 0);
		if (ret != SCE_OK)
			return ret;
		HostAvchOhfiList::iterator end = state->m_path.m_ohfis.end();

		for (HostAvchOhfiList::iterator it = state->m_path.m_ohfis.begin(); it != end; ++it)
			objects->push_back(*it);
	}
	return ret;
}

/*
 * Copies the objects of folder ohfi under state: the folder handler is asked where the folder's
 * items go (enterFolder), and they are copied unless it takes the folder itself or skips it.
 */
int AvContentHandlerMedia::copyFolder(SceUInt64 ohfi, HostAvchFolderState *state,
				      HostAvchStatusMgr *status)
{
	HostAvchOhfiList objects;
	SceUInt64 listId = (SceUInt64)-1;
	int ret = enterFolder(state, ohfi, &listId, status, &objects);

	if (ret == SCE_AVCH_INFO_EMPTY_DATA)
		return SCE_OK;
	if (ret != SCE_OK)
		return ret;
	if (state->m_folderStatus == HOST_AVCH_STATUS_SKIP ||
	    state->m_folderStatus == HOST_AVCH_STATUS_OK)
		return SCE_OK;
	ret = copyFolderObjects(&objects, status, state, &listId);
	if (ret != SCE_OK) {
		int error = ret;

		avchConvertError(&error, NULL);
		return ret;
	}
	return ret;
}

/* the loose objects copied together (name ours) */
#define AVCH_LOOSE_OBJECT_BATCH		10

/*
 * Copies request: its folders one by one first, then the other objects in batches, grouped
 * ones up to ten at a time. A paused copy saves the pass and the position it stopped at; a
 * resumed one skips what was copied before.
 */
int AvContentHandlerMedia::copyFolders(const HostAvchOhfiList *request, HostAvchStatusMgr *status)
{
	bool inFolders = true;
	int resumeIndex = 0;
	int ret = SCE_OK;
	SceUInt32 index = 0;

	if (g_avchMode == 1)
		m_hostConnection->readResult(&inFolders, &resumeIndex);

	SceUInt32 count = request->size();
	SceUInt32 lastLoose = 0;

	for (; index < count; index++) {
		if (g_avchMode == 1) {
			if (!inFolders)
				break;
			if (index < (SceUInt32)resumeIndex)
				continue;
		}

		SceUInt64 ohfi = request->at(index);

		if (avchGetOhfiStorage(ohfi) != AVCH_OHFI_STORAGE_FOLDER) {
			lastLoose = index;
			continue;
		}

		HostAvchFolderState state;

		ret = copyFolder(ohfi, &state, status);
		if (ret != SCE_OK)
			break;
		if (state.m_folderStatus == HOST_AVCH_STATUS_SKIP ||
		    state.m_folderStatus == HOST_AVCH_STATUS_OK)
			continue;
	}
	if (ret != SCE_OK) {
		int error = ret;

		avchConvertError(&error, NULL);
		if (error == SCE_AVCH_ERROR_PAUSED)
			m_hostConnection->writeResult(true, index);
		return ret;
	}

	HostAvchOhfiList batch;
	HostAvchFolderState state;

	for (SceUInt32 i = 0; i < count; i++) {
		if (g_avchMode == 1 && !inFolders && i < (SceUInt32)resumeIndex)
			continue;

		SceUInt64 ohfi = request->at(i);

		if (avchGetOhfiStorage(ohfi) == AVCH_OHFI_STORAGE_FOLDER)
			continue;
		if (avchGetOhfiStorage(ohfi) == AVCH_OHFI_STORAGE_GROUPED) {
			batch.push_back(ohfi);
			if (batch.size() == AVCH_LOOSE_OBJECT_BATCH || i == count - 1 || i == lastLoose) {
				ret = copyLooseObjects(&batch, &state, status);
				batch.clear();
				if (ret != SCE_OK)
					break;
			}
		} else {
			batch.push_back(ohfi);
			ret = copyLooseObjects(&batch, &state, status);
			batch.clear();
			if (ret != SCE_OK)
				break;
		}
	}
	if (ret != SCE_OK) {
		int error = ret;

		avchConvertError(&error, NULL);
		if (error == SCE_AVCH_ERROR_PAUSED)
			m_hostConnection->writeResult(false, index);
		return ret;
	}
	return ret;
}

/*
 * Files loose objects under parent, the folder they are in on the host: the folder handler is
 * asked for the list the folder's items go to, and told the folder is entered. A folder the
 * caller skips as a whole is reported done.
 */
int AvContentHandlerMedia::registerLooseFolder(SceUInt64 parent, HostAvchFolderState *state,
					       SceUInt64 *listId, HostAvchStatusMgr *status)
{
	HostAvchMetadataRequest request(parent);

	request.m_propertyIds = status->m_folderIndices;

	HostAvchPropertyList list;
	int ret = getSpecifiedMetadata(request, &list, status);

	if (ret != SCE_OK)
		return ret;

	HostAvchFolderLookupInfo lookup;
	SceInt64 folderListId = -1;

	lookup.m_ohfi = parent;
	lookup.m_kind = 0;
	lookup.m_properties = list.m_values;
	status->SetState(AVCH_STATE_FOLDER_CHECKING, NULL);

	int answer = m_folderHandler->onFolderConflictCheck(&lookup, &folderListId);

	status->SetState(AVCH_STATE_FOLDER_CHECKED, NULL);
	if (answer == HOST_AVCH_STATUS_ERROR)
		return SCE_AVCH_ERROR_ABORTED;
	state->m_folderOhfi = folderListId;
	if (folderListId != -1) {
		*listId = folderListId;

		HostAvchCopyItem item(status, parent);

		item.m_folderState.reset(new HostAvchFolderState(*state));
		item.m_dstOhfi = state->m_folderOhfi;
		answer = (SceUInt8)status->reportConflict(0, (SceUInt64)-1, ret, &item);
		state->m_folderStatus = answer;
		item.m_folderState->m_folderStatus = answer;
		if (answer == HOST_AVCH_STATUS_OK) {
			item.m_parentOhfi = parent;
			status->SetState(AVCH_STATE_FOLDER_SKIPPED, &item);
			return ret;
		}
		if (state->m_folderStatus == HOST_AVCH_STATUS_ERROR)
			return SCE_AVCH_ERROR_ABORTED;
	}

	HostAvchFolderPrepareInfo prepare;
	HostAvchFolderPrepareOption option;

	prepare.m_itemCount = 1;
	prepare.m_ohfi = parent;
	prepare.m_properties = list.m_values;
	status->SetState(AVCH_STATE_FOLDER_ENTERING, NULL);
	answer = m_folderHandler->onFolderEntered(&prepare, &option);
	status->SetState(AVCH_STATE_FOLDER_ENTERED, NULL);
	if (answer == HOST_AVCH_STATUS_OK || answer == HOST_AVCH_STATUS_SKIP)
		return ret;
	return SCE_AVCH_ERROR_ABORTED;
}

/* the folder ohfi is in on the host: its parent property, as a folder handle */
int AvContentHandlerMedia::readParentFolder(SceUInt64 ohfi, SceUInt64 *parent,
					    HostAvchStatusMgr *status)
{
	HostAvchMetadataRequest request(ohfi);

	request.m_propertyIds.push_back(HOST_AVCH_PROPERTY_OHFI_PARENT);

	HostAvchPropertyList list;
	int ret = getSpecifiedMetadata(request, &list, status);

	if (ret != SCE_OK)
		return ret;

	HostAvchPropertyValue value;

	ret = list.Get(HOST_AVCH_PROPERTY_OHFI_PARENT, &value);
	if (ret == SCE_OK)
		*parent = (SceUInt64)value.m_int64 | (1ULL << (AVCH_OHFI_STORAGE_FOLDER + 32));
	return ret;
}

/*
 * Copies loose objects, all in the folder of the first: the folder is filed with the folder
 * handler the first time, then the objects go to the list it gave.
 */
int AvContentHandlerMedia::copyLooseObjects(const HostAvchOhfiList *objects,
					    HostAvchFolderState *state, HostAvchStatusMgr *status)
{
	SceUInt64 listId = (SceUInt64)-1;

	if (!state->m_registered) {
		int ret = readParentFolder(objects->at(0), &state->m_parentListId, status);

		if (ret != SCE_OK)
			return ret;
		registerLooseFolder(state->m_parentListId, state, &listId, status);
	} else {
		listId = state->m_listId;
	}
	return copyFolderObjects(objects, status, state, &listId);
}

/* the folder handler's calls before a folder copy (names ours) */
#define AVCH_STATE_FOLDER_INITIALIZING		62
#define AVCH_STATE_FOLDER_INITIALIZED		63
#define AVCH_STATE_FOLDER_COUNTING		66
#define AVCH_STATE_FOLDER_COUNTED		67

/*
 * Starts the folder handler for a copy of request: it is given the database and may add to the
 * properties the copy reads, then says how many items the copy makes in all.
 */
int AvContentHandlerMedia::initFolderHandler(const HostAvchOhfiList *request,
					     HostAvchStatusMgr *status)
{
	if (m_folderHandler == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	HostAvchHandlerInitInfo info;
	HostAvchPropertyRequest properties;

	properties.m_folderIndices = &status->m_folderIndices;
	properties.m_itemIndices = &status->m_itemIndices;
	info.m_connection = m_initParam.m_connection;
	status->SetState(AVCH_STATE_FOLDER_INITIALIZING, NULL);

	int answer = m_folderHandler->onFolderInitialize(&info, &properties);

	status->SetState(AVCH_STATE_FOLDER_INITIALIZED, NULL);
	if (answer == HOST_AVCH_STATUS_ERROR)
		return SCE_AVCH_ERROR_ABORTED;

	HostAvchFolderCountInfo countInfo;
	int count;

	countInfo.m_objects = request;
	count = 0;
	status->SetState(AVCH_STATE_FOLDER_COUNTING, NULL);
	answer = m_folderHandler->getNumOfOverallCopyItems(&countInfo, &count);
	status->SetState(AVCH_STATE_FOLDER_COUNTED, NULL);
	switch (answer) {
	case HOST_AVCH_STATUS_OK:
		if (status->m_totalCount != (SceUInt32)count)
			status->growTotalCount(count);
		break;
	case HOST_AVCH_STATUS_DEFAULT:
		status->m_totalCount = status->m_itemCount;
		break;
	default:
		return SCE_AVCH_ERROR_ABORTED;
	}
	return SCE_OK;
}

/* the copy of request's objects starts (name ours) */
#define AVCH_STATE_COPYING			8

/*
 * A copy where the folder handler files the items: request's folders are copied folder by
 * folder, under the lists the handler gives them. A paused copy saves where it stopped.
 */
int AvContentHandlerMedia::prepareCopy(const void *request, HostAvchStatusMgr *status)
{
	HostAvchOhfiList ids;
	int ret = prepareRegister(static_cast<const HostAvchOhfiList *>(request), status, &ids);

	if (ret == SCE_OK) {
		ret = initFolderHandler(static_cast<const HostAvchOhfiList *>(request), status);
		if (ret == SCE_OK) {
			if (isCanceled(status)) {
				m_mtpClientManager->RequestCancel();
				ret = SCE_AVCH_ERROR_ABORTED;
			} else {
				ContentOperation operation;

				SceContentOperation_668CB1E5(&operation);
				m_contentOperation = &operation;
				ret = SceContentOperation_1A67467D(&operation, m_initParam.m_connection,
								   NULL);
				if (ret != SCE_OK) {
					SceContentOperation_AF89DF37(&operation);
				} else {
					status->SetState(AVCH_STATE_COPYING, NULL);
					ret = copyFolders(static_cast<const HostAvchOhfiList *>(request),
							  status);
					SceContentOperation_AF89DF37(&operation);
				}
			}
		}
	}

	int error = ret;

	avchConvertError(&error, NULL);
	if (error == SCE_AVCH_ERROR_PAUSED) {
		HostAvchBgCopyResume resume = { HOST_AVCH_BGCOPY_RESUME_COPY };

		resume.m_contentType = status->m_contentType;
		resume.m_copyOhfis = (HostAvchOhfiList *)request;
		m_hostConnection->writeResume(&resume);
	}

	HostAvchHandlerTermInfo term;

	m_folderHandler->onFolderTerminate(&term);
	if (ret != SCE_OK) {
		if ((SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1, ret, NULL) ==
		    HOST_AVCH_STATUS_ERROR) {
			ret = SCE_AVCH_ERROR_ABORTED;
		} else {
			int converted = ret;

			avchConvertError(&converted, NULL);
			if (converted != SCE_AVCH_ERROR_PAUSED)
				ret = SCE_OK;
		}
	}
	if (status->isInTransaction() && m_metagen != NULL) {
		int err;

		status->SetState(AVCH_STATE_METAGEN_COMMITTING, NULL);
		err = m_metagen->endTransaction(METAGEN_SESSION_COMMIT);
		status->SetState(AVCH_STATE_METAGEN_COMMITTED, NULL);
		status->setInTransaction(false);
		if (err != SCE_OK &&
		    (SceUInt8)status->reportError(-1, (SceUInt64)-1, (SceUInt64)-1, err, NULL) ==
		    HOST_AVCH_STATUS_ERROR)
			ret = SCE_AVCH_ERROR_ABORTED;
	}
	return ret;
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

/* the steps of a group file's register (names ours) */
#define AVCH_GROUP_STEP_START		0
#define AVCH_GROUP_STEP_PROPERTIES	1
#define AVCH_GROUP_STEP_FOLDER		2
#define AVCH_GROUP_STEP_CHECK		3
#define AVCH_GROUP_STEP_MOVE		4
#define AVCH_GROUP_STEP_REGISTER	5
#define AVCH_GROUP_STEP_NOTIFY		6
#define AVCH_GROUP_STEP_FINISH		7
#define AVCH_GROUP_STEP_END		8

/* the call states of a group file's register (names ours) */
#define AVCH_STATE_REGISTER_STARTED		2
#define AVCH_STATE_REGISTER_OPENING		7
#define AVCH_STATE_OBJECT_INFO_RECEIVED		12
#define AVCH_STATE_REGISTER_ENDING		31
#define AVCH_STATE_REGISTER_DONE		39
#define AVCH_STATE_FILE_MOVING			56
#define AVCH_STATE_FILE_MOVED			57

/* the folder handler is told what the item is not given for */
#define AVCH_FOLDER_KIND_NONE			0

/*
 * Registers a local file as the host's object ohfi, filed by the folder handler under the list
 * of the object's folder on the host. The file is moved back where it was if the register
 * fails after the move.
 */
int AvContentHandlerMedia::registerGroupFile(const paf::string &path, SceUInt64 ohfi,
					     HostAvchStatusMgr *status)
{
	HostAvchStep steps[] = {
		{ AVCH_GROUP_STEP_START, 0, AVCH_STATE_REGISTER_STARTED },
		{ AVCH_GROUP_STEP_PROPERTIES, AVCH_STATE_REGISTER_OPENING, AVCH_STATE_COPYING },
		{ AVCH_GROUP_STEP_FOLDER, AVCH_STATE_COPY_OBJECT, 0 },
		{ AVCH_GROUP_STEP_CHECK, 0, AVCH_STATE_OBJECT_INFO_RECEIVED },
		{ AVCH_GROUP_STEP_MOVE, AVCH_STATE_FILE_MOVING, AVCH_STATE_FILE_MOVED },
		{ AVCH_GROUP_STEP_REGISTER, 0, 0 },
		{ AVCH_GROUP_STEP_NOTIFY, 0, 0 },
		{ AVCH_GROUP_STEP_FINISH, 0, 0 },
		{ AVCH_GROUP_STEP_END, 0, 0 },
	};
	bool folderStarted = false;
	int ret;

	if (status == NULL) {
		ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
	} else if (path.length() == 0) {
		ret = SCE_AVCH_INFO_EMPTY_DATA;
	} else {
		do {
			HostAvchOhfiList objects;
			HostAvchOhfiList ids;

			objects.push_back(ohfi);
			ret = prepareRegister(&objects, status, &ids);
			if (ret != SCE_OK)
				break;
			ret = initFolderHandler(&objects, status);
			if (ret != SCE_OK)
				break;

			HostAvchRegisterItem item(status, ohfi, path);

			item.m_folderState.reset(new HostAvchFolderState());
			item.m_statusMgr->m_countAll = true;
			folderStarted = true;

			HostAvchStep *step = steps;

			for (; step->step < AVCH_GROUP_STEP_END; step++) {
				if (isCanceled(status)) {
					m_mtpClientManager->RequestCancel();
					ret = SCE_AVCH_ERROR_ABORTED;
					break;
				}
				if (step->beginState != 0)
					status->SetState(step->beginState, &item);
				switch (step->step) {
				case AVCH_GROUP_STEP_START:
					ret = status->start(NULL);
					if (ret == SCE_OK)
						status->startNotifier(this);
					break;
				case AVCH_GROUP_STEP_PROPERTIES: {
					HostAvchMetadataRequest request(ohfi);
					paf::vector<int> propertyIds;
					paf::vector<int> &indices = item.m_statusMgr->m_itemIndices;

					for (paf::vector<int>::iterator it = indices.begin(), end = indices.end();
					     it != end; ++it)
						propertyIds.push_back(*it);
					propertyIds.push_back(HOST_AVCH_PROPERTY_CONTENT_SIZE);
					propertyIds.push_back(HOST_AVCH_PROPERTY_THUMBNAIL);
					request.m_propertyIds = propertyIds;

					HostAvchPropertyList list;

					ret = getSpecifiedMetadata(request, &list, status);
					if (ret != SCE_OK)
						break;

					HostAvchPropertyValue thumbnail(m_initParam.m_heap);

					if (list.Get(HOST_AVCH_PROPERTY_THUMBNAIL, &thumbnail) == 0) {
						item.m_properties.m_values.push_back(thumbnail);
					} else {
						HostAvchPropertyValue none;

						item.m_properties.m_values.push_back(none);
					}
					propertyIds.pop_back();
					for (paf::vector<int>::iterator it = propertyIds.begin(),
					     end = propertyIds.end(); it != end; ++it) {
						HostAvchPropertyValue value;

						list.Get(*it, &value);
						item.m_properties.m_values.push_back(value);
					}
					break;
				}
				case AVCH_GROUP_STEP_FOLDER: {
					SceUInt64 parent = (SceUInt64)-1;
					SceUInt64 listId = (SceUInt64)-1;

					ret = readParentFolder(ohfi, &parent, status);
					if (ret != SCE_OK)
						break;
					item.m_folderState->m_parentListId = parent;
					ret = registerLooseFolder(parent, item.m_folderState.get(), &listId,
								  status);
					break;
				}
				case AVCH_GROUP_STEP_CHECK:
					ret = importPrepareItem(&item);
					if (ret != SCE_OK || item.m_dstOhfi == (SceUInt64)-1)
						break;
					switch ((SceUInt8)item.m_statusMgr->reportConflict(0, (SceUInt64)-1, ret,
											    &item)) {
					case HOST_AVCH_STATUS_ERROR:
						ret = SCE_AVCH_ERROR_ABORTED;
						break;
					case HOST_AVCH_STATUS_OK:
					case HOST_AVCH_STATUS_SKIP:
						item.m_conflictResult = AVCH_CONFLICT_SKIP;
						break;
					case HOST_AVCH_STATUS_OVERWRITE:
						item.m_conflictResult = AVCH_CONFLICT_OVERWRITE;
						break;
					case AVCH_CONFLICT_RENAME:
						item.m_conflictResult = AVCH_CONFLICT_RENAME;
						break;
					default:
						break;
					}
					break;
				case AVCH_GROUP_STEP_MOVE:
					ret = placeRegisterFile(&item);
					break;
				case AVCH_GROUP_STEP_REGISTER:
					ret = importRegisterContent(&item);
					break;
				case AVCH_GROUP_STEP_NOTIFY:
					ret = registerItemFolder(&item, AVCH_FOLDER_KIND_NONE);
					if (ret == SCE_OK)
						ret = notifyContentRegistered(&item, AVCH_FOLDER_KIND_NONE);
					break;
				case AVCH_GROUP_STEP_FINISH:
					ret = onImportItemEnd(&item);
					break;
				default:
					break;
				}
				if (step->endState != 0)
					status->SetState(step->endState, &item);
				if (ret != SCE_OK) {
					item.m_error = ret;
					break;
				}
				if (item.m_conflictResult == AVCH_CONFLICT_SKIP)
					break;
			}
			if (ret != SCE_OK) {
				if (step->step > AVCH_GROUP_STEP_MOVE) {
					sceIoRename(item.m_path.c_str(), item.m_file.c_str());

					paf::string dir = paf::common::StripFilename(item.m_path, "P");

					avchRemoveFileAndDir(NULL, dir.c_str());
				}
			} else {
				paf::string dir = paf::common::StripFilename(item.m_file, "P");

				avchRemoveFileAndDir(item.m_file.c_str(), dir.c_str());
			}
			status->SetState(AVCH_STATE_ITEM_DONE, &item);
		} while (0);
	}
	if (m_folderHandler != NULL && folderStarted) {
		HostAvchHandlerTermInfo term;

		m_folderHandler->onFolderTerminate(&term);
	}
	status->SetState(AVCH_STATE_REGISTER_ENDING, NULL);
	endContentOperation(status);
	if (ret == SCE_OK)
		status->SetState(AVCH_STATE_REGISTER_DONE, NULL);
	endRegister(status);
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
