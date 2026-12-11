/*
 * SceAvContentHandler: the register of a file the caller imported. The file name is ours; Sony's
 * code for it follows av_content_handler_base.cpp's, 0x8100D7E4..0x8100E694.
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

/* registerFile() calls the copy of a property request out of line */
PAF_VECTOR_NOINLINE_COPY(int)

/* the call states a register goes through (names ours) */
#define AVCH_STATE_COPYING			8
#define AVCH_STATE_OBJECT_INFO_RECEIVED		12
#define AVCH_STATE_ITEM_FINISHING		13
#define AVCH_STATE_ITEM_FINISHED		14
#define AVCH_STATE_REGISTER_ENDING		31
#define AVCH_STATE_REGISTER_DONE		39

/* an imported file is registered, in its object group if it has one */
int AvContentHandlerBase::registerImportedObject(SceUInt64 ohfi, HostAvchStatusMgr *status)
{
	paf::string path;
	paf::map<SceUInt64, HostAvchFileRecord>::iterator it = m_importedFiles.find(ohfi);

	if (it == m_importedFiles.end())
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;
	path = it->second.m_path;

	SceUInt64 fileOhfi = it->second.m_ohfi;
	int ret;

	if (avchHasOhfiGroup(fileOhfi))
		ret = registerGroupFile(path, fileOhfi, status);
	else
		ret = registerFile(path, fileOhfi, status);
	if (ret == SCE_OK)
		m_importedFiles.erase(it);
	return ret;
}

int AvContentHandlerBase::registerGroupFile(const paf::string &path, SceUInt64 ohfi,
					    HostAvchStatusMgr *status)
{
	return 0;
}


/*
 * Moves a registered file into a folder of the import folder no file of its name is in yet; its
 * item's path is then the file's under photo0:.
 */
int AvContentHandlerBase::moveToImportDir(HostAvchRegisterItem *item)
{
	if (item->m_file.length() == 0)
		return SCE_AVCH_INFO_EMPTY_DATA;
	if (item->m_dir.length() == 0)
		item->m_dir = getImportDir(0);

	paf::string name = paf::common::StripFilename(item->m_file, "FE");

	makeUniqueImportDir(item, name);

	paf::string path = item->m_dir + '/' + paf::common::StripFilename(item->m_file, "FE");

	item->m_path =
		"photo0:/" + path.substr(path.find("ALL", 0, sce_paf_strlen("ALL")), paf::string::npos);
	if (paf::LocalFile::IsFile(path.c_str()))
		sceIoRemove(path.c_str());
	return sceIoRename(item->m_file.c_str(), path.c_str());
}

int AvContentHandlerBase::placeRegisterFile(HostAvchRegisterItem *item)
{
	return moveToImportDir(item);
}

static int readRegisterData(const ContentOperationReadParam *param,
			    paf::vector<unsigned char> *data);

/* the longest file name a register takes */
#define AVCH_REGISTER_NAME_MAX	255

/*
 * Looks for a copy of a registered file among the contents already registered; one found is
 * the object the item conflicts with, and the caller answers what is done with it.
 */
int AvContentHandlerBase::registerCheckContent(HostAvchRegisterItem *item)
{
	int ret = SCE_OK;

	if (m_contentOperation == NULL)
		return ret;
	if (paf::common::StripFilename(item->m_file, "FE").length() > AVCH_REGISTER_NAME_MAX)
		return SCE_AVCH_ERROR_TOO_LONG_FILENAME;

	int type = avchGetCollaboContentType(getStorageType());

	if (type == 0)
		return SCE_AVCH_ERROR_INVALID_CONTENT;
	if (item->m_size == 0)
		return ret;

	HostAvchCopyQuery copy;
	ContentOperationQuery query;

	copy.item = item;
	copy.handler = this;
	query.type = type;
	query.size = item->m_size;
	query.read = NULL;
	query.readArg = &copy;
	query.listId = 0;
	query.maxCount = 100;
	query.codecType = 0;
	if (isExportSupported(item))
		query.read = readRegisterData;
	else
		query.maxCount = 1;

	ContentOperationEntry entry;

	ret = SceContentOperation_52DCED70(m_contentOperation, &query, &entry);
	if (ret != SCE_OK)
		return SCE_OK;
	if (entry.id == 0)
		return ret;
	item->m_dstOhfi = entry.id;
	item->m_dstName = entry.path;

	SceUInt8 answer = item->m_statusMgr->reportConflict(0, (SceUInt64)-1, ret, item);

	if (answer == HOST_AVCH_STATUS_ERROR)
		return SCE_AVCH_ERROR_ABORTED;
	switch (answer) {
	case HOST_AVCH_STATUS_OK:
	case HOST_AVCH_STATUS_SKIP:
		item->m_conflictResult = AVCH_CONFLICT_SKIP;
		break;
	case AVCH_CONFLICT_RENAME:
		item->m_conflictResult = AVCH_CONFLICT_RENAME;
		break;
	case HOST_AVCH_STATUS_OVERWRITE:
		item->m_conflictResult = AVCH_CONFLICT_OVERWRITE;
		break;
	default:
		break;
	}
	return ret;
}

/* the steps of a file's register (names ours) */
#define AVCH_REGISTER_STEP_START	0
#define AVCH_REGISTER_STEP_BATTERY	1
#define AVCH_REGISTER_STEP_SIZE		2
#define AVCH_REGISTER_STEP_OPEN		3
#define AVCH_REGISTER_STEP_THUMBNAIL	4
#define AVCH_REGISTER_STEP_CHECK	5
#define AVCH_REGISTER_STEP_PREPARE	6
#define AVCH_REGISTER_STEP_MOVE		7
#define AVCH_REGISTER_STEP_REGISTER	8
#define AVCH_REGISTER_STEP_FINISH	9
#define AVCH_REGISTER_STEP_END		10

/* the call states around the register steps (names ours) */
#define AVCH_STATE_REGISTER_STARTED	2
#define AVCH_STATE_REGISTER_OPENING	7
#define AVCH_STATE_FILE_MOVING		56
#define AVCH_STATE_FILE_MOVED		57
#define AVCH_STATE_ITEM_DONE		35

/* sizes the file: the call is told of its one item and the size */
static int readRegisterSize(HostAvchStatusMgr *status, HostAvchRegisterItem *item)
{
	if (status == NULL)
		return SCE_AVCH_ERROR_INVALID_ARGUMENT;

	SceIoStat stat;
	int ret = sceIoGetstat(item->m_file.c_str(), &stat);

	if (ret == SCE_OK) {
		item->m_size = stat.st_size;
		status->setItemCount(1, stat.st_size);
		if ((SceUInt8)status->reportEnd(1) == HOST_AVCH_STATUS_ERROR)
			return SCE_AVCH_ERROR_ABORTED;
	}
	return ret;
}

/*
 * Registers a file the caller imported: it is sized, checked for a copy among the contents, moved
 * into the import folder and registered. A failure after the move moves it back.
 */
int AvContentHandlerBase::registerFile(const paf::string &path, SceUInt64 ohfi,
				       HostAvchStatusMgr *status)
{
	HostAvchStep steps[] = {
		{ AVCH_REGISTER_STEP_START, 0, AVCH_STATE_REGISTER_STARTED },
		{ AVCH_REGISTER_STEP_BATTERY, 0, 0 },
		{ AVCH_REGISTER_STEP_SIZE, 0, 0 },
		{ AVCH_REGISTER_STEP_OPEN, AVCH_STATE_REGISTER_OPENING, AVCH_STATE_COPYING },
		{ AVCH_REGISTER_STEP_THUMBNAIL, AVCH_STATE_COPY_OBJECT, 0 },
		{ AVCH_REGISTER_STEP_CHECK, 0, AVCH_STATE_OBJECT_INFO_RECEIVED },
		{ AVCH_REGISTER_STEP_PREPARE, AVCH_STATE_ITEM_FINISHING, AVCH_STATE_ITEM_FINISHED },
		{ AVCH_REGISTER_STEP_MOVE, AVCH_STATE_FILE_MOVING, AVCH_STATE_FILE_MOVED },
		{ AVCH_REGISTER_STEP_REGISTER, 0, 0 },
		{ AVCH_REGISTER_STEP_FINISH, 0, 0 },
		{ AVCH_REGISTER_STEP_END, 0, 0 },
	};
	int ret;

	if (status == NULL) {
		ret = SCE_AVCH_ERROR_INVALID_ARGUMENT;
	} else if (path.length() == 0) {
		ret = SCE_AVCH_INFO_EMPTY_DATA;
	} else {
		ret = beginContentOperation(status);
		if (ret == SCE_OK) {
			ContentOperation operation;

			SceContentOperation_668CB1E5(&operation);
			{
				HostAvchRegisterItem item(status, ohfi, path);
				HostAvchStep *step = steps;

				for (; step->step < AVCH_REGISTER_STEP_END; step++) {
					if (isCanceled(status)) {
						m_mtpClientManager->RequestCancel();
						ret = SCE_AVCH_ERROR_ABORTED;
						break;
					}
					if (step->beginState != 0)
						status->SetState(step->beginState, &item);
					switch (step->step) {
					case AVCH_REGISTER_STEP_START:
						ret = status->start(NULL);
						if (ret == SCE_OK)
							status->startNotifier(this);
						break;
					case AVCH_REGISTER_STEP_BATTERY:
						ret = checkBattery(status);
						break;
					case AVCH_REGISTER_STEP_SIZE:
						ret = readRegisterSize(status, &item);
						break;
					case AVCH_REGISTER_STEP_OPEN:
						ret = SceContentOperation_1A67467D(
							&operation, m_initParam.m_connection, NULL);
						if (ret == SCE_OK)
							m_contentOperation = &operation;
						break;
					case AVCH_REGISTER_STEP_THUMBNAIL: {
						HostAvchMetadataRequest request(ohfi);
						paf::vector<int> ids;

						ids.push_back(HOST_AVCH_PROPERTY_THUMBNAIL);
						request.m_propertyIds = ids;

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
						break;
					}
					case AVCH_REGISTER_STEP_CHECK:
						ret = registerCheckContent(&item);
						break;
					case AVCH_REGISTER_STEP_PREPARE:
						ret = removePartialFile(&item);
						item.m_backupPath.clear();
						item.m_hasBackup = false;
						break;
					case AVCH_REGISTER_STEP_MOVE:
						ret = placeRegisterFile(&item);
						break;
					case AVCH_REGISTER_STEP_REGISTER:
						ret = importRegisterContent(&item);
						break;
					case AVCH_REGISTER_STEP_FINISH:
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
					if (step->step > AVCH_REGISTER_STEP_MOVE) {
						sceIoRename(item.m_path.c_str(), item.m_file.c_str());

						paf::string dir = paf::common::StripFilename(item.m_path, "P");

						avchRemoveFileAndDir(NULL, dir.c_str());
					}
				} else {
					paf::string dir = paf::common::StripFilename(item.m_file, "P");

					avchRemoveFileAndDir(item.m_file.c_str(), dir.c_str());
				}
				status->SetState(AVCH_STATE_ITEM_DONE, &item);
			}
			SceContentOperation_AF89DF37(&operation);
		}
	}
	status->SetState(AVCH_STATE_REGISTER_ENDING, NULL);
	endContentOperation(status);
	if (ret == SCE_OK)
		status->SetState(AVCH_STATE_REGISTER_DONE, NULL);
	endRegister(status);
	return ret;
}

int AvContentHandlerBase::removePartialFile(HostAvchCopyItem *item)
{
	prepareOverwrite(item, false);
	return 0;
}

/* reads size bytes of a registered file for SceContentOperation: nonzero for an error */
static int readRegisterData(const ContentOperationReadParam *param,
			    paf::vector<unsigned char> *data)
{
	SceUInt32 size = param->size;
	HostAvchCopyQuery *copy = static_cast<HostAvchCopyQuery *>(param->arg);

	if (size == 0 || copy == NULL)
		return 2;
	if (data->capacity() < size)
		data->reserve(size);

	unsigned char *buffer = data->ptr;
	SceUID fd = sceIoOpen(static_cast<HostAvchRegisterItem *>(copy->item)->m_file.c_str(),
			      SCE_O_RDONLY, SCE_STM_RU);

	if (fd < 0)
		return 1;
	if (sceIoRead(fd, buffer, param->size) < 0) {
		sceIoClose(fd);
		return 1;
	}
	sceIoClose(fd);
	return 0;
}
