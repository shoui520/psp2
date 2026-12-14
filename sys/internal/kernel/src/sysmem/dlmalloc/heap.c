/*
 * SceSysmem: kernel heaps (Sony's dlmalloc/heap.c). A heap is a UID object
 * around a dlmalloc mspace (dlmalloc_sce.patch) that grows by memblocks:
 * sceKernelDlMmap/DlMunmap are the mspace's system memory.
 */

#include "../sysmem_internal.h"
#include <kernel/sysmem/uid_guid.h>
#include <kernel/sysmem/sysroot.h>
#include <kernel/sysmem/dipsw.h>
#define MEMBLOCK_OBJ_MODULE_FILE	"dlmalloc/../memblock_obj_module.h"
#include "../memblock_obj_module.h"
#include <kernel/sysmem/heap_info.h>
#include <kernel/sysmem/sysclib.h>

#undef __FILE_NAME__
#define __FILE_NAME__ "dlmalloc/heap.c"

typedef void *mspace;

mspace create_mspace(SceSize capacity, int locked, void *heap);
mspace create_mspace_with_base(void *base, SceSize capacity, int locked, void *heap);
SceSize destroy_mspace(mspace msp);
void *mspace_malloc(mspace msp, SceSize bytes);
void mspace_free(mspace msp, void *mem);
void *mspace_realloc(mspace msp, void *mem, SceSize newsize);
void *mspace_memalign(mspace msp, SceSize alignment, SceSize bytes);
SceSize mspace_release_unused_segment(mspace msp);
int mspace_malloc_stats(mspace msp);
SceSize mspace_footprint(mspace msp);
SceSize mspace_usable_size(void *mem);
int mspace_verify_all_chunk(mspace msp, const char *name, void *mem);

/* dlmalloc's numbers (mallinfo, malloc_stats) */
struct mallinfo {
	SceSize arena;
	SceSize ordblks;
	SceSize smblks;
	SceSize hblks;
	SceSize hblkhd;
	SceSize usmblks;
	SceSize fsmblks;
	SceSize uordblks;
	SceSize fordblks;
	SceSize keepcost;
};

struct malloc_stats {
	SceSize max_system_bytes;
	SceSize system_bytes;
	SceSize in_use_bytes;
};

struct mallinfo mspace_mallinfo(mspace msp);
void mspace_get_malloc_stats(mspace msp, struct malloc_stats *stats);
SceSize mspace_get_mmapped_segments(mspace msp, SceSize max, struct malloc_segment_range *list);

/* SceKernelHeapCreateOpt flags kept in the heap (HEAP_HAS_*: sysmem/sysmem.h) */
#define HEAP_VERIFY			0x00000010	/* every chunk checked around a free */
#define HEAP_ACTIVE			0x00000020
#define HEAP_OPT_INVALID		0x0000e0ec

/* the memory types whose new pages are invalidated first */
#define HEAP_CODE_UNCACHED_1		0x30608006	/* PLACEHOLDER: name */
#define HEAP_CODE_UNCACHED_2		0x30600806	/* PLACEHOLDER: name */

/* the memblocks of a heap that is not the kernel's (slots from index 2) */
typedef struct HeapBlockVector {
	SceUInt32 capacity;
	SceUInt32 count;
	MemBlockObject *block[];
} HeapBlockVector;

/* what the last DlMmap/DlMunmap of an AllocHeapMemoryWithOption did */
typedef struct HeapMmapResult {
	SceUInt32 kind;				/* 1 mapped, 2 unmapped */
	void *base;
	SceSize size;
} HeapMmapResult;

/* SceUIDKernelHeapClass (0x80, from the 0x80 fixed heap) */
typedef struct KernelHeap {
	mspace msp;				/* 0x00 */
	SceClass *cls;				/* 0x04 */
	SceUInt32 reserved0;
	SceKernelSpinlock lock;			/* 0x0c */
	SceUInt32 reserved1;
	SceUInt32 reserved2;			/* 0x14: zeroed at creation, never read */
	SceUInt32 flags;			/* 0x18: HEAP_* */
	SceUID pid;				/* 0x1c: -1 the kernel's */
	SceUInt32 code;				/* 0x20: memblock code of its blocks */
	SceSize maxSize;			/* 0x24 */
	SceSize size;				/* 0x28: of its blocks */
	SceSize peakSize;			/* 0x2c */
	SceUInt32 chunks;			/* 0x30 */
	SceUInt32 peakChunks;			/* 0x34 */
	SceSize used;				/* 0x38 */
	SceSize peakUsed;			/* 0x3c */
	SceSize maxChunk;			/* 0x40 */
	HeapMmapResult *mmapResult;		/* 0x44 */
	char *name;				/* 0x48: 0x20, from the 0x20 fixed heap */
	HeapBlockVector *blocks;		/* 0x4c */
	SceUInt8 reserved3[0x30];
} KernelHeap;

_Static_assert(sizeof(KernelHeap) == 0x80, "KernelHeap size");

SceUInt32 s_uncacheHeap = (SceUInt32)-1;	/* the uncached heap's UID */
static KernelHeap *s_kernelHeap;		/* UIDManager +0x44 */
static SceClass *s_heapClass;			/* "SceUIDKernelHeapClass" */
#if SYSMEM_NSKBL && !defined(SYSMEM_SKBL)
static SceUID s_toolHeap;			/* SceToolHeap, -1 without one */
#endif

/* the allocation hooks: a debug kernel's, not the secure world's or the boot loader's */
#if FW_DEBUG && !defined(SYSMEM_TZS) && !SYSMEM_NSKBL
#define HEAP_HOOKS 1
#else
#define HEAP_HOOKS 0
#endif

#if HEAP_HOOKS
static HeapHooks s_hooks;
#endif

/* name unknown: SceUIDKernelHeapClass's constructor */
static int HeapObjectCreate(SceObjectBase *object)
{
	KernelHeap *heap = (KernelHeap *)object;

	heap->lock = 0;
	heap->reserved2 = 0;
	heap->msp = NULL;
	heap->flags = 0;
	heap->size = 0;
	heap->peakSize = 0;
	heap->chunks = 0;
	heap->peakChunks = 0;
	heap->used = 0;
	heap->peakUsed = 0;
	heap->maxChunk = 0;
	heap->mmapResult = NULL;
	heap->name = NULL;
	heap->blocks = NULL;
	return 0;
}

#if !defined(SYSMEM_SKBL)
/* name unknown: sceKernelCreateHeap's funcUID, a new GUID for the heap */
static SceUID HeapCreateGUID(KernelHeap *heap, const char *name)
{
	return sceGUIDRegister(s_heapClass, name, heap);
}
#endif

/* name unknown: a block of the heap given back; returns its size */
SceSize HeapFreeBlock(KernelHeap *heap, MemBlockObject *block)
{
	SceSize size;
	int intr;

	intr = SceCpuForDriver_EC53D007(&block->lock);
	size = MemBlockGetAllocMapSizeRaw(block);
	heap->size -= size;
	sceKernelRWSpinlockLowReadUnlockCpuResumeIntr(&block->lock, intr);
	MemBlockFreeFromPartition(block);
	return size;
}

#if !SYSMEM_NSKBL
/* name unknown: the heap's memory ranges (its mmapped segments, then its other
   blocks), up to max of them; returns how many there are */
SceUInt32 HeapGetBlockList(KernelHeap *heap, SceUInt32 max,
				  struct malloc_segment_range *list)
{
	HeapBlockVector *blocks;
	struct malloc_segment_range *next;
	SceUInt32 segments, count, i, j;
	MemBlockObject *block;
	uintptr_t base;

	if (list == NULL) {
		blocks = heap->blocks;
		if (blocks == NULL)
			return 0;
		count = 0;
		for (i = 2; i < blocks->capacity; i++) {
			if (blocks->block[i - 2] != NULL)
				count++;
		}
		return count;
	}
	segments = mspace_get_mmapped_segments(heap->msp, max, list);
	blocks = heap->blocks;
	next = list + segments;
	if (blocks == NULL || blocks->capacity < 3)
		return segments;
	count = segments;
	for (i = 2; i < blocks->capacity; i++) {
		block = blocks->block[i - 2];
		if (block == NULL)
			continue;
		base = block->vbase;
		for (j = 0; j < segments; j++) {
			if (list[j].base == (void *)base)
				break;
		}
		if (j < segments)
			continue;
		if (count < max) {
			next->base = (void *)base;
			next->size = block->size;
			next++;
		}
		count++;
	}
	return count;
}
#endif

/* name unknown: the heap object cleared and given back, unless it was the caller's */
int FreeHeapObject(KernelHeap *heap)
{
	SceUInt32 flags = heap->flags;

	heap->lock = 0;
	heap->reserved2 = 0;
	heap->msp = NULL;
	heap->flags = 0;
	heap->size = 0;
	heap->peakSize = 0;
	heap->chunks = 0;
	heap->peakChunks = 0;
	heap->used = 0;
	heap->peakUsed = 0;
	heap->maxChunk = 0;
	heap->mmapResult = NULL;
	heap->name = NULL;
	heap->blocks = NULL;
	if (flags & HEAP_HAS_HEAPCB)
		return 0;
	return KernelFixedHeapFreeObject(sizeof(KernelHeap), heap);
}

static inline int AllocHeapObject(KernelHeap **heap)
{
	int ret = KernelFixedHeapAllocObject(sizeof(KernelHeap), (void **)heap);

	if (ret < 0)
		SCE_DBG_PRINTF_FUNC(0xb, 356, "AllocHeapObject",
				    "KernelFixedHeapAllocObject failed 0x%08x\n", ret);
	return ret;
}

static inline void InitHeapObject(KernelHeap *heap)
{
	int ret = sceUIDCallConstructor(s_heapClass, (SceObjectBase *)heap);

	if (ret < 0)
		SCE_DBG_PRINTF_FUNC(0xb, 339, "InitHeapObject",
				    "sceUIDCallConstructor failed 0x%08x\n", ret);
}

SceUID CreateHeap(const char *name, SceSize size, SceUID uid, const SceKernelHeapCreateOpt *opt,
		  SceUID (*funcUID)(KernelHeap *heap, const char *name))
{
	KernelHeap *heap = NULL;
	SceUInt32 code = 0x1060d006;
	SceUInt32 flags;
	SceSize maxSize;
	SceUID pid;
	void *base;
	SceSize baseSize;
	int ret;

	if (opt == NULL) {
		maxSize = (SceSize)-1;
		pid = -1;
		flags = 0;
	} else {
		if (opt->size != sizeof(*opt)) {
			SCE_DBG_PRINTF(0xb, 645, "pOpt->size=0x%08x\n", opt->size);
			return SCE_KERNEL_ERROR_INVALID_ARGUMENT_SIZE;
		}
		flags = opt->flags;
		if (flags & HEAP_OPT_INVALID) {
			SCE_DBG_PRINTF(0xb, 652, "pOpt->flags=0x%08x\n", flags);
			return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
		}
		if (flags & HEAP_HAS_MAX_SIZE) {
			maxSize = opt->maxSize;
			if (maxSize < size) {
				SCE_DBG_PRINTF(0xb, 659, "pOpt->maxSize=0x%08x\n", maxSize);
				return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
			}
		} else {
			maxSize = (SceSize)-1;
		}
		if ((flags & (HEAP_HAS_MEMBLOCK | HEAP_HAS_MEMTYPE)) ==
		    (HEAP_HAS_MEMBLOCK | HEAP_HAS_MEMTYPE))
			return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
		if (flags & HEAP_HAS_MEMTYPE) {
			ret = MemBlockType2Code(opt->memtype, &code);
			if (ret < 0) {
				SCE_DBG_PRINTF(0xb, 672, "MemBlockType2Code(0x%08x) failed 0x%08x\n",
					       opt->memtype, ret);
				return ret;
			}
		}
		pid = (flags & HEAP_HAS_PID) ? opt->pid : -1;
		if (flags & HEAP_HAS_HEAPCB) {
			heap = opt->heap;
			if (heap == NULL) {
				SCE_DBG_PRINTF(3, 686,
					       "WARNING: SCE_KERNEL_HEAP_HAS_HEAPCB with NULL heap\n");
				flags &= ~HEAP_HAS_HEAPCB;
			}
		}
	}
	if (heap == NULL) {
		ret = AllocHeapObject(&heap);
		if (ret < 0) {
			SCE_DBG_PRINTF(0xb, 695, "AllocHeapObject failed 0x%08x\n", ret);
			return ret;
		}
	}
	InitHeapObject(heap);
	heap->maxSize = maxSize;
	heap->pid = pid;
	heap->flags = flags;
	heap->code = code;
	ret = KernelFixedHeapAllocObject(0x20, (void **)&heap->name);
	if (ret < 0) {
		SCE_DBG_PRINTF(0xb, 713, "KernelFixedHeapAllocObject failed 0x%08x\n", ret);
		SCE_DBG_ASSERT_FAIL(714);
		FreeHeapObject(heap);
		return ret;
	}
	strncpy(heap->name, name, 0x20);
	if (heap->flags & HEAP_HAS_MEMBLOCK) {
		ret = sceKernelGetMemBlockBase(opt->memBlock, &base);
		if (ret < 0) {
			SCE_DBG_PRINTF(0xb, 727, "sceKernelGetMemBlockBase failed 0x%08x\n", ret);
			SCE_DBG_ASSERT_FAIL(728);
			goto fail;
		}
		ret = sceKernelGetMemBlockAllocMapSize(opt->memBlock, &baseSize);
		if (ret < 0) {
			SCE_DBG_PRINTF(0xb, 737, "sceKernelGetMemBlockAllocMapSize failed 0x%08x\n",
				       ret);
			SCE_DBG_ASSERT_FAIL(738);
			goto fail;
		}
		heap->msp = create_mspace_with_base(base, baseSize, 1, heap);
		if (heap->msp == NULL)
			SCE_DBG_PRINTF(0xb, 747, "create_mspace_with_base failed\n");
		heap->size = baseSize;
		if (heap->peakSize < baseSize)
			heap->peakSize = baseSize;
	} else {
		heap->msp = create_mspace(size, 1, heap);
		if (heap->msp == NULL)
			SCE_DBG_PRINTF(0xb, 753, "create_mspace failed\n");
	}
	if (heap->msp == NULL) {
		KernelFixedHeapFreeObject(0x20, heap->name);
		FreeHeapObject(heap);
		return SCE_KERNEL_ERROR_HEAPLIB_ERROR;
	}
	if (uid == -1) {
		uid = funcUID(heap, name);
		if (uid < 0) {
			SCE_DBG_PRINTF(0xb, 769, "funcUID failed 0x%08x\n", uid);
			KernelFixedHeapFreeObject(0x20, heap->name);
			FreeHeapObject(heap);
			return uid;
		}
	} else {
		ret = sceGUIDSet(uid, s_heapClass, NULL, (SceObjectBase *)heap);
		if (ret < 0) {
			SCE_DBG_PRINTF(0xb, 782, "sceGUIDSet failed 0x%08x\n", ret);
			KernelFixedHeapFreeObject(0x20, heap->name);
			FreeHeapObject(heap);
			return ret;
		}
	}
	heap->flags |= HEAP_ACTIVE;
	return uid;

fail:
	KernelFixedHeapFreeObject(0x20, heap->name);
	FreeHeapObject(heap);
	return ret;
}

/* the heap behind a UID, with a reference */
static inline KernelHeap *GUIDReferHeap(SceUID uid)
{
	KernelHeap *heap = NULL;
	int ret;

	ret = sceGUIDReferObjectWithClass(uid, s_heapClass, (SceObjectBase **)&heap);
	if (ret < 0) {
		SCE_DBG_PRINTF_FUNC(0xb, 281, "GUIDReferHeap",
				    "sceGUIDReferObjectWithClass failed 0x%08x\n", ret);
		return NULL;
	}
	if (heap == NULL && uid == SCE_KERNEL_HEAP_TOOL_ID)
		SCE_DBG_ASSERT_CHECK_FUNC(0, 285, "GUIDReferHeap");
	return heap;
}

#if !SYSMEM_NSKBL
/* name kept from the records */
static int HeapEnableDiableMode(SceUID uid, SceUInt32 mode, int enable)
{
	KernelHeap *heap;
	int intr;

	if (mode & ~HEAP_VERIFY)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	heap = GUIDReferHeap(uid);
	if (heap == NULL) {
		SCE_DBG_PRINTF(0xb, 995, "UIDtoHeap(0x%08x) failed\n", uid);
		return SCE_KERNEL_ERROR_ILLEGAL_HEAP_ID;
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	if (enable)
		heap->flags |= mode;
	else
		heap->flags &= ~mode;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	sceGUIDReleaseObject(uid);
	return 0;
}
#endif

#pragma push_macro("__FILE_NAME__")
#undef __FILE_NAME__
#define __FILE_NAME__ "dlmalloc/heaplib_dlmalloc.h"

/* a chunk of size freed from the heap's accounting */
static inline void KernelHeapDecChunk(KernelHeap *heap, SceSize size)
{
	if (heap->chunks == 0) {
		SCE_DBG_PRINTF_LEVEL(2, 0xb, 232, "nChunk=%d\n", heap->chunks);
		return;
	}
	heap->chunks--;
	heap->used -= size;
}

#pragma pop_macro("__FILE_NAME__")

/* a chunk freed; the heap is locked */
int HeapFree(KernelHeap *heap, void *ptr)
{
	SceSize size = 0;
	int ret;

	if (ptr != NULL)
		size = mspace_usable_size(ptr);
#if !defined(SYSMEM_TZS) && !SYSMEM_NSKBL	/* the secure world and the boot loader do not check the lock */
	if (heap->lock == 0) {
		SCE_DBG_PRINTF(0xb, 1148, "heap must been locked.(heap=%p)\n***\n", heap);
		SCE_DBG_ASSERT_FAIL(1149);
	}
#endif
	if (!(heap->flags & HEAP_ACTIVE)) {
		SCE_DBG_PRINTF(0xb, 1154, "heap is not active\n");
		ret = SCE_KERNEL_ERROR_HEAP_NOT_ACTIVE;
	} else {
		ret = 0;
		if (heap->flags & HEAP_VERIFY) {
			ret = mspace_verify_all_chunk(heap->msp, heap->name, ptr);
			SCE_DBG_ASSERT_CHECK(ret >= 0, 1159);
		}
		mspace_free(heap->msp, ptr);
		if (heap->flags & HEAP_VERIFY) {
			ret = mspace_verify_all_chunk(heap->msp, heap->name, NULL);
			SCE_DBG_ASSERT_CHECK(ret >= 0, 1166);
		}
	}
	if (ptr != NULL)
		KernelHeapDecChunk(heap, size);
	return ret;
}

/* name unknown: SceUIDKernelHeapClass's free (HeapFree inlined) */
__attribute__((flatten)) static int HeapObjectFree(void *object, void *ptr)
{
	KernelHeap *heap = object;
	int intr, ret;

	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	ret = HeapFree(heap, ptr);
#if HEAP_HOOKS
	if (s_hooks.free != NULL)
		s_hooks.free((SceUID)heap, ptr);
#endif
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	return ret;
}

#if !SYSMEM_NSKBL
/* name unknown: hooks on every allocation and free; NULL removes them */
int SceSysmemForKernel_42834422(const HeapHooks *hooks)
{
#if HEAP_HOOKS
	if (hooks == NULL) {
		s_hooks.alloc = NULL;
		s_hooks.free = NULL;
		return 0;
	}
	s_hooks.alloc = hooks->alloc;
	s_hooks.free = hooks->free;
#endif
	return 0;
}
#endif

#if !defined(SYSMEM_SKBL)
SceUID sceKernelCreateHeap(const char *name, SceSize size, SceKernelHeapCreateOpt *opt)
{
	return CreateHeap(name, size, -1, opt, HeapCreateGUID);
}

int sceKernelDeleteHeap(SceUID uid)
{
	int ret;

	do {
		ret = sceGUIDClose(uid);
		if (ret < 0)
			SCE_DBG_PRINTF_FUNC(0xb, 867, "sceKernelDeleteHeap",
					    "sceGUIDClose failed 0x%08x\n", ret);
	} while (ret < 0);
	return ret;
}
#endif

#if !SYSMEM_NSKBL
int sceKernelPrintHeapSegmentList(SceUID uid)
{
	KernelHeap *heap;
	int ret;
#if FW_DEBUG
	HeapBlockVector *blocks;
	MemBlockObject **ppBlock;
	SceUInt32 i, capacity, count;
	uintptr_t base;
	SceSize size, headFreeSize;
	int intr;
#endif

	heap = GUIDReferHeap(uid);
	if (heap == NULL) {
		SCE_DBG_PRINTF(0xb, 923, "UIDtoHeap(0x%08x) failed\n", uid);
		return SCE_KERNEL_ERROR_ILLEGAL_HEAP_ID;
	}
	ret = mspace_malloc_stats(heap->msp);
#if FW_DEBUG
	blocks = heap->blocks;
	capacity = blocks->capacity;
	count = blocks->count;
	for (i = 2, ppBlock = blocks->block; i < capacity; i++, ppBlock++) {
		if (*ppBlock == NULL)
			continue;
		intr = SceCpuForDriver_EC53D007(&(*ppBlock)->lock);
		base = (*ppBlock)->vbase;
		headFreeSize = MemBlockGetHeadFreeSize(*ppBlock);
		size = MemBlockGetAllocMapSizeRaw(*ppBlock);
		SCE_DBG_PRINTF(0xb, 947, "ui=%02d/%2d/%02d,*ppBlock=%p/%p+0x%08x\n", i, count,
			       capacity, *ppBlock, base + headFreeSize, size);
		sceKernelRWSpinlockLowReadUnlockCpuResumeIntr(&(*ppBlock)->lock, intr);
	}
#endif
	sceGUIDReleaseObject(uid);
	return ret;
}

int sceKernelShrinkHeap(SceUID uid)
{
	KernelHeap *heap;
	int intr, ret;

	heap = GUIDReferHeap(uid);
	if (heap == NULL) {
		SCE_DBG_PRINTF(0xb, 966, "UIDtoHeap(0x%08x) failed\n", uid);
		return SCE_KERNEL_ERROR_ILLEGAL_HEAP_ID;
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	ret = mspace_release_unused_segment(heap->msp);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	sceGUIDReleaseObject(uid);
	return ret;
}

/* name unknown: sets heap mode bits (HEAP_VERIFY) */
int SceSysmemForKernel_0B36F7F9(SceUID uid, SceUInt32 mode)
{
	return HeapEnableDiableMode(uid, mode, 1);
}

/* name unknown: clears them */
int SceSysmemForKernel_6E82D5A0(SceUID uid, SceUInt32 mode)
{
	return HeapEnableDiableMode(uid, mode, 0);
}
#endif

/* name unknown: the heap's lock taken; returns the interrupt state */
int HeapLock(KernelHeap *heap)
{
	return sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
}

/* name unknown */
void HeapUnlock(KernelHeap *heap, int intr)
{
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
}

/* a chunk allocated (aligned when alignment is not 0); the heap is locked */
static inline __attribute__((always_inline))
void *HeapAllocPrologueBody(KernelHeap *heap, SceSize size, SceSize alignment)
{
	SceSize usable;
	void *ptr;
	int ret;

#if !defined(SYSMEM_TZS) && !SYSMEM_NSKBL	/* the secure world and the boot loader do not check the lock */
	if (heap->lock == 0) {
		SCE_DBG_PRINTF_FUNC(0xb, 1050, "HeapAllocPrologue",
				    "heap must been locked.(heap=%p)\n***\n", heap);
		SCE_DBG_ASSERT_CHECK_FUNC(0, 1051, "HeapAllocPrologue");
	}
#endif
	if (!(heap->flags & HEAP_ACTIVE)) {
		SCE_DBG_PRINTF_FUNC(0xb, 1058, "HeapAllocPrologue", "heap is not active.\n");
		return NULL;
	}
	if (heap->flags & HEAP_VERIFY) {
		ret = mspace_verify_all_chunk(heap->msp, heap->name, NULL);
		SCE_DBG_ASSERT_CHECK_FUNC(ret >= 0, 1063, "HeapAllocPrologue");
	}
	if (alignment == 0)
		ptr = mspace_malloc(heap->msp, size);
	else
		ptr = mspace_memalign(heap->msp, alignment, size);
	if (ptr != NULL) {
		usable = mspace_usable_size(ptr);
		heap->chunks++;
		if (heap->peakChunks < heap->chunks)
			heap->peakChunks = heap->chunks;
		heap->used += usable;
		if (heap->peakUsed < heap->used)
			heap->peakUsed = heap->used;
		if (heap->maxChunk < usable)
			heap->maxChunk = usable;
	}
	return ptr;
}

/* the same for the callers that ask for no alignment (Sony's compiler made this copy) */
static __attribute__((noinline)) void *HeapAllocPrologueNoAlign(KernelHeap *heap, SceSize size)
{
	return HeapAllocPrologueBody(heap, size, 0);
}

/* name unknown: SceUIDKernelHeapClass's allocation */
static int HeapObjectAlloc(void *object, SceSize size, void **ptr)
{
	KernelHeap *heap = object;
	void *mem;
	int intr;

	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	mem = HeapAllocPrologueNoAlign(heap, size);
#if HEAP_HOOKS
	if (mem != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc((SceUID)heap, mem, size, __builtin_return_address(0),
			      HEAP_FUNC_ALLOC_METHOD);
#endif
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	*ptr = mem;
	return mem != NULL ? 0 : SCE_KERNEL_ERROR_HEAPLIB_ERROR;
}

void *HeapAllocPrologue(KernelHeap *heap, SceSize size, SceSize alignment)
{
	return HeapAllocPrologueBody(heap, size, alignment);
}

/* name kept from the records: an allocation, reporting the memblock it mapped */
static __attribute__((noinline)) void *HeapAllocHeapMemoryWithOption(KernelHeap *heap, SceSize size,
					   SceAllocOpt *opt)
{
	HeapMmapResult result;
	HeapMmapResult *last;
	SceSize align;
	void *ptr;
	int intr;

	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	if (opt == NULL) {
		ptr = HeapAllocPrologueNoAlign(heap, size);
	} else {
		align = opt->align;
		heap->mmapResult = &result;
		result.kind = 0;
		result.base = NULL;
		result.size = 0;
		ptr = HeapAllocPrologue(heap, size, align);
		last = heap->mmapResult;
		opt->mmapKind = last->kind;
		switch (last->kind) {
		case 0:
			opt->mmapBase = NULL;
			opt->mmapSize = 0;
			break;
		case 1:
		case 2:
			if (last->size == 0) {
				SCE_DBG_ASSERT_FAIL(1283);
			} else {
				opt->mmapBase = last->base;
				opt->mmapSize = last->size;
			}
			break;
		default:
			SCE_DBG_ASSERT_FAIL(1287);
			break;
		}
		heap->mmapResult = NULL;
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	return ptr;
}

/* name kept from the records */
#if !defined(SYSMEM_SKBL)
static
#endif
__attribute__((noinline)) void *sceKernelAllocHeapMemoryWithOptionCore(SceUID uid, SceSize size,
								       SceAllocOpt *opt)
{
	KernelHeap *heap;
	void *ptr;

	if (opt != NULL && opt->size != sizeof(*opt)) {
		SCE_DBG_PRINTF(0xb, 1310, "0x%08x != 0x%08x(expect)\n", opt->size, sizeof(*opt));
		SCE_DBG_ASSERT_FAIL(1311);
		return NULL;
	}
	heap = GUIDReferHeap(uid);
	if (heap == NULL)
		return NULL;
	ptr = HeapAllocHeapMemoryWithOption(heap, size, opt);
	sceGUIDReleaseObject(uid);
	return ptr;
}

#if !SYSMEM_NSKBL
/* the caller passes its own return address for the hook */
void *SceSysmemForDriver_B415B5A8(SceUID uid, SceSize size, void *opt, const void *caller)
{
	void *ptr = sceKernelAllocHeapMemoryWithOptionCore(uid, size, opt);

#if HEAP_HOOKS
	if (ptr != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc(uid, ptr, size, caller, HEAP_FUNC_ALLOC_HEAP_MEMORY_WITH_OPT);
#endif
	return ptr;
}

void *sceKernelAllocHeapMemoryWithOption(SceUID uid, SceSize size, SceAllocOpt *opt)
{
	void *ptr = sceKernelAllocHeapMemoryWithOptionCore(uid, size, opt);

#if HEAP_HOOKS
	if (ptr != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc(uid, ptr, size, __builtin_return_address(0),
			      HEAP_FUNC_ALLOC_HEAP_MEMORY_WITH_OPTION);
#endif
	return ptr;
}
#endif

#if defined(SYSMEM_SKBL)
static inline
#endif
void *sceKernelAllocHeapMemory(SceUID uid, SceSize size)
{
	void *ptr = sceKernelAllocHeapMemoryWithOptionCore(uid, size, NULL);

#if HEAP_HOOKS
	if (ptr != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc(uid, ptr, size, __builtin_return_address(0),
			      HEAP_FUNC_ALLOC_HEAP_MEMORY);
#endif
	return ptr;
}

/* name kept from the records: a new block vector of capacity slots */
int AllocVectorBlock(KernelHeap *heap, SceUInt32 capacity)
{
	HeapBlockVector *blocks;
	MemBlockObject **ppBlock;
	SceUInt32 i;

	blocks = sceKernelAllocHeapMemory(SCE_KERNEL_HEAP_ID, capacity * sizeof(void *));
	heap->blocks = blocks;
	if (blocks == NULL) {
		SCE_DBG_PRINTF(0xb, 421, "sceKernelAllocHeapMemory failed\n");
		return SCE_KERNEL_ERROR_ERROR;
	}
	blocks->capacity = capacity;
	ppBlock = blocks->block;
	for (i = 2; i < capacity; i++)
		*ppBlock++ = NULL;
	return 0;
}

#if !SYSMEM_NSKBL
/* sceKernelReallocHeapMemory (without the hooks or the heap lock) */
void *SceSysmemForKernel_8EE8B917(SceUID uid, void *ptr, SceSize size)
{
	KernelHeap *heap = GUIDReferHeap(uid);

	if (heap == NULL)
		return NULL;
	return mspace_realloc(heap->msp, ptr, size);
}
#endif

int sceKernelFreeHeapMemory(SceUID uid, void *ptr)
{
	KernelHeap *heap;
	int intr, ret;

	heap = GUIDReferHeap(uid);
	if (heap == NULL) {
		SCE_DBG_PRINTF_FUNC(0xb, 1405, "sceKernelFreeHeapMemory",
				    "UIDtoHeap(0x%08x) failed\n", uid);
		SCE_DBG_ASSERT_CHECK_FUNC(0, 1406, "sceKernelFreeHeapMemory");
		return SCE_KERNEL_ERROR_ILLEGAL_HEAP_ID;
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	ret = HeapFree(heap, ptr);
#if HEAP_HOOKS
	if (ret == 0 && s_hooks.free != NULL)
		s_hooks.free(uid, ptr);
#endif
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	sceGUIDReleaseObject(uid);
	return ret;
}

/* reports the blocks still held, then frees them */
static inline void CheckBlock(KernelHeap *heap)
{
	HeapBlockVector *blocks = heap->blocks;
	MemBlockObject **ppBlock = blocks->block;
	SceUInt32 i, capacity;

	capacity = blocks->capacity;
	for (i = 2; i < capacity; i++) {
		if (*ppBlock++ != NULL) {
			SCE_DBG_PRINTF_FUNC(0xb, 600, "CheckBlock", "%02d/%02d: leak pBlock=%p\n", i,
					    capacity, ppBlock[-1]);
			HeapFreeBlock(heap, ppBlock[-1]);
		}
	}
}

/* name unknown: SceUIDKernelHeapClass's destructor */
static int HeapObjectDestroy(SceObjectBase *object)
{
	KernelHeap *heap = (KernelHeap *)object;
	int intr;

	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	destroy_mspace(heap->msp);
	if (heap->blocks != NULL) {
		CheckBlock(heap);
		sceKernelFreeHeapMemory(SCE_KERNEL_HEAP_ID, heap->blocks);
		heap->blocks = NULL;
	}
	heap->flags &= ~HEAP_ACTIVE;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	KernelFixedHeapFreeObject(0x20, heap->name);
	return FreeHeapObject(heap);
}

#if !SYSMEM_NSKBL
int sceKernelVerifyHeap(SceUID uid, void *ptr)
{
	KernelHeap *heap;
	int intr, ret;

	heap = GUIDReferHeap(uid);
	if (heap == NULL) {
		SCE_DBG_ASSERT_FAIL(1425);
		return SCE_KERNEL_ERROR_ILLEGAL_HEAP_ID;
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	ret = mspace_verify_all_chunk(heap->msp, heap->name, ptr);
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	sceGUIDReleaseObject(uid);
	return ret;
}
#endif

void *SceSysmemForKernel_85571907(SceSize size)
{
	void *ptr = HeapAllocHeapMemoryWithOption(s_kernelHeap, size, NULL);

#if HEAP_HOOKS
	if (ptr != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc(SCE_KERNEL_HEAP_ID, ptr, size, __builtin_return_address(0),
			      HEAP_FUNC_ALLOC);
#endif
	return ptr;
}

#if !SYSMEM_NSKBL
/* sceKernelAllocWithOpt */
void *sceKernelAllocWithOpt(SceSize size, SceAllocOpt *opt)
{
	void *ptr = HeapAllocHeapMemoryWithOption(s_kernelHeap, size, opt);

#if HEAP_HOOKS
	if (ptr != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc(SCE_KERNEL_HEAP_ID, ptr, size, __builtin_return_address(0),
			      HEAP_FUNC_ALLOC_WITH_OPT);
#endif
	return ptr;
}
#endif

int SceSysmemForKernel_4233C16D(void *ptr)
{
	KernelHeap *heap = s_kernelHeap;
	int intr, ret;

	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	ret = HeapFree(heap, ptr);
#if HEAP_HOOKS
	if (ret == 0 && s_hooks.free != NULL) {
		s_hooks.free(SCE_KERNEL_HEAP_ID, ptr);
		sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
		return 0;
	}
#endif
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	return ret;
}

/* a new block in the heap's vector (not for the kernel heap) */
static inline void AddBlock(KernelHeap *heap, MemBlockObject *block)
{
	HeapBlockVector *blocks = heap->blocks, *old;
	MemBlockObject **ppBlock;
	SceUInt32 capacity, i;
	int ret;

	if (blocks == NULL) {
		AllocVectorBlock(heap, 8);
		heap->blocks->count = 0;
		blocks = heap->blocks;
		capacity = blocks->capacity;
	} else {
		capacity = blocks->capacity;
		if (capacity <= blocks->count + 2) {
			old = blocks;
			ret = AllocVectorBlock(heap, capacity * 2);
			if (ret < 0) {
				SCE_DBG_PRINTF_FUNC(0xb, 482, "AddBlock",
						    "AllocVectorBlock(%p, 0x%08x) failed 0x%08x\n",
						    heap, capacity * 2, ret);
				return;
			}
			heap->blocks->count = old->count;
			for (i = 2; i < capacity; i++)
				heap->blocks->block[i - 2] = old->block[i - 2];
			sceKernelFreeHeapMemory(SCE_KERNEL_HEAP_ID, old);
			blocks = heap->blocks;
			capacity = blocks->capacity;
		}
	}
	ppBlock = blocks->block;
	for (i = 2; i < capacity; i++, ppBlock++) {
		if (*ppBlock == NULL) {
			*ppBlock = block;
			goto added;
		}
	}
	SCE_DBG_PRINTF_FUNC(0xb, 507, "AddBlock", "Cannot add:size=%02d, count=%02d\n", capacity,
			    blocks->count);
added:
	heap->blocks->count++;
}

/* the size from which the default heap's growth is reported */
#if defined(SYSMEM_TZS) || defined(SYSMEM_SKBL)
#define HEAP_GROW_REPORT_SIZE	0x2000
#else
#define HEAP_GROW_REPORT_SIZE	0xff000
#endif

/* the heap grows by a new memblock (dlmalloc's mmap) */
void *sceKernelDlMmap(KernelHeap *heap, SceSize size)
{
	SceKernelAllocMemBlockKernelOpt opt;
	void *phyMemPart, *base;
	MemBlockObject *block;
	AddressSpaceObject *as;
	struct Partition *partition;
	SceSize mapSize, total;
	SceUInt32 code;
	char *name;
	int intr, ret;

	if (!(heap->flags & HEAP_AUTO_EXTEND) && heap->size != 0) {
		SCE_PRINTF_WITH_INFO(0, 1520, "Warning:\n");
		SCE_PRINTF_WITH_INFO(0, 1522,
				     "\tGrow request for pHeap %p[%32s] without AUTO_EXTEND option\n",
				     heap, heap->name);
		SCE_PRINTF_WITH_INFO(0, 1524, "\tCurrent page size: 0x%08x -> +0x%08x [request]\n",
				     heap->size, size);
		return (void *)-1;
	}
	if ((g_uidManager->heapDefault == NULL || heap == g_uidManager->heapDefault) &&
	    heap->size >= HEAP_GROW_REPORT_SIZE)
		SCE_DBG_PRINTF(0xb, 1534, "Grow request for pHeap %p[%s], 0x%08x += 0x%08x\n", heap,
			       heap->name, heap->size, size);
	if (heap->size + size > heap->maxSize) {
		SCE_DBG_PRINTF(0xb, 1542,
			       "Warning:Heap[%s] size overflow 0x%08x+0x%08x > 0x%08x[max]\n",
			       heap->name, heap->size, size, heap->maxSize);
		return (void *)-1;
	}
	code = heap->code;
	if (heap->pid == -1) {
		as = sceKernelGetKernelAddressSpace();
	} else {
		ret = SysrootPIDtoAddressSpaceCB(heap->pid, (void **)&as);
		if (ret < 0) {
			SCE_DBG_PRINTF(0xb, 1554, "GetAddressSpace failed 0x%08x\n", ret);
			return (void *)-1;
		}
	}
	if (as == NULL) {
		partition = PartitionGetKernel();
		phyMemPart = SceSysmemForKernel_0164D817();
	} else {
		partition = AddressSpaceGetPartitionByIndex(as, code >> 28);
		if (partition == NULL)
			partition = PartitionGetKernel();
		if (AddressSpaceGetPhyMemPartByIndex(as, (code >> 20) & 0xf, &phyMemPart) < 0) {
			ret = PartitionGetPhyMemPart(partition, heap->code, &phyMemPart);
			if (ret < 0) {
				SCE_DBG_PRINTF(0xb, 1570,
					       "PartitionGetPhyMemPart(%p[%s]) failed 0x%08x\n",
					       partition, partition->tiny.name, ret);
				return (void *)-1;
			}
		}
	}
	if (sceKernelSysrootGetStatus() < 3) {
		name = sceKernelSysrootAlloc(0x20);
		strncpy(name, heap->name, 0x1f);
	} else {
		name = heap->name;
	}
	/* the rest of the options stays unset (as in the original) */
	opt.size = sizeof(opt);
	opt.attr = 0x80000000;
	ret = PartitionAllocMemBlockWithPhyMemPartExt(partition, phyMemPart, name, heap->code, size,
						      &opt, &block);
	if (ret < 0) {
		SCE_DBG_PRINTF(0xb, 1595, "PartitionAllocMemBlock(size 0x%08x) failed 0x%08x\n",
			       size, ret);
		SCE_DBG_PRINTF(0xb, 1596, "\tpHeap->name=[%s]\n", heap->name);
		return (void *)-1;
	}
	if (g_uidManager->heapDefault != NULL && heap != g_uidManager->heapDefault)
		AddBlock(heap, block);
	intr = SceCpuForDriver_4C38CE4D(&block->lock);
#pragma push_macro("__FILE_NAME__")
#undef __FILE_NAME__
#define __FILE_NAME__ "dlmalloc/../memblock_obj_module.h"
	SCE_DBG_ASSERT_CHECK_FUNC(name != NULL, 653, "MemBlockSetNameRaw");
#pragma pop_macro("__FILE_NAME__")
	block->name = name;
	block->flags |= MEMBLOCK_FLAG_NAMED;
	mapSize = MemBlockGetAllocMapSizeRaw(block);
	base = (void *)block->vbase;
	sceKernelRWSpinlockLowWriteUnlockCpuResumeIntr(&block->lock, intr);
	total = heap->size + mapSize;
	if (heap->peakSize < total)
		heap->peakSize = total;
	heap->size = total;
	if (heap->code == HEAP_CODE_UNCACHED_1 || heap->code == HEAP_CODE_UNCACHED_2)
		sceKernelDcacheInvalidateRange(base, mapSize);
	if (heap->mmapResult != NULL) {
		heap->mmapResult->base = base;
		heap->mmapResult->size = mapSize;
		heap->mmapResult->kind = 1;
	}
	return base;
}

/* a block leaves the heap's vector */
static inline void RemoveBlock(KernelHeap *heap, MemBlockObject *block)
{
	HeapBlockVector *blocks = heap->blocks;
	MemBlockObject **slot = blocks != NULL ? &blocks->block[0] : NULL;
	SceUInt32 i, capacity;

	capacity = blocks->capacity;
	for (i = 2; i < capacity; i++, slot++) {
		if (*slot == block) {
			*slot = NULL;
			heap->blocks->count--;
			return;
		}
	}
	SCE_DBG_PRINTF_FUNC(0xb, 555, "RemoveBlock", "No such block %p\n", block);
}

/* the heap shrinks: its blocks over [base, base + size) are freed (dlmalloc's munmap) */
int sceKernelDlMunmap(KernelHeap *heap, void *base, SceSize size)
{
	MemBlockObject *block;
	uintptr_t va = (uintptr_t)base;
	SceSize rest = size, done;
	int ret;

	while (rest != 0) {
		ret = TinyPartitionFindMemBlock(&PartitionGetKernel()->tiny, va, 0, &block);
		if (ret < 0) {
			SCE_DBG_PRINTF(0xb, 1653, "Heap->name=[%s]\n", heap->name);
			SCE_DBG_PRINTF(0xb, 1655,
				       "PartitionFindMemBlockByAddr(0x%08x) failed, res=0x%08x\n", va,
				       ret);
			SCE_DBG_PRINTF(0xb, 1656, "sizeRest=0x%08x, size=0x%08x\n", rest, size);
			SCE_PRINTF_WITH_INFO(0, 1659, "unmap 0x%08x failed\n", va);
			SCE_DBG_ASSERT_FAIL(1665);
			done = 0x1000;
		} else {
			if ((uintptr_t)base != MemBlockGetVBase(block)) {
				SCE_PRINTF_WITH_INFO(0, 1669, "ptr %p!=%p failed->DUMMY\n", base,
						     (void *)block->vbase);
				return -1;
			}
			done = HeapFreeBlock(heap, block);
			if (g_uidManager->heapDefault != NULL && heap != g_uidManager->heapDefault)
				RemoveBlock(heap, block);
			if (done >= rest)
				done = rest;
		}
		rest -= done;
		va += done;
	}
	if (heap->mmapResult != NULL) {
		heap->mmapResult->kind = 2;
		heap->mmapResult->base = base;
		heap->mmapResult->size = size;
	}
	return 0;
}

/* name unknown: dlmalloc's direct mmap, the same as its mmap */
void *sceKernelDlDirectMmap(KernelHeap *heap, SceSize size)
{
	return sceKernelDlMmap(heap, size);
}

#if !SYSMEM_NSKBL

int sceKernelGetHeapInfoByPtr(void *object, void *pInfo)
{
	KernelHeap *heap = object;
	HeapInfo *info = pInfo;
	struct malloc_stats stats;
	struct mallinfo mi;
	SceUID uid;
	int intr;
	SceUInt32 ret;

	if (info == NULL) {
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT;
		goto out;
	}
	if (info->size != sizeof(*info)) {
		SCE_DBG_PRINTF_FUNC(0xb, 1877, "sceKernelGetHeapInfoByPtr",
				    "pInfo size mismatch: 0x%08x!=0x%08x[expect]\n",
				    info->size, sizeof(*info));
		ret = SCE_KERNEL_ERROR_INVALID_ARGUMENT_SIZE;
		goto out;
	}
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	uid = SceSysmemForKernel_EC90AA11((SceObjectBase *)heap);
	if (uid < 0)
		info->uid = 0;
	else
		info->uid = uid;
	info->name = heap->name;
	info->totalSize = heap->size;
	info->peakTotalSize = heap->peakSize;
	info->maxSize = heap->maxSize;
	info->footprint = mspace_footprint(heap->msp);
	mi = mspace_mallinfo(heap->msp);
	info->arena = mi.arena;
	info->ordblks = mi.ordblks;
	info->hblkhd = mi.hblkhd;
	info->usmblks = mi.usmblks;
	info->uordblks = mi.uordblks;
	info->fordblks = mi.fordblks;
	info->keepcost = mi.keepcost;
	info->stateSize = mspace_usable_size(heap->msp);
	mspace_get_malloc_stats(heap->msp, &stats);
	info->maxSystemBytes = stats.max_system_bytes;
	info->systemBytes = stats.system_bytes;
	info->inUseBytes = stats.in_use_bytes;
	info->chunks = heap->chunks;
	info->peakChunks = heap->peakChunks;
	info->used = heap->used;
	info->peakUsed = heap->peakUsed;
	info->maxChunk = heap->maxChunk;
	if (heap->flags & HEAP_HAS_MEMBLOCK) {
		if (info->maxBlocks == 0 || info->blockList == NULL) {
			info->blockCount = 0;
		} else {
			info->blockCount = 1;
			info->blockList->base = (char *)heap->msp - 8;
			info->blockList->size = heap->size;
		}
	} else {
		info->blockCount = HeapGetBlockList(heap, info->maxBlocks, info->blockList);
	}
	info->flags = heap->flags;
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	ret = 0;
out:
	return ret;
}

int sceKernelGetHeapInfo(SceUID uid, SceUInt32 level, void *pInfo)
{
	SceObjectBase *heap;
	const char *name;
	SceUInt32 ret;

	ret = sceGUIDReferObjectWithLevel(uid, level, &heap);
	if ((SceInt32)ret < 0) {
		SCE_DBG_PRINTF_FUNC(0xb, 1895, "sceKernelGetHeapInfo",
				    "sceGUIDReferObjectWithLevel failed 0x%08x\n", ret);
		return ret;
	}
	ret = sceKernelGetHeapInfoByPtr(heap, pInfo);
	if ((SceInt32)ret < 0) {
		SCE_DBG_PRINTF_FUNC(0xb, 1900, "sceKernelGetHeapInfo",
				    "sceKernelGetHeapInfoByPtr failed 0x%08x\n", ret);
	} else {
		ret = sceGUIDGetName(uid, &name);
		if ((SceInt32)ret < 0)
			SCE_DBG_PRINTF_FUNC(0xb, 1905, "sceKernelGetHeapInfo",
					    "GUIDGetName failed 0x%08x\n", ret);
		else
			((HeapInfo *)pInfo)->name = name;
	}
	sceGUIDReleaseObject(uid);
	return ret;
}

/* name unknown: the heap's memory ranges, up to max of them; returns how many */
int SceSysmemForKernel_BF70207B(SceUID uid, SceUInt32 level, SceUInt32 max,
				struct malloc_segment_range *list)
{
	KernelHeap *heap;
	int intr, ret;

	if (max != 0 && list == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	ret = sceGUIDReferObjectWithLevel(uid, level, (SceObjectBase **)&heap);
	if (ret < 0)
		return ret;
	intr = sceKernelSpinlockLowLockCpuSuspendIntr(&heap->lock);
	if (heap->flags & HEAP_HAS_MEMBLOCK) {
		ret = 1;
		if (list != NULL) {
			list->base = (char *)heap->msp - 8;
			list->size = heap->size;
		}
	} else {
		ret = HeapGetBlockList(heap, max, list);
	}
	sceKernelSpinlockLowUnlockCpuResumeIntr(&heap->lock, intr);
	sceGUIDReleaseObject(uid);
	return ret;
}

/* name unknown: the info of every heap visible at level, as many as fit in size bytes */
int sceKernelGetHeapInfoAll(SceUInt32 level, HeapInfo *infos, SceSize size, SceSize *count)
{
	SceUID *uids;
	SceSize n = 0;
	int i, ret, max;

	if (count == NULL)
		return SCE_KERNEL_ERROR_INVALID_ARGUMENT;
	*count = 0;
	ret = sceGUIDGetUIDVectorByClass(s_heapClass, level, NULL, 0, &n);
	if (ret < 0)
		return ret;
	max = size / sizeof(*infos);
	if (ret < max)
		max = ret;
	if (max != 0) {
		uids = sceKernelAllocHeapMemory(SCE_KERNEL_HEAP_ID, max * sizeof(SceUID));
		if (uids == NULL)
			return SCE_ERROR_ERRNO_ENOMEM;
		sceGUIDGetUIDVectorByClass(s_heapClass, level, uids, max, &n);
		for (i = 0; i < (int)n; i++) {
			infos->size = sizeof(*infos);
			ret = sceKernelGetHeapInfo(uids[i], level, infos);
			if (ret < 0) {
				sceKernelFreeHeapMemory(SCE_KERNEL_HEAP_ID, uids);
				return ret;
			}
			infos++;
		}
		sceKernelFreeHeapMemory(SCE_KERNEL_HEAP_ID, uids);
	}
	*count = n;
	return max;
}

void *sceKernelAllocUncacheHeapMemory(SceSize size)
{
	void *ptr = sceKernelAllocHeapMemoryWithOptionCore(s_uncacheHeap, size, NULL);

#if HEAP_HOOKS
	if (ptr != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc(s_uncacheHeap, ptr, size, __builtin_return_address(0),
			      HEAP_FUNC_ALLOC_UNCACHE);
#endif
	return ptr;
}

#endif

#if !defined(SYSMEM_SKBL)
void *sceKernelAllocUncacheHeapMemoryWithOption(SceSize size, SceAllocOpt *opt)
{
	void *ptr = sceKernelAllocHeapMemoryWithOptionCore(s_uncacheHeap, size, opt);

#if HEAP_HOOKS
	if (ptr != NULL && s_hooks.alloc != NULL)
		s_hooks.alloc(s_uncacheHeap, ptr, size, __builtin_return_address(0),
			      HEAP_FUNC_ALLOC_UNCACHE_WITH_OPTION);
#endif
	return ptr;
}
#endif

#if !SYSMEM_NSKBL

int sceKernelFreeUncacheHeapMemory(void *ptr)
{
	return sceKernelFreeHeapMemory(s_uncacheHeap, ptr);
}

/* name unknown: the usable size of a heap chunk */
SceSize SceSysmemForKernel_D124075A(void *ptr)
{
	return mspace_usable_size(ptr);
}

/* name unknown: SceUIDKernelHeapClass and the kernel's two heaps */
int HeapModuleStart(const UIDManager *manager)
{
	s_heapClass = manager->heapClass;
	sceUIDHeapClassInit((UIDHeapClass *)s_heapClass, "SceUIDKernelHeapClass",
			 (SceClassCallback)HeapObjectCreate, (SceClassCallback)HeapObjectDestroy,
			 HeapObjectAlloc, HeapObjectFree);
	s_kernelHeap = manager->heapDefault;
	s_uncacheHeap = manager->uncacheHeap;
	return 0;
}
#else
/* the boot loader's: SceUIDKernelHeapClass and SceKernelHeap, made by core 0 */
int HeaplibImplementationStartCore0(UIDManager *manager)
{
	UIDHeapClass *cls;
	KernelHeap *heap;
	int ret;

	cls = sceKernelSysrootAlloc(sizeof(UIDHeapClass));
	manager->heapClass = &cls->cls;
	s_heapClass = &cls->cls;
	ret = sceUIDHeapClassInit(cls, "SceUIDKernelHeapClass", SceSysmemForKernel_7C878E94(),
				  sizeof(KernelHeap), (SceClassCallback)HeapObjectCreate,
				  (SceClassCallback)HeapObjectDestroy, HeapObjectAlloc, HeapObjectFree);
	if (ret < 0) {
		SCE_DBG_ASSERT_FAIL(2160);
		return ret;
	}
	CreateHeap("SceKernelHeap", HEAP_GROW_REPORT_SIZE, SCE_KERNEL_HEAP_ID, NULL, NULL);
	heap = SceSysmemForKernel_FA6C098C(SCE_KERNEL_HEAP_ID);
	manager->heapDefault = heap;
	s_kernelHeap = heap;
	ObjectHeapSetKernelSizeClass((SceSize)-1, heap, -1);
	sceKernelSysrootSetStatus(3);
	return 0;
}

/* name unknown: nothing for the other cores */
int HeaplibImplementationStart(void)
{
	return 0;
}

static inline SceUID CreateUncacheHeap(void)
{
	SceKernelHeapCreateOpt opt;
	SceUID uid;

	if (s_uncacheHeap != (SceUInt32)-1)
		return s_uncacheHeap;
	opt.size = sizeof(opt);
	opt.flags = HEAP_AUTO_EXTEND | HEAP_HAS_MEMTYPE;
	opt.maxSize = 0;
	opt.memBlock = 0;
	opt.memtype = SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_ROOT_NC_RW;
	opt.pid = 0;
	opt.heap = NULL;
	uid = CreateHeap("SceKernelHeapUncache", 0x8000, SCE_KERNEL_HEAP_UNCACHE_ID, &opt, NULL);
	s_uncacheHeap = uid;
	if (uid < 0) {
		SCE_DBG_PRINTF_FUNC(0xb, 2062, "CreateUncacheHeap",
				    "sceKernelCreateHeap failed 0x%08x\n", uid);
		s_uncacheHeap = (SceUInt32)-1;
		return -1;
	}
	return uid;
}

#if !defined(SYSMEM_SKBL)
/* SceToolHeap, only with the tool's physical partition */
static inline void CreateToolHeap(void)
{
	SceKernelHeapCreateOpt opt;

	if (sceKernelCheckDipsw(SCE_DIPSW_ENABLE_TOOL_PHYMEMPART)) {
		opt.size = sizeof(opt);
		opt.flags = HEAP_AUTO_EXTEND | HEAP_HAS_MEMTYPE;
		opt.maxSize = 0;
		opt.memBlock = 0;
		opt.memtype = SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_TOOL_RW;
		opt.pid = 0;
		opt.heap = NULL;
		s_toolHeap = CreateHeap("SceToolHeap", 0x10000, SCE_KERNEL_HEAP_TOOL_ID, &opt, NULL);
		if (s_toolHeap < 0) {
			SCE_DBG_PRINTF_FUNC(0xb, 2089, "CreateToolHeap",
					    "CreateHeap failed 0x%08x\n", s_toolHeap);
			s_toolHeap = -1;
		}
	} else {
		s_toolHeap = -1;
	}
}
#endif

/* name unknown: the uncached heap and the tool's, made by core 0 */
int HeaplibImplementationStartPhase2Core0(UIDManager *manager)
{
	manager->uncacheHeap = CreateUncacheHeap();
#if !defined(SYSMEM_SKBL)
	CreateToolHeap();
#endif
	return 0;
}

/* name unknown: nothing for the other cores */
int HeaplibImplementationStartPhase2(void)
{
	return 0;
}
#endif

#if FW_DEBUG && !SYSMEM_NSKBL
/* CreateToolHeap: this firmware's link keeps only its record (no code reaches it) */
SCE_DBGINFO_DEFINE(static, createToolHeapRecord, 2089, "CreateToolHeap");
#endif

#if defined(SYSMEM_TZS) && FW_IS_400
/* 4.00's secure link keeps these records without the code */
SCE_DBGINFO_DEFINE_ORPHAN(sceKernelPrintHeapSegmentListRecord947, 947, "sceKernelPrintHeapSegmentList");
SCE_DBGINFO_DEFINE_ORPHAN(sceKernelShrinkHeapRecord966, 966, "sceKernelShrinkHeap");
#endif
