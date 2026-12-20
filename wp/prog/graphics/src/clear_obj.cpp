#include "clear_obj.h"

#include <stddef.h>
#include <string.h>

#include "sh_heap.h"
#include "sh_log.h"

#define CLEAR_OBJ_SOURCE_FILE "d:/sce_prj/psp2/wp/prog/graphics/src/clear_obj.cpp"

// Owned by the shader patcher TU (shd_patcher.cpp); declared here until it lands.
extern unsigned char g_shaderPatcherObject[84];
SceGxmShaderPatcher *wpGetShaderPatcher(unsigned char *object);
unsigned int wpGetProgramRegIndex(unsigned int programId, const char *name);

unsigned int g_clearVertexProgramId;
unsigned int g_clearFragmentProgramId;

static unsigned int emitPair(GxmCmdBufferPart *part, unsigned int word0, unsigned int word1)
{
	uint8_t *dst = part->m_cur;
	if ((unsigned int)(dst - part->m_base) + 8 > part->m_size) {
		int result = part->m_grow(part, 8);
		if (result != 0)
			return (unsigned int)result;
		dst = part->m_cur;
	}
	uint32_t *words = (uint32_t *)dst;
	words[0] = word0;
	words[1] = word1;
	part->m_cur = dst + 8;
	return (unsigned int)(uintptr_t)part->m_cur;
}

static uint8_t *align4(uint8_t *ptr)
{
	return (uint8_t *)(((uintptr_t)ptr + 3) & ~(uintptr_t)3);
}

WpVertexBuffer::~WpVertexBuffer()
{
	if (m_allocated != 0) {
		if (m_vertexData != NULL) {
			void *ptr = m_vertexData;
			ShHeap::getMyHeap(ptr)->free(ptr);
		}
		if (m_indexData != NULL) {
			void *ptr = m_indexData;
			ShHeap::getMyHeap(ptr)->free(ptr);
		}
		m_vertexData = NULL;
		m_indexData = NULL;
	}
}

int WpVertexBuffer::setupQuad(uint32_t color, float x, float y, float z, float width, float height)
{
	ShHeap *heap = &g_wpHeaps[3].mHeap;
	m_vertexData = (float *)heap->allocateAligned(4, 4 * sizeof(WpVertex));
	m_indexData = (uint16_t *)heap->allocateAligned(2, 4 * sizeof(uint16_t));
	m_vprogVattrInfo.m_attr_num = 4;
	m_allocated = 1;
	m_vprogVattrInfo.m_stride = sizeof(WpVertex);
	m_vprogVattrInfo.m_attrs[0].m_semantic = 11;
	m_vprogVattrInfo.m_attrs[0].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[0].m_componentCount = 3;
	m_vprogVattrInfo.m_attrs[0].m_format = 9;
	m_vprogVattrInfo.m_attrs[0].m_offset = 0;
	m_vprogVattrInfo.m_attrs[1].m_semantic = 9;
	m_vprogVattrInfo.m_attrs[1].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[1].m_componentCount = 3;
	m_vprogVattrInfo.m_attrs[1].m_format = 9;
	m_vprogVattrInfo.m_attrs[1].m_offset = 12;
	m_vprogVattrInfo.m_attrs[2].m_semantic = 6;
	m_vprogVattrInfo.m_attrs[2].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[2].m_componentCount = 4;
	m_vprogVattrInfo.m_attrs[2].m_format = 4;
	m_vprogVattrInfo.m_attrs[2].m_offset = 24;
	m_vprogVattrInfo.m_attrs[3].m_semantic = 14;
	m_vprogVattrInfo.m_attrs[3].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[3].m_componentCount = 2;
	m_vprogVattrInfo.m_attrs[3].m_format = 9;
	m_vprogVattrInfo.m_attrs[3].m_offset = 28;
	WpVertex *vertices = reinterpret_cast<WpVertex *>(m_vertexData);
	vertices[0].m_position[0] = x;
	vertices[0].m_position[1] = y;
	vertices[0].m_position[2] = z;
	vertices[0].m_normal[0] = 0.0f;
	vertices[0].m_normal[1] = 0.0f;
	vertices[0].m_normal[2] = 1.0f;
	vertices[0].m_color = color;
	vertices[0].m_uv[0] = 0.0f;
	vertices[0].m_uv[1] = 0.0f;
	vertices[1].m_position[0] = x + width;
	vertices[1].m_position[1] = y;
	vertices[1].m_position[2] = z;
	vertices[1].m_normal[0] = 0.0f;
	vertices[1].m_normal[1] = 0.0f;
	vertices[1].m_normal[2] = 1.0f;
	vertices[1].m_color = color;
	vertices[1].m_uv[0] = 1.0f;
	vertices[1].m_uv[1] = 0.0f;
	vertices[2].m_position[0] = x;
	vertices[2].m_position[1] = y - height;
	vertices[2].m_position[2] = z;
	vertices[2].m_normal[0] = 0.0f;
	vertices[2].m_normal[1] = 0.0f;
	vertices[2].m_normal[2] = 1.0f;
	vertices[2].m_color = color;
	vertices[2].m_uv[0] = 0.0f;
	vertices[2].m_uv[1] = 1.0f;
	vertices[3].m_position[0] = x + width;
	vertices[3].m_position[1] = y - height;
	vertices[3].m_position[2] = z;
	vertices[3].m_normal[0] = 0.0f;
	vertices[3].m_normal[1] = 0.0f;
	vertices[3].m_normal[2] = 1.0f;
	vertices[3].m_color = color;
	vertices[3].m_uv[0] = 1.0f;
	vertices[3].m_uv[1] = 1.0f;
	m_indexData[0] = 0;
	m_indexData[1] = 1;
	m_indexData[2] = 2;
	m_indexData[3] = 3;
	m_vertexFormat = 0x0C000000;
	m_vertexCount = 4;
	m_indexCount = 4;
	return 1;
}

int WpVertexBuffer::setVertices(const WpVertex *vertices, unsigned int count)
{
	ShHeap *heap = &g_wpHeaps[3].mHeap;
	m_vertexData = (float *)heap->allocateAligned(4, count * sizeof(WpVertex));
	m_indexData = (uint16_t *)heap->allocateAligned(2, count * sizeof(uint16_t));
	m_vprogVattrInfo.m_attr_num = 4;
	m_allocated = 1;
	m_vprogVattrInfo.m_stride = sizeof(WpVertex);
	m_vprogVattrInfo.m_attrs[0].m_semantic = 11;
	m_vprogVattrInfo.m_attrs[0].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[0].m_componentCount = 3;
	m_vprogVattrInfo.m_attrs[0].m_format = 9;
	m_vprogVattrInfo.m_attrs[0].m_offset = 0;
	m_vprogVattrInfo.m_attrs[1].m_semantic = 9;
	m_vprogVattrInfo.m_attrs[1].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[1].m_componentCount = 3;
	m_vprogVattrInfo.m_attrs[1].m_format = 9;
	m_vprogVattrInfo.m_attrs[1].m_offset = 12;
	m_vprogVattrInfo.m_attrs[2].m_semantic = 6;
	m_vprogVattrInfo.m_attrs[2].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[2].m_componentCount = 4;
	m_vprogVattrInfo.m_attrs[2].m_format = 4;
	m_vprogVattrInfo.m_attrs[2].m_offset = 24;
	m_vprogVattrInfo.m_attrs[3].m_semantic = 14;
	m_vprogVattrInfo.m_attrs[3].m_semanticIndex = 0;
	m_vprogVattrInfo.m_attrs[3].m_componentCount = 2;
	m_vprogVattrInfo.m_attrs[3].m_format = 9;
	m_vprogVattrInfo.m_attrs[3].m_offset = 28;
	for (unsigned int i = 0; i < count; i++) {
		reinterpret_cast<WpVertex *>(m_vertexData)[i] = vertices[i];
		m_indexData[i] = static_cast<uint16_t>(i);
	}
	m_vertexCount = count;
	m_vertexFormat = 0x0C000000;
	m_indexCount = count;
	return 1;
}

int ClearObj::setupVertices(int color)
{
	ShHeap *heap = &g_wpHeaps[3].mHeap;
	m_vertexData = (float *)heap->allocateAligned(4, 144);
	m_indexData = (uint16_t *)heap->allocateAligned(2, 8);
	m_allocated = 1;
	unsigned int *raw = (unsigned int *)m_vertexData;
	m_vertexData[0] = -1.0f;
	m_vertexData[1] = 1.0f;
	m_vertexData[2] = 1.0f;
	raw[6] = (unsigned int)color;
	m_vertexData[9] = 1.0f;
	m_vertexData[10] = 1.0f;
	m_vertexData[11] = 1.0f;
	raw[15] = (unsigned int)color;
	m_vertexData[18] = -1.0f;
	m_vertexData[19] = -1.0f;
	m_vertexData[20] = 1.0f;
	raw[24] = (unsigned int)color;
	m_vertexData[27] = 1.0f;
	m_vertexData[28] = -1.0f;
	m_vertexData[29] = -1.0f;
	raw[33] = (unsigned int)color;
	m_indexData[0] = 0;
	m_indexData[1] = 1;
	m_indexData[2] = 2;
	m_indexData[3] = 3;
	m_vertexFormat = 0x0C000000;
	m_vertexCount = 4;
	m_indexCount = 4;
	return 1;
}

int ClearObj::createShaders(int arg)
{
	SceGxmVertexAttribute attributes[2];
	SceGxmVertexStream streams;
	SceGxmShaderPatcher *patcher = wpGetShaderPatcher(g_shaderPatcherObject);
	attributes[0].streamIndex = 0;
	attributes[0].offset = 0;
	attributes[0].format = 9;
	attributes[0].componentCount = 3;
	attributes[0].regIndex = (uint16_t)wpGetProgramRegIndex(g_clearVertexProgramId, "vert");
	attributes[1].streamIndex = 0;
	attributes[1].offset = 24;
	attributes[1].format = 4;
	attributes[1].componentCount = 4;
	attributes[1].regIndex = (uint16_t)wpGetProgramRegIndex(g_clearVertexProgramId, "col");
	streams.indexSource = 0;
	streams.stride = 36;
	if (sceGxmShaderPatcherCreateVertexProgram(patcher, g_clearVertexProgramId, attributes, 2,
						   &streams, 1, &m_vertexProgram) != 0)
		wpHeapAssert("err == SCE_OK", CLEAR_OBJ_SOURCE_FILE, 58);
	const SceGxmProgram *program = sceGxmShaderPatcherGetProgramFromId(g_clearVertexProgramId);
	sceGxmShaderPatcherCreateFragmentProgram(patcher, g_clearFragmentProgramId, 1, 0, NULL,
						 program, &m_fragmentProgram);
	return setupVertices(arg);
}

int WpVertexBuffer::emitVertexData(GxmCmdBuffer *buffer)
{
	if (m_enabled == 0)
		return 1;
	GxmCmdBufferPart *second = &buffer->m_second;
	uint8_t *dst = align4(second->m_cur);
	second->m_cur = dst;
	if ((unsigned int)(dst - second->m_base) + 8 > second->m_size) {
		if (second->m_grow(second, 8) == 0) {
			dst = align4(second->m_cur);
			second->m_cur = dst;
			uint32_t *words = (uint32_t *)dst;
			words[0] = (unsigned int)(uintptr_t)m_vertexData;
			words[1] = 0;
			second->m_cur = dst + 8;
			emitPair(&buffer->m_first, 81, (unsigned int)(uintptr_t)dst);
		}
	} else {
		uint32_t *words = (uint32_t *)dst;
		words[0] = (unsigned int)(uintptr_t)m_vertexData;
		words[1] = 0;
		second->m_cur = dst + 8;
		emitPair(&buffer->m_first, 81, (unsigned int)(uintptr_t)dst);
	}
	dst = align4(second->m_cur);
	second->m_cur = dst;
	if ((unsigned int)(dst - second->m_base) + 16 > second->m_size) {
		if (second->m_grow(second, 16) != 0)
			return 1;
		dst = align4(second->m_cur);
		second->m_cur = dst;
	}
	uint32_t *words = (uint32_t *)dst;
	words[0] = (unsigned int)(uintptr_t)m_indexData;
	words[1] = m_vertexFormat;
	words[2] = 0;
	words[3] = m_indexCount;
	second->m_cur = dst + 16;
	emitPair(&buffer->m_first, 82, (unsigned int)(uintptr_t)dst);
	return 1;
}

unsigned int ClearObj::submitClear(GxmCmdBuffer *buffer)
{
	emitPair(&buffer->m_first, 64, (unsigned int)(uintptr_t)m_vertexProgram);
	emitPair(&buffer->m_first, 66, (unsigned int)(uintptr_t)m_fragmentProgram);
	emitPair(&buffer->m_first, 20, 0);
	emitPair(&buffer->m_first, 16, 0x01C00000);
	emitVertexData(buffer);
	return emitPair(&buffer->m_first, 16, 0x400000);
}

int WpVertexBuffer::reset()
{
	if (m_allocated != 0) {
		if (m_vertexData != NULL) {
			void *ptr = m_vertexData;
			ShHeap::getMyHeap(ptr)->free(ptr);
		}
		if (m_indexData != NULL) {
			void *ptr = m_indexData;
			ShHeap::getMyHeap(ptr)->free(ptr);
		}
	}
	m_vertexData = NULL;
	m_indexData = NULL;
	return 0;
}

int WpVertexBuffer::allocVertexData(GxmCmdBuffer *buffer, unsigned int size)
{
	m_vertexFormat = 0x0C000000u;
	GxmCmdBufferPart *part = &buffer->m_second;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 3u) & ~static_cast<uintptr_t>(3u);
	if (static_cast<unsigned int>(reinterpret_cast<uint8_t *>(aligned) - part->m_base) + size >
	    part->m_size) {
		part->m_cur = reinterpret_cast<uint8_t *>(aligned);
		int err = part->m_grow(part, size);
		if (err != 0)
			return err;
		aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 3u) & ~static_cast<uintptr_t>(3u);
	}
	m_vertexData = reinterpret_cast<float *>(aligned);
	part->m_cur = reinterpret_cast<uint8_t *>(aligned) + size;
	return static_cast<int>(aligned);
}

int WpVertexBuffer::allocIndexData(GxmCmdBuffer *buffer, unsigned int count)
{
	m_indexCount = count;
	GxmCmdBufferPart *part = &buffer->m_second;
	uintptr_t aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 3u) & ~static_cast<uintptr_t>(3u);
	unsigned int size = count * 2u;
	if (static_cast<unsigned int>(reinterpret_cast<uint8_t *>(aligned) - part->m_base) + size >
	    part->m_size) {
		part->m_cur = reinterpret_cast<uint8_t *>(aligned);
		int err = part->m_grow(part, size);
		if (err != 0)
			return err;
		aligned = (reinterpret_cast<uintptr_t>(part->m_cur) + 3u) & ~static_cast<uintptr_t>(3u);
	}
	m_indexData = reinterpret_cast<uint16_t *>(aligned);
	part->m_cur = reinterpret_cast<uint8_t *>(aligned) + size;
	return static_cast<int>(aligned);
}

WpVprogVattrInfo *WpVertexBuffer::getVprogVattrInfo()
{
	return &m_vprogVattrInfo;
}
