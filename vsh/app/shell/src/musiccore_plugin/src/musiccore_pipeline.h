/*
 * musiccore_pipeline.h: MusicCore stage interfaces, worker thread bases,
 * Pipe, BufRefPipe, and Audio Interface (AIF)
 * (3.650.011-CEX: 0x81206E14..0x81207E74, 0x81208C34..0x81209B60).
 */
#ifndef MUSICCORE_PIPELINE_H
#define MUSICCORE_PIPELINE_H

#include <stdint.h>
#include <scetypes.h>
#include "musiccore_sema.h"
#include "musiccore_evflag.h"

class MusicCoreParserBase;
struct MusicCoreDecoderBase;

struct MusicCorePipeChunk {
	void *data;		/* +0x00 */
	int capacity;		/* +0x04 */
	int dataSize;		/* +0x08 */
	float ptsMs;		/* +0x0C */
	float durationMs;	/* +0x10 */
	int sampleRate;		/* +0x14 */
	int bitRate;		/* +0x18 */
	int flags;		/* +0x1C */
	uint8_t eos;		/* +0x20 */
	int readCtx;		/* +0x24 */
	uint16_t trimFront;	/* +0x28 */
	uint16_t trimBack;	/* +0x2A */
	uint32_t codecMeta[5];	/* +0x2C..+0x3F */
	uint8_t channels;	/* +0x40 */
	uint32_t sampleStart;	/* +0x44 */
	uint32_t sampleEnd;	/* +0x48 (total 0x4C) */
};

/* vtable 0x81534668 (3 slots) */
class MusicCoreEventListener {
public:
	virtual ~MusicCoreEventListener();
	virtual void OnThreadEvent(int event, void *sender, int err) = 0;
};

/* vtable 0x815347AC (3 slots) */
class MusicCorePosListener {
public:
	virtual ~MusicCorePosListener();
	virtual void OnPositionUpdate(int posMs) = 0;
};

/* vtable 0x8153477C (4 slots) */
class MusicCorePipeConsumer {
public:
	virtual ~MusicCorePipeConsumer();
	virtual int OnPipeInputReady() = 0;
	virtual int OnPipeInputWait() = 0;
};

/* vtable 0x81534794 (4 slots) */
class MusicCorePipeProducer {
public:
	virtual ~MusicCorePipeProducer();
	virtual int OnPipeOutputReady(int arg) = 0;
	virtual int OnPipeOutputWait() = 0;
};

/* vtable 0x81534588 (6 slots) */
class MusicCoreStageInterface {
public:
	virtual ~MusicCoreStageInterface();
	virtual void SetListener(MusicCoreEventListener *listener) = 0;
	virtual bool IsValid() = 0;
	virtual int Start() = 0;
	virtual int Stop() = 0;
};

/* vtable 0x81534740 (13 slots) */
class MusicCorePipeBase {
public:
	virtual ~MusicCorePipeBase();
	virtual void SetPosListener(MusicCorePosListener *listener) = 0;
	virtual bool IsValid() = 0;
	virtual int GetLastPos() = 0;
	virtual void SetLastPos(int posMs) = 0;
	virtual void Reset() = 0;
	virtual bool HasData() = 0;
	virtual bool HasPending() = 0;
	virtual int AcquireWrite(MusicCorePipeChunk **outChunk) = 0;
	virtual int CommitWrite(MusicCorePipeChunk *chunk) = 0;
	virtual int AcquireRead(MusicCorePipeChunk **outChunk) = 0;
	virtual int CommitRead(MusicCorePipeChunk *chunk) = 0;
};

/* vtable 0x81534564 (7 slots), size 0x28 */
class MusicCoreThreadBase : public MusicCoreStageInterface {
public:
	MusicCoreThreadBase(int threadKind, const char *name);
	virtual ~MusicCoreThreadBase();
	virtual void SetListener(MusicCoreEventListener *listener);
	virtual bool IsValid() = 0;
	virtual int Start();
	virtual int Stop();
	virtual int RunLoop() = 0;

	bool IsThreadReady();
	bool IsRunning();

protected:
	void ThreadMain();
	static int ThreadEntry(uint32_t args, void *argp);

	MusicCoreEventListener *m_listener;	/* +0x04 */
	MusicCoreEventFlag m_evf;		/* +0x08..+0x0F */
	MusicCoreSema m_sema;			/* +0x10..+0x17 */
	SceUID m_threadId;			/* +0x18 */
	int m_threadState;			/* +0x1C */
	MusicCoreThreadBase **m_threadArg;	/* +0x20 */
	uint8_t m_useThreadMgr;			/* +0x24 */
};

/* vtable 0x815345A8 + -4 (0x815345DC) + -8 (0x815345F4), size 0x38 */
class MusicCoreFilterThreadBase : public MusicCorePipeProducer,
				  public MusicCorePipeConsumer,
				  public MusicCoreThreadBase {
public:
	MusicCoreFilterThreadBase(int threadKind, const char *name);
	virtual ~MusicCoreFilterThreadBase();
	virtual int OnPipeOutputReady(int arg);
	virtual int OnPipeOutputWait();
	virtual int OnPipeInputReady();
	virtual int OnPipeInputWait();
	virtual int OnPipeOutputEvent(int arg) = 0;
	virtual int RunLoop();
	virtual int OnStart() = 0;
	virtual int OnStop() = 0;
	virtual int OnProcess(MusicCorePipeChunk *inChunk,
			      MusicCorePipeChunk *outChunk) = 0;

	void SetInputPipe(MusicCorePipeBase *pipe);
	void SetOutputPipe(MusicCorePipeBase *pipe);

protected:
	MusicCorePipeBase *m_inPipe;		/* +0x30 */
	MusicCorePipeBase *m_outPipe;		/* +0x34 */
};

/* vtable 0x81534618 + -4 (0x81534644), size 0x30 */
class MusicCoreSourceThreadBase : public MusicCorePipeProducer,
				  public MusicCoreThreadBase {
public:
	MusicCoreSourceThreadBase(int threadKind, const char *name);
	virtual ~MusicCoreSourceThreadBase();
	virtual int OnPipeOutputReady(int arg);
	virtual int OnPipeOutputWait();
	virtual int OnPipeOutputEvent(int arg) = 0;
	virtual int RunLoop();
	virtual int OnStart() = 0;
	virtual int OnStop() = 0;
	virtual int OnProcess(MusicCorePipeChunk *outChunk) = 0;

	void SetOutputPipe(MusicCorePipeBase *pipe);

protected:
	MusicCorePipeBase *m_outPipe;		/* +0x2C */
};

/* vtable 0x8153467C + -4 (0x815346E0), size 0x30 */
class MusicCoreParserThreadBase : public MusicCoreSourceThreadBase {
public:
	MusicCoreParserThreadBase(int threadKind, const char *name);
	virtual ~MusicCoreParserThreadBase();
	virtual int LookupCachedParser(const char *path,
				       MusicCoreParserBase **outParser) = 0; /* slot 9 (+0x24) */
	virtual int SetParser(MusicCoreParserBase *parser) = 0;		/* slot 10 (+0x28) */
	virtual int SetNextParser(MusicCoreParserBase *parser) = 0;	/* slot 11 (+0x2C) */
	virtual bool HasNextParser() = 0;				/* slot 12 (+0x30) */
	virtual const void *GetConfig(uint32_t *outSize) = 0;		/* slot 13 (+0x34) */
	virtual void SetSpeed(int speed) = 0;				/* slot 14 (+0x38) */
	virtual int SetStartMs(int startMs) = 0;			/* slot 15 (+0x3C) */
	virtual int SetEndMs(int endMs) = 0;				/* slot 16 (+0x40) */
	virtual int GetDurationMs() = 0;				/* slot 17 (+0x44) */
	virtual int SeekMs(int posMs) = 0;				/* slot 18 (+0x48) */
	virtual int ResetPosition() = 0;				/* slot 19 (+0x4C) */
	virtual int GetSpeed() = 0;					/* slot 20 (+0x50) */
	virtual int GetStartMs() = 0;					/* slot 21 (+0x54) */
	virtual int GetEndMs() = 0;					/* slot 22 (+0x58) */
};

/* vtable 0x815349E8 + -4 (0x81534A20) + -8 (0x81534A38), size 0x38 */
class MusicCoreDecoderThreadBase : public MusicCoreFilterThreadBase {
public:
	MusicCoreDecoderThreadBase(int threadKind, const char *name);
	virtual ~MusicCoreDecoderThreadBase();
	virtual int SetConfig(const void *cfg, uint32_t size) = 0;	/* slot 11 (+0x2C) */
};

/* vtable 0x81534704 (13 slots), size 0x34 */
class MusicCorePipe : public MusicCorePipeBase {
public:
	MusicCorePipe(int chunkSize, int chunkCount,
		      MusicCorePipeProducer *producer,
		      MusicCorePipeConsumer *consumer);
	virtual ~MusicCorePipe();
	virtual void SetPosListener(MusicCorePosListener *listener);
	virtual bool IsValid();
	virtual int GetLastPos();
	virtual void SetLastPos(int posMs);
	virtual void Reset();
	virtual bool HasData();
	virtual bool HasPending();
	virtual int AcquireWrite(MusicCorePipeChunk **outChunk);
	virtual int CommitWrite(MusicCorePipeChunk *chunk);
	virtual int AcquireRead(MusicCorePipeChunk **outChunk);
	virtual int CommitRead(MusicCorePipeChunk *chunk);

private:
	int m_chunkSize;			/* +0x04 */
	int m_chunkCount;			/* +0x08 */
	void *m_backingBuf;			/* +0x0C */
	MusicCorePipeChunk *m_chunks;		/* +0x10 */
	int m_readIdx;				/* +0x14 */
	int m_writeIdx;				/* +0x18 */
	MusicCorePipeProducer *m_producer;	/* +0x1C */
	MusicCorePipeConsumer *m_consumer;	/* +0x20 */
	MusicCorePosListener *m_posListener;	/* +0x24 */
	int m_lastPos;				/* +0x28 */
	MusicCoreSema m_sema;			/* +0x2C..+0x33 */
};

/* vtable 0x815349AC (13 slots), size 0x2C */
class MusicCoreBufRefPipe : public MusicCorePipeBase {
public:
	MusicCoreBufRefPipe(int chunkCount,
			    MusicCorePipeProducer *producer,
			    MusicCorePipeConsumer *consumer);
	virtual ~MusicCoreBufRefPipe();
	virtual void SetPosListener(MusicCorePosListener *listener);
	virtual bool IsValid();
	virtual int GetLastPos();
	virtual void SetLastPos(int posMs);
	virtual void Reset();
	virtual bool HasData();
	virtual bool HasPending();
	virtual int AcquireWrite(MusicCorePipeChunk **outChunk);
	virtual int CommitWrite(MusicCorePipeChunk *chunk);
	virtual int AcquireRead(MusicCorePipeChunk **outChunk);
	virtual int CommitRead(MusicCorePipeChunk *chunk);

private:
	int m_chunkCount;			/* +0x04 */
	MusicCorePipeChunk *m_chunks;		/* +0x08 */
	int m_readIdx;				/* +0x0C */
	int m_writeIdx;				/* +0x10 */
	MusicCorePipeProducer *m_producer;	/* +0x14 */
	MusicCorePipeConsumer *m_consumer;	/* +0x18 */
	MusicCorePosListener *m_posListener;	/* +0x1C */
	int m_lastPos;				/* +0x20 */
	MusicCoreSema m_sema;			/* +0x24..+0x2B */
};

typedef int (*MusicCoreAifStartCb)(void *userArg);
typedef int (*MusicCoreAifStopCb)(void *userArg);
typedef int (*MusicCoreAifPushCb)(void *userArg, int ptsMs, int channels,
				  int sampleRate, int dataSize, void *data,
				  int (*doneCb)(void *buf));
typedef void (*MusicCoreAifFlushCb)(void *userArg);

/* vtable 0x81534928 + -4 (0x81534970), size 0x5C */
class MusicCoreAIF : public MusicCoreStageInterface,
		     public MusicCorePipeBase {
public:
	MusicCoreAIF(int chunkSize, int chunkCount,
		     MusicCorePipeProducer *producer,
		     MusicCoreAifStartCb cbStart,
		     MusicCoreAifStopCb cbStop,
		     MusicCoreAifPushCb cbPush,
		     MusicCoreAifFlushCb cbFlush,
		     void *cbUserArg);
	virtual ~MusicCoreAIF();
	virtual void SetListener(MusicCoreEventListener *listener);
	virtual bool IsValid();
	virtual int Start();
	virtual int Stop();
	virtual void SetPosListener(MusicCorePosListener *listener);
	virtual int GetLastPos();
	virtual void SetLastPos(int posMs);
	virtual void Reset();
	virtual bool HasData();
	virtual bool HasPending();
	virtual int AcquireWrite(MusicCorePipeChunk **outChunk);
	virtual int CommitWrite(MusicCorePipeChunk *chunk);
	virtual int AcquireRead(MusicCorePipeChunk **outChunk);
	virtual int CommitRead(MusicCorePipeChunk *chunk);

	int OnAudioOutputDone(void *buf);
	static int AudioOutputCallback(void *buf);

private:
	MusicCoreEventListener *m_eventListener;/* +0x08 */
	int m_chunkSize;			/* +0x0C */
	int m_chunkCount;			/* +0x10 */
	void *m_backingBuf;			/* +0x14 */
	MusicCorePipeChunk *m_chunks;		/* +0x18 */
	void *m_silenceBuf;			/* +0x1C */
	int m_readIdx;				/* +0x20 */
	int m_writeIdx;				/* +0x24 */
	int m_submittedData;			/* +0x28 */
	int m_submittedSilence;			/* +0x2C */
	MusicCorePipeProducer *m_producer;	/* +0x30 */
	MusicCorePipeConsumer *m_consumer;	/* +0x34 */
	MusicCorePosListener *m_posListener;	/* +0x38 */
	int m_lastPos;				/* +0x3C */
	SceUID m_mutexId;			/* +0x40 */
	uint8_t m_started;			/* +0x44 */
	MusicCoreAifStartCb m_cbStart;		/* +0x48 */
	MusicCoreAifStopCb m_cbStop;		/* +0x4C */
	MusicCoreAifPushCb m_cbPush;		/* +0x50 */
	MusicCoreAifFlushCb m_cbFlush;		/* +0x54 */
	void *m_cbUserArg;			/* +0x58 */
};

MusicCorePipe *musicCoreCreatePipe(int chunkSize, int chunkCount,
				   MusicCorePipeProducer *producer,
				   MusicCorePipeConsumer *consumer);
MusicCoreBufRefPipe *musicCoreCreateBufRefPipe(int chunkCount,
					       MusicCorePipeProducer *producer,
					       MusicCorePipeConsumer *consumer);
MusicCoreAIF *musicCoreCreateAif(int chunkSize, int chunkCount,
				 MusicCorePipeProducer *producer,
				 void *cbStart, void *cbStop,
				 void *cbPush, void *cbFlush, void *cbUserArg);
MusicCoreDecoderBase *musicCoreCreateDecoderMgr(MusicCoreParserThreadBase *parserThread,
						MusicCorePipeBase *parserPipe,
						MusicCoreDecoderThreadBase *decoderThread,
						MusicCoreAIF *aif);

#endif /* MUSICCORE_PIPELINE_H */
