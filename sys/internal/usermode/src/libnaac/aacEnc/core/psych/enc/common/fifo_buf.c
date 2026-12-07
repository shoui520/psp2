/* fifo_buf.c: fifos of float blocks, newest block first */
#include "naac_front.h"

static FloatFifoBuffer *getFifo(NaacWork *memory, int id, int channel)
{
	switch (id) {
	case FIFO_PSY_LONG:
		return &memory->fifo[channel].psyLongFifo;
	case FIFO_PSY_SHORT:
		return &memory->fifo[channel].psyShortFifo;
	case FIFO_PSY_LONG_DELAYED:
		return &memory->fifo[channel].psyLongDelayedFifo;
	case FIFO_PSY_SHORT_DELAYED:
		return &memory->fifo[channel].psyShortDelayedFifo;
	case FIFO_SWITCH:
		return &memory->fifo[channel].switchFifo;
	case FIFO_THR:
		return &memory->fifo[channel].thrFifo;
	}
	return NULL;
}

static float **getFifoSlots(NaacWork *memory, int id, int channel)
{
	switch (id) {
	case FIFO_PSY_LONG:
		return memory->fifo[channel].psyLongSlots;
	case FIFO_PSY_SHORT:
		return memory->fifo[channel].psyShortSlots;
	case FIFO_PSY_LONG_DELAYED:
		return memory->fifo[channel].psyLongDelayedSlots;
	case FIFO_PSY_SHORT_DELAYED:
		return memory->fifo[channel].psyShortDelayedSlots;
	case FIFO_SWITCH:
		return memory->fifo[channel].switchSlots;
	case FIFO_THR:
		return memory->fifo[channel].thrSlots;
	}
	return NULL;
}

static float *getFifoBuffer(NaacWork *memory, int id, int channel)
{
	switch (id) {
	case FIFO_PSY_LONG:
		return memory->fifo[channel].psyLong[0];
	case FIFO_PSY_SHORT:
		return memory->fifo[channel].psyShort[0];
	case FIFO_PSY_LONG_DELAYED:
		return memory->fifo[channel].psyLongDelayed[0];
	case FIFO_PSY_SHORT_DELAYED:
		return memory->fifo[channel].psyShortDelayed[0];
	case FIFO_SWITCH:
		return (float *)memory->fifo[channel].switchRecords[0];
	case FIFO_THR:
		return (float *)memory->fifo[channel].thrRecords[0];
	}
	return NULL;
}

static float *getFifoSlot(NaacWork *memory, int id, int channel, int slot)
{
	switch (id) {
	case FIFO_PSY_LONG:
		return memory->fifo[channel].psyLong[slot];
	case FIFO_PSY_SHORT:
		return memory->fifo[channel].psyShort[slot];
	case FIFO_PSY_LONG_DELAYED:
		return memory->fifo[channel].psyLongDelayed[slot];
	case FIFO_PSY_SHORT_DELAYED:
		return memory->fifo[channel].psyShortDelayed[slot];
	case FIFO_SWITCH:
		return (float *)memory->fifo[channel].switchRecords[slot];
	case FIFO_THR:
		return (float *)memory->fifo[channel].thrRecords[slot];
	}
	return NULL;
}

int __f98CreateFloatFifoBuffer(FloatFifoBuffer **result, NaacWork *memory, int id, int channel,
			       SceUInt32 depth, SceInt32 length)
{
	FloatFifoBuffer *fifo;

	*result = NULL;
	if (depth == 0 || length == 0)
		return __f98ReportError(__FILE__, 65, "__f98CreateFloatFifoBuffer",
					"invalid function parameters");

	fifo = getFifo(memory, id, channel);
	if (fifo == NULL)
		return __f98ReportError(__FILE__, 96, "__f98CreateFloatFifoBuffer", "out of memory");
	fifo->length = length;
	fifo->fill = 0;
	fifo->depth = depth;

	fifo->slots = getFifoSlots(memory, id, channel);
	if (fifo->slots == NULL)
		return __f98ReportError(__FILE__, 134, "__f98CreateFloatFifoBuffer", "out of memory");

	fifo->buffer = getFifoBuffer(memory, id, channel);
	if (fifo->buffer == NULL)
		return __f98ReportError(__FILE__, 172, "__f98CreateFloatFifoBuffer", "out of memory");

	for (SceUInt32 i = 0; i < depth; i++)
		fifo->slots[i] = getFifoSlot(memory, id, channel, i);

	*result = fifo;
	return 0;
}

/* the oldest slot becomes the newest and takes a copy of data */
SceInt32 __f98PushFloatFifoBuffer(FloatFifoBuffer *fifo, const float *data)
{
	SceUInt32 i = fifo->depth - 1;
	float *oldest = fifo->slots[i];

	for (; i != 0; i--)
		fifo->slots[i] = fifo->slots[i - 1];
	fifo->slots[0] = oldest;
	naacCopyFloat(data, oldest, fifo->length);
	fifo->fill = fifo->fill + 1 > fifo->depth ? fifo->depth : fifo->fill + 1;
	return 1;
}

/* the oldest slot becomes the newest, cleared */
SceInt32 __f98RotateFloatFifoBuffer(FloatFifoBuffer *fifo)
{
	SceUInt32 i = fifo->depth - 1;
	float *oldest = fifo->slots[i];

	for (; i != 0; i--)
		fifo->slots[i] = fifo->slots[i - 1];
	fifo->slots[0] = oldest;
	naacSetFloat(fifo->slots[0], fifo->length, 0.0f);
	fifo->fill = fifo->fill + 1 > fifo->depth ? fifo->depth : fifo->fill + 1;
	return 1;
}

float *__f98GetFloatFifoSlot(FloatFifoBuffer *fifo, SceUInt32 index)
{
	if (index >= fifo->fill)
		return NULL;
	return fifo->slots[index];
}

/* the oldest slot becomes the newest, as it was */
FloatFifoBuffer *__f98AdvanceFloatFifoBuffer(FloatFifoBuffer *fifo)
{
	SceUInt32 depth = fifo->depth;
	SceUInt32 i = depth - 1;
	float *oldest = fifo->slots[i];

	for (; i != 0; i--)
		fifo->slots[i] = fifo->slots[i - 1];
	fifo->slots[0] = oldest;
	fifo->fill = fifo->fill + 1 > depth ? depth : fifo->fill + 1;
	return fifo;
}
