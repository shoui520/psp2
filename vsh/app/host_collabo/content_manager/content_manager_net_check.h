/*
 * content_manager_net_check.h: Background network check job for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100d090..0x8100d1f6, 0x8109c270..0x8109c4f0).
 */
#ifndef CONTENT_MANAGER_NET_CHECK_H
#define CONTENT_MANAGER_NET_CHECK_H

#include <scetypes.h>

#define CM_NET_CHECK_FLAG_CHECK_PS_PLUS	0x1
#define CM_NET_CHECK_FLAG_NO_FLAG_1	0x2
#define CM_NET_CHECK_FLAG_NO_FLAG_0	0x4

typedef void (*CmNetCheckCallback)(int result);

void cmStartNetCheck(CmNetCheckCallback cb, int flags);
bool cmGetNetCheckResult(int *outResult);
void cmCancelNetCheck(void);

#endif /* CONTENT_MANAGER_NET_CHECK_H */
