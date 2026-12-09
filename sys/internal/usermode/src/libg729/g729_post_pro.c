#include "g729_internal.h"

__attribute__((noinline))
void g729InitPostProcess(G729DecoderCoreState *core)
{
	core->postHpf.xHistPrev = 0.0f;
	core->postHpf.xHistPrevPrev = 0.0f;
	core->postHpf.yHistPrevPrev = 0.0f;
	core->postHpf.yHistPrev = 0.0f;
}

__attribute__((noinline))
void g729PostProcess(float *signal, int32_t length, G729DecoderCoreState *core)
{
	float xPrev = core->postHpf.xHistPrev;
	float xPrevPrev = core->postHpf.xHistPrevPrev;
	float yPrev = core->postHpf.yHistPrev;
	float yPrevPrev = core->postHpf.yHistPrevPrev;

	for (uint32_t i = 0; i < length; i++) {
		float xCur = signal[i];
		float yCur = yPrevPrev * g_g729PostProcA[2] + yPrev * g_g729PostProcA[1]
		           + xPrev * g_g729PostProcB[1] + xPrevPrev * g_g729PostProcB[2]
		           + xCur * g_g729PostProcB[0];
		signal[i] = yCur;
		yPrevPrev = yPrev;
		yPrev = yCur;
		xPrevPrev = xPrev;
		xPrev = xCur;
	}

	core->postHpf.xHistPrev = xPrev;
	core->postHpf.xHistPrevPrev = xPrevPrev;
	core->postHpf.yHistPrev = yPrev;
	core->postHpf.yHistPrevPrev = yPrevPrev;
}
