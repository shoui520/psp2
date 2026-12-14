/*
 * Who may do what on a PFS mount: file attributes through SceSblACMgr, open
 * flags per mode, and the access check every operation begins with.
 */

#include <kernel/threadmgr_driver.h>
#include <kernel/processmgr_driver.h>
#include <kernel/sysmem/cpu.h>
#include <kernel/acmgr.h>
#include "pfsmgr_internal.h"

#define PFS_ACMGR_ATTR		6	/* SceSblACMgrValue.type of a file attribute */
#define PFS_ACCESS_LEVEL_FULL	0x80
#define PFS_PERMISSION		0x40
#define SCE_PFS_ERROR_ACCESS	-2146164716	/* 0x80142014 */


int pfsModeToAttr(SceUInt32 mode, SceUInt16 *attr)
{
	SceSblACMgrValue value;

	value.type = PFS_ACMGR_ATTR;
	value.value = (unsigned char *)attr;
	value.size = sizeof(*attr);
	return SceSblACMgrForDriver_6210D745(SceThreadmgrForDriver_FA54D49A(), &value, mode);
}


int pfsAttrToMode(SceUInt32 attr, SceUInt32 *mode)
{
	SceUInt16 attr16 = attr;
	SceSblACMgrValue value;

	value.type = PFS_ACMGR_ATTR;
	value.value = (unsigned char *)&attr16;
	value.size = sizeof(attr16);
	return SceSblACMgrForDriver_3B356B98(&value, mode);
}


SceUInt32 pfsAdjustAttr(ScePfsPmi *pmi, SceUInt32 flags)
{
	SceUInt16 mode = pmi->mode;

	if (!(flags & 6) && (mode == 2 || mode == 5 || mode == 6 || mode == 13))
		flags |= 1;
	if (mode == 9) {
		flags = (flags & 0xfffd) | 5;
	} else if (mode == 7) {
		if ((flags & 6) == 4)
			flags &= 0xfffb;
		flags &= 0xfffd;
	}
	return flags;
}


SceUInt32 pfsCreateAttr(ScePfsPmi *pmi, SceUInt32 mode)
{
	SceUInt32 attr = (mode & IO_STA_FDIR) ? 0x8000 : 0;

	if (pmi->mode == 20)
		return attr | 5;
	if (pmi->mode == 22)
		return attr | 4;
	return attr;
}


SceUInt32 pfsLowerMode(SceUInt32 mode)
{
	if (mode & SCE_STM_RU)
		mode = (mode & ~SCE_STM_RU) | IO_STM_RS;
	if (mode & IO_STM_WU)
		mode = (mode & ~IO_STM_WU) | IO_STM_WS;
	return mode;
}


/* operations that only read */
static inline int pfsOpIsRead(int op, SceUInt32 arg)	/* name unknown */
{
	switch (op) {
	case PFS_OP_OPEN:
		return (arg & 3) == 1;
	case PFS_OP_IOCTL:
		return arg - 0x4420 < 3;
	case PFS_OP_DEVCTL:
		return 0;
	case 6:
	case PFS_OP_SYNC:
	case PFS_OP_DECODE_PATH_ELEM:
		return 1;
	case PFS_OP_CLOSE:
	case PFS_OP_LOOKUP:
	case PFS_OP_READ:
	case PFS_OP_PREAD:
	case PFS_OP_LSEEK:
	case PFS_OP_REMOVE:
	case PFS_OP_GETSTAT:
	case PFS_OP_DOPEN:
	case PFS_OP_DREAD:
	case 28:
	case PFS_OP_VNODE_SYNC:
	case PFS_OP_CLEANUP:
		return 1;
	default:
		return 0;
	}
}


int _is_owner(ScePfsPmi *pmi, int op, SceUInt32 arg, int *oldPermission)
{
	SceSelfAuthInfo authInfo;
	ScePfsPmi *owner;
	int always, isRead, level, isSystem, approved, approvedSystem;
	SceUInt16 flags;

	always = (unsigned int)op < 9 && ((1 << op) & 0x1ef) != 0;
	isRead = pfsOpIsRead(op, arg);
	level = sceKernelSysrootGetThreadAccessLevel();
	isSystem = sceSblACMgrIsSystemProgram(SceThreadmgrForDriver_FA54D49A());
	if ((unsigned int)(pmi->mode - 0x1f) < 3) {
		owner = pmi->parent;
		if (sceKernelGetProcessSelfAuthInfo(SceThreadmgrForDriver_FA54D49A(), &authInfo) < 0)
			approved = 0;
		else
			approved = pfsPmiIsApproved(owner, authInfo.programAuthorityId);
		flags = pmi->parent->flags;
	} else {
		if (sceKernelGetProcessSelfAuthInfo(SceThreadmgrForDriver_FA54D49A(), &authInfo) < 0)
			approved = 0;
		else
			approved = pfsPmiIsApproved(pmi, authInfo.programAuthorityId);
		flags = pmi->flags;
	}
	if (flags & PFS_PMI_NOT_APPROVED)
		approved = 0;
	if (always)
		goto grant;

	approvedSystem = approved && isSystem == 1;
	switch (pmi->mode) {
	case 2:
	case 9:
	case 13:
	case 20:
	case 33:
		if (isRead)
			goto approvedOnly;
		break;
	case 3:
	case 31:
	systemOnly:
		if (approvedSystem || level == PFS_ACCESS_LEVEL_FULL)
			goto grant;
		break;
	case 4:
	case 5:
	case 6:
	case 8:
	case 22:
		if (approvedSystem || level == PFS_ACCESS_LEVEL_FULL ||
		    (isSystem != 1 && approved && isRead))
			goto grant;
		break;
	case 7:
	case 21:
	case 23:
	case 10:
	approvedOnly:
		if (approved || level == PFS_ACCESS_LEVEL_FULL)
			goto grant;
		break;
	case 12:
		if (isRead)
			goto grant;
		break;
	case 32:
		if (isRead)
			goto systemOnly;
		break;
	}
	return SCE_PFS_ERROR_ACCESS;

grant:
	*oldPermission = sceKernelSetThreadAccessLevel(PFS_PERMISSION);
	sceKernelAtomicAddAndGet32(&g_pfsBusy, 1);
	return 0;
}


void pfsAccessEnd(int oldPermission)
{
	sceKernelSetThreadAccessLevel(oldPermission);
	sceKernelAtomicSubAndGet32(&g_pfsBusy, 1);
}
