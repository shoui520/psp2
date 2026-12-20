#pragma once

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

typedef int (*GxmCmdBufferGrowFunc)(void *buffer, unsigned int size);

struct GxmCmdBufferPart {
	uint32_t m_bufferBase;
	uint8_t *m_base;
	uint8_t *m_cur;
	unsigned int m_size;
	GxmCmdBufferGrowFunc m_grow;
	uint32_t m_flags;
};

struct GxmCmdBuffer {
	GxmCmdBufferPart m_first;
	GxmCmdBufferPart m_second;
	GxmCmdBufferPart m_third;
};

class WpVertexBuffer {
public:
	~WpVertexBuffer();

protected:
	uint8_t m_enabled;
	uint8_t m_enabledAlign[3];
	unsigned int m_vertexFormat;
	unsigned int m_vertexCount;
	unsigned int m_indexCount;
	float *m_vertexData;
	uint16_t *m_indexData;
	uint8_t m_allocated;
	uint8_t m_internalState[203];
};

class ClearObj : public WpVertexBuffer {
public:
	int reset();

	int createShaders(int arg);
	int allocVertexData(GxmCmdBuffer *buffer, unsigned int size);
	int allocIndexData(GxmCmdBuffer *buffer, unsigned int count);
	unsigned int submitClear(GxmCmdBuffer *buffer);

private:
	int setupVertices(int color);
	int emitVertexData(GxmCmdBuffer *buffer);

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
