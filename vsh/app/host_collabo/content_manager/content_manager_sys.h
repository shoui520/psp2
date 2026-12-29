/*
 * content_manager_sys.h: System lock, PSM DRM KDC cleanup, and wireless radio
 * state save/restore helpers for SceContentManager
 * (vs0:app/NPXS10026/eboot.bin, 3.650.011-TOOL 0x81013560..0x810139d0).
 */
#ifndef CONTENT_MANAGER_SYS_H
#define CONTENT_MANAGER_SYS_H

#include <scetypes.h>

void cmLockPsButton(void);
void cmUnlockPsButton(void);
void cmLockSystemForTransfer(void);
void cmUnlockSystemForTransfer(void);
int cmCleanupPsmDrmKdc(void);
int cmSetWirelessState(int enable);
void cmSaveAndEnableWireless(void);
void cmRestoreWireless(void);

#endif /* CONTENT_MANAGER_SYS_H */
