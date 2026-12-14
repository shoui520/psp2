/* MagicGate key-manager dependencies recovered from its call sites. */
#pragma once

#include <scetypes.h>
#include <kernel/sysmem/suspend.h>
#include <sbl/ss_mgr.h>

#define SCE_SBL_ERROR_MGKM_INVALID_ARGUMENT	-2146494954	/* 0x800F1616 */
#define SCE_SBL_ERROR_MGKM_NOT_SUPPORTED	-2146494939	/* 0x800F1625 */
#define SCE_SBL_ERROR_MGKM_OPERATION		-2146494936	/* 0x800F1628 */

int SceSblMgKeyMgrForDriver_DF3B808D(const void *first, const void *second,
	const void *input, void *output);
int SceSblMgKeyMgrForDriver_1263FB04(void *first, void *second);
