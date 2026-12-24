/*
 * SceVoiceMsg voice message engine (0x810C04EE..0x810C3F24): records voice
 * messages as AAC-in-3GPP files (SceAudioIn -> SceAacencInternal -> Ff4 writer)
 * and plays them back (SceLibFflMp4 reader -> SceAudiocodec -> SceAudioOut).
 * One controller thread ("SceVoiceMsgTaskThr") runs one task at a time; the
 * tasks and their buffers live on the "SceVoiceMsgHeap" heap.
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_MANAGER_VOICE_MSG_ENGINE_H
#define VSH_APP_MAIL_MAILCLIENTS_MANAGER_VOICE_MSG_ENGINE_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <std/list>
#include <allocator/heap_allocator.h>
#include "sys/internal/usermode/src/libSceMp4Rec/ff4_api.h"
#include "vsh/app/common/src/libFflMp4/fflmp4.h"

PAF_LIST_INLINE_DTOR(void *)

extern "C" {
/* SceAudiocodec (vs0:sys/external/audiocodec.suprx), exported by NID only */
int SceAudiocodec_E2AF3A54(void *ctrl, int codecType);
int SceAudiocodec_1F9A3722(void *ctrl, int codecType);
int SceAudiocodec_E827E04F(void *ctrl, int codecType);

/* SceAacencInternal (libnaac), exported by NID only */
int32_t SceAacencInternal_118F588C(void);
int32_t SceAacencInternal_71BDD121(void **handleOut, void *workBuffer);
int32_t SceAacencInternal_B3004C1B(void *handle);
int32_t SceAacencInternal_C867CE87(void *handle, const void *param);
int32_t SceAacencInternal_B8BEEDE6(void *handle, const void *pcmIn, int32_t inputBytes,
				   uint8_t *out, int32_t *outBytes, int32_t maxOut);
int32_t SceAacencInternal_30D75275(void *handle, uint8_t *out, int32_t *outBytes, int32_t maxOut);
}

namespace mail {

/* engine results */
enum {
	VOICE_MSG_ERROR_IO		= (int32_t)0x80689500,	/* file I/O failed / nothing running */
	VOICE_MSG_ERROR_CANCELED	= (int32_t)0x80689501,
	VOICE_MSG_ERROR_BUSY		= (int32_t)0x80689502,	/* a task is running / level read */
	VOICE_MSG_ERROR_BAD_TASK_TYPE	= (int32_t)0x80689503,
	VOICE_MSG_ERROR_INVALID_ARG	= (int32_t)0x80689504,
	VOICE_MSG_ERROR_NO_MICROPHONE	= (int32_t)0x80689505,
	VOICE_MSG_ERROR_MIC_DISABLED	= (int32_t)0x80689506,	/* shown as MAIL_ERROR_MICROPHONE_DISABLED */
	VOICE_MSG_ERROR_MIC_MUTED	= (int32_t)0x80689507,
	VOICE_MSG_ERROR_INTERNAL	= (int32_t)0x80689508
};

/* the controller and file threads' priority */
enum { VOICE_MSG_THREAD_PRIORITY = 0x100000E7 };

/* VoiceTask::m_taskType, VoiceEngineSetCallback()'s type */
enum {
	VOICE_TASK_RECORD	= 0,
	VOICE_TASK_PLAY		= 1
};

/* the voice heap: tasks, PCM buffers, codec memory, file thread stacks */
void *VoiceHeapAlloc(size_t size);
void *VoiceHeapAllocAligned(size_t alignment, size_t size);
void VoiceHeapFree(void *ptr);
/* the same with sce_paf_malloc, under the heap lock */
void *VoiceSysAlloc(size_t size);
void VoiceSysFree(void *ptr);
int32_t VoiceSleep(SceUInt32 usec);

/* vtable 0x811431EC */
class VoiceLock {
public:
	virtual int32_t Lock(SceUInt32 *timeout) = 0;
	virtual int32_t TryLock() = 0;
	virtual int32_t Unlock() = 0;
	virtual ~VoiceLock()
	{
	}
};

/* vtable 0x81143208 */
class VoiceSemaLock : public VoiceLock {
public:
	VoiceSemaLock() : m_sema(-1)
	{
	}

	virtual int32_t Lock(SceUInt32 *timeout)
	{
		return sceKernelWaitSema(m_sema, 1, timeout);
	}

	virtual int32_t TryLock()
	{
		return sceKernelPollSema(m_sema, 1);
	}

	virtual int32_t Unlock()
	{
		return sceKernelSignalSema(m_sema, 1);
	}

	virtual ~VoiceSemaLock()
	{
		Delete();
	}

	void Create(const char *name)
	{
		m_sema = sceKernelCreateSema(name, 0, 1, 1, NULL);
		if (m_sema < 0)
			m_sema = -1;
	}

	void Delete()
	{
		if (m_sema != -1) {
			sceKernelDeleteSema(m_sema);
			m_sema = -1;
		}
	}

	SceUID m_sema;				/* +0x04 */
};

/* holds a lock for its scope */
class VoiceScopedLock {
public:
	explicit VoiceScopedLock(VoiceLock &lock) : m_lock(lock)
	{
		m_lock.Lock(NULL);
	}

	~VoiceScopedLock()
	{
		m_lock.Unlock();
	}

private:
	VoiceLock &m_lock;
};

/* one decoded PCM block handed from the decoder to the player (0x1004) */
struct VoicePcmBuffer {
	int32_t size;				/* bytes of samples */
	int16_t samples[2048];
};

/* mono sample FIFO; PopStereo() doubles each sample into both channels */
struct VoiceRingBuffer {
	enum { CAPACITY = 341 };

	void Reset();
	int32_t Push(const int16_t *src, int32_t count);
	int32_t PopStereo(int16_t *dst, int32_t count);

	int16_t m_samples[854];			/* +0x000 (CAPACITY used) */
	int32_t m_writeIndex;			/* +0x6AC */
	int32_t m_readIndex;			/* +0x6B0 */
	int32_t m_count;			/* +0x6B4 */
	int16_t m_unusedLevel[3];		/* +0x6B8 only cleared by Reset() */
	int32_t m_unusedTotal;			/* +0x6C0 only cleared by Reset() */
};

/* the 3GPP file of one task, read with SceLibFflMp4 or written with Ff4 */
class VoiceMp4File {
public:
	enum {
		MODE_WRITE	= 0,
		MODE_READ	= 1
	};

	VoiceMp4File();
	~VoiceMp4File();

	int32_t Open(const char *path, int32_t mode, bool systemAlloc);
	int32_t Close();
	int32_t GetSampleRate() const;
	int32_t ReadSample(uint64_t time, uint32_t *outDuration, void *buf, uint32_t *outSize);
	int32_t WriteSample(uint64_t size, const void *data);
	int32_t Finalize();
	int32_t GetDurationMs() const;
	int32_t GetChannelCount() const;

	static void InitializeLibrary();
	static void FinalizeLibrary();

private:
	int32_t FindTracks(FflMp4File *file, uint32_t *outVideoTrack, uint32_t *outAudioTrack);
	int32_t ReadMovieInfo();
	int32_t WriteHeader();

	int32_t m_mode;				/* +0x00 */
	SceUID m_fd;				/* +0x04 */
	Ff4Callbacks m_callbacks;		/* +0x08 */
	Ff4Session m_session;			/* +0x40 */
	FflMp4File *m_reader;			/* +0x44 */
	uint32_t m_readerBoxes;			/* +0x48 */
	Ff4Writer m_writer;			/* +0x4C */
	uint64_t m_fileOffset;			/* +0x50 */
	uint64_t m_unusedPosition[2];		/* +0x58 only cleared by Open() */
	uint32_t m_sampleDescIndex;		/* +0x68 */
	uint64_t m_writePos;			/* +0x70 */
	uint64_t m_mdatOffset;			/* +0x78 */
	uint64_t m_mdatHeaderSize;		/* +0x80 */
	uint32_t m_audioTrack;			/* +0x88 */
	uint32_t m_videoTrack;			/* +0x8C */
	int32_t m_sampleRate;			/* +0x90 */
	int32_t m_durationMs;			/* +0x94 */
	int32_t m_channelCount;			/* +0x98 */
};

/* vtable 0x81143224 */
class VoiceTask {
public:
	static void *operator new(size_t size)
	{
		return VoiceHeapAlloc(size);
	}

	static void operator delete(void *ptr)
	{
		VoiceHeapFree(ptr);
	}

	VoiceTask()
	{
		m_positionLock.Create("SceVoiceTaskTimeSyncSema");
		m_bufferIndex = 0;
		m_unusedCounter = 0;
		m_paused = false;
		m_stopRequested = false;
		m_cancelRequested = false;
	}

	virtual ~VoiceTask()
	{
	}

	virtual int32_t Prepare() = 0;
	virtual int32_t Run() = 0;
	virtual int32_t Close() = 0;
	virtual void Cancel()
	{
	}
	virtual void Stop()
	{
	}
	virtual bool TogglePause()
	{
		m_paused = !m_paused;
		return m_paused;
	}

	float GetPosition()
	{
		VoiceScopedLock lock(m_positionLock);

		return m_position;
	}

	void UpdatePosition(float position)
	{
		VoiceScopedLock lock(m_positionLock);

		m_position = position;
		if (m_position > (float)m_file.GetDurationMs() / 1000.0f)
			m_position = (float)m_file.GetDurationMs() / 1000.0f;
	}

	float m_position;			/* +0x004 seconds */
	VoiceSemaLock m_positionLock;		/* +0x008 */
	VoiceMp4File m_file;			/* +0x010 */
	char m_path[0x105];			/* +0x0B0 */
	bool m_cancelRequested;			/* +0x1B5 */
	bool m_paused;				/* +0x1B6 */
	int32_t m_taskType;			/* +0x1B8 */
	bool m_stopRequested;			/* +0x1BC */
	int32_t m_bufferIndex;			/* +0x1C0 */
	int32_t m_unusedCounter;		/* +0x1C4 only cleared by the ctor */
};

/* vtable 0x81143268, 0x910 bytes */
class VoicePlayTask : public VoiceTask {
public:
	enum {
		BUFFER_COUNT	= 25,
		QUEUE_MAX	= 24
	};

	explicit VoicePlayTask(const char *path);

	virtual int32_t Prepare();
	virtual int32_t Run();
	virtual int32_t Close();
	virtual void Cancel();
	virtual void Stop();
	virtual bool TogglePause();

	int16_t *CurrentBuffer() const
	{
		int32_t index = m_bufferIndex;

		if (index < BUFFER_COUNT && index >= 0)
			return m_buffers[index]->samples;
		return NULL;
	}

	int16_t *SubmitBuffer(int32_t size);

private:
	int32_t OutputFrame(int32_t port, int16_t *samples, float frameSeconds);
	int32_t PreparePlayback();
	int32_t ClosePlayback();
	int32_t OutputBuffer(VoicePcmBuffer *buffer, int32_t sampleRate, bool isStereo,
			     int32_t port);
	int32_t OpenOutPort(int32_t sampleRate);
	int32_t ReleaseOutPort(int32_t port);

	SceUID m_eventFlag;			/* +0x1C8 */
	int32_t m_framesOutput;			/* +0x1CC */
	VoicePcmBuffer *m_buffers[BUFFER_COUNT];	/* +0x1D0 */
	VoiceSemaLock m_queueLock;		/* +0x234 */
	VoiceRingBuffer m_ring;			/* +0x23C */
	paf::list<VoicePcmBuffer *> m_queue;	/* +0x900 */
};

class VoiceAacEncoder;

/* vtable 0x81143290, 0x1D0 bytes */
class VoiceRecordTask : public VoiceTask {
public:
	enum {
		FRAME_END	= 937		/* 15 s of 16 ms frames */
	};

	explicit VoiceRecordTask(const char *path);

	virtual int32_t Prepare();
	virtual int32_t Run();
	virtual int32_t Close();
	virtual void Cancel()
	{
		m_cancelRequested = true;
	}
	virtual void Stop()
	{
		m_stopRequested = true;
	}

private:
	int32_t PrepareRecording();
	int32_t CloseRecording();
	int32_t StartEncoder(VoiceAacEncoder *encoder);
	void *SubmitCaptured(int32_t frame, void *buf, VoiceAacEncoder *encoder, int32_t *outError);
	int32_t OpenInPort();
	int32_t ReleaseInPort(int32_t port);
	int32_t GetFirstFrame();

	int32_t m_result;			/* +0x1C8 */
};

/* vtable 0x811432F8: a task half that runs on its own "SceVoiceMsgFileTaskThr" */
class VoiceFileThread {
public:
	VoiceFileThread();
	virtual ~VoiceFileThread()
	{
	}

	virtual int32_t Start(const char *path, VoiceMp4File *file);
	virtual int32_t Run()
	{
		return 0;
	}
	virtual int32_t Stop();

	static SceInt32 RunOnThreadStack(void *arg);
	static SceInt32 ThreadEntry(SceSize argSize, void *argp);

	char m_path[0x105];			/* +0x004 */
	SceUID m_thread;			/* +0x10C */
	void *m_threadStack;			/* +0x110 */
	VoiceRingBuffer m_ring;			/* +0x114 */
	int32_t m_error;			/* +0x7D8 */
	VoiceMp4File *m_file;			/* +0x7DC */
};

/* SceAudiocodec control block for AAC (0x60) */
struct VoiceAacCodecCtrl {
	int32_t error;				/* +0x00 */
	void *workBuf;				/* +0x04 */
	uint32_t workSize;			/* +0x08 */
	uint32_t workAttr;			/* +0x0C */
	const void *inBuf;			/* +0x10 */
	uint32_t inSize;			/* +0x14 */
	int16_t *outBuf;			/* +0x18 */
	int32_t outSize;			/* +0x1C */
	uint8_t isAdts;				/* +0x20 */
	int32_t channels;			/* +0x24 */
	int32_t sampleRate;			/* +0x28 */
	uint8_t isSbr;				/* +0x2C */
	uint8_t infoTail[0x33];			/* +0x2D */
};

/* vtable 0x811432C0: decodes the file's AAC frames into the player's buffers */
class VoiceAacDecoder : public VoiceFileThread {
public:
	enum { CODEC_TYPE_AAC = 0x1003 };

	explicit VoiceAacDecoder(VoicePlayTask *owner);

	virtual int32_t Start(const char *path, VoiceMp4File *file);
	virtual int32_t Run();
	virtual int32_t Stop();

	int32_t BeginDecode(const char *path, VoiceMp4File *file);
	int32_t StopThread();
	int32_t InitCodec();
	int32_t Decode(const void *in, uint32_t inSize, int16_t *out, int32_t outCapacity);

	bool m_threadDone;			/* +0x7E0 */
	bool m_quit;				/* +0x7E1 */
	VoicePlayTask *m_owner;			/* +0x7E4 */
	VoiceAacCodecCtrl m_codec;		/* +0x7E8 */
};

/* the SceAacencInternal encoder parameters (0x80) */
struct VoiceAacEncodeParam {
	int32_t numChannels;
	int32_t sampleRate;
	int32_t bitRate;
	float bandwidth;
	int32_t headerType;
	uint32_t useTns;
	uint32_t useMs;
	uint32_t useLowpass;
	const int32_t *channelMap;
	const int32_t *channelLimit;
	const char *comment;
	int32_t copyrightIdPresent;
	uint8_t copyrightId[12];
	uint32_t originalCopy;
	uint32_t home;
	int32_t dualMono;
	uint32_t mixdownPresent;
	uint32_t mixdownIndex;
	uint32_t pseudoSurroundEnable;
	int32_t quality;
	uint32_t paramTail[10];
};

/* vtable 0x811432DC: encodes the captured PCM blocks and writes the samples */
class VoiceAacEncoder : public VoiceFileThread {
public:
	enum {
		BUFFER_COUNT	= 32,
		QUEUE_MAX	= 31
	};

	VoiceAacEncoder();
	virtual ~VoiceAacEncoder();

	virtual int32_t Start(const char *path, VoiceMp4File *file);
	virtual int32_t Run();
	virtual int32_t Stop();

	void *CurrentBuffer() const
	{
		int32_t index = m_bufIndex;

		if (index < BUFFER_COUNT && index >= 0)
			return m_buffers[index];
		return NULL;
	}

	void *Submit(void *buf);
	int32_t GetPending();

private:
	int32_t AllocBuffers();
	int32_t FinishEncoding();
	int32_t CheckMicrophone();
	void *CreateEncoder(void **outWork);
	int32_t EncodeAndWrite(void *encoder, int32_t inBytes, const void *pcm);
	int32_t EncodeBlock(void *encoder, int16_t *pcmBase, const int16_t *monoIn,
			    int16_t **ioFill, uint32_t *ioBytes);
	int32_t Flush(void *encoder, uint8_t *out, int32_t *ioSize);
	int32_t DestroyEncoder(void *encoder, void *work);

	paf::list<void *> m_queue;		/* +0x7E0 */
	SceUID m_eventFlag;			/* +0x7EC */
	void *m_buffers[BUFFER_COUNT];		/* +0x7F0 */
	VoiceSemaLock m_queueLock;		/* +0x870 */
	bool m_finishRequested;			/* +0x878 */
	int32_t m_bufIndex;			/* +0x87C */
};

typedef void (*VoiceMsgCallback)(int32_t result, int32_t taskType, int32_t positionMs);
typedef void (*VoiceMsgMimeCallback)(int32_t result, int32_t taskType, int32_t positionMs,
				     const char *mimeType);

/* the controller and its thread (0x34 bytes) */
class VoiceMsgController {
public:
	VoiceMsgController();
	~VoiceMsgController();

	int32_t Start(int32_t taskType, const char *path);
	int32_t ThreadMain();
	float GetPosition();
	int32_t ConsumeLevel();
	void RequestQuit();
	int32_t StartThread();
	int32_t StopThread();
	void SetLevel(int32_t peak);

	static SceInt32 ThreadEntry(SceSize argSize, void *argp);

	void SetCallbackEntry(int32_t taskType, VoiceMsgCallback func, int32_t kind)
	{
		VoiceScopedLock lock(m_cbLock);

		m_callbacks[taskType].func = func;
		m_callbacks[taskType].kind = kind;
	}

	void CancelTask()
	{
		VoiceScopedLock lock(m_taskLock);

		if (m_task != NULL)
			m_task->Cancel();
	}

	void StopTask()
	{
		VoiceScopedLock lock(m_taskLock);

		if (m_task != NULL)
			m_task->Stop();
	}

	struct Callback {
		VoiceMsgCallback func;
		int32_t kind;			/* 0: plain, 1: with the MIME type */
	};

	VoiceTask *m_task;			/* +0x00 */
	bool m_quit;				/* +0x04 */
	Callback m_callbacks[2];		/* +0x08 */
	VoiceSemaLock m_taskLock;		/* +0x18 */
	VoiceSemaLock m_cbLock;			/* +0x20 */
	int32_t m_level;			/* +0x28 */
	SceUID m_eventFlag;			/* +0x2C */
	SceUID m_thread;			/* +0x30 */
};

/* the engine's entry points (VoiceMessageManager) */
void VoiceEngineSetLevel(int32_t peak);
int32_t VoiceEngineStartPlay(const char *path);
int32_t VoiceEngineStartRecord(const char *path);
int32_t VoiceEngineGetDuration(const char *path);
int32_t VoiceEngineCancel();
int32_t VoiceEngineStop();
int32_t VoiceEngineSetCallback(VoiceMsgCallback cb, int32_t taskType);
int32_t VoiceEngineGetPosition();
int32_t VoiceEngineGetLevel();
int32_t VoiceEngineInitialize();
int32_t VoiceEngineFinalize();

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_MANAGER_VOICE_MSG_ENGINE_H */
