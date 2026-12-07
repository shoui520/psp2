/* bit_fram.c: frame size and bit reservoir */
#include "naac_front.h"

SceInt32 __f98InitFrameInfo(void *encoder, BitFrame **result, SceInt32 bitRate, SceInt32 maxBitRate,
			    SceInt32 numChannels, SceInt32 coupledChannels, SceInt32 sampleRate, SceInt32 frameLength,
			    SceInt32 mode, SceInt32 lfeChannels)
{
	BitFrame *frame = *result;
	SceInt32 reservoir, reservoirBytes;
	float fill;

	if (frame == NULL)
		return __f98ReportError("../../aacEnc/core/bitmux/enc/aac/bit_fram.c", 160, "__f98InitFrameInfo",
					"out of memory");
	frame->bitRate = bitRate;
	frame->sampleRate = sampleRate;
	frame->mode = mode;
	frame->frameLength = frameLength;
	if (bitRate / numChannels > BIT_FRAME_MAX_CHANNEL_BITS * sampleRate / frameLength)
		return 0;
	if (mode == BIT_FRAME_MODE_UNSUPPORTED)
		return NAAC_ERR_FRAME_MODE;
	frame->padding = 0;
	reservoir = BIT_FRAME_MAX_CHANNEL_BITS * (coupledChannels - lfeChannels) -
		    (double)bitRate * frameLength / sampleRate;
	if (reservoir < 0)
		reservoir = 0;
	reservoirBytes = (SceInt32)(reservoir * ((float)bitRate / (float)maxBitRate)) >> 3;
	fill = reservoirBytes;
	frame->reservoirSize = reservoirBytes * 8;
	frame->maxReservoirBits = reservoirBytes * 8;
	frame->reservoirBits = (SceInt32)fill * 8;
	return 0;
}

SceInt32 __f98GetFrameBits(BitFrame *frame, FrameBits *bits)
{
	const SceInt32 sampleRate = frame->sampleRate;
	const SceInt32 bytes = frame->bitRate * (frame->frameLength >> 3);
	SceInt32 paddingByte;

	frame->padding -= bytes % sampleRate;
	if (frame->padding < 0) {
		paddingByte = 1;
		frame->padding += sampleRate;
	} else {
		paddingByte = 0;
	}
	bits->paddingByte = paddingByte;
	bits->frameBytes = bytes / sampleRate + paddingByte;
	bits->reservoirBits = frame->reservoirBits;
	bits->maxReservoirBits = frame->maxReservoirBits;
	return bits->frameBytes * 8;
}

SceInt32 __f98UpdateBitReservoir(BitFrame *frame, SceInt32 unusedBits)
{
	const SceInt32 total = unusedBits + frame->reservoirBits;
	const SceInt32 overflow = total - frame->maxReservoirBits;
	SceInt32 level = total < frame->maxReservoirBits ? total : frame->maxReservoirBits;
	const SceInt32 stuffing = level % 8;

	frame->reservoirBits = level - stuffing;
	if (overflow >= 0)
		return stuffing + overflow;
	return stuffing;
}
