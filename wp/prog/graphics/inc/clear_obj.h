#pragma once

#include <stddef.h>
#include <stdint.h>

#ifndef _SCE_GXM_STRUCTS_H
struct SceGxmShaderPatcher;
struct SceGxmVertexProgram;
struct SceGxmFragmentProgram;
struct SceGxmProgram;

struct SceGxmVertexAttribute {
	uint16_t streamIndex;
	uint16_t offset;
	uint8_t format;
	uint8_t componentCount;
	uint16_t regIndex;
};

struct SceGxmBlendInfo {
	uint8_t colorMask;
	uint8_t colorFunc : 4;
	uint8_t alphaFunc : 4;
	uint8_t colorSrc : 4;
	uint8_t colorDst : 4;
	uint8_t alphaSrc : 4;
	uint8_t alphaDst : 4;
};

struct SceGxmVertexStream {
	uint16_t stride;
	uint16_t indexSource;
};

extern "C" int sceGxmShaderPatcherCreateVertexProgram(SceGxmShaderPatcher *shaderPatcher,
						      unsigned int programId,
						      const SceGxmVertexAttribute *attributes,
						      unsigned int attributeCount,
						      const SceGxmVertexStream *streams,
						      unsigned int streamCount,
						      SceGxmVertexProgram **vertexProgram);
extern "C" const SceGxmProgram *sceGxmShaderPatcherGetProgramFromId(unsigned int programId);
extern "C" int sceGxmShaderPatcherCreateFragmentProgram(SceGxmShaderPatcher *shaderPatcher,
							unsigned int programId, int outputFormat,
							int multisampleMode, const void *blendInfo,
							const SceGxmProgram *vertexProgram,
							SceGxmFragmentProgram **fragmentProgram);
#endif

extern unsigned int g_clearVertexProgramId;
extern unsigned int g_clearFragmentProgramId;

struct SceGxmProgramParameter;

typedef int (*GxmCmdBufferGrowFunc)(void *buffer, unsigned int size);

struct GxmCmdBufferPart {
	uint32_t m_bufferBase;
	uint8_t *m_base;
	uint8_t *m_cur;
	unsigned int m_size;
	GxmCmdBufferGrowFunc m_grow;
	uint32_t m_flags;

	// Aligned block; NULL when the part cannot grow.
	void *allocAligned(unsigned int size, unsigned int alignment)
	{
		void *block = NULL;
		uintptr_t aligned =
			(reinterpret_cast<uintptr_t>(m_cur) + alignment - 1) & ~(alignment - 1);
		if (static_cast<unsigned int>(aligned - reinterpret_cast<uintptr_t>(m_base)) + size >
		    m_size) {
			m_cur = reinterpret_cast<uint8_t *>(aligned);
			if (m_grow(this, size) != 0)
				return block;
			aligned = (reinterpret_cast<uintptr_t>(m_cur) + alignment - 1) &
				  ~(alignment - 1);
		}
		block = reinterpret_cast<void *>(aligned);
		m_cur = reinterpret_cast<uint8_t *>(aligned + size);
		return block;
	}

	void alignCur4()
	{
		m_cur = reinterpret_cast<uint8_t *>((reinterpret_cast<uintptr_t>(m_cur) + 3u) & ~3u);
	}

	bool fits(unsigned int size) const
	{
		return static_cast<unsigned int>(m_cur - m_base) + size <= m_size;
	}

	// Word-aligned record; the caller fills it and then advances m_cur.
	uint32_t *reserve(unsigned int size)
	{
		m_cur = reinterpret_cast<uint8_t *>((reinterpret_cast<uintptr_t>(m_cur) + 3u) & ~3u);
		if (static_cast<unsigned int>(m_cur - m_base) + size > m_size) {
			if (m_grow(this, size) != 0)
				return NULL;
			m_cur = reinterpret_cast<uint8_t *>(
				(reinterpret_cast<uintptr_t>(m_cur) + 3u) & ~3u);
		}
		return reinterpret_cast<uint32_t *>(m_cur);
	}

	void push(uint32_t opcode, uint32_t arg)
	{
		if (static_cast<unsigned int>(m_cur - m_base) + 8u > m_size) {
			if (m_grow(this, 8) != 0)
				return;
		}
		uint32_t *cmd = reinterpret_cast<uint32_t *>(m_cur);
		cmd[0] = opcode;
		cmd[1] = arg;
		m_cur += 8;
	}
};

struct GxmCmdBuffer {
	GxmCmdBufferPart m_first;
	GxmCmdBufferPart m_second;
	GxmCmdBufferPart m_third;

	void emit(uint32_t opcode, uint32_t arg)
	{
		if (static_cast<unsigned int>(m_first.m_cur - m_first.m_base) + 8u > m_first.m_size) {
			if (m_first.m_grow(&m_first, 8) != 0)
				return;
		}
		uint32_t *cmd = reinterpret_cast<uint32_t *>(m_first.m_cur);
		cmd[0] = opcode;
		cmd[1] = arg;
		m_first.m_cur = reinterpret_cast<uint8_t *>(cmd + 2);
	}

	// sceGxmSetUniformDataF record {parameter, offset, count, data} (opcode 71).
	void setUniformDataF(const SceGxmProgramParameter *parameter, unsigned int componentOffset,
			     unsigned int componentCount, const float *sourceData)
	{
		m_second.alignCur4();
		if (!m_second.fits(16)) {
			if (m_second.m_grow(&m_second, 16) != 0)
				return;
			m_second.alignCur4();
		}
		uint32_t *record = reinterpret_cast<uint32_t *>(m_second.m_cur);
		record[0] = reinterpret_cast<uint32_t>(parameter);
		record[1] = componentOffset;
		record[2] = componentCount;
		record[3] = reinterpret_cast<uint32_t>(sourceData);
		m_second.m_cur += 16;
		m_first.push(71, reinterpret_cast<uint32_t>(record));
	}

	// Texture record {control words, unit + 1} (opcode 67).
	void setTexture(unsigned int unit, const uint32_t *control)
	{
		m_third.alignCur4();
		if (!m_third.fits(20)) {
			if (m_third.m_grow(&m_third, 20) != 0)
				return;
			m_third.alignCur4();
		}
		uint32_t *record = reinterpret_cast<uint32_t *>(m_third.m_cur);
		record[0] = control[0];
		record[1] = control[1];
		record[2] = control[2];
		record[3] = control[3];
		record[4] = unit;
		m_third.m_cur += 20;
		emit(67, reinterpret_cast<uint32_t>(record));
	}

#ifdef _SCE_GXM_STRUCTS_H
	// Texture record {texture, unit} queued with a plain command push (opcode 67).
	void setTexture(unsigned int unit, const SceGxmTexture *texture)
	{
		m_third.alignCur4();
		if (!m_third.fits(20)) {
			if (m_third.m_grow(&m_third, 20) != 0)
				return;
			m_third.alignCur4();
		}
		SceGxmTexture *record = reinterpret_cast<SceGxmTexture *>(m_third.m_cur);
		record[0] = *texture;
		reinterpret_cast<uint32_t *>(record + 1)[0] = unit;
		m_third.m_cur += 20;
		m_first.push(67, reinterpret_cast<uint32_t>(record));
	}
#endif

	// Uniform buffer record {buffer index, data, size} (opcode 78).
	void setUniformBuffer(unsigned int index, const void *data, unsigned int size)
	{
		m_third.alignCur4();
		if (!m_third.fits(12)) {
			if (m_third.m_grow(&m_third, 12) != 0)
				return;
			m_third.alignCur4();
		}
		uint32_t *record = reinterpret_cast<uint32_t *>(m_third.m_cur);
		record[0] = index;
		record[1] = reinterpret_cast<uint32_t>(data);
		record[2] = size;
		m_third.m_cur = reinterpret_cast<uint8_t *>(record + 3);
		emit(78, reinterpret_cast<uint32_t>(record));
	}

	// Default uniform buffer record {buffer index, data} (opcode 75).
	void setDefaultUniformBuffer(unsigned int index, const void *data)
	{
		m_second.alignCur4();
		if (!m_second.fits(8)) {
			if (m_second.m_grow(&m_second, 8) != 0)
				return;
			m_second.alignCur4();
		}
		uint32_t *record = reinterpret_cast<uint32_t *>(m_second.m_cur);
		record[0] = index;
		record[1] = reinterpret_cast<uint32_t>(data);
		m_second.m_cur = reinterpret_cast<uint8_t *>(record + 2);
		emit(75, reinterpret_cast<uint32_t>(record));
	}
};

struct WpVertexAttributeDesc {
	uint32_t m_semantic;
	uint8_t m_semanticIndex;
	uint8_t m_componentCount;
	uint8_t m_format;
	uint8_t m_offsetPadding;
	uint16_t m_offset;
	uint16_t m_tailPadding;
};

struct WpVprogVattrInfo {
	uint32_t m_attr_num;
	uint32_t m_stride;
	WpVertexAttributeDesc m_attrs[16];
};

// Interleaved vertex: position, normal, RGBA8 color and texture coordinate (36-byte stride).
struct WpVertex {
	float m_position[3];
	float m_normal[3];
	uint32_t m_color;
	float m_uv[2];
};

extern unsigned int *wpCharaInitObjectStateBlock(unsigned int *block);

class WpVertexBuffer {
public:
	WpVertexBuffer() { wpCharaInitObjectStateBlock(reinterpret_cast<unsigned int *>(this)); }
	~WpVertexBuffer();

	int reset();
	int setupQuad(uint32_t color, float x, float y, float z, float width, float height);
	int setVertices(const WpVertex *vertices, unsigned int count);
	int allocVertexData(GxmCmdBuffer *buffer, unsigned int size);
	int allocIndexData(GxmCmdBuffer *buffer, unsigned int count);
	int emitVertexData(GxmCmdBuffer *buffer);
	WpVprogVattrInfo *getVprogVattrInfo();

	uint8_t m_enabled;
	unsigned int m_vertexFormat;
	unsigned int m_vertexCount;
	unsigned int m_indexCount;
	float *m_vertexData;
	uint16_t *m_indexData;
	uint8_t m_allocated;
	WpVprogVattrInfo m_vprogVattrInfo;
};

class ClearObj : public WpVertexBuffer {
public:
	int createShaders(int arg);
	unsigned int submitClear(GxmCmdBuffer *buffer);

private:
	int setupVertices(int color);

	SceGxmVertexProgram *m_vertexProgram;
	SceGxmFragmentProgram *m_fragmentProgram;
};

struct SceGxmProgramParameter;
const SceGxmProgramParameter *wpGxmFindSemantic(unsigned id, unsigned semantic, unsigned index);
unsigned wpGxmResourceIndex(const SceGxmProgramParameter *parameter);
int wpGxmIsRegFormat(unsigned id, const SceGxmProgramParameter *parameter);
int wpGxmUsesDiscard(const SceGxmProgram *program);
int wpGxmUsesDepthReplace(const SceGxmProgram *program);
int wpGxmRegisterProgram(const SceGxmProgram *program, unsigned *id);
int wpGxmUnregisterProgram(unsigned id);
int wpGxmCreateVertexProgram(unsigned id, const SceGxmVertexAttribute *attributes,
	unsigned count, const SceGxmVertexStream *streams, unsigned streamCount, SceGxmVertexProgram **out);
int wpGxmCreateFragmentProgram(unsigned id, int format, int samples, const void *blend,
	const SceGxmProgram *vertex, SceGxmFragmentProgram **out);

SceGxmShaderPatcher *wpGetShaderPatcher(unsigned char *object);
unsigned int wpGetProgramSemanticRegIndex(unsigned int programId, unsigned int semantic,
					  unsigned int index);
