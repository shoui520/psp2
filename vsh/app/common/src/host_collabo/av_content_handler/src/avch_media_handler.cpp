/*
 * SceAvContentHandler: what the photo, music and video handlers share. The file name is ours;
 * Sony's code for it starts at 0x81021E20.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"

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

/* HostAvchItem::m_conflictResult: the item is skipped */
#define AVCH_CONFLICT_SKIP		1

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
