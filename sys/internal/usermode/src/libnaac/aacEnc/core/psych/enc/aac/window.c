#include "naac_front.h"

SceInt32 __f98GetPsySpectrum(PsySpectrum *out, const PsyChannel *chan, SceInt32 length, SceInt32 blockType)
{
	const float *source;
	SceInt32 lines;
	int window, i;

	out->blockType = blockType;
	switch (blockType) {
	case BLOCK_LONG:
	case BLOCK_LONG_START:
	case BLOCK_LONG_STOP:
		source = __f98GetFloatFifoSlot(chan->fifo.longFifo, 0);
		for (i = 0; i < length; i++)
			out->spectrum[i] = 2.0f * source[2 * i];
		break;
	case BLOCK_SHORT:
		lines = length / 8;
		for (window = 0; window < PSY_SHORT_WINDOWS; window++) {
			float *spectrum = &out->spectrum[window * 128];

			source = __f98GetFloatFifoSlot(chan->fifo.shortFifo, 15 - window);
			for (i = 0; i < lines; i++)
				spectrum[i] = 2.0f * source[2 * i];
			for (; i < 128; i++)
				spectrum[i] = 0.0f;
		}
		break;
	}
	if (chan->longOnly == 1)
		naacSetFloat(&out->spectrum[13], length - 13, 0.0f);
	return 1;
}

SceInt32 __f98InitWindowShape(SceUInt32 shape, SceInt32 length, WindowShapeSet *set)
{
	__f98CalculateLongWindow(set->longWindow, length, shape);
	__f98CalculateShortWindow(set->shortWindow, length / 8, shape);
	return 0;
}

SceInt32 __f98SetWindow(const SceInt32 shape[2], BlockWindow *window, SceInt32 length, SceInt32 blockType,
			const WindowShapeSet *sets)
{
	window->length = length;
	switch (blockType) {
	case BLOCK_LONG:
		if (shape[0] != shape[1])
			return __f98ReportError("../../aacEnc/core/psych/enc/aac/window.c", 66, "__f98SetWindow",
						"different window shapes for long blocks not allowed");
		window->left = sets[shape[0]].longWindow;
		window->right = sets[shape[0]].longWindow;
		break;
	case BLOCK_LONG_START:
		window->left = sets[shape[0]].longWindow;
		window->right = sets[shape[1]].shortWindow;
		break;
	case BLOCK_SHORT:
		window->left = sets[shape[0]].shortWindow;
		window->right = sets[shape[1]].shortWindow;
		break;
	case BLOCK_LONG_STOP:
		window->left = sets[shape[0]].shortWindow;
		window->right = sets[shape[1]].longWindow;
		break;
	}
	return 0;
}

/* multiplies a block by its analysis window: a symmetric window from one half, otherwise the rising left half and
 * the falling right half; the start and stop windows put a short slope between a flat part and zeros */
void __f98ApplyWindow(const BlockWindow *window, float *data, SceInt32 blockType)
{
	SceInt32 half = window->length >> 1;
	SceInt32 shortHalf, flat;
	int i;

	if (window->left == window->right) {
		for (i = 0; i < half; i++) {
			data[i] *= window->left[i];
			data[window->length - 1 - i] *= window->left[i];
		}
		return;
	}
	if (blockType == BLOCK_LONG_STOP) {
		shortHalf = window->length >> 4;
		flat = (7 * shortHalf) >> 1;
		for (i = 0; i < flat; i++)
			data[i] = 0.0f;
		for (i = 0; i < shortHalf; i++)
			data[flat + i] *= window->left[i];
		data += half;
	} else {
		for (i = 0; i < half; i++)
			*data++ *= window->left[i];
	}
	if (blockType == BLOCK_LONG_START) {
		shortHalf = window->length >> 4;
		flat = 7 * (window->length >> 5);
		data += flat;
		for (i = shortHalf - 1; i >= 0; i--)
			*data++ *= window->right[i];
		for (i = 0; i < flat; i++)
			*data++ = 0.0f;
	} else {
		for (i = half - 1; i >= 0; i--)
			*data++ *= window->right[i];
	}
}

void __f98InitBlockShapes(SceInt32 shape[PSY_BLOCK_TYPES][2], SceInt32 longOnly)
{
	if (longOnly != 0) {
		shape[BLOCK_LONG][0] = WINDOW_SHAPE_SINE;
		shape[BLOCK_LONG][1] = WINDOW_SHAPE_SINE;
		return;
	}
	shape[BLOCK_LONG][0] = WINDOW_SHAPE_KBD;
	shape[BLOCK_LONG][1] = WINDOW_SHAPE_KBD;
	shape[BLOCK_LONG_START][0] = WINDOW_SHAPE_KBD;
	shape[BLOCK_LONG_START][1] = WINDOW_SHAPE_SINE;
	shape[BLOCK_SHORT][0] = WINDOW_SHAPE_SINE;
	shape[BLOCK_SHORT][1] = WINDOW_SHAPE_SINE;
	shape[BLOCK_LONG_STOP][0] = WINDOW_SHAPE_SINE;
	shape[BLOCK_LONG_STOP][1] = WINDOW_SHAPE_KBD;
}
