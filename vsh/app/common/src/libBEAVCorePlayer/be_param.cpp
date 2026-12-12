/*
 * BECore's player parameters and the decoders' buffer allocators. The parameters get their
 * defaults on first use; the thread priorities and stack sizes are the player's threads'.
 */
#include <stdarg.h>
#include "be_param.h"
#include "be_player_engine.h"

static BeParam s_params[BE_PARAM_COUNT];
static bool s_paramsInitialized;

/* the defaults, set on the first use of the table */
static inline void initParams(void)
{
	if (s_paramsInitialized)
		return;
	s_paramsInitialized = true;
	s_params[0].value = 256;
	s_params[1].value = 165;
	s_params[2].value = 0x4000;
	s_params[3].value = 165;
	s_params[4].value = 0x4000;
	s_params[5].value = 0x80000;
	s_params[6].value = 0x400000;
	s_params[7].value = 170;
	s_params[8].value = 0x4000;
	s_params[9].value = 170;
	s_params[10].value = 0x4000;
	s_params[11].value = 170;
	s_params[12].value = 0x4000;
	s_params[13].value = 175;
	s_params[14].value = 0x4000;
	s_params[15].value = 32;
	s_params[16].value = 0x09408060;
	s_params[17].value = 50;
	s_params[32].flag = false;
	s_params[20].flag = false;
	s_params[19].flag = false;
	s_params[18].flag = false;
	s_params[21].value = 0x2000;
	s_params[22].value = 0;
	s_params[23].value = 191;
	s_params[24].value = 0x4000;
	s_params[25].value = 160;
	s_params[26].value = 0;
	s_params[27].value = 0;
	s_params[28].value = 2;
	s_params[29].value = 0;
	s_params[30].value = 0;
	s_params[31].value = 1200;
}

void beParamInit(void)
{
	initParams();
}

BeParam *beParamGet(int index)
{
	initParams();
	if (index < 0 || index >= BE_PARAM_COUNT)
		return 0;
	return &s_params[index];
}

bool beParamSet(int index, ...)
{
	va_list args;

	initParams();
	if (index < 0 || index >= BE_PARAM_COUNT)
		return false;
	va_start(args, index);
	s_params[index].value = va_arg(args, int);
	va_end(args);
	return true;
}

/*
 * The buffer allocators: two, each with an override the host can set on top; an override also
 * gets the caller's argument.
 */
static BeBufferAllocFunc s_bufferAllocFunc[2] = { 0, 0 };
static BeFreeFunc s_bufferFreeFunc[2] = { 0, 0 };
static BeBufferAllocOverrideFunc s_bufferAllocOverride[2] = { 0, 0 };
static BeBufferFreeOverrideFunc s_bufferFreeOverride[2] = { 0, 0 };

void beAvpNotifyCompInitFail(BePlayerEngine *engine, BePlayerEngineObserver *observer,
	int streamKind, int descKind, SceInt64 value)
{
	if (observer != 0 && engine != 0) {
		BeAvpCompInitFailEvent event;

		event.m_data.streamKind = streamKind;
		event.m_data.descKind = descKind;
		event.m_data.value = value;
		observer->OnEvent(engine, &event);
	}
}

void beAvpNotifyPlugMportFail(BePlayerEngine *engine, BePlayerEngineObserver *observer, int kind,
	int descKind, int reason)
{
	if (observer != 0 && engine != 0) {
		BeAvpPlugMportFailEvent event;

		event.m_data.kind = kind;
		event.m_data.descKind = descKind;
		event.m_data.reason = reason;
		observer->OnEvent(engine, &event);
	}
}

void beSetBufferAllocator(BeBufferAllocFunc allocFunc, BeFreeFunc freeFunc)
{
	s_bufferAllocFunc[0] = allocFunc;
	s_bufferFreeFunc[0] = freeFunc;
}

void *beBufferAlloc(SceSize size, SceSize alignment)
{
	if (s_bufferAllocFunc[0] == 0)
		return 0;
	return s_bufferAllocFunc[0](size, alignment);
}

void beBufferFree(void *pointer)
{
	if (s_bufferFreeFunc[0] != 0)
		s_bufferFreeFunc[0](pointer);
}

void beSetSubBufferAllocator(BeBufferAllocFunc allocFunc, BeFreeFunc freeFunc)
{
	s_bufferAllocFunc[1] = allocFunc;
	s_bufferFreeFunc[1] = freeFunc;
}

void *beSubBufferAlloc(SceSize size, SceSize alignment)
{
	if (s_bufferAllocFunc[1] == 0)
		return 0;
	return s_bufferAllocFunc[1](size, alignment);
}

void beSubBufferFree(void *pointer)
{
	if (s_bufferFreeFunc[1] != 0)
		s_bufferFreeFunc[1](pointer);
}

void beSetBufferAllocatorOverride(BeBufferAllocOverrideFunc allocFunc, BeBufferFreeOverrideFunc freeFunc)
{
	s_bufferAllocOverride[0] = allocFunc;
	s_bufferFreeOverride[0] = freeFunc;
}

void *beBufferAllocOverridable(SceSize size, SceSize alignment, void *arg)
{
	if (s_bufferAllocOverride[0] != 0)
		return s_bufferAllocOverride[0](size, alignment, arg);
	return beBufferAlloc(size, alignment);
}

void beBufferFreeOverridable(void *pointer, void *arg)
{
	if (s_bufferFreeOverride[0] == 0)
		beBufferFree(pointer);
	else
		s_bufferFreeOverride[0](pointer, arg);
}

void beSetSubBufferAllocatorOverride(BeBufferAllocOverrideFunc allocFunc, BeBufferFreeOverrideFunc freeFunc)
{
	s_bufferAllocOverride[1] = allocFunc;
	s_bufferFreeOverride[1] = freeFunc;
}

void *beSubBufferAllocOverridable(SceSize size, SceSize alignment, void *arg)
{
	if (s_bufferAllocOverride[1] != 0)
		return s_bufferAllocOverride[1](size, alignment, arg);
	return beSubBufferAlloc(size, alignment);
}

void beSubBufferFreeOverridable(void *pointer, void *arg)
{
	if (s_bufferFreeOverride[1] == 0)
		beSubBufferFree(pointer);
	else
		s_bufferFreeOverride[1](pointer, arg);
}
