#include "clear_obj.h"

#include "sh_log.h"

struct SceGxmProgramParameter;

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
