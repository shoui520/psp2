/*
 * memc_param.c - grover's DDR settings
 */
#include "miniboot.h"

static const struct memc_param grover_memc_param = {
	.ddr_flags	= 0x00000001,
	.config		= 0x00000102,
	.timing		= 0x00000000,
	.auto_refresh	= 0x0000001f,
	.ddr_timing0	= 0x54443203,
	.ddr_timing1	= 0x08dd1042,
	.ddr_timing2	= 0x80400033,
	.ddr_mrs	= 0x00690069,
	.ddr_emrs	= 0x37771f1f,
	.ddr_emrs2	= 0x00001515,
	.dll_ctrl	= 0x000d0803,
	.dqs_delay	= 0x15141516,
	.ddr_mode	= 0x00001c1d,
	.drive		= 0x00000000,
	.dqs_offset	= { 0, 0, 0, 1 },
};

const struct memc_param *memc_param(void)
{
	return &grover_memc_param;
}
