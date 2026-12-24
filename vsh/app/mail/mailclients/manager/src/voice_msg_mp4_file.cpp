/*
 * SceVoiceMsg engine: the 3GPP file of a task (0x810C1114..0x810C2110).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <kernel/modulemgr.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "manager/include/voice_msg_engine.h"

namespace mail {

enum {
	FILE_RESULT_OK		= 0,
	FILE_RESULT_BAD_ARG	= 1,
	FILE_RESULT_IO_ERROR	= 0x101,
	FILE_RESULT_END		= 0x200,
	FILE_RESULT_TOO_BIG	= 0x201
};

enum {
	OPEN_READ	= 1,
	OPEN_WRITE	= 2
};

enum {
	SAMPLE_MAX_SIZE		= 0x600,
	AAC_FRAME_SAMPLES	= 1024
};

static int32_t IoOpen(const char *path, int32_t mode, SceUID *outFd);
static int32_t IoClose(SceUID fd);
static int32_t IoRead(void *fileCtx, void *buf, uint64_t size, uint64_t *outRead);
static int32_t IoWrite(void *fileCtx, const void *buf, uint64_t size, uint64_t *outWritten);
static int32_t IoSeek(void *fileCtx, int64_t offset, int32_t whence);
static int32_t IoTell(void *fileCtx, uint64_t *outPos);
static int32_t IoGetSize(void *fileCtx, uint64_t *outSize);
static void *HeapAlloc(void *allocUser, uint64_t size);
static void HeapFree(void *allocUser, void *ptr);
static char *StrCpy(void *allocUser, char *dst, uint64_t dstSize, const char *src, uint64_t n);
static int32_t StrCmp(void *allocUser, const char *lhs, const char *rhs, uint64_t n);
static int32_t MemCmp(void *allocUser, const void *lhs, const void *rhs, uint64_t n);
static void *MemCpy(void *allocUser, void *dst, uint64_t dstSize, const void *src, uint64_t n);
static void *MemMove(void *allocUser, void *dst, uint64_t dstSize, const void *src, uint64_t n);
static void *MemSet(void *allocUser, void *dst, int32_t val, uint64_t n);
static void *SysAlloc(void *allocUser, uint64_t size);
static void SysFree(void *allocUser, void *ptr);
static uint16_t *GetCurrentDate(uint16_t *outDate);
static void LoadFflModule();
static void UnloadFflModule();

static int32_t s_fflRefCount;
static SceUID s_fflModule = -1;
VoiceSemaLock g_voiceFflLock;

static inline int32_t InitCallbacks(Ff4Callbacks *cb, bool systemAlloc)
{
	if (cb == NULL)
		return FILE_RESULT_BAD_ARG;
	cb->ioRead = IoRead;
	cb->allocUser = NULL;
	cb->ioWrite = IoWrite;
	cb->ioSeek = IoSeek;
	cb->ioTell = IoTell;
	cb->ioGetSize = IoGetSize;
	if (systemAlloc) {
		cb->memFree = SysFree;
		cb->memAlloc = SysAlloc;
	} else {
		cb->memFree = HeapFree;
		cb->memAlloc = HeapAlloc;
	}
	cb->strCmp = StrCmp;
	cb->strCpy = StrCpy;
	cb->memCmp = MemCmp;
	cb->memCpy = MemCpy;
	cb->memMove = MemMove;
	cb->memSet = MemSet;
	return FILE_RESULT_OK;
}

static inline void *FileContext(SceUID fd)
{
	return reinterpret_cast<void *>(fd);
}

static inline SceUID FileDescriptor(void *fileCtx)
{
	return reinterpret_cast<SceUID>(fileCtx);
}

int32_t VoiceMp4File::FindTracks(FflMp4File *file, uint32_t *outVideoTrack,
				 uint32_t *outAudioTrack)
{
	if (outVideoTrack == NULL || outAudioTrack == NULL || file == NULL)
		return FILE_RESULT_BAD_ARG;

	FflMp4SampleDescList *descs = NULL;
	uint32_t descCount = 0;
	uint32_t trackCount = 0;
	VuMp4DrefList *drefs = NULL;
	int32_t ret = SceLibFflMp4_884A6E85(file, &trackCount);

	if (ret == 0) {
		uint32_t videoTrack = 0;
		uint32_t audioTrack = 0;

		for (uint32_t track = 1; track <= trackCount; track++) {
			FflMp4TrackHeader header;

			ret = SceLibFflMp4_14900E0E(file, track, &header);
			if (ret != 0)
				break;
			if ((header.flags & 1) == 0)
				continue;

			FflMp4Handler handler;

			ret = SceLibFflMp4_83560726(file, track, &handler);
			if (ret != 0)
				break;
			if (handler.handler_type != 0x736F756E)		/* 'soun' */
				continue;

			ret = SceLibFflMp4_B835995F(file, track);
			if (ret != 0)
				break;
			ret = SceLibFflMp4_B01C79BD(file, track, &descs);
			if (ret != 0)
				break;
			ret = SceLibFflMp4_A2217072(file, descs, &descCount);
			if (ret != 0)
				break;
			if (descCount == 0) {
				SceLibFflMp4_9BB8AC98(file, descs);
				descs = NULL;
				continue;
			}

			uint32_t dataRefIndex;

			if (handler.handler_type == 0x76696465) {		/* 'vide' */
				FflMp4VisualEntryInfo visual;

				ret = SceLibFflMp4_C511A702(file, descs, 1, &visual);
				if (ret != 0)
					break;
				if ((int32_t)visual.kind <= 0 || (int32_t)visual.kind > 2) {
					SceLibFflMp4_9BB8AC98(file, descs);
					descs = NULL;
					continue;
				}
				dataRefIndex = visual.data_ref_index;
			} else {
				FflMp4AudioEntryInfo audio;

				ret = SceLibFflMp4_B5D78F05(file, descs, 1, &audio);
				if (ret != 0)
					break;
				if (audio.kind != FFLMP4_ENTRY_AUDIO) {
					SceLibFflMp4_9BB8AC98(file, descs);
					descs = NULL;
					continue;
				}
				dataRefIndex = audio.data_ref_index;
				m_channelCount = audio.channel_count;
			}

			ret = SceLibFflMp4_54EE5D5E(file, track, &drefs);
			if (ret != 0)
				break;

			FflMp4DrefInfo dref;

			ret = SceLibFflMp4_3312CD88(file, drefs, dataRefIndex, &dref);
			if (ret != 0)
				break;
			SceLibFflMp4_5D840AE1(file, drefs);
			drefs = NULL;
			SceLibFflMp4_9BB8AC98(file, descs);
			descs = NULL;
			if (dref.location_size != 0)
				continue;

			if (handler.handler_type == 0x76696465) {
				if (videoTrack != 0) {
					ret = SceLibFflMp4_25A5C555(file, track);
					if (ret != 0)
						break;
				} else {
					videoTrack = track;
				}
			} else if (audioTrack != 0) {
				ret = SceLibFflMp4_25A5C555(file, track);
				if (ret != 0)
					break;
			} else {
				audioTrack = track;
			}
		}
		if (ret == 0) {
			*outVideoTrack = videoTrack;
			*outAudioTrack = audioTrack;
		}
	}
	SceLibFflMp4_CB87C83D(file, NULL);
	SceLibFflMp4_5D840AE1(file, drefs);
	SceLibFflMp4_9BB8AC98(file, descs);
	return ret;
}

int32_t VoiceMp4File::ReadMovieInfo()
{
	int32_t ret = FindTracks(m_reader, &m_videoTrack, &m_audioTrack);

	if (ret == 0) {
		FflMp4MovieHeader movie;

		ret = SceLibFflMp4_6E3172D8(m_reader, &movie);
		if (ret == 0) {
			FflMp4MediaHeader media;

			ret = SceLibFflMp4_6DAD9DD1(m_reader, m_audioTrack, &media);
			if (ret == 0) {
				switch (media.timescale) {
				case 48000:
					m_sampleRate = 48000;
					break;
				case 16000:
					m_sampleRate = 16000;
					break;
				case 8000:
					m_sampleRate = 8000;
					break;
				default:
					ret = -1;
					break;
				}
				m_durationMs = (int32_t)(((float)(double)media.duration /
							  (float)media.timescale) * 1000.0f);
				if (m_durationMs <= 0)
					ret = -1;
			}
		}
	}
	return ret;
}

int32_t VoiceMp4File::WriteHeader()
{
	Ff4FtypParam ftyp;
	uint64_t written;

	sce_paf_memset(&ftyp, 0, sizeof(ftyp));
	ftyp.majorBrand = 0x33677036;			/* '3gp6' */
	ftyp.minorVersion = 0x400;

	int32_t ret = Ff4SetFtyp(m_writer, &ftyp);

	if (ret != 0)
		return ret;
	ret = Ff4AddCompatibleBrand(m_writer, ftyp.majorBrand);
	if (ret != 0)
		return ret;
	ret = Ff4AddCompatibleBrand(m_writer, 0x33677035);	/* '3gp5' */
	if (ret != 0)
		return ret;
	ret = Ff4AddCompatibleBrand(m_writer, 0x33677034);	/* '3gp4' */
	if (ret != 0)
		return ret;
	ret = Ff4AddCompatibleBrand(m_writer, 0x6D703432);	/* 'mp42' */
	if (ret != 0)
		return ret;
	ret = Ff4AddCompatibleBrand(m_writer, 0x6D703431);	/* 'mp41' */
	if (ret != 0)
		return ret;
	ret = Ff4AddCompatibleBrand(m_writer, 0x69736F32);	/* 'iso2' */
	if (ret != 0)
		return ret;
	ret = Ff4AddCompatibleBrand(m_writer, 0x69736F6D);	/* 'isom' */
	if (ret != 0)
		return ret;
	ret = Ff4WriteFtyp(m_writer, FileContext(m_fd), m_fileOffset, &written);
	if (ret != 0)
		return ret;
	m_fileOffset += written;

	uint32_t profileFlags;

	sce_paf_memset(&profileFlags, 0, sizeof(profileFlags));
	profileFlags = 0;
	ret = Ff4CreateProfileBox(m_writer, &profileFlags);
	if (ret != 0)
		return ret;

	Ff4ProfAudioParam profile;

	sce_paf_memset(&profile, 0, sizeof(profile));
	profile.trackIndex = 1;
	profile.codecFourcc = 0x6D703461;			/* 'mp4a' */
	profile.profileLevel = 0x229;
	profile.reserved = 0;
	profile.avgBitrateKbps = 64;
	profile.maxBitrateKbps = 64;
	profile.sampleRate = 16000;
	profile.channels = 2;
	ret = Ff4AddAudioProfile(m_writer, &profile);
	if (ret != 0)
		return ret;
	ret = Ff4WriteProfileBox(m_writer, FileContext(m_fd), m_fileOffset, &written);
	if (ret != 0)
		return ret;
	m_fileOffset += written;
	m_mdatOffset = m_fileOffset;

	ret = Ff4WriteMdatHeader(m_writer, NULL, 0, 0x6D646174, 0, &written);	/* 'mdat' */
	if (ret != 0)
		return ret;
	m_mdatHeaderSize = written;
	m_writePos = m_mdatOffset + written;
	ret = IoSeek(FileContext(m_fd), m_writePos, 0);
	if (ret != 0)
		return ret;
	ret = Ff4SetMovieTimescale(m_writer, 90000);
	if (ret != 0)
		return ret;

	Ff4AudioTrackParam track;

	sce_paf_memset(&track, 0, sizeof(track));
	track.trackId = 1;
	track.timescale = 16000;
	track.language = 0x15C7;			/* 'eng' */
	ret = Ff4AddAudioTrack(m_writer, &track, &m_audioTrack);
	if (ret != 0)
		return ret;

	uint32_t trackHandle = m_audioTrack;
	Ff4DataRefParam dataRef;
	uint32_t dataRefIndex;

	sce_paf_memset(&dataRef, 0, sizeof(dataRef));
	ret = Ff4AddTrackDataRef(m_writer, trackHandle, &dataRef, &dataRefIndex);
	if (ret != 0)
		return ret;

	Ff4AudioSampleDescParam sampleDesc;

	sce_paf_memset(&sampleDesc, 0, sizeof(sampleDesc));
	sampleDesc.dataRefIndex = dataRefIndex;
	sampleDesc.channelCount = 2;
	sampleDesc.sampleSize = 16;
	ret = Ff4AddAudioSampleDesc(m_writer, m_audioTrack, &sampleDesc, &m_sampleDescIndex);
	if (ret != 0)
		return ret;

	Ff4EsdsParam esds;
	uint8_t decoderConfig[2];

	sce_paf_memset(&esds, 0, sizeof(esds));
	esds.objTypeInd = 0x40;				/* MPEG-4 audio */
	esds.streamType = 5;				/* audio stream */
	esds.bufferSizeDb = SAMPLE_MAX_SIZE;
	esds.maxBitrate = 64;
	esds.avgBitrate = 64;
	esds.decSpecific = decoderConfig;
	decoderConfig[0] = 0x14;			/* AAC LC, 16 kHz, stereo */
	decoderConfig[1] = 0x10;
	esds.decSpecificSize = sizeof(decoderConfig);
	ret = Ff4SetAudioEsds(m_writer, m_audioTrack, m_sampleDescIndex, &esds);
	if (ret != 0)
		return ret;
	m_durationMs = 14992;
	return 0;
}

VoiceMp4File::VoiceMp4File()
{
	m_mode = -1;
	m_durationMs = 0;
	m_channelCount = 0;
	LoadFflModule();
}

VoiceMp4File::~VoiceMp4File()
{
	UnloadFflModule();
}

int32_t VoiceMp4File::Open(const char *path, int32_t mode, bool systemAlloc)
{
	m_mode = mode;

	int32_t ioMode = OPEN_WRITE;

	if (mode == MODE_READ)
		ioMode = OPEN_READ;
	m_durationMs = 0;
	m_sampleDescIndex = 0;
	m_fileOffset = 0;
	m_unusedPosition[0] = 0;
	m_unusedPosition[1] = 0;
	m_writePos = 0;
	m_mdatOffset = 0;
	m_mdatHeaderSize = 0;
	m_audioTrack = 0;
	m_videoTrack = 0;
	m_session = NULL;
	m_reader = NULL;
	m_readerBoxes = 0;
	m_writer = NULL;
	m_fd = 0;

	if (path == NULL || sce_paf_strlen(path) > 0x104 || sce_paf_strlen(path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;

	int32_t ret = IoOpen(path, ioMode, &m_fd);

	if (ret == 0)
		ret = InitCallbacks(&m_callbacks, systemAlloc);
	if (ret == 0)
		ret = Ff4CreateSession(&m_callbacks, &m_session);
	if (ret == 0) {
		if (m_mode == MODE_READ) {
			FflMp4OpenParam param;

			sce_paf_memset(&param, 0, sizeof(param));
			param.memory_size = 0;
			param.cache_percent = 100;
			param.scan_all = 0;
			ret = SceLibFflMp4_B087B0FA(static_cast<Ff4SessionImpl *>(m_session),
						    FileContext(m_fd), &param, &m_reader,
						    &m_readerBoxes);
			if (ret == 0)
				ret = ReadMovieInfo();
		} else if (m_mode == MODE_WRITE) {
			Ff4WriterInitParam param;

			sce_paf_memset(&param, 0, sizeof(param));
			param.modeFlags = 1;
			ret = Ff4CreateWriter(m_session, &param, &m_writer);
			if (ret == 0)
				ret = WriteHeader();
		} else {
			ret = VOICE_MSG_ERROR_INTERNAL;
		}
	}
	if (ret != 0) {
		if (ret == FILE_RESULT_IO_ERROR)
			return VOICE_MSG_ERROR_IO;
		return VOICE_MSG_ERROR_INTERNAL;
	}
	return 0;
}

int32_t VoiceMp4File::Close()
{
	if (m_mode == MODE_READ) {
		if (m_reader != NULL) {
			SceLibFflMp4_BFEEF435(m_reader);
			m_reader = NULL;
		}
	} else if (m_mode == MODE_WRITE && m_writer != NULL) {
		Ff4DestroyWriter(m_writer);
		m_writer = NULL;
	}
	if (m_session != NULL) {
		Ff4DestroySession(m_session);
		m_session = NULL;
	}
	if (m_fd != 0) {
		IoClose(m_fd);
		m_fd = 0;
	}
	return 0;
}

int32_t VoiceMp4File::GetSampleRate() const
{
	return m_sampleRate;
}

int32_t VoiceMp4File::ReadSample(uint64_t time, uint32_t *outDuration, void *buf,
				 uint32_t *outSize)
{
	if (outDuration == NULL || buf == NULL || outSize == NULL)
		return FILE_RESULT_BAD_ARG;

	uint64_t sampleTime = 0;
	FflMp4SampleInfo info;

	sce_paf_memset(&info, 0, sizeof(info));

	int32_t ret = SceLibFflMp4_81059EC0(m_reader, m_audioTrack, time, 1, 0, &sampleTime,
					    &info);

	if (ret == FILE_RESULT_END)
		return FILE_RESULT_END;
	if (ret != 0)
		return ret;
	if (info.size > SAMPLE_MAX_SIZE)
		return FILE_RESULT_TOO_BIG;

	ret = IoSeek(FileContext(m_fd), info.offset, 0);
	if (ret != 0)
		return ret;

	uint64_t readBytes;

	ret = IoRead(FileContext(m_fd), buf, info.size, &readBytes);
	if (ret != 0)
		return ret;
	*outDuration += info.duration;
	*outSize = info.size;
	return 0;
}

int32_t VoiceMp4File::WriteSample(uint64_t size, const void *data)
{
	int32_t ret = 0;

	if (data == NULL)
		return FILE_RESULT_BAD_ARG;

	Ff4SampleEntry sample;

	if (size > 0) {
		uint64_t written;

		ret = IoWrite(FileContext(m_fd), data, size, &written);
		sce_paf_memset(&sample, 0, sizeof(sample));
		sample.size = (uint32_t)size;
		sample.offset = m_writePos;
		sample.duration = AAC_FRAME_SAMPLES;
		sample.isSync = 1;
		sample.sampleDescIndex = m_sampleDescIndex;
		Ff4AddTrackSample(m_writer, m_audioTrack, &sample, 0);
		m_writePos += size;
	} else {
		sce_paf_memset(&sample, 0, sizeof(sample));
		sample.size = (uint32_t)size;
		sample.offset = m_writePos;
		sample.duration = AAC_FRAME_SAMPLES;
		sample.isSync = 1;
		sample.sampleDescIndex = m_sampleDescIndex;
		Ff4AddTrackSample(m_writer, m_audioTrack, &sample, 0);
	}
	return ret;
}

int32_t VoiceMp4File::Finalize()
{
	Ff4FlushTrackChunk(m_writer, m_audioTrack);

	Ff4FinalizeTrackParam finalize;

	sce_paf_memset(&finalize, 0, sizeof(finalize));
	finalize.noMediaOffset = 0;

	int32_t ret = Ff4FinalizeTrack(m_writer, m_audioTrack, &finalize);

	if (ret != 0)
		return ret;

	uint64_t headerSize;

	ret = Ff4WriteMdatHeader(m_writer, FileContext(m_fd), m_mdatOffset, 0x6D646174,
				 m_writePos - m_mdatOffset - m_mdatHeaderSize, &headerSize);
	if (ret != 0)
		return ret;

	uint16_t date[6];
	uint64_t mp4Time;

	ret = Ff4ConvertDateToMp4Time(m_session, GetCurrentDate(date), &mp4Time);
	if (ret != 0)
		return ret;
	ret = Ff4SetCreationTime(m_writer, 0, (uint32_t)-1, mp4Time, mp4Time);
	if (ret != 0)
		return ret;

	uint64_t written;

	ret = Ff4WriteMoov(m_writer, FileContext(m_fd), m_writePos, &written);
	if (ret != 0)
		return ret;
	m_fileOffset += written;
	return 0;
}

int32_t VoiceMp4File::GetDurationMs() const
{
	return m_durationMs;
}

int32_t VoiceMp4File::GetChannelCount() const
{
	return m_channelCount;
}

static void *HeapAlloc(void *allocUser, uint64_t size)
{
	return VoiceHeapAlloc((size_t)size);
}

static void HeapFree(void *allocUser, void *ptr)
{
	if (ptr != NULL)
		VoiceHeapFree(ptr);
}

static char *StrCpy(void *allocUser, char *dst, uint64_t dstSize, const char *src, uint64_t n)
{
	if (src != NULL && dst != NULL && dstSize >= n)
		return sce_paf_strncpy(dst, src, (size_t)n);
	return NULL;
}

static int32_t StrCmp(void *allocUser, const char *lhs, const char *rhs, uint64_t n)
{
	if (lhs != NULL && rhs != NULL)
		return sce_paf_strncmp(lhs, rhs, (size_t)n);
	return -1;
}

static int32_t MemCmp(void *allocUser, const void *lhs, const void *rhs, uint64_t n)
{
	if (lhs != NULL && rhs != NULL)
		return sce_paf_memcmp(lhs, rhs, (size_t)n);
	return -1;
}

static void *MemCpy(void *allocUser, void *dst, uint64_t dstSize, const void *src, uint64_t n)
{
	if (src != NULL && dst != NULL && dstSize >= n)
		return sce_paf_memcpy(dst, src, (size_t)n);
	return NULL;
}

static void *MemMove(void *allocUser, void *dst, uint64_t dstSize, const void *src, uint64_t n)
{
	if (src != NULL && dst != NULL && dstSize >= n)
		return sce_paf_memmove(dst, src, (size_t)n);
	return NULL;
}

static void *MemSet(void *allocUser, void *dst, int32_t val, uint64_t n)
{
	if (dst != NULL)
		return sce_paf_memset(dst, val, (size_t)n);
	return NULL;
}

static void *SysAlloc(void *allocUser, uint64_t size)
{
	return VoiceSysAlloc((size_t)size);
}

static void SysFree(void *allocUser, void *ptr)
{
	if (ptr != NULL)
		VoiceSysFree(ptr);
}

static int32_t IoOpen(const char *path, int32_t mode, SceUID *outFd)
{
	int32_t flags;
	SceIoMode perm = 0;

	if (path == NULL || outFd == NULL)
		return FILE_RESULT_BAD_ARG;
	switch (mode) {
	case OPEN_READ:
		flags = SCE_O_RDONLY;
		break;
	case OPEN_WRITE:
		flags = SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC;
		perm = 6;
		break;
	default:
		return FILE_RESULT_BAD_ARG;
	}

	SceUID fd = sceIoOpen(path, flags, perm);

	if (fd < 0)
		return FILE_RESULT_IO_ERROR;
	*outFd = fd;
	return FILE_RESULT_OK;
}

static int32_t IoClose(SceUID fd)
{
	if (fd != -1)
		sceIoClose(fd);
	return 0;
}

static int32_t IoRead(void *fileCtx, void *buf, uint64_t size, uint64_t *outRead)
{
	SceUID fd = FileDescriptor(fileCtx);

	if (fd < 0 || buf == NULL || outRead == NULL)
		return FILE_RESULT_BAD_ARG;

	SceSSize got = sceIoRead(fd, buf, (SceSize)size);

	if (got == 0)
		return FILE_RESULT_IO_ERROR;
	*outRead = (SceSize)got;
	return FILE_RESULT_OK;
}

static int32_t IoWrite(void *fileCtx, const void *buf, uint64_t size, uint64_t *outWritten)
{
	SceUID fd = FileDescriptor(fileCtx);

	if (fd < 0 || buf == NULL || outWritten == NULL)
		return FILE_RESULT_BAD_ARG;

	SceSSize put = sceIoWrite(fd, buf, (SceSize)size);

	if (put != (SceSSize)(SceSize)size)
		return FILE_RESULT_IO_ERROR;
	*outWritten = (SceSize)put;
	return FILE_RESULT_OK;
}

static int32_t IoSeek(void *fileCtx, int64_t offset, int32_t whence)
{
	SceUID fd = FileDescriptor(fileCtx);
	int32_t ioWhence;

	if (fd < 0)
		return FILE_RESULT_BAD_ARG;
	switch (whence) {
	case 0:
		ioWhence = SCE_SEEK_SET;
		break;
	case 1:
		ioWhence = SCE_SEEK_CUR;
		break;
	case 2:
		ioWhence = SCE_SEEK_END;
		break;
	default:
		return FILE_RESULT_BAD_ARG;
	}
	if (sceIoLseek(fd, offset, ioWhence) < 0)
		return FILE_RESULT_IO_ERROR;
	return FILE_RESULT_OK;
}

static int32_t IoTell(void *fileCtx, uint64_t *outPos)
{
	SceUID fd = FileDescriptor(fileCtx);

	if (fd < 0 || outPos == NULL)
		return FILE_RESULT_BAD_ARG;

	SceOff pos = sceIoLseek(fd, 0, SCE_SEEK_CUR);

	if (pos < 0)
		return FILE_RESULT_IO_ERROR;
	*outPos = pos;
	return FILE_RESULT_OK;
}

static int32_t IoGetSize(void *fileCtx, uint64_t *outSize)
{
	uint64_t current = 0;
	uint64_t end = 0;

	if (FileDescriptor(fileCtx) < 0 || outSize == NULL)
		return FILE_RESULT_BAD_ARG;

	int32_t ret = IoTell(fileCtx, &current);

	if (ret != 0)
		return ret;
	ret = IoSeek(fileCtx, 0, 2);
	if (ret != 0)
		return ret;
	ret = IoTell(fileCtx, &end);
	if (ret != 0)
		return ret;
	ret = IoSeek(fileCtx, current, 0);
	if (ret != 0)
		return ret;
	*outSize = end;
	return FILE_RESULT_OK;
}

static uint16_t *GetCurrentDate(uint16_t *outDate)
{
	if (outDate != NULL) {
		SceRtcTick tick;
		SceDateTime time;

		sceRtcGetCurrentNetworkTick(&tick);
		sceRtcSetTick(&time, &tick);
		outDate[0] = time.year;
		outDate[1] = time.month;
		outDate[2] = time.day;
		outDate[3] = time.hour;
		outDate[4] = time.minute;
		outDate[5] = time.second;
	}
	return outDate;
}

void VoiceMp4File::InitializeLibrary()
{
	g_voiceFflLock.Create("SceVoiceMsgFflSema");
}

void VoiceMp4File::FinalizeLibrary()
{
	g_voiceFflLock.Delete();
}

static void LoadFflModule()
{
	VoiceScopedLock lock(g_voiceFflLock);

	if (s_fflRefCount == 0) {
		int32_t status = 0;

		s_fflModule = sceKernelLoadStartModule("vs0:vsh/common/libFflMp4.suprx", 0, NULL, 0,
						       NULL, &status);
		if (s_fflModule < 0) {
			s_fflModule = -1;
			return;
		}
	}
	s_fflRefCount++;
}

static void UnloadFflModule()
{
	VoiceScopedLock lock(g_voiceFflLock);

	if (--s_fflRefCount == 0) {
		int32_t status = 0;

		sceKernelStopUnloadModule(s_fflModule, 0, NULL, 0, NULL, &status);
		s_fflModule = -1;
	}
}

} /* namespace mail */
