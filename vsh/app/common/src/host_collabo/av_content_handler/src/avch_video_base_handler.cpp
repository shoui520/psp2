/*
 * SceAvContentHandler: the video handler's Marlin part. The file name is ours; Sony's code for
 * it starts at 0x81025C2E.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"
#include "avch_mtp_client_manager.h"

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

int AvContentHandlerVideoBase::notifyProgress(int event, const HostAvchPropertyList *list,
					      HostAvchStatusMgr *status)
{
	status->addItemCost(1);
	return 0;
}
