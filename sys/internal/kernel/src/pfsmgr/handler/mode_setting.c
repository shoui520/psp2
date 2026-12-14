/*
 * Who may do what on a PFS mount: file attributes through SceSblACMgr, open
 * flags per mode, and the access check every operation begins with.
 */

#include <kernel/threadmgr_driver.h>
#include <kernel/processmgr_driver.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/acmgr.h>
#include "pfsmgr_internal.h"

#define SCE_PFS_ERROR_FS_TYPE	-2146170618	/* 0x80140906 */
#define PFS_MODE_COUNT		0x22

static const ScePfsModeInfo g_pfsModeIcvRwShared = { 0, 1, 1, 0x203, 0x203, 6, 6, 0, 0, 0 };
static const ScePfsModeInfo g_pfsModeUnicvRo = { 1, 0, 1, 1, 1, 0, 0, 1, 1, 1 };
static const ScePfsModeInfo g_pfsModePlainRw = { 2, 2, 0, 0, 0, 0, 0, 0, 0, 0 };
static const ScePfsModeInfo g_pfsModeUnicvRoCreate = { 1, 0, 1, 0x203, 0x203, 6, 6, 0, 0, 1 };
static const ScePfsModeInfo g_pfsModeUnicvRoSync = { 1, 0, 1, 1, 1, 6, 6, 1, 0, 1 };
static const ScePfsModeInfo g_pfsModeIcvRw = { 0, 1, 1, 0x203, 0x203, 6, 6, 0, 0, 0 };
static const ScePfsModeInfo g_pfsModePlainRwAcid = { 2, 2, 0, 0, 0, 0, 0, 0, 0, 0 };
static const ScePfsModeInfo g_pfsModeIcvRo = { 0, 1, 1, 1, 1, 0, 0, 1, 1, 0 };
static const ScePfsModeInfo g_pfsModeUnicvRoExt = { 1, 0, 1, 1, 1, 0, 0, 1, 1, 1 };

static const ScePfsModeInfo g_pfsModePlainRo;

static const ScePfsModeInfo *const g_pfsModeInfo[PFS_MODE_COUNT] = {
	[0]  = &g_pfsModePlainRw,
	[2]  = &g_pfsModeUnicvRo,
	[3]  = &g_pfsModeUnicvRoSync,
	[4]  = &g_pfsModeIcvRw,
	[5]  = &g_pfsModeIcvRwShared,
	[6]  = &g_pfsModeIcvRwShared,
	[7]  = &g_pfsModeIcvRwShared,
	[8]  = &g_pfsModeIcvRw,
	[9]  = &g_pfsModeIcvRwShared,
	[10] = &g_pfsModeUnicvRoCreate,
	[11] = &g_pfsModeUnicvRoCreate,
	[12] = &g_pfsModeIcvRo,
	[13] = &g_pfsModeUnicvRo,
	[20] = &g_pfsModePlainRo,
	[21] = &g_pfsModePlainRwAcid,
	[22] = &g_pfsModePlainRwAcid,
	[23] = &g_pfsModePlainRwAcid,
	[32] = &g_pfsModeUnicvRoExt,
	[33] = &g_pfsModeUnicvRoExt,
};

static const ScePfsModeInfo g_pfsModePlainRo = { 2, 2, 0, 0, 0, 0, 0, 1, 1, 0 };

static const SceUInt16 g_pfsModeFsType[PFS_MODE_COUNT] = {
	0, 0xffff, 1, 1, 3, 2, 2, 2, 3, 2, 1, 4, 3, 4,
	0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
	0, 0, 0, 0,
	0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff, 0xffff,
	4, 4,
};


const ScePfsModeInfo *pfsModeInfo(SceUInt32 mode)
{
	if (mode < PFS_MODE_COUNT)
		return g_pfsModeInfo[mode];
	return NULL;
}


SceUInt16 pfsModeFsType(SceUInt32 mode)
{
	if (mode < PFS_MODE_COUNT)
		return g_pfsModeFsType[mode];
	return 0xffff;
}


int pfsModeCheckFsType(SceUInt32 mode, SceUInt32 fsType)
{
	if (fsType == pfsModeFsType(mode))
		return 0;
	return SCE_PFS_ERROR_FS_TYPE;
}


int pfsFsTypeIsX(int fsType)	/* name unknown */
{
	return fsType == 1 || fsType == 4;
}
