#ifndef GAIKAI_DEBUG_MANAGER_H
#define GAIKAI_DEBUG_MANAGER_H

#include "CriticalSection.h"
#include "GaikaiEvent.h"
#include "GaikaiProfiler.h"
#include "GaikaiTimer.h"
#include "MediaFrame.h"
#include "RendererBase.h"
#include "VideoFileIo.h"
#include "WorkerThread.h"

#include <stdint.h>
#include <string>

class DebugManager;
struct PlayerImpl;
struct StreamVideoPacket;
struct StreamAudioPacket;

class DebugOverlay : public Renderable {
public:
	explicit DebugOverlay(DebugManager *owner);
	virtual ~DebugOverlay();

	virtual void update();
	virtual void render();

	void loadAssets();
	void unloadAssets();
	bool startFadeOut();

	DebugManager *m_owner;                /* +4 */
	GaikaiStopwatch m_stopwatch;          /* +8 (40B) */
	double m_lastAnimTime;                /* +48 */
	double m_lastTouchFadeTime;           /* +56 */
	bool m_visible;                       /* +64 */
	float m_barOffset;                    /* +68 */
	uint32_t m_rightColorIdx;             /* +72 */
	uint32_t m_leftColorIdx;              /* +76 */
	float m_colors[8][4];                 /* +80 (128B) */
	float m_fadeAlpha;                    /* +208 */
	int m_backTouchAlpha;                 /* +212 */
	int m_highlightAlpha[4];              /* +216 */
	bool m_backTouchFading;               /* +232 */
	bool m_highlightFading[4];            /* +233 */
	bool m_loadingAssetsLoaded;           /* +237 */
	bool m_psnowLoaded;                   /* +238 */
	bool m_backTouchLoaded;               /* +239 */
	bool m_showLoading;                   /* +240 */
	bool m_showPsnow;                     /* +241 */
	bool m_showBackTouch;                 /* +242 */
	bool m_showDebugStats;                /* +243 */
	bool m_showLatencyOverlay;            /* +244 */
	bool m_fadingOut;                     /* +245 */
	RenderTexture *m_loadingIcons[30];    /* +248 (120B) */
	RenderTexture *m_loadingGameTex;      /* +368 */
	RenderTexture *m_psnowTex;            /* +372 */
	RenderTexture *m_bgTex;               /* +376 */
	RenderTexture *m_backTouchTex;        /* +380 */
	RenderTexture *m_backHighlightTex;    /* +384 */
	uint32_t m_loadingFrame;              /* +388 */
	float m_quadSize[2];                  /* +392 */
};

class DebugManager {
public:
	explicit DebugManager(PlayerImpl *player);
	~DebugManager();

	static uint32_t getFlags();

	void runPlayback();
	void stopPlayback();
	void resetPlaybackClock();
	void openVideoWriter(uint32_t width, uint32_t height, uint32_t fps);
	void openAudioWriter(uint32_t sampleRate, uint32_t frameSize, uint32_t channels, bool isFloat, uint32_t fps);
	void writeVideoFrame(const MediaFrame &frame);
	void writeAudioFrame(const MediaFrame &frame);
	void writeYuvFrame(const void *data, size_t size);
	static void dumpCategoryStats(const GaikaiProfilerCategoryStats *stats);
	static void dumpFrameSnapshot(const GaikaiProfilerFrameSnapshot *snapshot);
	void dumpProfilerSummary(const GaikaiProfilerSummary *summary);
	void fadeOutLoading();
	void setCurrentFrame(int frameId);
	void configureFromFlags();
	bool readNextVideoFrame(StreamVideoPacket *outPkt, int timeoutMs);
	int16_t *generateTone(int freqHz, float amplitude);
	bool readNextAudioFrame(StreamAudioPacket *outPkt, int timeoutMs);

	static void videoFeedThread(void *arg);
	static void audioFeedThread(void *arg);

	bool waitForTimestamp(float targetMs);

	VideoFileWriter *getVideoWriter() const { return m_videoWriter; }

	PlayerImpl *m_player;                 /* +0 */
	bool m_dumpProfiler;                  /* +4 */
	VideoFileWriter *m_videoWriter;       /* +8 */
	VideoFileReader *m_videoReader;       /* +12 */
	AudioFileWriter *m_audioWriter;       /* +16 */
	AudioFileReader *m_audioReader;       /* +20 */
	GaikaiEvent m_videoFeedEvent;         /* +28 (12B) */
	GaikaiEvent m_audioFeedEvent;         /* +40 (12B) */
	int m_stepMode;                       /* +52 */
	CriticalSection m_clockLock;          /* +56 (8B) */
	GaikaiStopwatch m_stopwatch;          /* +64 (40B) */
	double m_playbackTimeMs;              /* +104 */
	double m_playbackSpeed;               /* +112 */
	float m_maxTimestamp;                 /* +120 */
	WorkerThread *m_videoFeedThread;      /* +124 */
	WorkerThread *m_audioFeedThread;      /* +128 */
	DebugOverlay *m_overlay;              /* +132 */
	volatile int m_currentFrame;          /* +136 */
	int m_toneFreqHz;                     /* +140 */
};

extern "C" std::string gaikai_player_BDB44E43();

#endif
