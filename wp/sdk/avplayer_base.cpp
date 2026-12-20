#include <stddef.h>
#include <stdint.h>

extern "C" void avPlayerHeapFree(void *ptr);

/* 0x81225f1c (20 slots: 0x8115e8c0..0x8115e970) */
struct AvPlayerDemuxBase {
	static void operator delete(void *ptr) { avPlayerHeapFree(ptr); }

	virtual ~AvPlayerDemuxBase();
	virtual int open() { return -1; }
	virtual int close() { return -1; }
	virtual int start() { return -1; }
	virtual int stop() { return -1; }
	virtual int setLooping(int enable) { (void)enable; return -1; }
	virtual int getStreamCount() { return -1; }
	virtual int selectStream(int id) { (void)id; return -1; }
	virtual int getStreamInfo(int id, void *out) { (void)id; (void)out; return -1; }
	virtual int readAudio(void *out) { (void)out; return -1; }
	virtual int readVideo(void *out) { (void)out; return -1; }
	virtual int seek(uint64_t timeMs) { (void)timeMs; return -1; }
	virtual int64_t getDuration() { return -1; }
	virtual int64_t getCurrentTime() { return -1; }
	virtual void onFlush() {}
	virtual void onReset() {}
	virtual int isActive() { return -1; }
	virtual int isBuffering() { return -1; }
	virtual int getError() { return -1; }
};

/* 0x81225fcc (5 slots: 0x8115e978..0x8115e9b0) */
struct AvPlayerDecoderBase {
	static void operator delete(void *ptr) { avPlayerHeapFree(ptr); }

	virtual ~AvPlayerDecoderBase();
	virtual int init(void *cfg) { (void)cfg; return -1; }
	virtual int decode(void *inBuf, void *outBuf) { (void)inBuf; (void)outBuf; return -1; }
	virtual int shutdown() { return -1; }
};

AvPlayerDemuxBase::~AvPlayerDemuxBase()
{
}

AvPlayerDecoderBase::~AvPlayerDecoderBase()
{
}
