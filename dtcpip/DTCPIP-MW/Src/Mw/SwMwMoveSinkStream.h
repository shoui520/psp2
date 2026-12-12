/*
 * The move sink's stream (SwMwMoveSinkStream.cpp): the transfer object the system
 * engine's 0x2806 openStream creates behind a move sink. It is laid out as the sink
 * stream (SwMwSinkStream.h): the sink at +4, the transfer object at +0xC, the window
 * at +0x14, the transfer bookkeeping at +0x4D8 and the gate at +0x660; its listener
 * is the move form, which also marks the stream when the reader asks to retain.
 */

#pragma once

#include <scetypes.h>
#include <kernel/threadmgr.h>
#include "SwMwSinkStream.h"
#include "SwMwSync.h"
#include "SwMwMoveSink.h"

/* the move stream's listener: the sink stream's, discarding on any EEMI but a movable
 * C1 and recording the reader's retention request on the stream */
class SwMwMoveStreamEvent : public SwMwStreamListener {
public:
	SwMwMoveStreamEvent() : context(NULL), handler(NULL), argument(NULL), eemi(0xFF) {}

	void set(SwMwStreamHandler handler, void *context, void *argument);
	unsigned char type() const { return eemi; }

	virtual void onEemi(int eemi, int cci, unsigned char retention);
	virtual void onTransitToDiscardStream(unsigned char reason);
	virtual void onKeyBeingExpired();

	void *context;			/* 0x04: the move stream */
	SwMwStreamHandler handler;	/* 0x08 */
	void *argument;			/* 0x0C */
	unsigned char eemi;		/* 0x10 */
};

/* the move stream object (0x700 bytes) */
struct SwMwMoveSinkStream {
	SwMwMoveSinkStream();
	~SwMwMoveSinkStream();

	int state;			/* 0x000: 1 once init succeeded */
	int sink;			/* 0x004: the move sink that created the stream */
	int contentId;			/* 0x008 */
	struct SwMwTransferSws *downloader;	/* 0x00C: the download object */
	struct SwSdiBuffer *reader;	/* 0x010: the SdiBuffer the stream drains */
	struct SwMwStreamWindow window;	/* 0x014: the shared-memory windows */
	SwMwMoveStreamEvent event;	/* 0x02C: the reader's listener */
	struct SwMwSinkWork work;	/* 0x040: the reader's work area */
	struct SwMwContentManager *manager;	/* 0x4D8: the content manager */
	struct SwMwStreamChunk *receiveChunks;	/* 0x4DC */
	int receiveCount;		/* 0x4E0 */
	int receiveIndex;		/* 0x4E4 */
	int receiveConsumed;		/* 0x4E8 */
	int receiveHave;		/* 0x4EC */
	struct SwMwStreamChunk *sendChunks;	/* 0x4F0 */
	int sendCount;			/* 0x4F4 */
	int sendIndex;			/* 0x4F8 */
	int sendConsumed;		/* 0x4FC */
	int sendHave;			/* 0x500 */
	int sendTotal;			/* 0x504 */
	SceKernelLwMutexWork mutex;	/* 0x508: the bookkeeping's lwmutex */
	int sending;			/* 0x528 */
	int sendingMessage;		/* 0x52C */
	int receiving;			/* 0x530 */
	int releasing;			/* 0x534 */
	int endOfStream;		/* 0x538 */
	int empty;			/* 0x53C */
	int finished;			/* 0x540 */
	int connected;			/* 0x544 */
	int status;			/* 0x548 */
	int emptyStatus;		/* 0x54C: 12401 */
	char name[0x100];		/* 0x550: the stream's name */
	int resume;			/* 0x650 */
	unsigned char connectData[8];	/* 0x654 */
	int eventArgument;		/* 0x65C: set when the reader asks to retain */
	struct SwMwGate gate;		/* 0x660 */
};

extern "C" {
int SwMwMoveSinkStreamInit(struct SwMwMoveSinkStream *stream, void *sink,
			   const struct SwMwStreamWindow *window);
int SwMwMoveSinkStreamCreate(struct SwMwMoveSinkStream **stream, void *sink,
			     const struct SwMwStreamWindow *window);
int SwMwMoveSinkStreamDestroy(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamCompleteLabel(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamFinalize(struct SwMwMoveSinkStream *stream, int value);
int SwMwMoveSinkStreamComplete(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamWaitClosed(struct SwMwMoveSinkStream *stream);
void SwMwMoveSinkStreamEventSet(struct SwMwMoveSinkStream *stream, SwMwStreamHandler handler,
				void *argument);
int SwMwMoveSinkStreamOnEvent(struct SwMwMoveSinkStream *stream, int *message);
int SwMwMoveSinkStreamKxExpiring(void);
int SwMwMoveSinkStreamConnect(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamStop(struct SwMwMoveSinkStream *stream, int mode);
int SwMwMoveSinkStreamSetParameter(struct SwMwMoveSinkStream *stream, int parameter);
int SwMwMoveSinkStreamAbort(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamDestroy(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamCompleteLabel(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamFinalize(struct SwMwMoveSinkStream *stream, int value);
int SwMwMoveSinkStreamComplete(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamWaitClosed(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamGetWindow(struct SwMwMoveSinkStream *stream, int *window);
int SwMwMoveSinkStreamMutexLock(SceKernelLwMutexWork *mutex);
int SwMwMoveSinkStreamMutexUnlock(SceKernelLwMutexWork *mutex);
int SwMwMoveSinkStreamSetFinished(struct SwMwMoveSinkStream *stream, int status);
int SwMwMoveSinkStreamIsOpen(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamSetName(struct SwMwMoveSinkStream *stream, const char *name);
int SwMwMoveSinkStreamNoop(void);
int SwMwMoveSinkStreamPoll(struct SwMwMoveSinkStream *stream);
int SwMwMoveSinkStreamSetEOS(struct SwMwMoveSinkStream *stream);
struct SwMwGate *SwMwMoveSinkStreamGate(struct SwMwMoveSinkStream *stream);
}
