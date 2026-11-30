/*
 * PlayStation 1 System ROM (PAL Shell 0x80030000..0x80030310)
 * Boot entry, disc license check, and ROM region detection.
 */

#include "pal_shell.h"

/* .data (0x8003EF40..0x8003EF50) */
SHELL_DB *g_curDb = &g_db[0];
int g_isPal = 0;
int g_bootDiscType = 0;

/* .bss */
int g_checkLicense;
int g_dispH;
char g_regionCode[8];

/* 0x80030000 */
int
start(void)
{
	__main();
	ResetCallback();
	g_isPal = check_rom_region();
	if (g_isPal == 1) {
		g_dispH = 512;
		SetVideoMode(1);
	} else {
		g_dispH = 480;
	}
	snd_scale_pal(g_isPal);
	snd_init(1);
	snd_load_vab();
	cd_init();
	while (boot_check_disc() != 0)
		;
	cd_deinit();
	return 0;
}

/* 0x800300A8 */
int
boot_check_disc(void)
{
	int i;

	if (cd_read_license(&g_bootDiscType) < 0)
		return -1;
	if (g_checkLicense != 0) {
		if (g_isPal == 1) {
			if (strcmp(g_licenseStr,
			    "          Licensed  by          Sony Computer Entertainment Euro pe   ") != 0 &&
			    strcmp(g_licenseStr,
			    "          Licensed  by          Sony Computer Entertainment(Europe)") != 0)
				return -1;
		} else {
			if (strcmp(g_licenseStr,
			    "          Licensed  by          Sony Computer Entertainment Inc.") != 0)
				return -1;
		}
	}
	snd_set_reverb_depth(94);
	draw_3d_diamond();
	draw_license_screen();
	while (snd_tick() == 1)
		VSync(0);
	for (i = 0; i < 200; i++)
		VSync(0);
	VSync(0);
	ResetGraph(3);
	return 0;
}

/* 0x800301B4 */
int
check_rom_region(void)
{
	u_char ver[64];
	u_char copy[64];
	u_char *p = (u_char *)0xbfc7ff32;
	int i;

	bzero(ver, 64);
	bzero(copy, 64);
	i = 0;
	while (*p != '\0')
		ver[i++] = *p++;
	ver[i] = '\0';
	p++;
	i = 0;
	while (*p != '\0')
		copy[i++] = *p++;
	copy[i] = '\0';

	if (ver[0] == '\0') {
		printf("System ROM Version 1.0\n");
		printf("Copyright 1993,1994 (C) Sony Computer Entertainment Inc.\n");
	} else {
		printf("%s\n", ver);
		printf("%s\n", copy);
	}

	g_checkLicense = 1;
	if (ver[strlen((char *)ver) - 1] == 'E')
		return 1;
	if (ver[strlen((char *)ver) - 1] == 'A')
		g_checkLicense = 0;
	return 0;
}
