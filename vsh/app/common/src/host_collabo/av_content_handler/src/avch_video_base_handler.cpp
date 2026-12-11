/*
 * SceAvContentHandler: the video handler's Marlin part. The file name is ours; Sony's code for
 * it starts at 0x81025C2E.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <file/localfile.h>
#include <common/string_util.h>
#include <kernel/threadmgr.h>
#include <appmgr/appmgr.h>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

/* what MarlinActivate answers when the console is to be activated (libmtp's names) */
#define SCE_MTP_ERROR_MARLIN_NOT_ACTIVATED	((int)0x8054602D)
#define SCE_MTP_ERROR_MARLIN_ALREADY_ACTIVATED	((int)0x80546063)

/* where the Marlin licences are kept */
#define AVCH_MARLIN_LICENSE_DIR		"ux0:/MLN_ROOT/LICENSE/"

/* the states the Marlin steps report (names ours) */
#define AVCH_STATE_EXPORT_SENDING		23
#define AVCH_STATE_EXPORT_SENT			24
#define AVCH_STATE_MARLIN_ACTIVATING		40
#define AVCH_STATE_MARLIN_ACTIVATED		41
#define AVCH_STATE_MARLIN_REACTIVATING		42
#define AVCH_STATE_MARLIN_REACTIVATED		43
#define AVCH_STATE_LICENSE_SENDING		44
#define AVCH_STATE_LICENSE_SENT			45
#define AVCH_STATE_M4T_SENDING			46
#define AVCH_STATE_M4T_SENT			47
#define AVCH_STATE_LICENSE_CHECKING		48
#define AVCH_STATE_LICENSE_CHECKED		49
#define AVCH_STATE_LICENSE_MOVING		50
#define AVCH_STATE_LICENSE_MOVED		51
#define AVCH_STATE_DRM_APP_SIGNALED		52
/* an item whose licence has moved is no longer canceled */
#define AVCH_STATE_LICENSE_COMMITTED		26

/* the steps of runMarlinSteps (names ours) */
#define AVCH_MARLIN_STEP_READ_ID		1
#define AVCH_MARLIN_STEP_ACTIVATE		2
#define AVCH_MARLIN_STEP_LAUNCH_DRM_APP		3
#define AVCH_MARLIN_STEP_WAIT_DRM_APP		4
#define AVCH_MARLIN_STEP_REACTIVATE		5
#define AVCH_MARLIN_STEP_CHECK_LICENSE		6
#define AVCH_MARLIN_STEP_TRANSFER		7
#define AVCH_MARLIN_STEP_TRANSFER_M4T		8
#define AVCH_MARLIN_STEP_TRANSFER_LICENSE	9
#define AVCH_MARLIN_STEP_RELEASE_LICENSE	10
#define AVCH_MARLIN_STEP_SIGNAL_DRM_APP		11
#define AVCH_MARLIN_STEP_END			13

/* the Marlin license type that moves rather than copies */
#define AVCH_MARLIN_LICENSE_MOVE		1
/* the host capability that says the host takes Marlin licences */
#define AVCH_CAPABILITY_MARLIN_LICENSE		8

/* one of runMarlinSteps' steps and the states reported around it */
struct HostAvchMarlinStep {
	int step;
	bool cancelable;
	int beginState;
	int endState;
};

AvContentHandlerVideoBase::AvContentHandlerVideoBase()
{
	m_unread[0] = 0;
	m_unread[1] = 0;
}

AvContentHandlerVideoBase::~AvContentHandlerVideoBase()
{
}

int AvContentHandlerVideoBase::marlinActivate(int request, int *result, int *status)
{
	return m_mtpClientManager->MarlinActivate(request, result, status);
}

int AvContentHandlerVideoBase::marlinActivateRequest(int request, HostAvchItem *item)
{
	int numOfMax = 0;
	int numOfCurrent = 0;
	int ret = marlinActivate(request, &numOfMax, &numOfCurrent);

	if (ret == SCE_MTP_ERROR_MARLIN_NOT_ACTIVATED ||
	    ret == SCE_MTP_ERROR_MARLIN_ALREADY_ACTIVATED) {
		HostAvchPropertyList list;
		HostAvchPropertyVar var;

		var.SetInt(HOST_AVCH_PROPERTY_CONSOLE_NUM_OF_MAX, numOfMax);
		list.m_values.push_back(var.m_value);
		var.SetInt(HOST_AVCH_PROPERTY_CONSOLE_NUM_OF_CURRENT, numOfCurrent);
		list.m_values.push_back(var.m_value);
		SceUInt8 answer = item->m_statusMgr->reportError(-1, (SceUInt64)-1, (SceUInt64)-1,
								 ret, &list);

		ret = SCE_AVCH_ERROR_ABORTED;
		if (answer != HOST_AVCH_STATUS_ERROR) {
			ret = SCE_OK;
			item->m_conflictOption = AVCH_CONFLICT_SKIP;
		}
	}
	return ret;
}

int AvContentHandlerVideoBase::marlinDeactivate(int request, int *result, int *status)
{
	return m_mtpClientManager->MarlinDeactivate(request, result, status);
}

/* the licence path goes with its terminating NUL */
int AvContentHandlerVideoBase::marlinLicenseMove(int flags, int *result)
{
	return m_mtpClientManager->MarlinLicenseMove(m_marlinPath.c_str(), m_marlinPath.size() + 1,
						     flags, result);
}

int AvContentHandlerVideoBase::marlinLicenseCopy(int flags, int *result)
{
	return m_mtpClientManager->MarlinLicenseCopy(m_marlinPath.c_str(), m_marlinPath.size() + 1,
						     flags, result);
}

int AvContentHandlerVideoBase::marlinLicenseCheck(int flags, int *result)
{
	return m_mtpClientManager->MarlinLicenseCheck(m_marlinPath.c_str(), m_marlinPath.size() + 1,
						      flags, result);
}

int AvContentHandlerVideoBase::marlinSharedInfoAcq(int *result)
{
	return m_mtpClientManager->MarlinSharedInfoAcq(m_marlinPath.c_str(), m_marlinPath.size() + 1,
						       result);
}

/*
 * An item the console has a Marlin licence for overwrites that content: the host gives the Marlin
 * id in the file name (a Wi-Fi host) or as a property.
 */
int AvContentHandlerVideoBase::importCheckContent(HostAvchCopyItem *item)
{
	int ret;
	bool checked = false;

#line 880
	AVCH_ASSERT(m_avDb);

	HostAvchPropertyValue value;

	do {
		paf::string marlinId;

		if (avchGetHostLinkKind() == 1) {
			if (item->m_properties.Get(HOST_AVCH_PROPERTY_HOST_FILE_NAME, &value) != SCE_OK)
				break;
			marlinId.clear();

			paf::string::size_type pos = value.m_string.rfind('.');

			if (pos != paf::string::npos)
				marlinId = value.m_string.substr(0, pos);
		} else {
			if (item->m_properties.Get(HOST_AVCH_PROPERTY_MARLIN_ID, &value) != SCE_OK)
				break;
			marlinId = value.m_string;
		}
		if (m_avDb->findMarlinId(marlinId, &item->m_dstOhfi) != SCE_OK) {
			item->m_conflictResult = 0;
			ret = SCE_OK;
			checked = true;
			break;
		}

		HostAvchContentRecord record;

		if (m_avDb->getContentPath(item->m_dstOhfi, &record) != SCE_OK)
			break;
		item->m_dstName = record.m_contentPath;
		item->m_conflictResult = AVCH_CONFLICT_OVERWRITE;
		backupDestination(item);
		ret = SCE_OK;
		checked = true;
	} while (0);
	if (!checked)
		ret = AvContentHandlerBase::importCheckContent(item);
	if (item->m_size == 0)
		ret = readItemSize(item);
	return ret;
}

/* the .M4T file beside the content goes to the host with it */
int AvContentHandlerVideoBase::exportM4tFile(HostAvchExportItem *item)
{
	HostAvchPropertyValue path;
	int ret = SCE_OK;

	if (item->m_properties.Get(HOST_AVCH_PROPERTY_CONTENT_PATH, &path) == SCE_OK) {
		paf::string m4tPath = paf::common::StripFilename(path.m_string, "PF") + ".M4T";

		if (paf::LocalFile::IsFile(m4tPath.c_str())) {
			HostAvchExportItem m4t(item->m_statusMgr, (SceUInt64)-1, -4);

			m4t.m_record.m_contentPath = m4tPath;

			MtpClientObjectData info;

			avchClearObjectData(&info);
			info.format = AVCH_MTP_FORMAT_M4T;
			ret = AvContentHandlerBase::exportFillObjectInfo(&info, &m4t);
			if (ret == SCE_OK) {
				ret = exportSendObjectInfo(&info, &m4t);
				if (ret == SCE_OK) {
					m4t.m_conflictResult = AVCH_CONFLICT_OVERWRITE;
					m4t.m_rootHandle = item->m_rootHandle;
					ret = AvContentHandlerBase::exportSendItem(&m4t);
				}
			}
		}
	}
	return ret;
}

void AvContentHandlerVideoBase::removeM4tFile(HostAvchCopyItem *item)
{
	paf::string m4tPath;

	m4tPath = paf::common::StripFilename(item->m_backupPath.c_str(), "PF") + ".M4T";

	bool exists = paf::LocalFile::IsFile(m4tPath.c_str());

	if (!exists) {
		m4tPath = paf::common::StripFilename(item->m_backupPath.c_str(), "PF") + ".m4t";
		exists = paf::LocalFile::IsFile(m4tPath.c_str());
	}
	if (exists) {
		avchRemoveFileAndDir(m4tPath.c_str(), NULL);
		item->m_record->m_tempPath = m4tPath;
	}
}

void AvContentHandlerVideoBase::importM4tFile(HostAvchCopyItem *item)
{
	HostAvchPropertyValue ccFile;
	int ret = item->m_properties.Get(HOST_AVCH_PROPERTY_CC_FILE_ID, &ccFile);

	if (ret == SCE_OK) {
		item->m_statusMgr->SetState(AVCH_STATE_M4T_SENDING, NULL);
		do {
			HostAvchCopyItem m4t(item->m_statusMgr, ccFile.m_int64);

			m4t.m_storageIndex = avchGetOhfiStorage(ccFile.m_int64);
			m4t.m_conflictResult = AVCH_CONFLICT_OVERWRITE;
			m4t.m_dir = item->m_dir;
			item->m_record->m_tempPath =
				paf::common::StripFilename(item->m_path.c_str(), "PF") + ".M4T";
			ret = receiveItemData(&m4t);
			item->m_statusMgr->SetState(AVCH_STATE_M4T_SENT, NULL);
			if (ret != SCE_OK)
				break;
		} while (0);
	}
	if (ret != SCE_OK) {
		/* the .M4T file the failed receive left goes, unless an old one is kept */
		if (!item->m_hasBackup && item->m_record->m_tempPath.length() != 0) {
			avchRemoveFileAndDir(item->m_record->m_tempPath.c_str(), NULL);
			item->m_record->m_tempPath.clear();
		}
	} else if (item->m_hasBackup == true && item->m_conflictResult == AVCH_CONFLICT_OVERWRITE &&
		   item->m_backupPath.length() != 0) {
		removeM4tFile(item);
	}
}

int AvContentHandlerVideoBase::runMarlinSteps(int isExport, HostAvchItem *item)
{
	int ret = SCE_OK;
	int launchResult = 0;
	const HostAvchMarlinStep steps[] = {
		{AVCH_MARLIN_STEP_READ_ID, true, 0, 0},
		{AVCH_MARLIN_STEP_ACTIVATE, true, AVCH_STATE_MARLIN_ACTIVATING,
		 AVCH_STATE_MARLIN_ACTIVATED},
		{AVCH_MARLIN_STEP_LAUNCH_DRM_APP, true, AVCH_STATE_DRM_APP_SIGNALED, 0},
		{AVCH_MARLIN_STEP_WAIT_DRM_APP, true, 0, 0},
		{AVCH_MARLIN_STEP_REACTIVATE, true, AVCH_STATE_MARLIN_REACTIVATING,
		 AVCH_STATE_MARLIN_REACTIVATED},
		{AVCH_MARLIN_STEP_CHECK_LICENSE, true, AVCH_STATE_LICENSE_CHECKING,
		 AVCH_STATE_LICENSE_CHECKED},
		{AVCH_MARLIN_STEP_TRANSFER, true, AVCH_STATE_EXPORT_SENDING, AVCH_STATE_EXPORT_SENT},
		{AVCH_MARLIN_STEP_TRANSFER_LICENSE, false, AVCH_STATE_LICENSE_SENDING,
		 AVCH_STATE_LICENSE_SENT},
		{AVCH_MARLIN_STEP_TRANSFER_M4T, true, AVCH_STATE_M4T_SENDING, AVCH_STATE_M4T_SENT},
		{AVCH_MARLIN_STEP_RELEASE_LICENSE, false, AVCH_STATE_LICENSE_MOVING,
		 AVCH_STATE_LICENSE_MOVED},
		{AVCH_MARLIN_STEP_SIGNAL_DRM_APP, true, AVCH_STATE_DRM_APP_SIGNALED, 0},
		{AVCH_MARLIN_STEP_END, false, 0, 0},
	};
	HostAvchPropertyValue value;
	int licenseType = 0;
	int result = 0;
	int sharedInfo = 0;

	for (const HostAvchMarlinStep *step = steps; step->step != AVCH_MARLIN_STEP_END; step++) {
		if (step->cancelable && item->m_state == 0 && isCanceled(item->m_statusMgr)) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
			break;
		}
		if (step->beginState != 0)
			item->m_statusMgr->SetState(step->beginState, item);
		switch (step->step) {
		case AVCH_MARLIN_STEP_READ_ID:
			if (isExport) {
				m_marlinPath = static_cast<HostAvchExportItem *>(item)->m_record.m_marlinId;
			} else {
				ret = item->m_properties.Get(HOST_AVCH_PROPERTY_MARLIN_ID, &value);
				if (ret != SCE_OK)
					break;
				m_marlinPath = value.m_string;
			}
			ret = item->m_properties.Get(HOST_AVCH_PROPERTY_LICENSE_TYPE, &value);
			if (ret == SCE_OK)
				licenseType = value.m_int;
			break;
		case AVCH_MARLIN_STEP_ACTIVATE:
			ret = marlinActivateRequest(1, item);
			break;
		case AVCH_MARLIN_STEP_LAUNCH_DRM_APP: {
			SceUID flag = sceKernelOpenEventFlag("SceMarlinBgAppMsgProcEvent");

			if (flag >= 0)
				sceKernelSetEventFlag(flag, 0x10);
			ret = sceAppMgrLaunchAppByName(0, "NPXS10029", "DRMINIT");
			break;
		}
		case AVCH_MARLIN_STEP_WAIT_DRM_APP:
			ret = launchResult;
			break;
		case AVCH_MARLIN_STEP_REACTIVATE:
			ret = marlinActivateRequest(2, item);
			break;
		case AVCH_MARLIN_STEP_CHECK_LICENSE:
			ret = marlinLicenseCheck(isExport, &result);
			break;
		case AVCH_MARLIN_STEP_TRANSFER:
			if (isExport) {
				ret = AvContentHandlerBase::exportSendItem(
					static_cast<HostAvchExportItem *>(item));
			} else {
				value.m_int64 = 0;
				item->m_properties.Get(HOST_AVCH_PROPERTY_AVCH_ID, &value);
				ret = AvContentHandlerBase::importReceiveItem(
					static_cast<HostAvchCopyItem *>(item));
			}
			break;
		case AVCH_MARLIN_STEP_TRANSFER_M4T:
			if (isExport)
				ret = exportM4tFile(static_cast<HostAvchExportItem *>(item));
			else
				importM4tFile(static_cast<HostAvchCopyItem *>(item));
			break;
		case AVCH_MARLIN_STEP_TRANSFER_LICENSE:
			if (licenseType == AVCH_MARLIN_LICENSE_MOVE)
				ret = marlinLicenseMove(isExport, &result);
			else
				ret = marlinLicenseCopy(isExport, &result);
			if (ret == SCE_OK)
				item->m_state = AVCH_STATE_LICENSE_COMMITTED;
			break;
		case AVCH_MARLIN_STEP_RELEASE_LICENSE:
			if (isExport) {
				if (licenseType == AVCH_MARLIN_LICENSE_MOVE)
					deleteContent(static_cast<HostAvchExportItem *>(item)->m_ohfi);
			} else if (licenseType == AVCH_MARLIN_LICENSE_MOVE) {
				ret = marlinSharedInfoAcq(&sharedInfo);
				if (ret == SCE_OK && sharedInfo == 1)
					deleteHostObject(static_cast<HostAvchCopyItem *>(item));
			}
			break;
		case AVCH_MARLIN_STEP_SIGNAL_DRM_APP: {
			SceUID flag = sceKernelOpenEventFlag("SceMarlinBgAppMsgProcEvent");

			if (flag >= 0)
				sceKernelSetEventFlag(flag, 0x10);
			break;
		}
		default:
			break;
		}
		if (step->endState != 0)
			item->m_statusMgr->SetState(step->endState, item);
		if (ret != SCE_OK || item->m_conflictOption != 0)
			break;
	}
	return ret;
}

int AvContentHandlerVideoBase::importLicenseFile(HostAvchCopyItem *item)
{
	HostAvchPropertyValue licenseId;
	int ret = item->m_properties.Get(HOST_AVCH_PROPERTY_LICENSE_ID, &licenseId);

	if (ret == SCE_OK) {
		item->m_statusMgr->SetState(AVCH_STATE_LICENSE_SENDING, NULL);

		HostAvchCopyItem license(item->m_statusMgr, licenseId.m_int64);

		license.m_storageIndex = avchGetOhfiStorage(licenseId.m_int64);
		license.m_conflictResult = AVCH_CONFLICT_OVERWRITE;
		license.m_dir = AVCH_MARLIN_LICENSE_DIR;
		ret = receiveItemData(&license);
		item->m_statusMgr->SetState(AVCH_STATE_LICENSE_SENT, NULL);
	}
	return ret;
}

/* a failed item is undone unless the handler is paused or the old file is kept for it */
int AvContentHandlerVideoBase::importMarlinItem(HostAvchCopyItem *item)
{
	HostAvchPropertyValue value;	/* never used */
	int ret = AvContentHandlerBase::importReceiveItem(item);

	if (ret == SCE_OK) {
		bool canceled = isCanceled(item->m_statusMgr);

		if (!canceled) {
			ret = importLicenseFile(item);
			if (ret == SCE_OK) {
				importM4tFile(item);
				canceled = isCanceled(item->m_statusMgr);
				if (!canceled) {
					if (item->m_hasBackup == true &&
					    item->m_conflictResult == AVCH_CONFLICT_OVERWRITE &&
					    item->m_backupPath.length() != 0) {
						removeM4tFile(item);
						avchRemoveFileAndDir(item->m_backupPath.c_str(), NULL);
						item->m_backupPath.clear();
						item->m_hasBackup = false;
					}
					return ret;
				}
			}
		}
		if (canceled) {
			m_mtpClientManager->RequestCancel();
			ret = SCE_AVCH_ERROR_ABORTED;
		}
	}
	if (!m_paused && !item->m_hasBackup) {
		if (item->m_dstOhfi == (SceUInt64)-1)
			exportFinishItem(item);
		else
			deleteContent(item->m_dstOhfi);
		if (item->m_record->m_tempPath.length() != 0) {
			avchRemoveFileAndDir(item->m_record->m_tempPath.c_str(), NULL);
			item->m_record->m_tempPath.clear();
		}
	}
	return ret;
}

int AvContentHandlerVideoBase::importReceiveItem(HostAvchCopyItem *item)
{
	int kind = avchGetHostLinkKind();

	item->m_record.reset(new HostAvchItemRecord());
	if (kind == 1)
		return importMarlinItem(item);
	return runMarlinSteps(0, item);
}

int AvContentHandlerVideoBase::copyItem(HostAvchCopyItem *item)
{
	return AvContentHandlerMedia::copyItem(item);
}

/* an export always overwrites */
int AvContentHandlerVideoBase::setupImportRequest(HostAvchMetadataRequest *request, int kind)
{
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_LICENSE_ID);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_MARLIN_ID);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_LICENSE_TYPE);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_CC_FILE_ID);
	return AvContentHandlerBase::setupImportRequest(request, kind);
}

int AvContentHandlerVideoBase::setupExportRequest(HostAvchMetadataRequest *request, int kind)
{
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_MARLIN_ID);
	request->m_propertyIds.push_back(HOST_AVCH_PROPERTY_LICENSE_TYPE);
	return AvContentHandlerBase::setupExportRequest(request, kind);
}

int AvContentHandlerVideoBase::exportCheckItem(HostAvchExportItem *item)
{
	item->m_conflictResult = AVCH_CONFLICT_OVERWRITE;
	return 0;
}

int AvContentHandlerVideoBase::exportMarlinItem(HostAvchExportItem *item)
{
	item->m_statusMgr->SetState(AVCH_STATE_EXPORT_SENDING, item);

	int ret = AvContentHandlerBase::exportSendItem(item);

	if (ret != SCE_OK)
		return ret;
	item->m_statusMgr->SetState(AVCH_STATE_EXPORT_SENT, item);
	do {
		HostAvchExportItem license(item->m_statusMgr, (SceUInt64)-1, -4);

		license.m_record.m_contentPath =
			AVCH_MARLIN_LICENSE_DIR + item->m_record.m_marlinId + ".MNL";

		MtpClientObjectData info;

		avchClearObjectData(&info);
		info.format = AVCH_MTP_FORMAT_MNL;
		ret = AvContentHandlerBase::exportFillObjectInfo(&info, &license);
		if (ret != SCE_OK)
			break;
		item->m_statusMgr->SetState(AVCH_STATE_LICENSE_SENDING, NULL);
		ret = exportSendObjectInfo(&info, &license);
		if (ret != SCE_OK)
			break;
		license.m_conflictResult = AVCH_CONFLICT_OVERWRITE;
		license.m_rootHandle = item->m_rootHandle;
		ret = AvContentHandlerBase::exportSendItem(&license);
		item->m_statusMgr->SetState(AVCH_STATE_LICENSE_SENT, NULL);
		if (ret != SCE_OK)
			break;
		ret = exportM4tFile(item);
	} while (0);
	return ret;
}

/* a licence that moves goes only to a host that takes Marlin licences */
bool AvContentHandlerVideoBase::canSendLicense(HostAvchExportItem *item)
{
	HostAvchPropertyValue licenseType;

	if (item->m_properties.Get(HOST_AVCH_PROPERTY_LICENSE_TYPE, &licenseType) != SCE_OK)
		return true;
	if (licenseType.m_int != AVCH_MARLIN_LICENSE_MOVE)
		return true;

	HostAvchCapability capability;

	capability.m_id = AVCH_CAPABILITY_MARLIN_LICENSE;
	if (m_mtpClientManager->GetCapability(&capability, 3) != SCE_OK)
		return true;
	if (capability.m_bool)
		return true;
	return false;
}

int AvContentHandlerVideoBase::exportSendItem(HostAvchExportItem *item)
{
	if (item->m_record.m_marlinId.length() == 0)
		return SCE_AVCH_ERROR_INVALID_CONTENT;
	if (!canSendLicense(item))
		return SCE_AVCH_ERROR_INVALID_CONTENT;
	item->HostAvchItem::m_record.reset(new HostAvchItemRecord());
	if (avchGetHostLinkKind() == 1)
		return exportMarlinItem(item);
	return runMarlinSteps(1, item);
}

int AvContentHandlerVideoBase::notifyProgress(int event, const HostAvchPropertyList *list,
					      HostAvchStatusMgr *status)
{
	status->addItemCost(1);
	return 0;
}
