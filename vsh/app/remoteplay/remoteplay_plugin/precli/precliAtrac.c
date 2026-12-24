/* ATRAC, which this client does not decode. */
#include "precli.h"

int precliAtracStart(void)
{
	return 0;
}

void precliAtracStop(void)
{
}

int precliAtracInit(PrecliAudioDecoder *decoder, int frameSize)
{
	return 0;
}

void precliAtracTerm(PrecliAudioDecoder *decoder)
{
}

int precliAtracDecode(PrecliAudioDecoder *decoder, const void *in, int size, void *out)
{
	return 0;
}
