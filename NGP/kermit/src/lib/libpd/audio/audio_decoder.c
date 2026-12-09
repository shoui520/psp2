/*
 * NGP/kermit/src/lib/libpd/audio/audio_decoder.c
 *
 * Hardware AAC/MP3 audio decoder wrapper over SceAudiodec.
 */

#include "libpd.h"

int pdVnzAudioDecoderInit(SceUInt32 codecType)
{
	SceUInt32 initParam[4];
	int ret;

	memset(initParam, 0, sizeof(initParam));
	initParam[0] = sizeof(initParam);
	ret = sceAudiodecInitLibrary(codecType, initParam);
	if (ret < 0)
		PD_LOG_ERR("audio/audio_decoder.c", 45, "sceAudiodecInitLibrary() ret=0x%08x\n", ret);
	return ret;
}

int pdVnzAudioDecoderTerm(SceUInt32 codecType)
{
	return sceAudiodecTermLibrary(codecType);
}
