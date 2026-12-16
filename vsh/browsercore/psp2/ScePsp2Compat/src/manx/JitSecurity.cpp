#include <manx/JitSecurity.h>
#include <kernel.h>
#include <libsfmt19937.h>

extern "C" int sceKernelGetRandomNumber(void *output, SceSize size);

namespace Manx {
namespace JitSecurity {

static SceSfmt19937Context s_sfmtContext;
static bool s_sfmtInitialized = false;

static float randomUnitFloat()
{
	if (!s_sfmtInitialized) {
		s_sfmtInitialized = true;
		SceUInt32 seed;
		int err = sceKernelGetRandomNumber(&seed, sizeof(seed));
		SceUInt32 seedVal = seed;
		if (err != 0)
			__breakpoint(0);
		if (sceSfmt19937InitGenRand(&s_sfmtContext, seedVal) != 0)
			__breakpoint(0);
	}
	SceUInt32 val = sceSfmt19937GenRand32(&s_sfmtContext);
	val -= (val == 0xffffffffu) ? 1u : 0u;
	return (float)val * (1.0f / 4294967296.0f);
}

unsigned int methodEpilogueHltSledSize()
{
	unsigned int n = (unsigned int)(randomUnitFloat() * 8.0f) + 1;
	return (unsigned int)(float)n;
}

unsigned int execRegionPrologueHltSledSize()
{
	unsigned int n = (unsigned int)(randomUnitFloat() * 512.0f) + 1;
	return (unsigned int)(float)n;
}

} // namespace JitSecurity
} // namespace Manx
