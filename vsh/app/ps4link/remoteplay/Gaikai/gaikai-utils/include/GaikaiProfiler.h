#ifndef GAIKAI_UTILS_GAIKAI_PROFILER_H
#define GAIKAI_UTILS_GAIKAI_PROFILER_H

#include <stdint.h>
#include <list>
#include <map>

class GaikaiThread;

struct GaikaiProfilerEvent {
	enum ValueType {
		TYPE_TIME_US = 0,
		TYPE_UINT32 = 1,
		TYPE_INT32 = 2,
		TYPE_FLOAT = 3,
		TYPE_INT64 = 4
	};

	int frameId;
	int reserved;
	union {
		uint64_t timeUs;
		int64_t int64Val;
		uint32_t uint32Val;
		int32_t int32Val;
		float floatVal;
	} value;
	uint8_t category;
	uint8_t valueType;
	uint8_t flags;
	uint8_t pad;
};

struct GaikaiProfilerCategoryStats {
	int category;
	int minFrameId;
	int maxFrameId;
	int count;
	float average;
	float stdDev;
	float minValue;
	float maxValue;
};

struct GaikaiProfilerFrameSnapshot {
	int frameId;
	float values[26];
};

struct GaikaiProfilerSummary {
	GaikaiProfilerCategoryStats stats[26];
	GaikaiProfilerFrameSnapshot minFrames[26];
	GaikaiProfilerFrameSnapshot maxFrames[26];
};

class GaikaiProfiler {
public:
	enum Category {
		Category_VideoFrameLifetime = 0,
		Category_VideoTimeBetweenFrames = 1,
		Category_VideoFrameNalusComplete = 2,
		Category_VideoFecCorrection = 3,
		Category_VideoConcealedFrames = 4,
		Category_VideoFrameQueue = 5,
		Category_VideoDecoderFrameQueue = 6,
		Category_VideoSubmitToDecoder = 7,
		Category_VideoDecode = 8,
		Category_VideoDecodedPictureDrop = 9,
		Category_VideoYUVCopy = 10,
		Category_VideoTextureCopy = 11,
		Category_VideoRender = 12,
		Category_GraphicsPreRender = 13,
		Category_GraphicsPresent = 14,
		Category_AudioFrameLifetime = 15,
		Category_AudioTimeBetweenFrames = 16,
		Category_AudioFrameNalusComplete = 17,
		Category_AudioFecCorrection = 18,
		Category_AudioConcealedFrames = 19,
		Category_AudioFrameQueue = 20,
		Category_AudioDecoderFrameQueue = 21,
		Category_AudioSubmitToDecoder = 22,
		Category_AudioDecode = 23,
		Category_AudioBufferCopy = 24,
		Category_AudioRender = 25,
		Category_Count = 26
	};

	struct StackEntry {
		int category;
		int reserved;
		uint64_t startTimeUs;
		int frameId;
		int pad;
	};

	struct EventStack {
		int count;
		int reserved;
		StackEntry entries[4096];
	};

	GaikaiProfiler();
	~GaikaiProfiler();

	static GaikaiProfiler *getThreadInstance();
	static GaikaiProfiler *getInstance();
	static void releaseInstance();
	static void onThreadExit(GaikaiThread *thread);
	static void setEnabled(bool enabled);
	static bool isEnabled();
	static const char *getCategoryName(int category);

	void beginScope(int category, int frameId);
	void endScope();
	void markEvent(uint8_t category, int frameId);
	void recordTime(uint8_t category, int frameId, int64_t timeUs);
	void recordInt64(uint8_t category, int frameId, int64_t value);
	void recordUint32(uint8_t category, int frameId, uint32_t value);
	void recordInt32(uint8_t category, int frameId, int32_t value);
	void recordFloat(uint8_t category, int frameId, float value);

	EventStack *m_stack;
};

class GaikaiProfilerScope {
public:
	GaikaiProfilerScope(GaikaiProfiler *profiler, int category, int frameId)
		: m_profiler(profiler)
	{
		if (GaikaiProfiler::isEnabled() && m_profiler != 0)
			m_profiler->beginScope(category, frameId);
	}

	~GaikaiProfilerScope()
	{
		if (GaikaiProfiler::isEnabled() && m_profiler != 0)
			m_profiler->endScope();
	}

	GaikaiProfiler *m_profiler;
};

class GaikaiProfilerAggregator {
public:
	GaikaiProfilerAggregator();
	~GaikaiProfilerAggregator();

	void clearCompleted();
	bool processEvents();
	bool computeSummary(GaikaiProfilerSummary *summary);

	int m_completedFrames;
	std::list<GaikaiProfilerEvent *> m_pendingEvents;
	std::list<GaikaiProfilerEvent *> m_completedEvents;
	std::map<int, GaikaiProfilerEvent *> m_openEvents[26];
};

#endif
