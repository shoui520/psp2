/*
 * NGP/kermit/src/lib/libpd/audio/audio_decoder.c
 *
 * Hardware AT9 / MP3 / AAC / CELP audio decoder and stream header parsers
 * over SceAudiodec.
 */

#include "vnzvip_internal.h"

typedef struct AudiodecInfoAt9 {
	SceUInt32 size;
	SceUInt32 configData;
	SceUInt32 ch;
	SceUInt32 bitRate;
	SceUInt32 samplingRate;
	SceUInt32 superFrameSize;
	SceUInt32 framesInSuperFrame;
} AudiodecInfoAt9;

typedef struct AudiodecInfoMp3 {
	SceUInt32 size;
	SceUInt32 ch;
	SceUInt32 version;
} AudiodecInfoMp3;

typedef struct AudiodecInfoAac {
	SceUInt32 size;
	SceUInt32 isAdts;
	SceUInt32 ch;
	SceUInt32 samplingRate;
	SceUInt32 isSbr;
} AudiodecInfoAac;

typedef struct AudiodecInfoCelp {
	SceUInt32 size;
	SceUInt32 excitationMode;
	SceUInt32 samplingRate;
	SceUInt32 configuration;
	SceUInt32 wordSize;
} AudiodecInfoCelp;

typedef union AudiodecInfo {
	SceUInt32        size;
	AudiodecInfoAt9  at9;
	AudiodecInfoMp3  mp3;
	AudiodecInfoAac  aac;
	AudiodecInfoCelp celp;
} AudiodecInfo;

typedef struct AudiodecCtrl {
	SceUInt32     size;
	SceInt32      handle;
	SceUInt8     *pEs;
	SceUInt32     inputEsSize;
	SceUInt32     maxEsSize;
	void         *pPcm;
	SceUInt32     outputPcmSize;
	SceUInt32     maxPcmSize;
	SceUInt32     wordLength;
	AudiodecInfo *pInfo;
} AudiodecCtrl;

typedef struct AdtsHeaderInfo {
	SceUInt32 syncword;
	SceUInt32 id;
	SceUInt32 layer;
	SceUInt32 protectionAbsent;
	SceUInt32 profile;
	SceUInt32 samplingFreqIdx;
	SceUInt32 privateBit;
	SceUInt32 channelCfg;
	SceUInt32 originalCopy;
	SceUInt32 home;
	SceUInt32 samplingRate;
	SceUInt32 channels;
} AdtsHeaderInfo;

typedef struct MpegHeaderInfo {
	SceUInt32 syncword;
	SceUInt32 version;
	SceUInt32 layer;
	SceUInt32 protectionBit;
	SceUInt32 bitrateIdx;
	SceUInt32 samplingFreqIdx;
	SceUInt32 paddingBit;
	SceUInt32 privateBit;
	SceUInt32 channelMode;
	SceUInt32 modeExt;
	SceUInt32 copyright;
	SceUInt32 original;
	SceUInt32 emphasis;
	SceUInt32 bitRate;
	SceUInt32 samplingRate;
	SceUInt32 channels;
} MpegHeaderInfo;

typedef struct RiffAt9Header {
	SceUInt32 riffId;
	SceUInt32 riffSize;
	SceUInt32 waveId;
	SceUInt32 fmtId;
	SceUInt32 fmtSize;
	SceUInt16 formatTag;
	SceUInt16 channels;
	SceUInt32 samplesPerSec;
	SceUInt32 avgBytesPerSec;
	SceUInt16 blockAlign;
	SceUInt16 bitsPerSample;
	SceUInt16 cbSize;
	SceUInt16 validBitsPerSample;
	SceUInt32 channelMask;
	SceUInt8  subFormatGuid[16];
	SceUInt32 versionInfo;
	SceUInt32 configData;
	SceUInt32 reserved48;
	SceUInt32 factId;
	SceUInt32 factSize;
	SceUInt32 factData[3];
	SceUInt32 smplId;
	SceUInt32 smplSize;
	SceUInt32 smplData[15];
	SceUInt32 dataId;
	SceUInt32 dataSize;
} RiffAt9Header;

static const SceUInt8 s_at9SubFormatGuid[16] = {
	0xD2, 0x42, 0xE1, 0x47, 0xBA, 0x36, 0x8D, 0x4D,
	0x88, 0xFC, 0x61, 0x65, 0x4F, 0x8C, 0x83, 0x6C
};

static inline SceUInt32 read_u32_le(const SceUInt8 *p)
{
	return (SceUInt32)p[0] | ((SceUInt32)p[1] << 8) |
	       ((SceUInt32)p[2] << 16) | ((SceUInt32)p[3] << 24);
}

static void fill_audio_out_channels(PdVnzAudioOutCfg *outCfg, SceUInt32 ch)
{
	if (ch == 1) {
		outCfg->mode     = 0;
		outCfg->channels = 1;
	} else if (ch == 2) {
		outCfg->mode     = 1;
		outCfg->channels = 2;
	} else {
		outCfg->mode     = 0;
		outCfg->channels = 0;
	}
}

static int parse_adts_header(AdtsHeaderInfo *info, const SceUInt8 *buf, SceUInt32 size)
{
	static const SceUInt32 kSampleRates[16] = {
		96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050,
		16000, 12000, 11025, 8000, 0, 0, 0, 0
	};
	SceUInt32 syncword;
	SceUInt32 srIdx;
	SceUInt32 chCfg;

	if (buf == SCE_NULL || info == SCE_NULL || size <= 3u)
		return -1;

	memset(info, 0, sizeof(*info));
	syncword = ((SceUInt32)buf[0] << 4) | (buf[1] >> 4);
	info->syncword         = syncword;
	info->id               = (buf[1] & 0x08u) != 0 ? 1u : 0u;
	info->layer            = (buf[1] >> 1) & 3u;
	info->protectionAbsent = buf[1] & 1u;
	info->profile          = buf[2] >> 6;
	srIdx                  = (buf[2] >> 2) & 0x0Fu;
	info->samplingFreqIdx  = srIdx;
	info->privateBit       = (buf[2] & 0x02u) != 0 ? 1u : 0u;
	chCfg                  = ((buf[2] & 1u) << 2) | (buf[3] >> 6);
	info->channelCfg       = chCfg;
	info->originalCopy     = (buf[3] & 0x20u) != 0 ? 1u : 0u;
	info->home             = (buf[3] & 0x10u) != 0 ? 1u : 0u;

	if (syncword != 0xFFFu)
		return -1;

	info->samplingRate = kSampleRates[srIdx];
	info->channels     = chCfg;
	return 0;
}

static int parse_mpeg_header(MpegHeaderInfo *info, const SceUInt8 *buf, SceUInt32 size)
{
	static const SceUInt32 kChTable[4] = { 2, 2, 2, 1 };
	static const SceUInt32 kSampleRateTable[4][3] = {
		{ 11025, 12000,  8000 },
		{     0,     0,     0 },
		{ 22050, 24000, 16000 },
		{ 44100, 48000, 32000 },
	};
	static const SceUInt32 kBitrateTable[4][16] = {
		{ 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 },
		{ 0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,   0,   0,   0,   0, 0 },
		{ 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 },
		{ 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 },
	};
	SceUInt32 syncword;
	SceUInt32 ver, brIdx, srIdx, chMode;

	if (buf == SCE_NULL || info == SCE_NULL || size <= 3u)
		return -1;

	memset(info, 0, sizeof(*info));
	syncword = ((SceUInt32)buf[0] << 4) | ((buf[1] & 0xE0u) >> 4);
	ver      = (buf[1] >> 3) & 3u;
	brIdx    = buf[2] >> 4;
	srIdx    = (buf[2] >> 2) & 3u;
	chMode   = buf[3] >> 6;

	info->syncword        = syncword;
	info->version         = ver;
	info->layer           = (buf[1] >> 1) & 3u;
	info->protectionBit   = buf[1] & 1u;
	info->bitrateIdx      = brIdx;
	info->samplingFreqIdx = srIdx;
	info->paddingBit      = (buf[2] & 2u) != 0 ? 1u : 0u;
	info->privateBit      = buf[2] & 1u;
	info->channelMode     = chMode;
	info->modeExt         = (buf[3] >> 4) & 3u;
	info->copyright       = (buf[3] & 8u) != 0 ? 1u : 0u;
	info->original        = (buf[3] & 4u) != 0 ? 1u : 0u;
	info->emphasis        = buf[3] & 3u;

	if (syncword != 0xFFEu)
		return -1;

	info->bitRate      = kBitrateTable[ver][brIdx];
	info->samplingRate = (srIdx < 3u) ? kSampleRateTable[ver][srIdx] : 0u;
	info->channels     = kChTable[chMode];
	return 0;
}

static int parse_riff_wave_for_at9(RiffAt9Header *hdr, const SceUInt8 *buf, SceUInt32 size)
{
	SceUInt32 pos = 0;

	if (buf == SCE_NULL || hdr == SCE_NULL) {
		puts("error: invalid pointer");
		return -1;
	}

	memset(hdr, 0, sizeof(*hdr));
	for (;;) {
		SceUInt32 chunkSize;
		if (pos + 12u > size) {
			puts("error: buffer size is too small");
			return -1;
		}
		hdr->riffId   = read_u32_le(buf + pos);
		hdr->riffSize = read_u32_le(buf + pos + 4);
		hdr->waveId   = read_u32_le(buf + pos + 8);
		if (hdr->riffId != 0x46464952u) { /* 'RIFF' */
			puts("error: beginning of header is not \"RIFF\"");
			return -1;
		}
		chunkSize = hdr->riffSize;
		if ((chunkSize & 1u) != 0)
			chunkSize++;
		if (hdr->waveId == 0x45564157u) { /* 'WAVE' */
			pos += 12u;
			break;
		}
		pos += chunkSize + 8u;
		if (pos > size) {
			puts("error: buffer size is too small");
			return -1;
		}
	}

	for (;;) {
		SceUInt32 cId, cSize, padded;

		if (pos + 8u > size) {
			puts("error: buffer size is too small");
			return -1;
		}
		cId    = read_u32_le(buf + pos);
		cSize  = read_u32_le(buf + pos + 4);
		padded = (cSize & 1u) != 0 ? (cSize + 1u) : cSize;

		if (cId == 0x61746164u) { /* 'data' */
			SceUInt32 dataOff = pos + 8u;
			hdr->dataId   = cId;
			hdr->dataSize = cSize;
			if (dataOff + padded > size) {
				puts("error: buffer size is too small");
				return -1;
			}
			return (int)dataOff;
		} else if (cId == 0x20746D66u) { /* 'fmt ' */
			if (pos + 60u > size) {
				puts("error: buffer size is too small");
				return -1;
			}
			hdr->fmtId   = cId;
			hdr->fmtSize = cSize;
			memcpy(&hdr->formatTag, buf + pos + 8, 52);
			if (hdr->formatTag != 0xFFFEu) {
				printf("unknown ID: %X\n", hdr->formatTag);
				return -1;
			}
			if (memcmp(s_at9SubFormatGuid, hdr->subFormatGuid, 16) != 0) {
				printf("unknown codec ID: %08X%08X%08X%08X\n",
				       hdr->subFormatGuid[0], hdr->subFormatGuid[1],
				       hdr->subFormatGuid[3], hdr->subFormatGuid[4]);
				return -1;
			}
			pos += 8u + padded;
		} else if (cId == 0x74636166u) { /* 'fact' */
			if (pos + 20u > size) {
				puts("error: buffer size is too small");
				return -1;
			}
			hdr->factId   = cId;
			hdr->factSize = cSize;
			memcpy(hdr->factData, buf + pos + 8, 12);
			pos += 8u + padded;
		} else if (cId == 0x6C706D73u) { /* 'smpl' */
			if (pos + 68u > size) {
				puts("error: buffer size is too small");
				return -1;
			}
			hdr->smplId   = cId;
			hdr->smplSize = cSize;
			memcpy(hdr->smplData, buf + pos + 8, 60);
			pos += 8u + padded;
		} else {
			puts("unknown");
			pos += 8u + padded;
		}

		if (pos > size) {
			puts("error: buffer size is too small");
			return -1;
		}
	}
}

static int init_at9_decoder(AudiodecCtrl *ctrl, PdVnzAudioStreamCtx *stream, PdVnzAudioOutCfg *outCfg)
{
	RiffAt9Header riff;
	int dataOff;
	int ret;

	dataOff = parse_riff_wave_for_at9(&riff, stream->esBuf, stream->esBufAllocSize);
	if (dataOff < 0) {
		printf("error: parseRiffWaveHeaderForAt9() failed: 0x%08X\n", dataOff);
		return dataOff;
	}

	ctrl->pInfo->at9.size       = sizeof(AudiodecInfoAt9);
	ctrl->pInfo->at9.configData = riff.configData;
	stream->esOffset            = (SceUInt32)dataOff;

	ret = sceAudiodecCreateDecoder(ctrl, VNZ_AUDIO_AT9);
	if (ret < 0) {
		printf("error: sceAudiodecCreateDecoder() failed: 0x%08X\n", ret);
		return ret;
	}

	if (outCfg != SCE_NULL && ctrl->pInfo->at9.ch != 0) {
		outCfg->grain = (ctrl->maxPcmSize / ctrl->pInfo->at9.ch) >> 1;
		outCfg->freq  = ctrl->pInfo->at9.samplingRate;
		fill_audio_out_channels(outCfg, ctrl->pInfo->at9.ch);
	}
	return ret;
}

static int init_mp3_decoder(AudiodecCtrl *ctrl, PdVnzAudioStreamCtx *stream, PdVnzAudioOutCfg *outCfg)
{
	MpegHeaderInfo mpeg;
	int ret;

	ret = parse_mpeg_header(&mpeg, stream->esBuf, stream->esBufAllocSize);
	if (ret < 0) {
		printf("error: parseMpegHeader() failed: 0x%08X\n", ret);
		return ret;
	}

	ctrl->pInfo->mp3.size    = sizeof(AudiodecInfoMp3);
	ctrl->pInfo->mp3.ch      = mpeg.channels;
	ctrl->pInfo->mp3.version = mpeg.version;
	stream->esOffset         = 0;

	ret = sceAudiodecCreateDecoder(ctrl, VNZ_AUDIO_MP3);
	if (ret < 0) {
		printf("error: sceAudiodecCreateDecoder() failed: 0x%08X\n", ret);
		return ret;
	}

	if (outCfg != SCE_NULL && ctrl->pInfo->mp3.ch != 0) {
		outCfg->grain = (ctrl->maxPcmSize / ctrl->pInfo->mp3.ch) >> 1;
		outCfg->freq  = mpeg.samplingRate;
		fill_audio_out_channels(outCfg, ctrl->pInfo->mp3.ch);
	}
	return ret;
}

static int init_aac_decoder(AudiodecCtrl *ctrl, PdVnzAudioStreamCtx *stream, PdVnzAudioOutCfg *outCfg)
{
	AdtsHeaderInfo adts;
	int ret;

	ret = parse_adts_header(&adts, stream->esBuf, stream->esBufAllocSize);
	if (ret < 0) {
		printf("error: parseAdtsHeader() failed: 0x%08X\n", ret);
		return ret;
	}

	ctrl->pInfo->aac.size         = sizeof(AudiodecInfoAac);
	ctrl->pInfo->aac.isAdts       = 1;
	ctrl->pInfo->aac.ch           = adts.channels;
	ctrl->pInfo->aac.samplingRate = adts.samplingRate;
	stream->esOffset              = 0;

	ret = sceAudiodecCreateDecoder(ctrl, VNZ_AUDIO_AAC);
	if (ret < 0) {
		printf("error: sceAudiodecCreateDecoder() failed: 0x%08X\n", ret);
		return ret;
	}

	if (outCfg != SCE_NULL && ctrl->pInfo->aac.ch != 0) {
		outCfg->grain = (ctrl->maxPcmSize / ctrl->pInfo->aac.ch) >> 1;
		outCfg->freq  = ctrl->pInfo->aac.samplingRate;
		fill_audio_out_channels(outCfg, ctrl->pInfo->aac.ch);
	}
	return ret;
}

static int init_celp_decoder(AudiodecCtrl *ctrl, PdVnzAudioStreamCtx *stream, PdVnzAudioOutCfg *outCfg)
{
	int ret;

	ctrl->pInfo->celp.size           = sizeof(AudiodecInfoCelp);
	ctrl->pInfo->celp.excitationMode = 0;
	ctrl->pInfo->celp.samplingRate   = 8000;
	ctrl->pInfo->celp.configuration  = 3850;
	stream->esOffset                 = 0;

	ret = sceAudiodecCreateDecoder(ctrl, VNZ_AUDIO_CELP);
	if (ret < 0) {
		printf("error: sceAudiodecCreateDecoder() failed: 0x%08X\n", ret);
		return ret;
	}

	if (outCfg != SCE_NULL) {
		outCfg->grain    = ctrl->maxPcmSize >> 1;
		outCfg->freq     = ctrl->pInfo->celp.samplingRate;
		outCfg->mode     = 0;
		outCfg->channels = 1;
	}
	return ret;
}

int pdVnzAudioDecoderInit(SceUInt32 codecType, void *pCtrl,
                          PdVnzAudioStreamCtx *stream, PdVnzAudioOutCfg *outCfg,
                          void *pInfoOut)
{
	AudiodecCtrl *ctrl = (AudiodecCtrl *)pCtrl;
	SceUInt32 *stats = (SceUInt32 *)pInfoOut;

	if (stats != SCE_NULL) {
		stats[1] = 0;
		stats[2] = 0;
		stats[3] = 0xFFFFFFFFu;
		stats[4] = 0;
		stats[5] = 0;
		stats[6] = 0xFFFFFFFFu;
		stats[7] = 0;
	}

	ctrl->size       = sizeof(AudiodecCtrl);
	ctrl->wordLength = 16;

	switch (codecType) {
	case VNZ_AUDIO_AT9:
		return init_at9_decoder(ctrl, stream, outCfg);
	case VNZ_AUDIO_MP3:
		return init_mp3_decoder(ctrl, stream, outCfg);
	case VNZ_AUDIO_AAC:
		return init_aac_decoder(ctrl, stream, outCfg);
	case VNZ_AUDIO_CELP:
		return init_celp_decoder(ctrl, stream, outCfg);
	default:
		PD_LOG_ERR("audio/audio_decoder.c", 128, "error: unknown codec type: 0x%X\n", codecType);
		return -1;
	}
}

int pdVnzAudioDecoderShutdown(SceUInt32 codecType, void *pCtrl)
{
	int ret;
	(void)codecType;

	ret = sceAudiodecDeleteDecoder(pCtrl);
	if (ret < 0) {
		PD_LOG_ERR("audio/audio_decoder.c", 155,
		           "error: sceAudiodecDeleteDecoder() failed: 0x%08X\n", ret);
		return ret;
	}
	return 0;
}

int pdVnzAudioDecoderDecode(SceUInt32 codecType, void *pCtrl,
                            PdVnzAudioStreamCtx *stream, PdVnzAudioPcmCtx *pcm)
{
	AudiodecCtrl *ctrl = (AudiodecCtrl *)pCtrl;
	int ret;
	(void)codecType;

	ctrl->pEs  = stream->esBuf + stream->esOffset;
	ctrl->pPcm = pcm->pcmBuf + pcm->pcmOffset;

	ret = sceAudiodecDecode(ctrl);
	if (ret < 0) {
		int internalErr = 0;
		sceAudiodecGetInternalError(ctrl, &internalErr);
		PD_LOG_ERR("audio/audio_decoder.c", 188,
		           "error: sceAudiodecDecode() failed: 0x%08X (%d)\n", ret, internalErr);
		return ret;
	}

	stream->esOffset += ctrl->inputEsSize;
	if (pcm->pcmBufSize != 0)
		pcm->pcmOffset = (pcm->pcmOffset + (pcm->pcmBufSize >> 1)) % pcm->pcmBufSize;
	return ret;
}
