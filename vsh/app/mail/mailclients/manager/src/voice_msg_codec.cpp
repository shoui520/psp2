/*
 * SceVoiceMsg engine: the sample FIFO and the AAC decoder and encoder threads
 * (0x810C2FC0..0x810C3F24).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <audioin.h>
#include <kernel/threadmgr.h>
#include <kernel/sysmodule.h>
#include <kernel/sysmodule_ids.h>
#include <kernel/regmgr.h>
#include <driver/av_config.h>
#include <std/string.h>
#include "manager/include/voice_msg_engine.h"

namespace mail {

enum {
	FILE_RESULT_IO_ERROR	= 0x101,
	FILE_RESULT_END		= 0x200
};

enum {
	AAC_FRAME_MAX		= 0x600,
	PCM_BLOCK_BYTES		= 0x1000,
	CAPTURE_SAMPLES		= 256,
	ENCODE_BUFFER_SIZE	= 0x200,
	WAIT_TIMEOUT_USEC	= 16000,
	POLL_DELAY_USEC		= 5000,
	FILE_THREAD_STACK	= 0x15000
};

void VoiceRingBuffer::Reset()
{
	m_readIndex = 0;
	m_count = 0;
	m_writeIndex = 0;
	m_unusedTotal = 0;
	m_unusedLevel[0] = 0;
	m_unusedLevel[1] = 0;
	m_unusedLevel[2] = 0;
}

int32_t VoiceRingBuffer::Push(const int16_t *src, int32_t count)
{
	if (src == NULL)
		return -1;
	if (count > 256)
		return -1;
	if (CAPACITY - m_count < count)
		return 0;

	int32_t peak = 0;

	while (count-- != 0) {
		int16_t sample = *src;

		if (peak < sample)
			peak = sample;
		m_samples[m_writeIndex] = sample;
		m_count++;
		m_writeIndex = (m_writeIndex + 1) % CAPACITY;
		src++;
	}
	return peak;
}

int32_t VoiceRingBuffer::PopStereo(int16_t *dst, int32_t count)
{
	if (dst == NULL)
		return -1;
	if (count > 256 || count <= 0)
		return -1;
	if (m_count == 0)
		return 0;

	int32_t remaining = count;

	while (remaining-- != 0) {
		int16_t sample = m_samples[m_readIndex];

		dst[1] = sample;
		dst[0] = sample;
		dst += 2;
		m_readIndex = (m_readIndex + 1) % CAPACITY;
		m_count--;
	}
	return count;
}

int32_t VoiceAacDecoder::BeginDecode(const char *path, VoiceMp4File *file)
{
	m_quit = false;
	m_threadDone = false;
	if (path == NULL || sce_paf_strlen(path) > 0x104 || sce_paf_strlen(path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;
	if (file == NULL)
		return VOICE_MSG_ERROR_INVALID_ARG;
	return VoiceFileThread::Start(path, file);
}

int32_t VoiceAacDecoder::StopThread()
{
	return VoiceFileThread::Stop();
}

VoiceAacDecoder::VoiceAacDecoder(VoicePlayTask *owner)
{
	m_owner = owner;
	m_threadDone = true;
}

int32_t VoiceAacDecoder::Run()
{
	VoicePlayTask *owner = m_owner;
	int16_t *out = owner->CurrentBuffer();
	uint64_t time = 0;

	if (InitCodec() >= 0) {
		for (;;) {
			uint8_t frame[AAC_FRAME_MAX];
			uint32_t duration = 0;
			uint32_t size = 0;
			int32_t ret = m_file->ReadSample(time, &duration, frame, &size);

			if (ret == FILE_RESULT_END)
				break;
			if (ret != 0) {
				if (ret == FILE_RESULT_IO_ERROR)
					m_error = VOICE_MSG_ERROR_IO;
				else
					m_error = VOICE_MSG_ERROR_INTERNAL;
				break;
			}
			if (m_quit)
				break;
			time += duration;
			if (Decode(frame, size, out, PCM_BLOCK_BYTES) < 0) {
				m_error = VOICE_MSG_ERROR_INTERNAL;
				break;
			}
			out = owner->SubmitBuffer(m_codec.outSize);
			if (out == NULL)
				break;
		}
	} else {
		m_error = VOICE_MSG_ERROR_INTERNAL;
	}
	m_threadDone = true;
	m_owner->SubmitBuffer(0);
	return 0;
}

int32_t VoiceAacDecoder::InitCodec()
{
	m_codec.isAdts = 0;
	m_codec.channels = 0;
	m_codec.sampleRate = m_file->GetSampleRate();
	m_codec.isSbr = 0;
	m_codec.workAttr = 1;
	return SceAudiocodec_1F9A3722(&m_codec, CODEC_TYPE_AAC);
}

int32_t VoiceAacDecoder::Decode(const void *in, uint32_t inSize, int16_t *out,
				int32_t outCapacity)
{
	if (in == NULL || out == NULL || inSize == 0 || outCapacity <= 0)
		return VOICE_MSG_ERROR_INTERNAL;
	m_codec.inBuf = in;
	m_codec.inSize = inSize;
	m_codec.outBuf = out;
	return SceAudiocodec_E827E04F(&m_codec, CODEC_TYPE_AAC);
}

int32_t VoiceAacDecoder::Start(const char *path, VoiceMp4File *file)
{
	m_error = VOICE_MSG_ERROR_INTERNAL;
	if (path == NULL || sce_paf_strlen(path) > 0x104 || sce_paf_strlen(path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;
	if (sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_AUDIOCODEC) < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	sce_paf_memset(&m_codec, 0, sizeof(m_codec));
	if (SceAudiocodec_E2AF3A54(&m_codec, CODEC_TYPE_AAC) < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	m_codec.workBuf = VoiceHeapAllocAligned(4, m_codec.workSize);
	if (m_codec.workBuf == NULL)
		return VOICE_MSG_ERROR_INTERNAL;
	m_error = BeginDecode(path, file);
	return m_error;
}

int32_t VoiceAacDecoder::Stop()
{
	int32_t ret = StopThread();

	if (m_codec.workBuf != NULL) {
		VoiceHeapFree(m_codec.workBuf);
		m_codec.workBuf = NULL;
	}
	if (sceSysmoduleIsLoadedInternal(SCE_SYSMODULE_INTERNAL_AUDIOCODEC) == 0)
		ret = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_AUDIOCODEC);
	return ret;
}

int32_t VoiceAacEncoder::AllocBuffers()
{
	m_bufIndex = 0;
	for (int32_t i = 0; i < BUFFER_COUNT; i++) {
		if (m_buffers[i] != NULL) {
			VoiceHeapFree(m_buffers[i]);
			m_buffers[i] = NULL;
		}
	}
	m_ring.Reset();
	for (int32_t i = 0; i < BUFFER_COUNT; i++) {
		m_buffers[i] = VoiceHeapAlloc(ENCODE_BUFFER_SIZE);
		if (m_buffers[i] == NULL)
			return VOICE_MSG_ERROR_INTERNAL;
	}
	return 0;
}

int32_t VoiceAacEncoder::FinishEncoding()
{
	m_finishRequested = true;
	if (m_eventFlag != 0)
		sceKernelSetEventFlag(m_eventFlag, 1);
	VoiceFileThread::Stop();
	for (int32_t i = 0; i < BUFFER_COUNT; i++) {
		if (m_buffers[i] != NULL) {
			VoiceHeapFree(m_buffers[i]);
			m_buffers[i] = NULL;
		}
	}
	if (m_error == 0) {
		int32_t ret = m_file->Finalize();

		if (ret != 0) {
			if (ret == FILE_RESULT_IO_ERROR)
				m_error = VOICE_MSG_ERROR_IO;
			else
				m_error = VOICE_MSG_ERROR_INTERNAL;
		}
	}
	return 0;
}

VoiceAacEncoder::VoiceAacEncoder()
{
	m_finishRequested = false;
	m_queueLock.Create("SceVoiceFileOutSema");
	for (int32_t i = 0; i < BUFFER_COUNT; i++)
		m_buffers[i] = NULL;
	m_bufIndex = 0;
	m_eventFlag = -1;
}

VoiceAacEncoder::~VoiceAacEncoder()
{
	m_queueLock.Lock(NULL);
	while (m_queue.size() != 0)
		m_queue.pop_front();
	m_queueLock.Unlock();
	for (int32_t i = 0; i < BUFFER_COUNT; i++) {
		if (m_buffers[i] != NULL) {
			VoiceHeapFree(m_buffers[i]);
			m_buffers[i] = NULL;
		}
	}
}

void *VoiceAacEncoder::Submit(void *buf)
{
	if (buf == NULL || m_error != 0)
		return NULL;
	m_queueLock.Lock(NULL);
	m_queue.push_back(buf);
	m_queueLock.Unlock();
	sceKernelSetEventFlag(m_eventFlag, 1);
	m_bufIndex++;
	if (m_bufIndex >= BUFFER_COUNT)
		m_bufIndex = 0;
	return m_buffers[m_bufIndex];
}

int32_t VoiceAacEncoder::GetPending()
{
	m_queueLock.Lock(NULL);

	int32_t error = m_error;

	if (error != 0) {
		m_queueLock.Unlock();
		return error;
	}

	int32_t pending = m_queue.size();

	m_queueLock.Unlock();
	return pending;
}

int32_t VoiceAacEncoder::Run()
{
	uint32_t pcmBytes = 0;
	void *work = NULL;
	void *encoder = CreateEncoder(&work);

	if (encoder == NULL)
		return VOICE_MSG_ERROR_INTERNAL;

	int16_t pcm[PCM_BLOCK_BYTES / sizeof(int16_t)];
	int16_t *fill = pcm;
	void *pending = NULL;

	for (;;) {
		SceUInt32 timeout = WAIT_TIMEOUT_USEC;
		int32_t ret = CheckMicrophone();

		if (ret < 0) {
			m_error = ret;
			break;
		}
		if (pending != NULL &&
		    EncodeBlock(encoder, pcm, static_cast<const int16_t *>(pending), &fill,
				&pcmBytes) < 0)
			break;

		m_queueLock.Lock(NULL);
		if (m_queue.size() != 0) {
			pending = m_queue.front();
			m_queue.pop_front();
			m_queueLock.Unlock();
			continue;
		}
		if (m_finishRequested) {
			m_queueLock.Unlock();
			if (m_error == 0) {
				uint8_t aac[AAC_FRAME_MAX];
				int32_t aacSize = AAC_FRAME_MAX;

				if (pcmBytes != 0) {
					sce_paf_memset(fill, 0, PCM_BLOCK_BYTES - pcmBytes);
					pcmBytes = PCM_BLOCK_BYTES;
					if (EncodeAndWrite(encoder, PCM_BLOCK_BYTES, pcm) < 0)
						break;
				}
				do {
					aacSize = AAC_FRAME_MAX;
					if (Flush(encoder, aac, &aacSize) < 0) {
						m_error = VOICE_MSG_ERROR_INTERNAL;
						break;
					}
					if (aacSize != 0) {
						int32_t written = m_file->WriteSample(aacSize, aac);

						if (written != 0) {
							if (written == FILE_RESULT_IO_ERROR)
								m_error = VOICE_MSG_ERROR_IO;
							else
								m_error = VOICE_MSG_ERROR_INTERNAL;
							break;
						}
					}
				} while (aacSize != 0);
			}
			break;
		}
		m_queueLock.Unlock();
		sceKernelWaitEventFlag(m_eventFlag, 1, SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL, NULL,
				       &timeout);
		pending = NULL;
	}

	DestroyEncoder(encoder, work);
	m_queueLock.Lock(NULL);
	while (m_queue.size() != 0)
		m_queue.pop_front();
	m_queueLock.Unlock();
	return 0;
}

static inline int32_t CheckAudioDevice()
{
	SceUInt32 devices = 0;

	if (sceAVConfigGetConnectedAudioDevice(&devices) < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	if ((devices & 0xFF00) == 0)
		return VOICE_MSG_ERROR_NO_MICROPHONE;
	return 0;
}

int32_t VoiceAacEncoder::CheckMicrophone()
{
	int device = 0;
	int fixed = 0;
	int avls = 0;

	if (sceAudioInGetStatus(SCE_AUDIO_IN_GETSTATUS_MUTE) != 0) {
		int muted = 0;
		int32_t ret = CheckAudioDevice();

		if (ret < 0)
			return ret;
		if (sceRegMgrGetKeyInt("/CONFIG/SHELL", "mic_mute", &muted) != 0)
			return VOICE_MSG_ERROR_INTERNAL;
		if (muted != 0)
			return VOICE_MSG_ERROR_MIC_MUTED;
		return VOICE_MSG_ERROR_NO_MICROPHONE;
	}
	if (sceAVConfigGetVolCtrlEnable(&device, &fixed, &avls) < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	if (fixed == 0)
		return 0;

	int32_t ret = CheckAudioDevice();

	if (ret < 0)
		return ret;
	return 0;
}

void *VoiceAacEncoder::CreateEncoder(void **outWork)
{
	if (outWork == NULL) {
		m_error = VOICE_MSG_ERROR_INTERNAL;
		return NULL;
	}
	*outWork = VoiceHeapAlloc(SceAacencInternal_118F588C());
	if (*outWork == NULL) {
		m_error = VOICE_MSG_ERROR_INTERNAL;
		return NULL;
	}

	void *encoder;

	if (SceAacencInternal_71BDD121(&encoder, *outWork) < 0) {
		VoiceHeapFree(outWork);
		m_error = VOICE_MSG_ERROR_INTERNAL;
		return NULL;
	}

	int32_t channelMap[4];
	int32_t channelLimit[2];
	VoiceAacEncodeParam param;

	channelMap[0] = 0;
	channelMap[1] = 1;
	channelMap[2] = 1;
	channelMap[3] = 0;
	channelLimit[0] = 2;
	channelLimit[1] = 2;
	sce_paf_memset(&param, 0, sizeof(param));
	param.numChannels = 2;
	param.sampleRate = 16000;
	param.bitRate = 64000;
	param.headerType = 0;
	param.useTns = 1;
	param.useLowpass = 1;
	param.channelMap = channelMap;
	param.channelLimit = channelLimit;
	param.mixdownPresent = 1;
	param.mixdownIndex = 2;
	param.pseudoSurroundEnable = 1;
	if (SceAacencInternal_C867CE87(encoder, &param) < 0) {
		if (encoder != NULL)
			SceAacencInternal_B3004C1B(encoder);
		VoiceHeapFree(outWork);
		m_error = VOICE_MSG_ERROR_INTERNAL;
		return NULL;
	}
	return encoder;
}

int32_t VoiceAacEncoder::EncodeAndWrite(void *encoder, int32_t inBytes, const void *pcm)
{
	if (pcm == NULL || inBytes == 0)
		return VOICE_MSG_ERROR_INTERNAL;

	uint8_t aac[AAC_FRAME_MAX];
	int32_t aacSize = AAC_FRAME_MAX;
	int32_t ret = SceAacencInternal_B8BEEDE6(encoder, pcm, inBytes, aac, &aacSize, 0);

	if (ret < 0) {
		m_error = VOICE_MSG_ERROR_IO;
		return ret;
	}

	int32_t written = m_file->WriteSample(aacSize, aac);

	if (written != 0) {
		if (written == FILE_RESULT_IO_ERROR)
			m_error = VOICE_MSG_ERROR_IO;
		else
			m_error = VOICE_MSG_ERROR_INTERNAL;
		return -1;
	}
	return 0;
}

int32_t VoiceAacEncoder::EncodeBlock(void *encoder, int16_t *pcmBase, const int16_t *monoIn,
				     int16_t **ioFill, uint32_t *ioBytes)
{
	if (pcmBase == NULL || monoIn == NULL || ioFill == NULL || ioBytes == NULL)
		return VOICE_MSG_ERROR_INTERNAL;

	int32_t peak = 0;
	int16_t *out = *ioFill;

	for (int32_t i = 0; i < CAPTURE_SAMPLES; i++) {
		int16_t sample = monoIn[i];

		if (peak < sample)
			peak = sample;
		out[1] = sample;
		out[0] = sample;
		out += 2;
	}
	VoiceEngineSetLevel(peak);
	*ioFill += CAPTURE_SAMPLES * 2;
	*ioBytes += CAPTURE_SAMPLES * 4;
	if (*ioBytes >= PCM_BLOCK_BYTES) {
		if (EncodeAndWrite(encoder, *ioBytes, pcmBase) < 0)
			return -1;
		*ioFill = pcmBase;
		*ioBytes = 0;
	}
	return 0;
}

int32_t VoiceAacEncoder::Flush(void *encoder, uint8_t *out, int32_t *ioSize)
{
	if (out == NULL || ioSize == NULL)
		return -4;
	return SceAacencInternal_30D75275(encoder, out, ioSize, 0);
}

int32_t VoiceAacEncoder::DestroyEncoder(void *encoder, void *work)
{
	if (encoder != NULL)
		SceAacencInternal_B3004C1B(encoder);
	if (work != NULL)
		VoiceHeapFree(work);
	return 0;
}

int32_t VoiceAacEncoder::Start(const char *path, VoiceMp4File *file)
{
	m_error = VOICE_MSG_ERROR_INTERNAL;
	if (path == NULL || sce_paf_strlen(path) > 0x104 || sce_paf_strlen(path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;
	if (AllocBuffers() < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	if (sceSysmoduleLoadModule(SCE_SYSMODULE_AACENC) < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	m_eventFlag = sceKernelCreateEventFlag("SceVoiceFileOutEvf", SCE_KERNEL_EVF_ATTR_MULTI, 0,
					       NULL);
	if (m_eventFlag < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	m_error = VoiceFileThread::Start(path, file);
	return m_error;
}

int32_t VoiceAacEncoder::Stop()
{
	FinishEncoding();
	if (m_eventFlag >= 0) {
		sceKernelDeleteEventFlag(m_eventFlag);
		m_eventFlag = -1;
	}
	if (sceSysmoduleIsLoaded(SCE_SYSMODULE_AACENC) == 0) {
		int32_t ret = sceSysmoduleUnloadModule(SCE_SYSMODULE_AACENC);

		if (ret < 0)
			return ret;
	}
	return 0;
}

VoiceFileThread::VoiceFileThread()
{
	m_error = 0;
	m_threadStack = NULL;
	m_thread = -1;
}

int32_t VoiceFileThread::Start(const char *path, VoiceMp4File *file)
{
	sce_paf_memset(m_path, 0, sizeof(m_path));
	if (path == NULL || sce_paf_strlen(path) > 0x104 || sce_paf_strlen(path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;
	sce_paf_strncpy(m_path, path, 0x104);
	m_file = file;
	if (m_thread != -1)
		return VOICE_MSG_ERROR_INTERNAL;
	m_threadStack = VoiceHeapAlloc(FILE_THREAD_STACK);
	if (m_threadStack == NULL)
		return VOICE_MSG_ERROR_INTERNAL;
	m_thread = sceKernelCreateThread("SceVoiceMsgFileTaskThr", ThreadEntry,
					 VOICE_MSG_THREAD_PRIORITY, 0x1000, 0, 0, NULL);

	VoiceFileThread *self = this;

	if (sceKernelStartThread(m_thread, sizeof(self), &self) != 0) {
		sceKernelDeleteThread(m_thread);
		m_thread = -1;
		return VOICE_MSG_ERROR_INTERNAL;
	}
	return 0;
}

int32_t VoiceFileThread::Stop()
{
	if (m_thread != -1) {
		int32_t status = 0;

		sceKernelWaitThreadEnd(m_thread, &status, NULL);
		sceKernelDeleteThread(m_thread);
		m_thread = -1;
		VoiceHeapFree(m_threadStack);
		m_threadStack = NULL;
	}
	return 0;
}

SceInt32 VoiceFileThread::RunOnThreadStack(void *arg)
{
	if (arg != NULL)
		(*static_cast<VoiceFileThread **>(arg))->Run();
	return 0;
}

SceInt32 VoiceFileThread::ThreadEntry(SceSize argSize, void *argp)
{
	if (argp != NULL) {
		VoiceFileThread *self = *static_cast<VoiceFileThread **>(argp);

		sceKernelCallWithChangeStack(self->m_threadStack, FILE_THREAD_STACK,
					     RunOnThreadStack, &self);
	}
	return 0;
}

} /* namespace mail */
