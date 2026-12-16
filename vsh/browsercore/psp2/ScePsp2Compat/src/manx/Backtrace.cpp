#include <manx/util.h>

typedef void (*GpTraceCallback)(void);

static GpTraceCallback s_gpTraceCallback = 0;

extern "C" {

GpTraceCallback ScePsp2Compat_027D35CC(const GpTraceCallback *cb)
{
	GpTraceCallback fn = *cb;
	s_gpTraceCallback = fn;
	return fn;
}

void gp_trace(void)
{
	if (s_gpTraceCallback != 0)
		s_gpTraceCallback();
}

}
