/* calcwindow.c: the long and short analysis windows */
#include "naac_front.h"

#define CALCWINDOW_FILE		"../../aacEnc/core/psych/enc/aac/calcwindow.c"

void __f98CalculateLongWindow(float *window, int length, SceUInt32 shape)
{
	double kbd[512];
	const double *table;
	int half = length >> 1;
	int i;

	switch (shape) {
	case WINDOW_SHAPE_SINE:
		for (i = 0; i < half; i++)
			window[i] = naacTrigf(NAAC_TRIG_SIN, (float)(NAAC_PI / (double)length * ((double)i + 0.5)));
		break;
	case WINDOW_SHAPE_KBD:
		if (length == 1920) {
			table = kbdLong1920;
		} else if (length == 2048) {
			table = kbdLong2048;
		} else {
			CalculateKbdWindow(kbd, length, 4.0);
			table = kbd;
		}
		for (i = 0; i < half; i++)
			window[i] = (float)table[i];
		break;
	case WINDOW_SHAPE_SINE_SQUARED:
		for (i = 0; i < half; i++)
			window[i] = naacTrigf(NAAC_TRIG_SIN, (float)(NAAC_PI / (double)length * ((double)i + 0.5)));
		for (i = 0; i < half; i++)
			window[i] = window[i] * window[i];
		break;
	default:
		__f98ReportMessage("CalculateWindow() called with invalid window shape", CALCWINDOW_FILE, 143,
				   "__f98CalculateLongWindow");
		break;
	}
}

void __f98CalculateShortWindow(float *window, int length, SceUInt32 shape)
{
	double kbd[64];
	const double *table;
	int half = length >> 1;
	int i;

	switch (shape) {
	case WINDOW_SHAPE_SINE:
		for (i = 0; i < half; i++)
			window[i] = naacTrigf(NAAC_TRIG_SIN, (float)(NAAC_PI / (double)length * ((double)i + 0.5)));
		break;
	case WINDOW_SHAPE_KBD:
		if (length == 240) {
			table = kbdShort240;
		} else if (length == 256) {
			table = kbdShort256;
		} else {
			CalculateKbdWindow(kbd, length, 6.0);
			table = kbd;
		}
		for (i = 0; i < half; i++)
			window[i] = (float)table[i];
		break;
	case WINDOW_SHAPE_SINE_SQUARED:
		for (i = 0; i < half; i++)
			window[i] = naacTrigf(NAAC_TRIG_SIN, (float)(NAAC_PI / (double)length * ((double)i + 0.5)));
		for (i = 0; i < half; i++)
			window[i] = window[i] * window[i];
		break;
	default:
		__f98ReportMessage("CalculateWindow() called with invalid window shape", CALCWINDOW_FILE, 192,
				   "__f98CalculateShortWindow");
		break;
	}
}
