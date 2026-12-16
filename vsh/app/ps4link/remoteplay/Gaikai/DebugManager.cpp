#include "DebugManager.h"
#include "PlayerImpl.h"
#include "heap.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <math.h>
#include <sstream>
#include <kernel/threadmgr.h>

static const char *s_dataPath = 0;
static const char *s_capturePrefix = "test";
static uint32_t s_debugFlags = 0;
static int s_toneSampleIndex = 0;
static int16_t s_toneBuffer[960];

static float s_psnowScaleX = 1.0f;
static float s_psnowScaleY = 1.0f;
static float s_psnowOffsetX = -0.03f;
static float s_psnowOffsetY = -0.02f;
static float s_backHighlightOffsets[4][2] = {
	{ -0.04f, -0.08f },
	{  0.04f, -0.08f },
	{ -0.04f, -0.215f },
	{  0.04f, -0.215f }
};

struct BinaryFileBuffer {
	void *data;
	int size;

	BinaryFileBuffer() : data(0), size(0) {}
	~BinaryFileBuffer()
	{
		if (data != 0) {
			gk_free(data);
			data = 0;
		}
	}

	bool load(const char *dir, const char *filename)
	{
		std::string fullPath = std::string(dir) + "/" + std::string(filename);
		std::ifstream file(fullPath.c_str(), std::ios::binary);
		if (!file.good() || file.fail())
			return false;
		file.seekg(0, std::ios::end);
		long fileLen = static_cast<long>(file.tellg());
		file.seekg(0, std::ios::beg);
		size = static_cast<int>(fileLen);
		data = gk_malloc(static_cast<size_t>(size));
		file.read(static_cast<char *>(data), size);
		file.close();
		return true;
	}
};

static void atomicExchange(volatile int *target, int value)
{
	*target = value;
}

static void atomicAdd(volatile int *target, int delta)
{
	*target += delta;
}

extern "C" std::string gaikai_player_BDB44E43()
{
	if (s_dataPath != 0)
		return std::string(s_dataPath);
	return std::string("app0:/");
}

DebugManager::DebugManager(PlayerImpl *player)
	: m_player(player),
	  m_dumpProfiler(true),
	  m_videoWriter(0),
	  m_videoReader(0),
	  m_audioWriter(0),
	  m_audioReader(0),
	  m_videoFeedEvent(false, 0),
	  m_audioFeedEvent(false, 0),
	  m_stepMode(0),
	  m_clockLock(),
	  m_stopwatch(GaikaiTimer::UNIT_MILLISECONDS, 0.0),
	  m_playbackTimeMs(0.0),
	  m_playbackSpeed(1.0),
	  m_maxTimestamp(0.0f),
	  m_videoFeedThread(0),
	  m_audioFeedThread(0),
	  m_overlay(0),
	  m_currentFrame(0),
	  m_toneFreqHz(-1)
{
	if (RendererBase::getInstance() != 0) {
		m_overlay = new DebugOverlay(this);
		m_overlay->m_visible = true;
		RendererBase::getInstance()->addRenderable(m_overlay);
	}
	configureFromFlags();
}

DebugManager::~DebugManager()
{
	if (m_overlay != 0) {
		if (RendererBase::getInstance() != 0)
			RendererBase::getInstance()->removeRenderable(m_overlay);
		delete m_overlay;
		m_overlay = 0;
	}
	if (m_videoWriter != 0) {
		delete m_videoWriter;
		m_videoWriter = 0;
	}
	if (m_audioWriter != 0) {
		delete m_audioWriter;
		m_audioWriter = 0;
	}
	if (m_videoReader != 0) {
		delete m_videoReader;
		m_videoReader = 0;
	}
	if (m_audioReader != 0) {
		delete m_audioReader;
		m_audioReader = 0;
	}
}

uint32_t DebugManager::getFlags()
{
	return s_debugFlags;
}

void DebugManager::runPlayback()
{
	if (m_player == 0)
		return;
	if (m_videoReader != 0) {
		m_player->m_sessionListener->onVideoFormat(
			static_cast<int>(m_videoReader->getWidth()),
			static_cast<int>(m_videoReader->getHeight()),
			static_cast<int>(m_videoReader->getFps()),
			716800);
	}
	if (m_audioReader != 0) {
		m_player->m_sessionListener->onAudioFormat(
			static_cast<int>(m_audioReader->getSampleRate()),
			static_cast<int>(m_audioReader->getFrameSize()),
			static_cast<int>(m_audioReader->getChannels()),
			m_audioReader->isFloat(),
			m_audioReader->getFrameSize());
	}
	if ((getFlags() & 1) != 0) {
		m_videoFeedThread = new WorkerThread("Video Feed Thread", 5, 0, &DebugManager::videoFeedThread, this, false, 0x8000);
		m_videoFeedThread->start();
	}
	if ((getFlags() & 2) != 0) {
		m_audioFeedThread = new WorkerThread("Audio Feed Thread", 5, 0, &DebugManager::audioFeedThread, this, false, 0x8000);
		m_audioFeedThread->start();
	}
	resetPlaybackClock();
	m_videoFeedEvent.set();
	m_audioFeedEvent.set();
	m_player->m_videoPumpThread->start();
	m_player->m_sessionDoneEvent.reset();
	m_player->m_sessionDoneEvent.wait();
	if (m_videoFeedThread != 0) {
		m_videoFeedThread->stop();
		delete m_videoFeedThread;
		m_videoFeedThread = 0;
	}
	if (m_audioFeedThread != 0) {
		m_audioFeedThread->stop();
		delete m_audioFeedThread;
		m_audioFeedThread = 0;
	}
}

void DebugManager::stopPlayback()
{
	m_player->m_sessionDoneEvent.set();
}

void DebugManager::resetPlaybackClock()
{
	AutoLock lock(&m_clockLock);
	m_stopwatch.reset();
	m_playbackTimeMs = 999999999.0;
	if (m_audioReader != 0) {
		double audioTs = m_audioReader->getNextTimestamp();
		if (m_playbackTimeMs > audioTs)
			m_playbackTimeMs = audioTs;
	}
	if (m_videoReader != 0) {
		double videoTs = m_videoReader->getMinTimestamp();
		if (m_playbackTimeMs > videoTs)
			m_playbackTimeMs = videoTs;
	}
}

void DebugManager::openVideoWriter(uint32_t width, uint32_t height, uint32_t fps)
{
	if (m_videoWriter != 0)
		m_videoWriter->open(width, height, fps);
}

void DebugManager::openAudioWriter(uint32_t sampleRate, uint32_t frameSize, uint32_t channels, bool isFloat, uint32_t fps)
{
	if (m_audioWriter != 0)
		m_audioWriter->open(sampleRate, frameSize, channels, isFloat, fps);
}

void DebugManager::writeVideoFrame(const MediaFrame &frame)
{
	if (m_videoWriter != 0)
		m_videoWriter->writeH264Frame(frame.getData(), frame.getSize());
}

void DebugManager::writeAudioFrame(const MediaFrame &frame)
{
	if (m_audioWriter != 0)
		m_audioWriter->writeFrame(frame.getData(), frame.getSize());
}

void DebugManager::writeYuvFrame(const void *data, size_t size)
{
	if (m_videoWriter != 0)
		m_videoWriter->writeYuvFrame(data, size);
}

void DebugManager::dumpCategoryStats(const GaikaiProfilerCategoryStats *stats)
{
	std::string line;
	std::stringstream ss;
	ss << std::setfill(' ') << std::setw(40) << "[Category],"
	   << std::setfill(' ') << std::setw(16) << "[Count],"
	   << std::setfill(' ') << std::setw(16) << "[Mean],"
	   << std::setfill(' ') << std::setw(16) << "[Std-dev.],"
	   << std::setfill(' ') << std::setw(16) << "[Min],"
	   << std::setfill(' ') << std::setw(16) << "[Max],"
	   << std::setfill(' ') << std::setw(20) << "[FrameRange]";
	line = ss.str();
	ss.str(std::string());
	ss << std::setfill(' ') << std::setw(40) << "-----------,"
	   << std::setfill(' ') << std::setw(16) << "-----------,"
	   << std::setfill(' ') << std::setw(16) << "-----------,"
	   << std::setfill(' ') << std::setw(16) << "-----------,"
	   << std::setfill(' ') << std::setw(16) << "-----------,"
	   << std::setfill(' ') << std::setw(16) << "-----------,"
	   << std::setfill(' ') << std::setw(20) << "------------";
	line = ss.str();
	ss.str(std::string());
	for (int i = 0; i < 26; ++i) {
		const GaikaiProfilerCategoryStats *entry = &stats[i];
		if (entry->count > 0) {
			std::stringstream col;
			col << std::string(GaikaiProfiler::getCategoryName(i)) << ",";
			std::string catStr = col.str();
			col.str(std::string());
			col << entry->count << ",";
			std::string cntStr = col.str();
			col.str(std::string());
			col << entry->average << ",";
			std::string avgStr = col.str();
			col.str(std::string());
			col << entry->stdDev << ",";
			std::string stdStr = col.str();
			col.str(std::string());
			col << entry->minValue << ",";
			std::string minStr = col.str();
			col.str(std::string());
			col << entry->maxValue << ",";
			std::string maxStr = col.str();
			col.str(std::string());
			col << "[" << entry->minFrameId << " - " << entry->maxFrameId << "]";
			std::string rngStr = col.str();
			col.str(std::string());
			ss << std::setfill(' ') << std::setw(40) << catStr
			   << std::setfill(' ') << std::setw(16) << cntStr
			   << std::setfill(' ') << std::setw(16) << avgStr
			   << std::setfill(' ') << std::setw(16) << stdStr
			   << std::setfill(' ') << std::setw(16) << minStr
			   << std::setfill(' ') << std::setw(16) << maxStr
			   << std::setfill(' ') << std::setw(20) << rngStr;
			line = ss.str();
			ss.str(std::string());
		}
	}
}

void DebugManager::dumpFrameSnapshot(const GaikaiProfilerFrameSnapshot *snapshot)
{
	std::stringstream ss;
	std::string line;
	ss << std::setfill(' ') << std::setw(40) << "[Category],"
	   << std::setfill(' ') << std::setw(16) << "[Value]";
	line = ss.str();
	ss.str(std::string());
	line = "";
	ss << std::setfill(' ') << std::setw(40) << "------------,"
	   << std::setfill(' ') << std::setw(16) << "-------------";
	line = ss.str();
	ss.str(std::string());
	line = "";
	for (int i = 0; i < 26; ++i) {
		if (snapshot->values[i] >= 0.0f) {
			std::string catStr = std::string(GaikaiProfiler::getCategoryName(i)) + std::string(",");
			ss << std::setfill(' ') << std::setw(40) << catStr
			   << std::setfill(' ') << std::setw(16) << snapshot->values[i];
			line = ss.str();
			ss.str(std::string());
			line = "";
		}
	}
}

void DebugManager::dumpProfilerSummary(const GaikaiProfilerSummary *summary)
{
	if (m_dumpProfiler) {
		dumpCategoryStats(summary->stats);
		dumpFrameSnapshot(&summary->minFrames[GaikaiProfiler::Category_VideoFrameLifetime]);
		dumpFrameSnapshot(&summary->maxFrames[GaikaiProfiler::Category_VideoFrameLifetime]);
		dumpFrameSnapshot(&summary->maxFrames[GaikaiProfiler::Category_VideoDecode]);
		dumpFrameSnapshot(&summary->minFrames[GaikaiProfiler::Category_AudioFrameLifetime]);
		dumpFrameSnapshot(&summary->maxFrames[GaikaiProfiler::Category_AudioFrameLifetime]);
		dumpFrameSnapshot(&summary->maxFrames[GaikaiProfiler::Category_AudioDecode]);
	}
}

void DebugManager::fadeOutLoading()
{
	if (m_overlay != 0)
		m_overlay->startFadeOut();
}

void DebugManager::setCurrentFrame(int frameId)
{
	atomicExchange(&m_currentFrame, frameId);
}

void DebugManager::configureFromFlags()
{
	std::string h264Path = gaikai_player_BDB44E43() + std::string(s_capturePrefix) + std::string(".h264");
	std::string idxPath = gaikai_player_BDB44E43() + std::string(s_capturePrefix) + std::string(".idx");
	std::string yuvPath = gaikai_player_BDB44E43() + std::string(s_capturePrefix) + std::string(".yuv");
	std::string pcmPath = gaikai_player_BDB44E43() + std::string(s_capturePrefix) + std::string(".pcm");
	std::string pcmHdrPath = gaikai_player_BDB44E43() + std::string(s_capturePrefix) + std::string(".pcmhdr");

	if ((s_debugFlags & 0x200) != 0) {
		if (m_overlay != 0)
			m_overlay->m_visible = true;
	} else if (m_overlay != 0) {
		m_overlay->m_visible = false;
	}
	if ((s_debugFlags & 0x400) != 0) {
		if (m_overlay != 0)
			m_overlay->m_showLoading = true;
	} else if (m_overlay != 0) {
		m_overlay->m_showLoading = false;
	}
	if ((s_debugFlags & 0x800) != 0) {
		if (m_overlay != 0)
			m_overlay->m_showPsnow = true;
	} else if (m_overlay != 0) {
		m_overlay->m_showPsnow = false;
	}

	if ((s_debugFlags & 4) != 0) {
		if (m_videoWriter == 0)
			m_videoWriter = new VideoFileWriter(&m_stopwatch, h264Path.c_str(), idxPath.c_str(), yuvPath.c_str());
	} else if (m_videoWriter != 0) {
		delete m_videoWriter;
		m_videoWriter = 0;
	}
	if ((s_debugFlags & 8) != 0) {
		if (m_audioWriter == 0)
			m_audioWriter = new AudioFileWriter(&m_stopwatch, pcmPath.c_str(), pcmHdrPath.c_str());
	} else if (m_audioWriter != 0) {
		delete m_audioWriter;
		m_audioWriter = 0;
	}
	if ((s_debugFlags & 1) != 0) {
		if (m_videoReader == 0)
			m_videoReader = new VideoFileReader(h264Path.c_str(), idxPath.c_str());
	} else if (m_videoReader != 0) {
		delete m_videoReader;
		m_videoReader = 0;
	}
	if ((s_debugFlags & 2) != 0) {
		if (m_audioReader == 0)
			m_audioReader = new AudioFileReader(pcmPath.c_str(), pcmHdrPath.c_str());
	} else if (m_audioReader != 0) {
		delete m_audioReader;
		m_audioReader = 0;
	}
}

bool DebugManager::readNextVideoFrame(StreamVideoPacket *outPkt, int timeoutMs)
{
	if (!m_videoFeedEvent.timedWait(timeoutMs) || m_videoReader == 0)
		return false;
	if (m_videoReader->getFrameIndex() >= m_videoReader->getFrameCount() && (s_debugFlags & 0x100) != 0) {
		resetPlaybackClock();
		m_audioReader->rewind();
		m_videoReader->rewind();
	}
	if (!waitForTimestamp(m_videoReader->getNextTimestamp()))
		return false;
	void *data = 0;
	uint32_t size = 0;
	uint32_t frameIdx = m_videoReader->getFrameIndex();
	bool ok = m_videoReader->readFrame(&data, &size);
	if (ok) {
		if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
			GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_VideoFrameLifetime, static_cast<int>(frameIdx));
		outPkt->data = data;
		outPkt->size = size;
		outPkt->width = static_cast<int>(m_videoReader->getWidth());
		outPkt->height = static_cast<int>(m_videoReader->getHeight());
		outPkt->frameId = static_cast<int>(frameIdx);
	}
	AutoLock lock(&m_clockLock);
	if (m_stepMode == 1)
		m_videoFeedEvent.reset();
	return ok;
}

int16_t *DebugManager::generateTone(int freqHz, float amplitude)
{
	for (int i = 0; i < 480; ++i) {
		float phase = (static_cast<float>(freqHz) * 6.2831855f / 48000.0f) * static_cast<float>(s_toneSampleIndex);
		int16_t sample = static_cast<int16_t>((sinf(phase) * 32768.0f) * amplitude);
		s_toneBuffer[2 * i] = sample;
		s_toneBuffer[2 * i + 1] = sample;
		++s_toneSampleIndex;
	}
	return s_toneBuffer;
}

bool DebugManager::readNextAudioFrame(StreamAudioPacket *outPkt, int timeoutMs)
{
	if (!m_audioFeedEvent.timedWait(timeoutMs) || m_audioReader == 0)
		return false;
	if (!waitForTimestamp(m_audioReader->getNextTimestamp()))
		return false;
	void *data = 0;
	uint32_t size = 0;
	uint32_t frameIdx = m_audioReader->getFrameIndex();
	bool ok = m_audioReader->readFrame(&data, &size);
	if (ok) {
		if (GaikaiProfiler::isEnabled() && GaikaiProfiler::getInstance() != 0)
			GaikaiProfiler::getInstance()->markEvent(GaikaiProfiler::Category_AudioFrameLifetime, static_cast<int>(frameIdx));
		if (m_toneFreqHz < 0)
			outPkt->data = data;
		else
			outPkt->data = generateTone(m_toneFreqHz, 0.5f);
		outPkt->size = size;
		outPkt->frameId = static_cast<int>(frameIdx);
	}
	AutoLock lock(&m_clockLock);
	if (m_stepMode == 1)
		m_audioFeedEvent.reset();
	return ok;
}

void DebugManager::videoFeedThread(void *arg)
{
	DebugManager *self = static_cast<DebugManager *>(arg);
	StreamVideoPacket pkt;
	if (static_cast<uint32_t>(self->m_player->m_videoQueueDepth) <= 1U) {
		if (self->readNextVideoFrame(&pkt, 128)) {
			if (pkt.frameId != 0)
				self->m_player->m_sessionListener->onVideoFrame(&pkt);
			else
				self->m_player->m_sessionListener->onVideoConfig(&pkt);
		}
	} else {
		sceKernelDelayThread(10000);
	}
}

void DebugManager::audioFeedThread(void *arg)
{
	DebugManager *self = static_cast<DebugManager *>(arg);
	StreamAudioPacket pkt;
	if (self->readNextAudioFrame(&pkt, 128))
		self->m_player->m_sessionListener->onAudioFrame(&pkt);
	sceKernelDelayThread(10000);
}

bool DebugManager::waitForTimestamp(float targetMs)
{
	double waitMs = 0.0;
	{
		AutoLock lock(&m_clockLock);
		m_playbackTimeMs += m_stopwatch.elapsed() * m_playbackSpeed;
		m_stopwatch.reset();
		if ((getFlags() & 0x20) != 0)
			waitMs = static_cast<double>(targetMs) - m_playbackTimeMs;
		if (m_maxTimestamp < targetMs)
			m_maxTimestamp = targetMs;
	}
	if (waitMs > 0.0) {
		double maxWait = 100.0;
		waitMs = std::min(waitMs, maxWait);
		if (static_cast<int>(waitMs) > 0)
			sceKernelDelayThread(1000 * static_cast<int>(waitMs));
		return false;
	}
	return true;
}

DebugOverlay::DebugOverlay(DebugManager *owner)
	: m_owner(owner),
	  m_stopwatch(GaikaiTimer::UNIT_MILLISECONDS, 0.0)
{
	m_visible = false;
	m_showLoading = false;
	m_showBackTouch = false;
	m_backTouchLoaded = false;
	m_showPsnow = false;
	m_rightColorIdx = 0;
	m_leftColorIdx = 0;
	m_loadingFrame = 0;
	m_loadingAssetsLoaded = false;
	m_psnowLoaded = false;
	m_fadeAlpha = 0.0f;
	m_fadingOut = false;
	m_showLatencyOverlay = false;
	m_quadSize[0] = 0.27f;
	m_quadSize[1] = 0.48f;
	m_showBackTouch = true;
	m_loadingGameTex = 0;
	m_bgTex = 0;
	m_psnowTex = 0;
	m_backTouchTex = 0;
	m_backHighlightTex = 0;
	for (int i = 0; i < 30; ++i)
		m_loadingIcons[i] = 0;
	m_backTouchAlpha = 0;
	m_backTouchFading = false;
	for (int j = 0; j < 4; ++j) {
		m_highlightAlpha[j] = 0;
		m_highlightFading[j] = false;
	}
	m_colors[0][0] = 1.0f; m_colors[0][1] = 0.0f; m_colors[0][2] = 0.0f; m_colors[0][3] = 1.0f;
	m_colors[1][0] = 0.0f; m_colors[1][1] = 1.0f; m_colors[1][2] = 0.0f; m_colors[1][3] = 1.0f;
	m_colors[2][0] = 0.0f; m_colors[2][1] = 0.0f; m_colors[2][2] = 1.0f; m_colors[2][3] = 1.0f;
	m_colors[3][0] = 1.0f; m_colors[3][1] = 1.0f; m_colors[3][2] = 0.0f; m_colors[3][3] = 1.0f;
	m_colors[4][0] = 0.5f; m_colors[4][1] = 0.0f; m_colors[4][2] = 0.5f; m_colors[4][3] = 1.0f;
	m_colors[5][0] = 1.0f; m_colors[5][1] = 0.5f; m_colors[5][2] = 0.0f; m_colors[5][3] = 1.0f;
	m_colors[6][0] = 0.0f; m_colors[6][1] = 0.0f; m_colors[6][2] = 0.0f; m_colors[6][3] = 1.0f;
	m_colors[7][0] = 1.0f; m_colors[7][1] = 1.0f; m_colors[7][2] = 1.0f; m_colors[7][3] = 1.0f;
	m_stopwatch.reset();
	m_lastAnimTime = m_stopwatch.elapsed();
}

DebugOverlay::~DebugOverlay()
{
	unloadAssets();
}

void DebugOverlay::update()
{
	loadAssets();
}

void DebugOverlay::render()
{
	if (!m_visible || RendererBase::getInstance() == 0)
		return;

	if ((s_debugFlags & 0x4000) != 0) {
		float pos[2] = { -0.97f, -0.94f };
		float size[2] = { 0.03f, 0.05f };
		float color[4] = { 0.0f, 1.0f, 0.0f, 0.5f };
		RendererBase::getInstance()->drawText(
			"Gaikai Player v.0.0.0.0 ----- (dev_build_host @ 1970-12-31 24:59:59  commit-id: none)",
			pos, size, color);
	}

	if (m_showLatencyOverlay) {
		float charSize[2] = { 0.18f, 0.32f };
		float textColor[4] = { 0.0f, 1.0f, 0.0f, 0.85f };
		{
			std::stringstream ss;
			ss << "FrameNo: " << m_owner->m_currentFrame;
			std::string str = ss.str();
			float pos[2] = { -0.97f, 0.95f };
			RendererBase::getInstance()->drawText(str.c_str(), pos, charSize, textColor);
		}
		float tsY = 0.95f - charSize[1] * 0.75f;
		{
			std::stringstream ss;
			ss << "TimeStp: " << GaikaiStopwatch::getSystemTimeUs();
			std::string str = ss.str();
			float pos[2] = { -0.97f, tsY };
			RendererBase::getInstance()->drawText(str.c_str(), pos, charSize, textColor);
		}
		float helpSize[2] = { 0.032f, 0.054f };
		float helpPos[2] = { -0.97f, tsY - charSize[1] };
		float helpColor[4] = { 1.0f, 0.85f, 0.0f, 1.0f };
		RendererBase::getInstance()->drawText(
			"--- Gaikai Latency App (GKTA00007) v0.3 ---\n"
			"  Input key map\n"
			"      Up/Down = Resize bottom left quad\n"
			"      Left/Right = Swap latency color, swap generated tone (if enabled)\n"
			"      L3 = Toggle black/white colors\n"
			"      R3 = Toggle game sound/generated tone mode: (1) game sound (2) 1khz and 2.5khz (3) 1khz and no tone",
			helpPos, helpSize, helpColor);

		float barPos[2] = { -1.0f, 0.0f };
		float barSize[2] = { 0.18f, 0.32f };
		float barColor[4] = { 0.0f, 0.0f, 1.0f, 0.5f };
		m_barOffset += 0.005f;
		if ((barPos[0] + barSize[0]) + m_barOffset > 1.0f)
			m_barOffset = 0.0f;
		barPos[0] += m_barOffset;
		RendererBase::getInstance()->drawRect(barPos, barSize, barColor);

		float leftPos[2] = { -1.0f, -1.0f };
		RendererBase::getInstance()->drawRect(leftPos, m_quadSize, m_colors[m_leftColorIdx]);

		float rightSize[2] = { 0.27f, 0.48f };
		float rightPos[2] = { 1.0f - 0.27f, -1.0f };
		RendererBase::getInstance()->drawRect(rightPos, rightSize, m_colors[m_rightColorIdx]);
		if (++m_rightColorIdx >= 8U)
			m_rightColorIdx = 0;
	}

	bool drawLoading = m_showLoading;
	if (m_fadingOut && m_fadeAlpha <= 0.0f)
		drawLoading = false;
	if (drawLoading && m_loadingAssetsLoaded) {
		double now = m_stopwatch.elapsed();
		if (now - m_lastAnimTime >= 33.33333206176758) {
			m_lastAnimTime = now;
			m_loadingFrame = (m_loadingFrame + 1) % 30;
			if (m_fadingOut) {
				if (m_fadeAlpha > 0.0f)
					m_fadeAlpha -= 0.2f;
			} else {
				if (m_fadeAlpha < 1.0f)
					m_fadeAlpha += 0.2f;
			}
		}
		float tint[4] = { m_fadeAlpha, m_fadeAlpha, m_fadeAlpha, 1.0f };
		if (m_bgTex != 0) {
			float size[2] = { 2.0f, 2.0f };
			float pos[2] = { -1.0f, -1.0f };
			RendererBase::getInstance()->drawImage(pos, size, tint, m_bgTex);
		}
		if (m_loadingGameTex != 0) {
			float scaleX = 2.0f, scaleY = 2.0f;
			float offX = 0.0f, offY = 0.08f;
			float size[2] = {
				(static_cast<float>(m_loadingGameTex->getWidth()) / 1920.0f) * scaleX,
				(static_cast<float>(m_loadingGameTex->getHeight()) / 1080.0f) * scaleY
			};
			float pos[2] = { size[0] * -0.5f + offX, size[1] * -0.5f + offY };
			RendererBase::getInstance()->drawImage(pos, size, tint, m_loadingGameTex);
		}
		RenderTexture *icon = m_loadingIcons[m_loadingFrame];
		if (icon != 0) {
			float scaleX = 2.0f, scaleY = 2.0f;
			float offX = 0.0f, offY = -0.08f;
			float size[2] = {
				(static_cast<float>(icon->getWidth()) / 1920.0f) * scaleX,
				(static_cast<float>(icon->getHeight()) / 1080.0f) * scaleY
			};
			float pos[2] = { size[0] * -0.5f + offX, size[1] * -0.5f + offY };
			RendererBase::getInstance()->drawImage(pos, size, tint, icon);
		}
	}

	if (m_showPsnow && m_psnowLoaded && m_psnowTex != 0) {
		float size[2] = {
			(static_cast<float>(m_psnowTex->getWidth()) / 1920.0f) * s_psnowScaleX,
			(static_cast<float>(m_psnowTex->getHeight()) / 1080.0f) * s_psnowScaleY
		};
		float pos[2] = {
			(1.0f - size[0]) + s_psnowOffsetX,
			(size[1] - 1.0f) + s_psnowOffsetY
		};
		float color[4] = { 1.0f, 1.0f, 1.0f, 0.5f };
		RendererBase::getInstance()->drawImage(pos, size, color, m_psnowTex);
	}

	if (m_showBackTouch && m_backTouchLoaded) {
		bool tick = false;
		double now = m_stopwatch.elapsed();
		if (now - m_lastTouchFadeTime >= 33.33333206176758) {
			m_lastTouchFadeTime = now;
			tick = true;
		}
		if (m_backHighlightTex != 0 && m_backTouchAlpha > 0) {
			float alpha = static_cast<float>(m_backTouchAlpha) * 0.00390625f;
			if (tick && m_backTouchFading)
				atomicAdd(&m_backTouchAlpha, -16);
			float scaleX = 4.0f, scaleY = 4.0f;
			float size[2] = {
				(static_cast<float>(m_backTouchTex->getWidth()) / 1920.0f) * scaleX,
				(static_cast<float>(m_backTouchTex->getHeight()) / 1080.0f) * scaleY
			};
			float pos[2] = { size[0] * -0.5f, 1.0f - size[1] };
			float color[4] = { 1.0f, 1.0f, 1.0f, alpha };
			RendererBase::getInstance()->drawImage(pos, size, color, m_backTouchTex);
		}
		if (m_backHighlightTex != 0) {
			for (int i = 0; i < 4; ++i) {
				if (m_highlightAlpha[i] > 0) {
					float alpha = static_cast<float>(m_highlightAlpha[i]) * 0.00390625f;
					if (tick && m_highlightFading[i])
						atomicAdd(&m_highlightAlpha[i], -16);
					float scaleX = 4.0f, scaleY = 4.0f;
					float size[2] = {
						(static_cast<float>(m_backHighlightTex->getWidth()) / 1920.0f) * scaleX,
						(static_cast<float>(m_backHighlightTex->getHeight()) / 1080.0f) * scaleY
					};
					float pos[2] = {
						size[0] * -0.5f + s_backHighlightOffsets[i][0],
						(1.0f - size[1]) + s_backHighlightOffsets[i][1]
					};
					float color[4] = { 1.0f, 1.0f, 1.0f, alpha };
					RendererBase::getInstance()->drawImage(pos, size, color, m_backHighlightTex);
				}
			}
		}
	}
}

void DebugOverlay::loadAssets()
{
	std::string imgDir = gaikai_player_BDB44E43() + std::string("images");
	if (m_showLoading && !m_loadingAssetsLoaded) {
		m_loadingFrame = 0;
		std::string prefix("loading_icon_");
		for (int i = 0; i < 30; ++i) {
			std::stringstream ss;
			ss << prefix << std::setw(2) << std::setfill('0') << (i + 1) << ".png";
			std::string name = ss.str();
			BinaryFileBuffer buf;
			if (buf.load(imgDir.c_str(), name.c_str()))
				m_loadingIcons[i] = reinterpret_cast<RenderTexture *>(
					gk_createRenderable(static_cast<int>(reinterpret_cast<uintptr_t>(buf.data)),
						reinterpret_cast<void *>(static_cast<uintptr_t>(buf.size))));
		}
		{
			BinaryFileBuffer buf;
			if (buf.load(imgDir.c_str(), "loadingGame.png"))
				m_loadingGameTex = reinterpret_cast<RenderTexture *>(
					gk_createRenderable(static_cast<int>(reinterpret_cast<uintptr_t>(buf.data)),
						reinterpret_cast<void *>(static_cast<uintptr_t>(buf.size))));
		}
		{
			BinaryFileBuffer buf;
			if (buf.load(imgDir.c_str(), "bg.png"))
				m_bgTex = reinterpret_cast<RenderTexture *>(
					gk_createRenderable(static_cast<int>(reinterpret_cast<uintptr_t>(buf.data)),
						reinterpret_cast<void *>(static_cast<uintptr_t>(buf.size))));
		}
		m_loadingAssetsLoaded = true;
	}
	if (m_showPsnow && !m_psnowLoaded) {
		BinaryFileBuffer buf;
		if (buf.load(imgDir.c_str(), "psnow.png"))
			m_psnowTex = reinterpret_cast<RenderTexture *>(
				gk_createRenderable(static_cast<int>(reinterpret_cast<uintptr_t>(buf.data)),
					reinterpret_cast<void *>(static_cast<uintptr_t>(buf.size))));
		m_psnowLoaded = true;
	}
	if (m_showBackTouch && !m_backTouchLoaded) {
		{
			BinaryFileBuffer buf;
			if (buf.load(imgDir.c_str(), "back_touch.png"))
				m_backTouchTex = reinterpret_cast<RenderTexture *>(
					gk_createRenderable(static_cast<int>(reinterpret_cast<uintptr_t>(buf.data)),
						reinterpret_cast<void *>(static_cast<uintptr_t>(buf.size))));
		}
		{
			BinaryFileBuffer buf;
			if (buf.load(imgDir.c_str(), "back_highlight.png"))
				m_backHighlightTex = reinterpret_cast<RenderTexture *>(
					gk_createRenderable(static_cast<int>(reinterpret_cast<uintptr_t>(buf.data)),
						reinterpret_cast<void *>(static_cast<uintptr_t>(buf.size))));
		}
		m_backTouchLoaded = true;
	}
}

void DebugOverlay::unloadAssets()
{
	if (m_loadingAssetsLoaded) {
		for (int i = 0; i < 30; ++i) {
			if (m_loadingIcons[i] != 0) {
				gk_destroyRenderable(reinterpret_cast<Renderable *>(m_loadingIcons[i]));
				m_loadingIcons[i] = 0;
			}
		}
		if (m_loadingGameTex != 0) {
			gk_destroyRenderable(reinterpret_cast<Renderable *>(m_loadingGameTex));
			m_loadingGameTex = 0;
		}
		if (m_bgTex != 0) {
			gk_destroyRenderable(reinterpret_cast<Renderable *>(m_bgTex));
			m_bgTex = 0;
		}
		m_loadingAssetsLoaded = false;
	}
	if (m_psnowLoaded) {
		if (m_psnowTex != 0) {
			gk_destroyRenderable(reinterpret_cast<Renderable *>(m_psnowTex));
			m_psnowTex = 0;
		}
		m_psnowLoaded = false;
	}
	if (m_backTouchLoaded) {
		if (m_backTouchTex != 0) {
			gk_destroyRenderable(reinterpret_cast<Renderable *>(m_backTouchTex));
			m_backTouchTex = 0;
		}
		if (m_backHighlightTex != 0) {
			gk_destroyRenderable(reinterpret_cast<Renderable *>(m_backHighlightTex));
			m_backHighlightTex = 0;
		}
	}
}

bool DebugOverlay::startFadeOut()
{
	m_fadingOut = true;
	return true;
}
