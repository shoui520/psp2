/*
 * NGP/kermit/src/lib/libpd/audio/audio.c
 *
 * VNZ-VIP audio playback pipeline over SceAudiodec + SceAudioOut.
 */

#include "vnzvip_internal.h"

typedef struct AudiodecInitParam {
	SceUInt32 size;
	SceUInt32 totalStreams;
} AudiodecInitParam;

static SceUInt32        s_audioCodecType = 0;
static const char      *s_audioFilePath  = SCE_NULL;
static PdVnzAudioOutCfg s_audioOutCfg;

int pdVnzAudioLibInit(SceUInt32 codecType, const char *filePath)
{
	AudiodecInitParam initParam;
	int ret = 0;

	s_audioCodecType    = codecType;
	s_audioFilePath     = filePath;
	s_audioOutCfg.portId   = -1;
	s_audioOutCfg.portType = 1;
	s_audioOutCfg.grain    = 0;
	s_audioOutCfg.freq     = 0;
	s_audioOutCfg.mode     = 0;
	s_audioOutCfg.vol[0]   = 0x2000;
	s_audioOutCfg.vol[1]   = 0x2000;
	s_audioOutCfg.channels = 0;

	if (codecType == VNZ_AUDIO_AT9) {
		initParam.size         = 8;
		initParam.totalStreams = 2;
		ret = sceAudiodecInitLibrary(VNZ_AUDIO_AT9, &initParam);
		if (ret < 0) {
			PD_LOG_ERR("audio/audio.c", 162, "error: sceAudiodecInitLibrary() failed: 0x%08X\n", ret);
			PD_LOG_ERR("audio/audio.c", 87,  "error: initAudioDecoderLibrary() failed: 0x%08X\n", ret);
			return ret;
		}
	} else if (codecType == VNZ_AUDIO_MP3) {
		initParam.size         = 8;
		initParam.totalStreams = 1;
		ret = sceAudiodecInitLibrary(VNZ_AUDIO_MP3, &initParam);
		if (ret < 0) {
			PD_LOG_ERR("audio/audio.c", 162, "error: sceAudiodecInitLibrary() failed: 0x%08X\n", ret);
			PD_LOG_ERR("audio/audio.c", 92,  "error: initAudioDecoderLibrary() failed: 0x%08X\n", ret);
			return ret;
		}
	} else if (codecType == VNZ_AUDIO_AAC) {
		initParam.size         = 8;
		initParam.totalStreams = 1;
		ret = sceAudiodecInitLibrary(VNZ_AUDIO_AAC, &initParam);
		if (ret < 0) {
			PD_LOG_ERR("audio/audio.c", 162, "error: sceAudiodecInitLibrary() failed: 0x%08X\n", ret);
			PD_LOG_ERR("audio/audio.c", 97,  "error: initAudioDecoderLibrary() failed: 0x%08X\n", ret);
			return ret;
		}
	} else if (codecType == VNZ_AUDIO_CELP) {
		initParam.size         = 8;
		initParam.totalStreams = 1;
		ret = sceAudiodecInitLibrary(VNZ_AUDIO_CELP, &initParam);
		if (ret < 0) {
			PD_LOG_ERR("audio/audio.c", 162, "error: sceAudiodecInitLibrary() failed: 0x%08X\n", ret);
			PD_LOG_ERR("audio/audio.c", 102, "error: initAudioDecoderLibrary() failed: 0x%08X\n", ret);
			return ret;
		}
	}

	return ret;
}

int pdVnzAudioMain(void)
{
	PdVnzAudioStreamCtx stream;
	PdVnzAudioPcmCtx pcm;
	SceUInt32 decCtrl[10];
	SceUInt32 decInfo[7];
	SceUInt32 stats[8];
	SceUInt32 extraBytes = 0;
	int ret;

	memset(&stream, 0, sizeof(stream));
	memset(&pcm, 0, sizeof(pcm));
	memset(decCtrl, 0, sizeof(decCtrl));
	memset(decInfo, 0, sizeof(decInfo));
	memset(stats, 0, sizeof(stats));

	stream.filePath = s_audioFilePath;
	decCtrl[9]      = (SceUInt32)(uintptr_t)decInfo;

	PD_LOG_DBG("audio/audio.c", 238, "<%s> is going to be decoded\n",
	           s_audioFilePath != SCE_NULL ? s_audioFilePath : "");

	ret = pdVnzAudioGetFileSize(stream.filePath, &stream.fileSize);
	if (ret < 0) {
		PD_LOG_ERR("audio/audio.c", 243, "error: getFileSize() failed: 0x%08X\n", ret);
		goto cleanup;
	}

	switch (s_audioCodecType) {
	case VNZ_AUDIO_AT9:  extraBytes = 1024; break;
	case VNZ_AUDIO_MP3:  extraBytes = 1441; break;
	case VNZ_AUDIO_AAC:  extraBytes = 1792; break;
	case VNZ_AUDIO_CELP: extraBytes = 27;   break;
	default:
		PD_LOG_ERR("audio/audio.c", 269, "error: unknown codec type: 0x%X\n", s_audioCodecType);
		ret = -1;
		goto cleanup;
	}

	stream.esBufAllocSize = (stream.fileSize + extraBytes + 255u) & ~255u;
	stream.esBuf = (SceUInt8 *)memalign(256, stream.esBufAllocSize);
	if (stream.esBuf == SCE_NULL) {
		PD_LOG_ERR("audio/audio.c", 280, "error: no more memory of %u byte\n", stream.fileSize);
		ret = -1;
		goto cleanup;
	}

	ret = pdVnzAudioReadFile(stream.filePath, stream.esBuf, stream.fileSize);
	if (ret < 0) {
		PD_LOG_ERR("audio/audio.c", 287, "error: readFile() failed: 0x%08X\n", ret);
		goto cleanup;
	}
	stream.esTotalSize = stream.fileSize;

	ret = pdVnzAudioDecoderInit(s_audioCodecType, decCtrl, &stream, &s_audioOutCfg, stats);
	if (ret < 0) {
		PD_LOG_ERR("audio/audio.c", 295, "error: initAudioDecoder() failed: 0x%08X\n", ret);
		goto cleanup;
	}

	pcm.pcmBufSize = 2u * ((2u * s_audioOutCfg.grain * s_audioOutCfg.channels + 255u) & ~255u);
	pcm.pcmBuf = (SceUInt8 *)memalign(256, pcm.pcmBufSize);
	if (pcm.pcmBuf == SCE_NULL) {
		PD_LOG_ERR("audio/audio.c", 306, "error: no more memory of %u byte\n", pcm.pcmBufSize);
		ret = -1;
		goto cleanup;
	}

	if (s_audioOutCfg.portId >= 0) {
		PD_LOG_ERR("audio/audio.c", 425, "error: audio output driver already initialized\n");
		ret = -1;
		PD_LOG_ERR("audio/audio.c", 313, "error: initAudioOut() failed: 0x%08X\n", ret);
		goto cleanup;
	}

	ret = sceAudioOutOpenPort((int)s_audioOutCfg.portType, (int)s_audioOutCfg.grain,
	                          (int)s_audioOutCfg.freq, (int)s_audioOutCfg.mode);
	if (ret < 0) {
		PD_LOG_ERR("audio/audio.c", 433, "error: sceAudioOutOpenPort() failed: 0x%08X\n", ret);
		PD_LOG_ERR("audio/audio.c", 313, "error: initAudioOut() failed: 0x%08X\n", ret);
		goto cleanup;
	}
	s_audioOutCfg.portId = ret;

	ret = sceAudioOutSetVolume(s_audioOutCfg.portId, 3, s_audioOutCfg.vol);
	if (ret < 0) {
		PD_LOG_ERR("audio/audio.c", 442, "error: sceAudioOutSetVolume() failed: 0x%08X\n", ret);
		PD_LOG_ERR("audio/audio.c", 313, "error: initAudioOut() failed: 0x%08X\n", ret);
		goto cleanup;
	}

	while (g_pdVnzStopAudio == 0) {
		SceUInt32 outOff;

		if (stream.esOffset >= stream.fileSize)
			stream.esOffset = 0;

		outOff = pcm.pcmOffset;
		ret = pdVnzAudioDecoderDecode(s_audioCodecType, decCtrl, &stream, &pcm);
		if (ret < 0) {
			PD_LOG_ERR("audio/audio.c", 328, "error: decodeAudio() failed: 0x%08X\n", ret);
			PD_LOG_DBG("audio/audio.c", 329, "error: offset / filesize = %u / %u byte\n",
			           stream.esOffset, stream.fileSize);
			break;
		}

		ret = sceAudioOutOutput(s_audioOutCfg.portId, pcm.pcmBuf + outOff);
		if (ret < 0) {
			PD_LOG_ERR("audio/audio.c", 480, "error: sceAudioOutOutput() failed: 0x%08X\n", ret);
			PD_LOG_ERR("audio/audio.c", 336, "error: outputAudio() failed: 0x%08X\n", ret);
			break;
		}
	}

cleanup:
	if (s_audioOutCfg.portId >= 0) {
		int r = sceAudioOutOutput(s_audioOutCfg.portId, SCE_NULL);
		if (r < 0)
			PD_LOG_ERR("audio/audio.c", 489, "error: sceAudioOutOutput() failed: 0x%08X\n", r);

		r = sceAudioOutReleasePort(s_audioOutCfg.portId);
		s_audioOutCfg.portId = -1;
		if (r < 0) {
			PD_LOG_ERR("audio/audio.c", 461, "error: sceAudioOutReleasePort() failed: 0x%08X\n", r);
			PD_LOG_ERR("audio/audio.c", 348, "error: shutdownAudioOut() failed: 0x%08X\n", r);
			ret = r;
		}
	}

	{
		int sd = pdVnzAudioDecoderShutdown(s_audioCodecType, decCtrl);
		if (sd < 0) {
			PD_LOG_ERR("audio/audio.c", 355, "error: shutdownAudioDecoder() failed: 0x%08X\n", sd);
			ret = sd;
		}
	}

	if (pcm.pcmBuf != SCE_NULL)
		free(pcm.pcmBuf);
	if (stream.esBuf != SCE_NULL)
		free(stream.esBuf);
	return ret;
}

int pdVnzAudioLibTerm(void)
{
	int ret = 0;
	int r;

	if (s_audioCodecType == VNZ_AUDIO_CELP) {
		r = sceAudiodecTermLibrary(VNZ_AUDIO_CELP);
		if (r < 0) {
			PD_LOG_ERR("audio/audio.c", 191, "error: sceAudiodecTermLibrary() failed: 0x%08X\n", r);
			PD_LOG_ERR("audio/audio.c", 382, "error: shutdownAudioDecoderLibrary() failed: 0x%08X\n", r);
			ret = r;
		}
	} else if (s_audioCodecType == VNZ_AUDIO_AAC) {
		r = sceAudiodecTermLibrary(VNZ_AUDIO_AAC);
		if (r < 0) {
			PD_LOG_ERR("audio/audio.c", 191, "error: sceAudiodecTermLibrary() failed: 0x%08X\n", r);
			PD_LOG_ERR("audio/audio.c", 387, "error: shutdownAudioDecoderLibrary() failed: 0x%08X\n", r);
			ret = r;
		}
	} else if (s_audioCodecType == VNZ_AUDIO_MP3) {
		r = sceAudiodecTermLibrary(VNZ_AUDIO_MP3);
		if (r < 0) {
			PD_LOG_ERR("audio/audio.c", 191, "error: sceAudiodecTermLibrary() failed: 0x%08X\n", r);
			PD_LOG_ERR("audio/audio.c", 392, "error: shutdownAudioDecoderLibrary() failed: 0x%08X\n", r);
			ret = r;
		}
	} else if (s_audioCodecType == VNZ_AUDIO_AT9) {
		r = sceAudiodecTermLibrary(VNZ_AUDIO_AT9);
		if (r < 0) {
			PD_LOG_ERR("audio/audio.c", 191, "error: sceAudiodecTermLibrary() failed: 0x%08X\n", r);
			PD_LOG_ERR("audio/audio.c", 397, "error: shutdownAudioDecoderLibrary() failed: 0x%08X\n", r);
			ret = r;
		}
	}

	return ret;
}
