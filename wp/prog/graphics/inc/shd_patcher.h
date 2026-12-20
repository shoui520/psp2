#pragma once

#include "clear_obj.h"

struct SceGxmProgramParameter;
struct SceGxmRegisteredProgram;
typedef struct SceGxmRegisteredProgram *SceGxmShaderPatcherId;

extern unsigned char g_shaderPatcherObject[84];

SceGxmShaderPatcher *wpGetShaderPatcher(unsigned char *object);
const SceGxmProgramParameter *wpFindProgramParameter(unsigned int programId, const char *name);
void wpCreateShaderPrograms(SceGxmShaderPatcher **patcher,
			    SceGxmVertexProgram **vertexProgram,
			    SceGxmFragmentProgram **fragmentProgram,
			    SceGxmShaderPatcherId programId,
			    SceGxmShaderPatcherId fragmentProgramId,
			    const WpVprogVattrInfo *vattr,
			    const SceGxmBlendInfo *blendInfo);
void wpReleaseShaderPrograms(SceGxmShaderPatcher **patcher, SceGxmVertexProgram *vertexProgram,
			     SceGxmFragmentProgram *fragmentProgram);
