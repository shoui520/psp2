/* AAC, with SceAudiocodec. */
#include <std/string.h>
#include "precli.h"

#define AUDIOCODEC_AAC	0x1003

int SceAudiocodec_1F9A3722(void *work, int codec);
int SceAudiocodec_E2AF3A54(void *work, int codec);
int SceAudiocodec_E827E04F(void *work, int codec);

int precliM4aStart(void)
{
	return 0;
}

void precliM4aStop(void)
{
}

void precliM4aTerm(PrecliAudioDecoder *decoder)
{
	if (decoder->work != NULL) {
		SaMemFree(decoder->work);
		decoder->work = NULL;
	}
}

int precliM4aInit(PrecliAudioDecoder *decoder)
{
	sce_paf_memset(decoder, 0, sizeof(*decoder));

	int ret = SceAudiocodec_E2AF3A54(decoder, AUDIOCODEC_AAC);
	if (ret >= 0) {
		decoder->work = SaMemAlloc(decoder->workSize);
		if (decoder->work == NULL) {
			ret = PREMO_ERROR_NO_MEMORY;
		} else {
			decoder->inited = 0;
			decoder->frameSize = 0;
			decoder->sampleRate = 48000;
			decoder->sbr = 0;
			ret = SceAudiocodec_1F9A3722(decoder, AUDIOCODEC_AAC);
			if (ret < 0)
				precliM4aTerm(decoder);
		}
	}
	return ret;
}

int precliM4aDecode(PrecliAudioDecoder *decoder, const void *in, int size, void *out)
{
	decoder->in = in;
	decoder->out = out;
	return SceAudiocodec_E827E04F(decoder, AUDIOCODEC_AAC);
}
