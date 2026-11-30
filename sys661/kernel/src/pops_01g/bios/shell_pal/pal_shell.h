/*
 * PlayStation 1 System ROM (PAL Shell 0x80030000..0x80050AD0)
 * Shared declarations for the PAL Boot Logo App.
 */

#ifndef PAL_SHELL_H
#define PAL_SHELL_H

#ifndef PAL_SHELL
#define PAL_SHELL 1
#endif
#include "../shell_ntsc/psx_shell.h"

extern void SystemError(int type, int code);
extern int strcmp(const char *a, const char *b);
extern void bzero(void *dst, int len);
extern int printf(const char *fmt, ...);
extern void puts(const char *s);
extern int SetVideoMode(int mode);
extern int cd_cmd_getid(u_char *stat, u_char *result);

extern SHELL_DB g_db[2];
extern SHELL_DB *g_curDb;
extern int g_isPal;
extern int g_bootDiscType;
extern int g_checkLicense;
extern int g_dispH;
extern char g_regionCode[8];
extern int g_numLicenseSprites;
extern u_long *g_tmdPtr;

extern u_long g_tmdDiamond[];
extern u_char g_vabChime[];
extern u_char g_timScei[];
extern u_char g_timTm[];

extern int boot_check_disc(void);
extern int check_rom_region(void);
extern void draw_3d_diamond(void);
extern int cd_read_license(int *disc_type);
extern int cd_get_id(u_char *stat, u_char *result);
extern int cd_read_sector(int count, int lba, void *buf);
extern void cd_init(void);
extern void cd_deinit();
extern void snd_scale_pal(int is_pal);
extern void draw_license_screen(void);

#endif
