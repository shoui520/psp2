#ifndef NGP_KERMIT_MANUFACTURING_UPDATER_H
#define NGP_KERMIT_MANUFACTURING_UPDATER_H

#include "kermit_types.h"
#include "sce_kernel.h"
#include "sce_devices.h"
#include "sce_gxm.h"
#include "sce_dbgfont.h"
#include "sce_sbl_libc_stub.h"
#include "sce_updater_core.h"
#include "sce_fs_util.h"

/* VSH mount IDs used by manufacturing_updater */
#define SCE_VSH_MOUNT_VS0  0x300
#define SCE_VSH_MOUNT_VD0  0x400
#define SCE_VSH_MOUNT_TM0  0x500
#define SCE_VSH_MOUNT_UR0  0x600
#define SCE_VSH_MOUNT_UD0  0x700
#define SCE_VSH_MOUNT_SA0  0xB00
#define SCE_VSH_MOUNT_PD0  0xC00

#define SCE_KERNEL_POWER_TICK_DEFAULT  0

/* Shared version banner string (0x81022000) */
extern char g_pupVersionText[20];

/* format.c (0x8100175c..0x81001e44) */
int    get_dev_name(SceUInt32 partId, SceUInt8 active, char *dst, SceSize len);
SceUID open_part_dev(SceUInt32 partId, SceUInt8 active);
int    do_format_by_part_id(int partId);
int    do_format(void);
int    umount_all(void);

/* update.c (0x81001e44..0x81002244) */
void progress_callback(int eventType, int errorCode, SceUpdaterProgressInfo info);
int  progress_thread(SceSize args, void *argp);
int  do_update_pup(const char *pupPath);
int  do_update(const char *mainPup, const char *optPup);

/* display.c (0x81002244..0x8100262a) */
int disp_draw(void);
int disp_flip(void);
int disp_set_progress(int phase, int err, int percent);
int disp_set_status(int phase, int err, const char *desc);
#ifdef MANU_UPDATER_INTERACTIVE_UI
int disp_draw_error(int err, const char *desc, int detailErr);
#endif
int disp_init(void);
int disp_term(void);

#endif /* NGP_KERMIT_MANUFACTURING_UPDATER_H */
