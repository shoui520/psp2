#include "clear_obj.h"

#include "sh_heap.h"
#include "sh_log.h"
#include "wp_font.h"

#include <stdint.h>
#include <string.h>

struct SceGxmProgramParameter;
struct SceGxmRegisteredProgram;
struct SceGxmBlendInfo;
typedef struct SceGxmRegisteredProgram *SceGxmShaderPatcherId;
typedef void *(*SceGxmShaderPatcherHostAllocCallback)(void *userData, uint32_t size);
typedef void (*SceGxmShaderPatcherHostFreeCallback)(void *userData, void *mem);
typedef void *(*SceGxmShaderPatcherBufferAllocCallback)(void *userData, uint32_t size);
typedef void (*SceGxmShaderPatcherBufferFreeCallback)(void *userData, void *mem);
typedef void *(*SceGxmShaderPatcherUsseAllocCallback)(void *userData, uint32_t size,
						      uint32_t *usseOffset);
typedef void (*SceGxmShaderPatcherUsseFreeCallback)(void *userData, void *mem);

struct SceGxmShaderPatcherParams {
	void *userData;
	SceGxmShaderPatcherHostAllocCallback hostAllocCallback;
	SceGxmShaderPatcherHostFreeCallback hostFreeCallback;
	SceGxmShaderPatcherBufferAllocCallback bufferAllocCallback;
	SceGxmShaderPatcherBufferFreeCallback bufferFreeCallback;
	void *bufferMem;
	uint32_t bufferMemSize;
	SceGxmShaderPatcherUsseAllocCallback vertexUsseAllocCallback;
	SceGxmShaderPatcherUsseFreeCallback vertexUsseFreeCallback;
	void *vertexUsseMem;
	uint32_t vertexUsseMemSize;
	uint32_t vertexUsseOffset;
	SceGxmShaderPatcherUsseAllocCallback fragmentUsseAllocCallback;
	SceGxmShaderPatcherUsseFreeCallback fragmentUsseFreeCallback;
	void *fragmentUsseMem;
	uint32_t fragmentUsseMemSize;
	uint32_t fragmentUsseOffset;
};

extern "C" {
const SceGxmProgramParameter *sceGxmProgramFindParameterByName(
	const SceGxmProgram *program, const char *name);
unsigned int sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *parameter);
const SceGxmProgramParameter *_sceGxmProgramFindParameterBySemantic(
	const SceGxmProgram *program, unsigned int semantic, unsigned int index);
int sceGxmShaderPatcherReleaseVertexProgram(SceGxmShaderPatcher *patcher,
					    SceGxmVertexProgram *vertexProgram);
int sceGxmShaderPatcherReleaseFragmentProgram(SceGxmShaderPatcher *patcher,
					      SceGxmFragmentProgram *fragmentProgram);
int sceGxmShaderPatcherCreate(const SceGxmShaderPatcherParams *params,
			      SceGxmShaderPatcher **shaderPatcher);
int sceGxmMapVertexUsseMemory(void *base, uint32_t size, uint32_t *offset);
int sceGxmMapFragmentUsseMemory(void *base, uint32_t size, uint32_t *offset);
unsigned int sceGxmProgramGetParameterCount(const SceGxmProgram *program);
const SceGxmProgramParameter *sceGxmProgramGetParameter(const SceGxmProgram *program,
							unsigned int index);
int sceGxmProgramParameterGetCategory(const SceGxmProgramParameter *parameter);
int _sceGxmProgramParameterGetSemantic(const SceGxmProgramParameter *parameter);
unsigned int sceGxmProgramParameterGetSemanticIndex(const SceGxmProgramParameter *parameter);
unsigned int sceGxmProgramParameterGetComponentCount(const SceGxmProgramParameter *parameter);
}

unsigned char g_shaderPatcherObject[84];

SceGxmShaderPatcher *wpGetShaderPatcher(unsigned char *object)
{
	return *(SceGxmShaderPatcher **)object;
}

unsigned int wpGetProgramRegIndex(unsigned int programId, const char *name)
{
	const SceGxmProgram *program = sceGxmShaderPatcherGetProgramFromId(programId);
	const SceGxmProgramParameter *parameter = sceGxmProgramFindParameterByName(program, name);
	return sceGxmProgramParameterGetResourceIndex(parameter);
}

unsigned int wpGetProgramParameterRegIndex(const SceGxmProgram *program, const char *name)
{
	const SceGxmProgramParameter *parameter = sceGxmProgramFindParameterByName(program, name);
	return sceGxmProgramParameterGetResourceIndex(parameter);
}

unsigned int wpGetProgramSemanticRegIndex(unsigned int programId, unsigned int semantic,
					  unsigned int index)
{
	const SceGxmProgram *program = sceGxmShaderPatcherGetProgramFromId(programId);
	const SceGxmProgramParameter *parameter =
		_sceGxmProgramFindParameterBySemantic(program, semantic, index);
	return sceGxmProgramParameterGetResourceIndex(parameter);
}

const SceGxmProgramParameter *wpFindProgramParameter(unsigned int programId, const char *name)
{
	const SceGxmProgram *program = sceGxmShaderPatcherGetProgramFromId(programId);
	return sceGxmProgramFindParameterByName(program, name);
}

void wpReleaseShaderPrograms(SceGxmShaderPatcher **patcher, SceGxmVertexProgram *vertex,
			     SceGxmFragmentProgram *fragment)
{
	int err = sceGxmShaderPatcherReleaseVertexProgram(*patcher, vertex);
	if (err != 0) {
		wpHeapLog("err == SCE_OK", "d:/sce_prj/psp2/wp/prog/graphics/src/shd_patcher.cpp",
			  141, "vertex program release\n");
	}
	sceGxmShaderPatcherReleaseFragmentProgram(*patcher, fragment);
	if (err != 0) {
		wpHeapLog("err == SCE_OK", "d:/sce_prj/psp2/wp/prog/graphics/src/shd_patcher.cpp",
			  143, "fragment program release\n");
	}
}

void *wpShaderPatcherHostAlloc(void *userData, uint32_t size)
{
	(void)userData;
	return g_wpHeaps[4].mHeap.allocateAligned(4, size);
}

void wpShaderPatcherHostFree(void *userData, void *mem)
{
	(void)userData;
	if (mem != NULL) {
		ShHeap *heap = ShHeap::getMyHeap(mem);
		heap->free(mem);
	}
}

void wpShaderPatcherCreate(SceGxmShaderPatcher **out)
{
	SceGxmShaderPatcherParams params;
	memset(&params, 0, sizeof(params));
	void *bufferMem = g_wpHeaps[0].mHeap.allocateAligned(4, 0x10000);
	void *vertexMem = g_wpHeaps[0].mHeap.allocateAligned(0x1000, 0x20000);
	uint32_t vertexOffset;
	sceGxmMapVertexUsseMemory(vertexMem, 0x20000, &vertexOffset);
	void *fragmentMem = g_wpHeaps[0].mHeap.allocateAligned(0x1000, 0x40000);
	uint32_t fragmentOffset;
	sceGxmMapFragmentUsseMemory(fragmentMem, 0x40000, &fragmentOffset);
	params.userData = NULL;
	params.hostAllocCallback = wpShaderPatcherHostAlloc;
	params.hostFreeCallback = wpShaderPatcherHostFree;
	params.bufferAllocCallback = NULL;
	params.bufferFreeCallback = NULL;
	params.bufferMem = bufferMem;
	params.bufferMemSize = 0x10000;
	params.vertexUsseAllocCallback = NULL;
	params.vertexUsseFreeCallback = NULL;
	params.vertexUsseMem = vertexMem;
	params.vertexUsseMemSize = 0x20000;
	params.vertexUsseOffset = vertexOffset;
	params.fragmentUsseAllocCallback = NULL;
	params.fragmentUsseFreeCallback = NULL;
	params.fragmentUsseMem = fragmentMem;
	params.fragmentUsseMemSize = 0x40000;
	params.fragmentUsseOffset = fragmentOffset;
	*out = NULL;
	int result = sceGxmShaderPatcherCreate(&params, out);
	if (result != 0)
		wpHeapAssert("err == SCE_OK",
			     "d:/sce_prj/psp2/wp/prog/graphics/src/shd_patcher.cpp", 69);
}

void wpCreateShaderPrograms(SceGxmShaderPatcher **patcher,
			    SceGxmVertexProgram **vertexProgram,
			    SceGxmFragmentProgram **fragmentProgram,
			    SceGxmShaderPatcherId programId,
			    SceGxmShaderPatcherId fragmentProgramId,
			    const WpVprogVattrInfo *vattr,
			    const SceGxmBlendInfo *blendInfo)
{
	const SceGxmProgram *program = sceGxmShaderPatcherGetProgramFromId((unsigned int)programId);
	unsigned int attributeCount = 0;
	unsigned int parameterCount = sceGxmProgramGetParameterCount(program);
	WpVertexAttributeDesc attributes[16];
	for (unsigned int i = 0; i < parameterCount; ++i) {
		const SceGxmProgramParameter *parameter = sceGxmProgramGetParameter(program, i);
		if (sceGxmProgramParameterGetCategory(parameter) == 0) {
			attributes[attributeCount].m_semantic =
				_sceGxmProgramParameterGetSemantic(parameter);
			attributes[attributeCount].m_semanticIndex =
				sceGxmProgramParameterGetSemanticIndex(parameter);
			sceGxmProgramParameterGetComponentCount(parameter);
			++attributeCount;
		}
	}
	SceGxmVertexAttribute outAttributes[attributeCount];
	unsigned int matched = 0;
	for (unsigned int i = 0; i < attributeCount; ++i) {
		outAttributes[i].streamIndex = 0;
		for (unsigned int j = 0; j < vattr->m_attr_num; ++j) {
			const WpVertexAttributeDesc *src = &vattr->m_attrs[j];
			if (src->m_semantic == attributes[i].m_semantic &&
			    src->m_semanticIndex == attributes[i].m_semanticIndex) {
				outAttributes[i].format = src->m_format;
				outAttributes[i].componentCount = src->m_componentCount;
				const SceGxmProgram *vertexProgramHeader =
					sceGxmShaderPatcherGetProgramFromId((unsigned int)programId);
				const SceGxmProgramParameter *parameter =
					_sceGxmProgramFindParameterBySemantic(
						vertexProgramHeader, attributes[i].m_semantic,
						attributes[i].m_semanticIndex);
				outAttributes[i].regIndex = (uint16_t)
					sceGxmProgramParameterGetResourceIndex(parameter);
				outAttributes[i].offset = src->m_offset;
				++matched;
			}
		}
	}
	if (matched != attributeCount)
		wpHeapAssert("chk_attr_cnt == vprog_vattr_info.m_attr_num",
			     "d:/sce_prj/psp2/wp/prog/graphics/src/shd_patcher.cpp", 110);
	SceGxmVertexStream stream;
	stream.stride = (uint16_t)vattr->m_stride;
	stream.indexSource = 0;
	int err = sceGxmShaderPatcherCreateVertexProgram(*patcher, (unsigned int)programId,
		outAttributes, attributeCount, &stream, 1, vertexProgram);
	if (err != 0)
		wpHeapAssert("err == SCE_OK",
			     "d:/sce_prj/psp2/wp/prog/graphics/src/shd_patcher.cpp", 131);
	const SceGxmProgram *vertexProgramHeader =
		sceGxmShaderPatcherGetProgramFromId((unsigned int)programId);
	if (sceGxmShaderPatcherCreateFragmentProgram(*patcher,
			(unsigned int)fragmentProgramId, 1, 0, blendInfo,
			vertexProgramHeader, fragmentProgram) != 0)
		wpHeapAssert("err == SCE_OK",
			     "d:/sce_prj/psp2/wp/prog/graphics/src/shd_patcher.cpp", 134);
}
