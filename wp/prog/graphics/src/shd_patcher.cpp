#include "clear_obj.h"
#include "shd_patcher.h"

#include "sh_heap.h"
#include "sh_log.h"
#include "wp_font.h"

#include <stdint.h>
#include <string.h>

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
int sceGxmShaderPatcherRegisterProgram(SceGxmShaderPatcher *patcher,
				       const SceGxmProgram *programHeader,
				       unsigned int *programId);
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

extern "C" {
extern const SceGxmProgram g_wpProgBlitV;
extern const SceGxmProgram g_wpProgBlitF;
extern const SceGxmProgram g_wpProgClearV;
extern const SceGxmProgram g_wpProgSpriteV;
extern const SceGxmProgram g_wpProgSpriteMvpV;
extern const SceGxmProgram g_wpProgColMvpV;
extern const SceGxmProgram g_wpProgColorMvpV;
extern const SceGxmProgram g_wpProgFontV;
extern const SceGxmProgram g_wpProgModelV;
extern const SceGxmProgram g_wpProgModelSimpleV;
extern const SceGxmProgram g_wpProgParticleV;
extern const SceGxmProgram g_wpProgShadowV;
extern const SceGxmProgram g_wpProgSpriteF;
extern const SceGxmProgram g_wpProgTexAlphaF;
extern const SceGxmProgram g_wpProgQuadUvV;
extern const SceGxmProgram g_wpProgTexF;
extern const SceGxmProgram g_wpProgAlphaMaskF;
extern const SceGxmProgram g_wpProgSolidF;
extern const SceGxmProgram g_wpProgReflectF;
extern const SceGxmProgram g_wpProgBlurF;
}

extern unsigned int g_wpProgIdClearV;
extern unsigned int g_wpProgIdBlitV;
extern unsigned int g_wpProgIdBlitF;
extern unsigned int g_wpProgIdSpriteV;
extern unsigned int g_wpProgIdSpriteMvpV;
extern unsigned int g_wpProgIdColMvpV;
extern unsigned int g_wpProgIdColorMvpV;
extern unsigned int g_wpProgIdFontV;
extern unsigned int g_wpProgIdModelV;
extern unsigned int g_wpProgIdModelSimpleV;
extern unsigned int g_wpProgIdParticleV;
extern unsigned int g_wpProgIdShadowV;
extern unsigned int g_wpProgIdSpriteF;
extern unsigned int g_wpProgIdTexAlphaF;
extern unsigned int g_wpProgIdQuadUvV;
extern unsigned int g_wpProgIdTexF;
extern unsigned int g_wpProgIdAlphaMaskF;
extern unsigned int g_wpProgIdSolidF;
extern unsigned int g_wpProgIdReflectF;
extern unsigned int g_wpProgIdBlurF;

extern uint16_t *g_blitIndexBuffer;
extern SceGxmVertexProgram *g_spriteVertexProgram;
extern SceGxmFragmentProgram *g_spriteFragmentProgram;
extern SceGxmFragmentProgram *g_fadeFragmentProgram;
extern SceGxmFragmentProgram *g_spriteOpaqueFragmentProgram;
extern SceGxmVertexProgram *g_blitVertexProgram;
extern SceGxmFragmentProgram *g_blitFragmentProgram;
extern SceGxmFragmentProgram *g_blitOpaqueFragmentProgram;
extern SceGxmVertexProgram *g_quadUvVertexProgram;
extern SceGxmFragmentProgram *g_quadUvFragmentProgram;

/* 0x81057180 */
void wpCharaInitShaderPatcher(SceGxmShaderPatcher *patcher)
{
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgBlitV, &g_wpProgIdBlitV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgBlitF, &g_wpProgIdBlitF);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgClearV, &g_wpProgIdClearV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgSpriteV, &g_wpProgIdSpriteV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgSpriteMvpV, &g_wpProgIdSpriteMvpV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgColMvpV, &g_wpProgIdColMvpV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgColorMvpV, &g_wpProgIdColorMvpV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgFontV, &g_wpProgIdFontV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgModelV, &g_wpProgIdModelV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgModelSimpleV, &g_wpProgIdModelSimpleV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgParticleV, &g_wpProgIdParticleV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgShadowV, &g_wpProgIdShadowV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgSpriteF, &g_wpProgIdSpriteF);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgTexAlphaF, &g_wpProgIdTexAlphaF);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgQuadUvV, &g_wpProgIdQuadUvV);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgTexF, &g_wpProgIdTexF);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgAlphaMaskF, &g_wpProgIdAlphaMaskF);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgSolidF, &g_wpProgIdSolidF);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgReflectF, &g_wpProgIdReflectF);
	sceGxmShaderPatcherRegisterProgram(patcher, &g_wpProgBlurF, &g_wpProgIdBlurF);

	SceGxmVertexAttribute spriteAttrs[3];
	spriteAttrs[0].streamIndex = 0;
	spriteAttrs[0].offset = 0;
	spriteAttrs[0].format = 9;
	spriteAttrs[0].componentCount = 3;
	spriteAttrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
		sceGxmProgramFindParameterByName(&g_wpProgSpriteV, "vert"));
	spriteAttrs[1].streamIndex = 0;
	spriteAttrs[1].offset = 12;
	spriteAttrs[1].format = 4;
	spriteAttrs[1].componentCount = 4;
	spriteAttrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
		sceGxmProgramFindParameterByName(&g_wpProgSpriteV, "col"));
	spriteAttrs[2].streamIndex = 1;
	spriteAttrs[2].offset = 0;
	spriteAttrs[2].format = 6;
	spriteAttrs[2].componentCount = 2;
	spriteAttrs[2].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
		sceGxmProgramFindParameterByName(&g_wpProgSpriteV, "st"));

	SceGxmVertexStream spriteStreams[2];
	spriteStreams[0].stride = 16;
	spriteStreams[0].indexSource = 0;
	spriteStreams[1].stride = 4;
	spriteStreams[1].indexSource = 0;

	sceGxmShaderPatcherCreateVertexProgram(patcher, g_wpProgIdSpriteV, spriteAttrs, 3u,
					       spriteStreams, 2u, &g_spriteVertexProgram);

	SceGxmBlendInfo blendInfo;
	blendInfo.colorMask = 15;
	blendInfo.colorFunc = 1;
	blendInfo.alphaFunc = 1;
	blendInfo.colorSrc = 4;
	blendInfo.colorDst = 5;
	blendInfo.alphaSrc = 1;
	blendInfo.alphaDst = 0;

	sceGxmShaderPatcherCreateFragmentProgram(patcher, g_wpProgIdSpriteF, 1, 0, &blendInfo,
						 &g_wpProgSpriteV, &g_spriteFragmentProgram);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, g_wpProgIdSpriteF, 1, 0, NULL,
						 &g_wpProgSpriteV, &g_spriteOpaqueFragmentProgram);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, g_wpProgIdTexAlphaF, 1, 0, &blendInfo,
						 &g_wpProgSpriteV, &g_fadeFragmentProgram);

	SceGxmVertexAttribute blitAttrs[2];
	blitAttrs[0].streamIndex = 0;
	blitAttrs[0].offset = 0;
	blitAttrs[0].format = 9;
	blitAttrs[0].componentCount = 3;
	blitAttrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
		sceGxmProgramFindParameterByName(&g_wpProgSpriteV, "vert"));
	blitAttrs[1].streamIndex = 0;
	blitAttrs[1].offset = 12;
	blitAttrs[1].format = 4;
	blitAttrs[1].componentCount = 4;
	blitAttrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
		sceGxmProgramFindParameterByName(&g_wpProgSpriteV, "col"));

	SceGxmVertexStream blitStream;
	blitStream.stride = 16;
	blitStream.indexSource = 0;

	SceGxmBlendInfo blitBlend;
	blitBlend.colorMask = 15;
	blitBlend.colorFunc = 1;
	blitBlend.alphaFunc = 1;
	blitBlend.colorSrc = 4;
	blitBlend.colorDst = 5;
	blitBlend.alphaSrc = 1;
	blitBlend.alphaDst = 0;

	sceGxmShaderPatcherCreateVertexProgram(patcher, g_wpProgIdBlitV, blitAttrs, 2u,
					       &blitStream, 1u, &g_blitVertexProgram);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, g_wpProgIdBlitF, 1, 0, &blitBlend,
						 &g_wpProgBlitV, &g_blitFragmentProgram);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, g_wpProgIdAlphaMaskF, 1, 0, NULL,
						 &g_wpProgBlitV, &g_blitOpaqueFragmentProgram);

	SceGxmVertexAttribute quadAttrs[2];
	quadAttrs[0].streamIndex = 0;
	quadAttrs[0].offset = 0;
	quadAttrs[0].format = 9;
	quadAttrs[0].componentCount = 3;
	quadAttrs[0].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
		sceGxmProgramFindParameterByName(&g_wpProgQuadUvV, "vert"));
	quadAttrs[1].streamIndex = 1;
	quadAttrs[1].offset = 0;
	quadAttrs[1].format = 9;
	quadAttrs[1].componentCount = 2;
	quadAttrs[1].regIndex = (uint16_t)sceGxmProgramParameterGetResourceIndex(
		sceGxmProgramFindParameterByName(&g_wpProgQuadUvV, "st0"));

	SceGxmVertexStream quadStreams[2];
	quadStreams[0].stride = 12;
	quadStreams[0].indexSource = 0;
	quadStreams[1].stride = 8;
	quadStreams[1].indexSource = 0;

	sceGxmShaderPatcherCreateVertexProgram(patcher, g_wpProgIdQuadUvV, quadAttrs, 2u,
					       quadStreams, 2u, &g_quadUvVertexProgram);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, g_wpProgIdTexF, 1, 0, NULL,
						 &g_wpProgQuadUvV, &g_quadUvFragmentProgram);

	uint16_t *indices = static_cast<uint16_t *>(g_wpHeaps[4].mHeap.allocateAligned(4u, 0x20u));
	g_blitIndexBuffer = indices;
	for (uint16_t i = 0; i < 16u; ++i)
		indices[i] = i;
}
