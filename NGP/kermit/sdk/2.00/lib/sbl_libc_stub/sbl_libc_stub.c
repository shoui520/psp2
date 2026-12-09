/*
 * NGP/kermit/sdk/2.00/lib/sbl_libc_stub/sbl_libc_stub.c
 *
 * Self-contained Sony SceSblSsLibcStub runtime (0x8100262c..0x810027f0)
 * for non-SceLibc SceLibKernel-only executables (manu_updater_peri1).
 */

#include "sce_kernel.h"
#include "sce_sbl_libc_stub.h"

extern int main(int argc, const char **argv);

static SceClibMspace s_mspace = SCE_NULL;
static SceUID        s_memblockUid = 0;

/* 0x8100262c */
void abort(void)
{
	sceClibAbort();
}

/* 0x81002634 */
int module_start(SceSize arglen, const void *argp)
{
	const char *argv[32];
	const char *cur = (const char *)argp;
	const char *end = (argp != SCE_NULL) ? (cur + arglen) : SCE_NULL;
	int argc = 0;
	int ret;

	while (argc < 31 && cur < end) {
		argv[argc++] = cur;
		while (cur < end && *cur != '\0')
			cur++;
		cur++;
	}
	argv[argc] = SCE_NULL;

	ret = main(argc, argv);
	sceKernelExitProcess(ret);
	return 0;
}

/* 0x810026a0 */
int sblLibcStubHeapInit(SceSize size)
{
	void *base = SCE_NULL;
	SceUID uid;
	int ret;

	uid = sceKernelAllocMemBlock("sceSblSsLibcStub", SCE_KERNEL_MEMBLOCK_TYPE_USER_RW, size, SCE_NULL);
	if (uid < 0)
		return uid;

	ret = sceKernelGetMemBlockBase(uid, &base);
	if (ret < 0)
		return ret;

	s_mspace = sceClibMspaceCreate(base, size);
	if (s_mspace == SCE_NULL)
		return (int)0x800F070Cu;

	s_memblockUid = uid;
	return 0;
}

/* 0x81002718 */
SceBool sblLibcStubHeapTerm(void)
{
	SceBool empty;

	if (s_mspace == SCE_NULL || s_memblockUid == 0)
		return (s_mspace != SCE_NULL) ? SCE_TRUE : SCE_FALSE;

	empty = sceClibMspaceIsHeapEmpty(s_mspace);
	if (empty != 0) {
		sceClibMspaceDestroy(s_mspace);
		s_mspace = SCE_NULL;
		empty = (SceBool)sceKernelFreeMemBlock(s_memblockUid);
		s_memblockUid = 0;
	}
	return empty;
}

/* 0x81002750 */
void *sblLibcStubMalloc(SceSize size)
{
	if (s_mspace == SCE_NULL || s_memblockUid == 0)
		return SCE_NULL;
	return sceClibMspaceMalloc(s_mspace, size);
}

/* 0x81002778 */
void sblLibcStubFree(void *ptr)
{
	if (s_mspace != SCE_NULL && s_memblockUid != 0 && ptr != SCE_NULL)
		sceClibMspaceFree(s_mspace, ptr);
}

/* 0x810027ac */
void *sblLibcStubMemalign(SceSize alignment, SceSize size)
{
	if (s_mspace == SCE_NULL || s_memblockUid == 0)
		return SCE_NULL;
	return sceClibMspaceMemalign(s_mspace, alignment, size);
}

/* 0x810027d8 */
void *memcpy(void *dst, const void *src, size_t n)
{
	return sceClibMemcpy(dst, src, (SceSize)n);
}

/* 0x810027e0 */
void *memset(void *dst, int c, size_t n)
{
	return sceClibMemset(dst, c, (SceSize)n);
}

/* 0x810027e8 */
char *strncpy(char *dst, const char *src, size_t n)
{
	return sceClibStrncpy(dst, src, (SceSize)n);
}
