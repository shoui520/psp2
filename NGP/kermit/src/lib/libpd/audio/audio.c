/*
 * NGP/kermit/src/lib/libpd/audio/audio.c
 *
 * VNZ-VIP audio output stream helper over SceAudioOut.
 */

#include "libpd.h"

static int s_vnzAudioPort = -1;

int pdVnzAudioInit(void)
{
	if (s_vnzAudioPort >= 0)
		return SCE_OK;
	s_vnzAudioPort = sceAudioOutOpenPort(0, 1024, 48000, 1);
	if (s_vnzAudioPort < 0)
		PD_LOG_ERR("audio/audio.c", 48, "sceAudioOutOpenPort() ret=0x%08x\n", s_vnzAudioPort);
	return s_vnzAudioPort;
}

int pdVnzAudioTerm(void)
{
	int ret = SCE_OK;
	if (s_vnzAudioPort >= 0) {
		ret = sceAudioOutReleasePort(s_vnzAudioPort);
		s_vnzAudioPort = -1;
	}
	return ret;
}

int pdVnzAudioOutput(const void *pcmBuf)
{
	if (s_vnzAudioPort < 0)
		return SCE_PD_ERROR_INVALID_ID;
	return sceAudioOutOutput(s_vnzAudioPort, pcmBuf);
}
