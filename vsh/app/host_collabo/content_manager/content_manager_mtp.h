/*
 * content_manager_mtp.h: Singleton MtpClient wrapper for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x8100cf34..0x8100d090).
 */
#ifndef CONTENT_MANAGER_MTP_H
#define CONTENT_MANAGER_MTP_H

#include <scetypes.h>
#include "mtp_client_lib.h"

MtpClient *cmGetMtpClient(void);
int cmMtpInit(void);
int cmMtpTerm(void);
int cmMtpGetHostStatus(void *outStatus, SceSize size);
int cmMtpGetHostStorageSize(int storageId, void *outInfo);
int cmMtpGetHostMode(void);
int cmMtpGetHostVersion(void *outVersion36);

#endif /* CONTENT_MANAGER_MTP_H */
