#include "display_buffers_psp2.h"

#include <stddef.h>

#include "sh_heap.h"
#include "sh_log.h"

#define VRM_ADMIN_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/graphics/src/vrm_admin.cpp"

// SDK-internal memory setup helpers (0x810c2596/25c4/31c8).
int wpCmdBufferSubmit(DisplayAllocator *allocator);

static unsigned int g_gxmRegisteredMemA;
struct WpGxmRegistration {
	unsigned int m_setup;
	SceGxmShaderPatcher *m_patcher;
};

static WpGxmRegistration g_gxmRegisteredMemPair;
static WpGxmRegistration *g_gxmRegisteredMemPairPtr;
static unsigned int g_gxmRegisteredMemBSecond;
static unsigned int g_gxmRegisteredMemBFirst;

int wpGxmInitMemA(int setupValue)
{
	if (setupValue == 0)
		return 1;
	g_gxmRegisteredMemA = (unsigned int)setupValue;
	return 0;
}

SceGxmContext *wpGxmGetContext()
{
	return (SceGxmContext *)g_gxmRegisteredMemA;
}

int wpGxmInitMemB(int setupValue, int setupA)
{
	if (setupValue == 0)
		return 1;
	g_gxmRegisteredMemBFirst = (unsigned int)setupValue;
	if (setupA == 0)
		return 5;
	g_gxmRegisteredMemBSecond = (unsigned int)setupA;
	return 0;
}

int wpGxmInitMemC(int setupValue, int setupA)
{
	if (setupValue == 0)
		return 1;
	g_gxmRegisteredMemPair.m_setup = (unsigned int)setupValue;
	g_gxmRegisteredMemPair.m_patcher = (SceGxmShaderPatcher *)setupA;
	g_gxmRegisteredMemPairPtr = &g_gxmRegisteredMemPair;
	return 0;
}

int wpCmdBufferGrow(void *allocator, unsigned int size)
{
	(void)allocator;
	(void)size;
	wpHeapAssert("0", VRM_ADMIN_SOURCE_FILE, 16);
	return 0;
}

int wpCmdBufferInit(DisplayAllocator *allocator, int setupA, int setupB, int setupC, int setupD)
{
	wpGxmInitMemA(setupA);
	wpGxmInitMemB(setupC, setupD);
	wpGxmInitMemC(setupA, setupB);
	for (int i = 0; i < 3; i++) {
		allocator->m_ringBases[i] =
			(unsigned int)(uintptr_t)g_wpHeaps[0].mHeap.allocateAligned(16, 0x600000);
	}
	allocator->m_index = 0;
	allocator->m_parts[0].m_grow = wpCmdBufferGrow;
	allocator->m_parts[1].m_grow = wpCmdBufferGrow;
	allocator->m_parts[2].m_grow = wpCmdBufferGrow;
	allocator->m_parts[0].m_size = 0x200000;
	allocator->m_parts[1].m_size = 0x200000;
	allocator->m_parts[2].m_size = 0x200000;
	return wpCmdBufferSubmit(allocator);
}

// SDK-internal command helpers (0x810c25f6 / 0x810c3328); declared until their TU lands.
int wpFlushCmdBuffer(unsigned int base, unsigned int cur);
__attribute__((noinline)) int wpProcessCmdBuffer(DisplayAllocator *allocator);

int wpCmdBufferProcess(DisplayAllocator *allocator)
{
	wpFlushCmdBuffer(allocator->m_parts[0].m_bufferBase, (unsigned int)(uintptr_t)allocator->m_parts[0].m_cur);
	wpProcessCmdBuffer(allocator);
	allocator->m_index = (allocator->m_index + 1) % 3;
	return (int)allocator->m_index;
}

int wpCmdBufferSubmit(DisplayAllocator *allocator)
{
	unsigned int base = allocator->m_ringBases[allocator->m_index];
	if (allocator != NULL && base != 0) {
		allocator->m_parts[0].m_bufferBase = base;
		allocator->m_parts[0].m_base = (uint8_t *)(uintptr_t)base;
		allocator->m_parts[0].m_cur = (uint8_t *)(uintptr_t)base;
		allocator->m_parts[0].m_size = 0x200000;
		allocator->m_parts[0].m_flags = 0;
	}
	unsigned int base2 = base + 0x200000;
	if (base2 != 0) {
		allocator->m_parts[1].m_bufferBase = base2;
		allocator->m_parts[1].m_base = (uint8_t *)(uintptr_t)base2;
		allocator->m_parts[1].m_cur = (uint8_t *)(uintptr_t)base2;
		allocator->m_parts[1].m_size = 0x200000;
		allocator->m_parts[1].m_flags = 0;
	}
	unsigned int base3 = base + 0x400000;
	if (base3 != 0) {
		allocator->m_parts[2].m_bufferBase = base3;
		allocator->m_parts[2].m_base = (uint8_t *)(uintptr_t)base3;
		allocator->m_parts[2].m_cur = (uint8_t *)(uintptr_t)base3;
		allocator->m_parts[2].m_size = 0x200000;
		allocator->m_parts[2].m_flags = 0;
	}
	return (int)(uintptr_t)allocator;
}

unsigned int wpCmdBufferGetIndex(DisplayAllocator *allocator)
{
	return allocator->m_index;
}

__attribute__((noinline)) WpGxmRegistration *wpGxmGetRegistration()
{
	return g_gxmRegisteredMemPairPtr;
}

extern "C" int sceGxmShaderPatcherReleaseVertexProgram(SceGxmShaderPatcher *, SceGxmVertexProgram *);

int wpGxmReleaseVertexProgram(SceGxmVertexProgram *program)
{
	if (!program)
		return 1;
	WpGxmRegistration *registration = wpGxmGetRegistration();
	if (!registration)
		return 10;
	if (sceGxmShaderPatcherReleaseVertexProgram(registration->m_patcher, program) != 0)
		return 13;
	return 0;
}

extern "C" int sceGxmShaderPatcherReleaseFragmentProgram(SceGxmShaderPatcher *, SceGxmFragmentProgram *);

int wpGxmReleaseFragmentProgram(SceGxmFragmentProgram *program)
{
	if (!program)
		return 1;
	WpGxmRegistration *registration = wpGxmGetRegistration();
	if (!registration)
		return 10;
	if (sceGxmShaderPatcherReleaseFragmentProgram(registration->m_patcher, program) != 0)
		return 13;
	return 0;
}

extern "C" {
int sceGxmProgramGetType(const SceGxmProgram *);
int sceGxmProgramIsDiscardUsed(const SceGxmProgram *);
int sceGxmProgramIsDepthReplaceUsed(const SceGxmProgram *);
const SceGxmProgramParameter *_sceGxmProgramFindParameterBySemantic(const SceGxmProgram *, unsigned, unsigned);
unsigned sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *);
int sceGxmProgramParameterIsRegFormat(const SceGxmProgram *, const SceGxmProgramParameter *);
int sceGxmShaderPatcherRegisterProgram(SceGxmShaderPatcher *, const SceGxmProgram *, unsigned *);
int sceGxmShaderPatcherUnregisterProgram(SceGxmShaderPatcher *, unsigned);
}

int wpGxmUsesDiscard(const SceGxmProgram *program)
{
	if (!program || !sceGxmProgramGetType(program))
		return 0;
	return sceGxmProgramIsDiscardUsed(program) != 0;
}

int wpGxmUsesDepthReplace(const SceGxmProgram *program)
{
	if (!program || !sceGxmProgramGetType(program))
		return 0;
	return sceGxmProgramIsDepthReplaceUsed(program) != 0;
}

const SceGxmProgramParameter *wpGxmFindSemantic(unsigned id, unsigned semantic, unsigned index)
{
	return _sceGxmProgramFindParameterBySemantic(sceGxmShaderPatcherGetProgramFromId(id), semantic, index);
}

unsigned wpGxmResourceIndex(const SceGxmProgramParameter *parameter)
{
	return parameter ? sceGxmProgramParameterGetResourceIndex(parameter) : 0;
}

int wpGxmIsRegFormat(unsigned id, const SceGxmProgramParameter *parameter)
{
	const SceGxmProgram *program = sceGxmShaderPatcherGetProgramFromId(id);
	if (!program || !parameter)
		return 0;
	return sceGxmProgramParameterIsRegFormat(program, parameter) != 0;
}

int wpGxmRegisterProgram(const SceGxmProgram *program, unsigned *id)
{
	if (!id || !program)
		return 1;
	WpGxmRegistration *registration = wpGxmGetRegistration();
	if (!registration)
		return 10;
	if (sceGxmShaderPatcherRegisterProgram(registration->m_patcher, program, id))
		return 13;
	return 0;
}

int wpGxmUnregisterProgram(unsigned id)
{
	if (!id)
		return 4;
	WpGxmRegistration *registration = wpGxmGetRegistration();
	if (!registration)
		return 10;
	if (sceGxmShaderPatcherUnregisterProgram(registration->m_patcher, id))
		return 13;
	return 0;
}

int wpGxmCreateVertexProgram(unsigned id, const SceGxmVertexAttribute *attributes,
	unsigned count, const SceGxmVertexStream *streams, unsigned streamCount, SceGxmVertexProgram **out)
{
	if (!attributes || !streams || !out)
		return 1;
	if (!count || count >= 16)
		return 4;
	if (!streamCount || streamCount >= 4)
		return 4;
	WpGxmRegistration *registration = wpGxmGetRegistration();
	if (!registration)
		return 10;
	if (sceGxmShaderPatcherCreateVertexProgram(registration->m_patcher, id, attributes, count,
						  streams, streamCount, out))
		return 13;
	return 0;
}

int wpGxmCreateFragmentProgram(unsigned id, int format, int samples, const void *blend,
	const SceGxmProgram *vertex, SceGxmFragmentProgram **out)
{
	WpGxmRegistration *registration = wpGxmGetRegistration();
	if (!out)
		return 1;
	if (!registration)
		return 10;
	if (sceGxmShaderPatcherCreateFragmentProgram(registration->m_patcher, id, format, samples,
						    blend, vertex, out))
		return 13;
	return 0;
}

__attribute__((noinline)) int wpProcessCmdBuffer(DisplayAllocator *allocator)
{
	allocator->m_parts[0].m_cur = (uint8_t *)(uintptr_t)allocator->m_parts[0].m_bufferBase;
	allocator->m_parts[1].m_cur = (uint8_t *)(uintptr_t)allocator->m_parts[1].m_bufferBase;
	allocator->m_parts[2].m_cur = (uint8_t *)(uintptr_t)allocator->m_parts[2].m_bufferBase;
	return 0;
}
