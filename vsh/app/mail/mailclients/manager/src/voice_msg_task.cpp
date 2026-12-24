/*
 * SceVoiceMsg engine: the play and record tasks (0x810C2110..0x810C2FC0).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <audioin.h>
#include <audioout.h>
#include <kernel/iofilemgr.h>
#include <kernel/threadmgr.h>
#include <std/string.h>
#include "manager/include/voice_msg_engine.h"

namespace mail {

enum {
	OUT_FRAME_SAMPLES	= 256,		/* stereo frames per sceAudioOutOutput() */
	IN_FRAME_SAMPLES	= 256,		/* mono samples per sceAudioInInput() */
	WAIT_TIMEOUT_USEC	= 16000,
	POLL_DELAY_USEC		= 5000,
	PRIME_BUFFER_COUNT	= 16
};

int32_t VoicePlayTask::OutputFrame(int32_t port, int16_t *samples, float frameSeconds)
{
	if (samples == NULL)
		return VOICE_MSG_ERROR_INTERNAL;

	int32_t peak = 0;

	for (int32_t i = 0; i < OUT_FRAME_SAMPLES * 2; i++) {
		if (peak < samples[i])
			peak = samples[i];
	}
	VoiceEngineSetLevel(peak);

	int32_t ret = sceAudioOutOutput(port, samples);

	m_framesOutput++;
	UpdatePosition(((float)m_framesOutput + 1.0f) * frameSeconds);
	return ret;
}

int32_t VoicePlayTask::PreparePlayback()
{
	if (sce_paf_strlen(m_path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;
	for (int32_t i = 0; i < BUFFER_COUNT; i++) {
		m_buffers[i] = static_cast<VoicePcmBuffer *>(VoiceHeapAlloc(sizeof(VoicePcmBuffer)));
		if (m_buffers[i] == NULL)
			return VOICE_MSG_ERROR_INTERNAL;
	}
	m_stopRequested = false;
	UpdatePosition(0.0f);
	return m_file.Open(m_path, VoiceMp4File::MODE_READ, false);
}

int32_t VoicePlayTask::ClosePlayback()
{
	m_file.Close();
	for (int32_t i = 0; i < BUFFER_COUNT; i++) {
		if (m_buffers[i] != NULL) {
			VoiceHeapFree(m_buffers[i]);
			m_buffers[i] = NULL;
		}
	}
	return 0;
}

VoicePlayTask::VoicePlayTask(const char *path)
{
	m_position = 0.0f;
	for (int32_t i = 0; i < BUFFER_COUNT; i++)
		m_buffers[i] = NULL;
	m_taskType = VOICE_TASK_PLAY;
	m_queueLock.Create("SceVoiceOutSema");
	sce_paf_memset(m_path, 0, sizeof(m_path));
	if (path == NULL || sce_paf_strlen(path) > 0x104)
		return;
	sce_paf_strncpy(m_path, path, 0x104);
	m_eventFlag = -1;
}

int32_t VoicePlayTask::Run()
{
	int32_t result = 0;
	int32_t sampleRate = m_file.GetSampleRate();
	VoiceAacDecoder decoder(this);
	bool isStereo = m_file.GetChannelCount() == 2;
	int32_t port = OpenOutPort(sampleRate);

	if (port < 0) {
		result = VOICE_MSG_ERROR_INTERNAL;
	} else {
		int volume[2];

		volume[0] = SCE_AUDIO_VOLUME_0DB;
		volume[1] = SCE_AUDIO_VOLUME_0DB;
		sceAudioOutSetVolume(port, SCE_AUDIO_VOLUME_FLAG_L_CH | SCE_AUDIO_VOLUME_FLAG_R_CH,
				     volume);
		if (decoder.Start(m_path, &m_file) < 0) {
			result = decoder.m_error;
		} else {
			bool priming = true;
			VoicePcmBuffer *buffer = NULL;

			m_framesOutput = 0;
			for (;;) {
				SceUInt32 timeout = WAIT_TIMEOUT_USEC;

				if (m_cancelRequested || m_stopRequested) {
					decoder.m_quit = true;
					if (m_cancelRequested)
						result = VOICE_MSG_ERROR_CANCELED;
					break;
				}
				if (decoder.m_error != 0)
					break;
				if (m_paused) {
					VoiceSleep(POLL_DELAY_USEC);
					continue;
				}
				if (buffer != NULL) {
					if (priming) {
						m_queueLock.Lock(NULL);
						if (m_queue.size() < QUEUE_MAX && !decoder.m_threadDone) {
							VoiceSleep(POLL_DELAY_USEC);
							buffer = NULL;
							m_queueLock.Unlock();
							continue;
						}
						priming = false;
						m_queueLock.Unlock();
					}

					int32_t ret = OutputBuffer(buffer, sampleRate, isStereo, port);

					if (ret < 0) {
						if (ret != VOICE_MSG_ERROR_CANCELED)
							result = VOICE_MSG_ERROR_INTERNAL;
						break;
					}
				} else if (decoder.m_threadDone) {
					m_queueLock.Lock(NULL);
					size_t queued = m_queue.size();

					m_queueLock.Unlock();
					if (queued == 0)
						break;
				} else {
					GetPosition();
				}

				m_queueLock.Lock(NULL);
				size_t queued = m_queue.size();

				if (buffer != NULL && queued != 0) {
					m_queue.pop_front();
					queued = m_queue.size();
				}
				buffer = NULL;
				if (queued != 0)
					buffer = m_queue.front();
				m_queueLock.Unlock();
				if (buffer == NULL)
					sceKernelWaitEventFlag(m_eventFlag, 1,
							       SCE_KERNEL_EVF_WAITMODE_CLEAR_ALL, NULL,
							       &timeout);
			}
		}
	}

	decoder.Stop();
	m_queueLock.Lock(NULL);
	while (m_queue.size() != 0)
		m_queue.pop_front();
	m_queueLock.Unlock();
	if (port >= 0) {
		sceAudioOutOutput(port, NULL);
		ReleaseOutPort(port);
	}
	if (result == 0) {
		result = decoder.m_error;
		if (result == 0 && !m_stopRequested)
			UpdatePosition((float)m_file.GetDurationMs() / 1000.0f);
	}
	return result;
}

void VoicePlayTask::Cancel()
{
	m_cancelRequested = true;
	sceKernelSetEventFlag(m_eventFlag, 1);
}

int16_t *VoicePlayTask::SubmitBuffer(int32_t size)
{
	if (m_cancelRequested || m_stopRequested) {
		sceKernelSetEventFlag(m_eventFlag, 1);
		return NULL;
	}
	if (size > 0) {
		m_buffers[m_bufferIndex]->size = size;
		for (;;) {
			m_queueLock.Lock(NULL);
			if (m_queue.size() < QUEUE_MAX)
				break;
			m_queueLock.Unlock();
			if (m_cancelRequested || m_stopRequested) {
				sceKernelSetEventFlag(m_eventFlag, 1);
				return NULL;
			}
			VoiceSleep(POLL_DELAY_USEC);
		}
		m_queue.push_back(m_buffers[m_bufferIndex]);
		m_queueLock.Unlock();
		m_bufferIndex++;
		if (m_bufferIndex >= BUFFER_COUNT)
			m_bufferIndex = 0;
	}
	sceKernelSetEventFlag(m_eventFlag, 1);
	return m_buffers[m_bufferIndex]->samples;
}

bool VoicePlayTask::TogglePause()
{
	m_paused = !m_paused;
	if (!m_paused) {
		sceKernelSetEventFlag(m_eventFlag, 1);
		return m_paused;
	}
	return m_paused;
}

void VoicePlayTask::Stop()
{
	m_stopRequested = true;
	sceKernelSetEventFlag(m_eventFlag, 1);
}

int32_t VoicePlayTask::OutputBuffer(VoicePcmBuffer *buffer, int32_t sampleRate, bool isStereo,
				    int32_t port)
{
	float frameSeconds = (float)OUT_FRAME_SAMPLES / 48000.0f;

	if (buffer == NULL)
		return VOICE_MSG_ERROR_INTERNAL;
	if (sampleRate == 16000)
		frameSeconds = (float)OUT_FRAME_SAMPLES / 16000.0f;
	else if (sampleRate == 8000)
		frameSeconds = (float)OUT_FRAME_SAMPLES / 8000.0f;

	int16_t *samples = buffer->samples;

	if (m_file.GetChannelCount() == 1) {
		int32_t remaining = buffer->size;

		while (remaining > 0) {
			m_ring.Push(samples, OUT_FRAME_SAMPLES);
			remaining -= OUT_FRAME_SAMPLES * 2;
			samples += OUT_FRAME_SAMPLES;
			for (;;) {
				int16_t frame[OUT_FRAME_SAMPLES * 2];

				if (m_cancelRequested)
					return VOICE_MSG_ERROR_CANCELED;
				sce_paf_memset(frame, 0, sizeof(frame));
				if (m_ring.PopStereo(frame, OUT_FRAME_SAMPLES) == 0)
					break;
				if (OutputFrame(port, frame, frameSeconds) < 0)
					return -1;
			}
		}
		return 0;
	}

	int32_t remaining = buffer->size;

	while (remaining > 0) {
		if (OutputFrame(port, samples, frameSeconds) < 0)
			return -1;
		remaining -= OUT_FRAME_SAMPLES * 4;
		samples += OUT_FRAME_SAMPLES * 2;
	}
	return 0;
}

int32_t VoicePlayTask::OpenOutPort(int32_t sampleRate)
{
	return sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_VOICE, OUT_FRAME_SAMPLES, sampleRate,
				   SCE_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
}

int32_t VoicePlayTask::ReleaseOutPort(int32_t port)
{
	return sceAudioOutReleasePort(port);
}

int32_t VoicePlayTask::Prepare()
{
	int32_t ret = PreparePlayback();

	if (ret < 0)
		return ret;
	m_eventFlag = sceKernelCreateEventFlag("SceVoiceOutEvf", SCE_KERNEL_EVF_ATTR_MULTI, 0, NULL);
	if (m_eventFlag < 0)
		return VOICE_MSG_ERROR_INTERNAL;
	return 0;
}

int32_t VoicePlayTask::Close()
{
	int32_t ret = ClosePlayback();

	if (m_eventFlag >= 0) {
		sceKernelDeleteEventFlag(m_eventFlag);
		m_eventFlag = -1;
	}
	return ret;
}

int32_t VoiceRecordTask::PrepareRecording()
{
	if (sce_paf_strlen(m_path) == 0)
		return VOICE_MSG_ERROR_INVALID_ARG;
	UpdatePosition(0.0f);
	m_stopRequested = false;
	return m_file.Open(m_path, VoiceMp4File::MODE_WRITE, false);
}

int32_t VoiceRecordTask::CloseRecording()
{
	m_file.Close();
	return 0;
}

int32_t VoiceRecordTask::StartEncoder(VoiceAacEncoder *encoder)
{
	if (encoder == NULL)
		return VOICE_MSG_ERROR_INTERNAL;

	int32_t ret = encoder->Start(m_path, &m_file);

	if (ret < 0)
		return encoder->m_error;

	void *buf = encoder->CurrentBuffer();

	if (buf == NULL)
		return VOICE_MSG_ERROR_INTERNAL;
	for (int32_t i = 0; i < PRIME_BUFFER_COUNT; i++) {
		buf = encoder->Submit(buf);
		if (buf == NULL) {
			if (encoder->m_error != 0)
				return encoder->m_error;
			return VOICE_MSG_ERROR_INTERNAL;
		}
	}
	while (encoder->GetPending() > 0)
		VoiceSleep(POLL_DELAY_USEC);
	return ret;
}

void *VoiceRecordTask::SubmitCaptured(int32_t frame, void *buf, VoiceAacEncoder *encoder,
				      int32_t *outError)
{
	if (buf == NULL || encoder == NULL || outError == NULL)
		return NULL;

	UpdatePosition((float)(frame + 1) / 62.5);
	for (;;) {
		if (m_cancelRequested || m_stopRequested) {
			if (m_cancelRequested)
				*outError = VOICE_MSG_ERROR_CANCELED;
			return NULL;
		}
		if (encoder->GetPending() < VoiceAacEncoder::QUEUE_MAX && !m_paused)
			break;
		VoiceSleep(POLL_DELAY_USEC);
	}
	if (m_cancelRequested)
		return NULL;
	return encoder->Submit(buf);
}

VoiceRecordTask::VoiceRecordTask(const char *path)
{
	m_position = 0.0f;
	m_taskType = VOICE_TASK_RECORD;
	sce_paf_memset(m_path, 0, sizeof(m_path));
	if (path == NULL || sce_paf_strlen(path) > 0x104)
		return;
	sce_paf_strncpy(m_path, path, 0x104);
}

int32_t VoiceRecordTask::Run()
{
	int32_t error = 0;
	VoiceAacEncoder encoder;
	int32_t frame = GetFirstFrame();
	int32_t ret = StartEncoder(&encoder);

	if (ret >= 0) {
		void *buf = encoder.CurrentBuffer();
		int32_t port = OpenInPort();

		if (port >= 0) {
			while (frame < FRAME_END) {
				if (sceAudioInInput(port, buf) < 0) {
					error = VOICE_MSG_ERROR_INTERNAL;
					break;
				}
				buf = SubmitCaptured(frame, buf, &encoder, &error);
				if (buf == NULL)
					break;
				frame++;
			}
			sceAudioInInput(port, NULL);
			ReleaseInPort(port);
		} else {
			error = VOICE_MSG_ERROR_INTERNAL;
		}
	} else {
		error = ret;
	}
	encoder.Stop();
	if (error == 0)
		error = encoder.m_error;
	m_result = error;
	return error;
}

int32_t VoiceRecordTask::OpenInPort()
{
	return sceAudioInOpenPort(SCE_AUDIO_IN_PORT_TYPE_VOICE, IN_FRAME_SAMPLES, 16000,
				  SCE_AUDIO_IN_PARAM_FORMAT_S16_MONO);
}

int32_t VoiceRecordTask::ReleaseInPort(int32_t port)
{
	return sceAudioInReleasePort(port);
}

int32_t VoiceRecordTask::GetFirstFrame()
{
	return 29;
}

int32_t VoiceRecordTask::Prepare()
{
	m_result = PrepareRecording();
	return m_result;
}

int32_t VoiceRecordTask::Close()
{
	int32_t ret = CloseRecording();

	if (m_result != 0 && sce_paf_strlen(m_path) != 0) {
		SceIoStat stat;

		if (sceIoGetstat(m_path, &stat) == 0)
			sceIoRemove(m_path);
	}
	return ret;
}

} /* namespace mail */
