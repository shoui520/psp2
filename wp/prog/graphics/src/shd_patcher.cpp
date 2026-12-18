#include "clear_obj.h"

struct SceGxmProgramParameter;

extern "C" const SceGxmProgramParameter *sceGxmProgramFindParameterByName(
	const SceGxmProgram *program, const char *name);
extern "C" unsigned int sceGxmProgramParameterGetResourceIndex(const SceGxmProgramParameter *parameter);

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
