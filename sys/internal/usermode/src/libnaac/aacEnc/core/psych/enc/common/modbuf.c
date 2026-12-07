#include "naac_front.h"

FloatModuloBuffer *CreateFloatModuloBuffer(FloatModuloBuffer *modulo, SceUInt32 size)
{
	if (modulo == NULL)
		return NULL;
	modulo->size = size;
	if (modulo->buffer == NULL)
		return NULL;
	modulo->position = 0;
	modulo->count = 0;
	return modulo;
}

SceInt32 AddFloatModuloBuffer(FloatModuloBuffer *modulo, const float *data, SceUInt32 count)
{
	SceUInt32 first = count;

	if (modulo->position + count > modulo->size)
		first = modulo->size - modulo->position;
	naacCopyFloat(data, modulo->buffer + modulo->position, first);
	modulo->position = (modulo->position + first) % modulo->size;
	count -= first;
	if (count != 0) {
		naacCopyFloat(data + first, modulo->buffer + modulo->position, count);
		modulo->position = (modulo->position + count) % modulo->size;
	}
	return 1;
}

SceInt32 ZeroFloatModuloBuffer(FloatModuloBuffer *modulo, SceUInt32 count)
{
	SceUInt32 end = modulo->position + count;
	SceUInt32 first;

	if (end > modulo->size)
		end = modulo->size;
	first = end - modulo->position;
	naacSetFloat(modulo->buffer + modulo->position, first, 0.0f);
	modulo->position = (modulo->position + first) % modulo->size;
	count -= first;
	if (count != 0) {
		naacSetFloat(modulo->buffer + modulo->position, count, 0.0f);
		modulo->position = (modulo->position + count) % modulo->size;
	}
	return 1;
}

SceInt32 GetFloatModuloBuffer(FloatModuloBuffer *modulo, float *data, SceUInt32 count, SceUInt32 delay)
{
	SceUInt32 size = modulo->size;
	SceUInt32 start = (size + modulo->position - delay) % size;
	SceUInt32 end = start + count;
	SceUInt32 first;

	if (end >= size)
		end = size;
	first = end - start;
	naacCopyFloat(modulo->buffer + start, data, first);
	count -= first;
	start = end % modulo->size;
	if (count != 0)
		naacCopyFloat(modulo->buffer + start, data + first, count);
	return 1;
}
