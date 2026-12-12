#include "be_core_player.h"
#include "be_stream.h"
#include "be_ts_engine.h"
#include "be_ls_stream.h"
#include "be_stream_info.h"
#include "be_stream_kind.h"
#include "be_os.h"
#include "be_log.h"
#include "ls_plugin.h"
#include "be_port.h"
#include "be_passthrough.h"
#include "be_tsidx_adapter.h"
#include "simple_vita_http.h"
#include "be_param.h"
#include "be_adec.h"
#include "be_vdec.h"
#include <kernel/threadmgr.h>

/* The download rate history: the samples OnReadEnd averages. */
#define BE_CORE_PLAYER_DOWNLOAD_SAMPLES		10
/* The seconds of playback the host buffers before playing a progressive download. */
#define BE_CORE_PLAYER_BUFFER_SECONDS		20
#define BE_CORE_PLAYER_HTTP_TIMEOUT		5000000
#define BE_CORE_PLAYER_HTTP_STATUS_OK		200
/* the ring buffer of a URL with no cache of the host's */
#define BE_CORE_PLAYER_RINGBUF_CHUNK_SIZE	4096
#define BE_CORE_PLAYER_RINGBUF_SIZE		0x400000
#define BE_CORE_PLAYER_RINGBUF_CENTER		33

BeCorePlayer::BeCorePlayer()
{
	m_maxWidth = 1280;
	m_maxHeight = 720;
	m_frameBufferCount = 4;
	m_refFrames = -1;
	m_frameMemory = 0;
	m_frameBuffers = 0;
	g_beClibMemset(m_sourcePath, 0, sizeof(m_sourcePath));
	g_beClibMemset(m_cachePath, 0, sizeof(m_cachePath));
	m_cacheSize = -1;
	m_cacheFlags = 0;
	m_chunkSize = 0x10000;
	m_priority = -1;
	m_monitorBuffer = false;
	g_beClibMemset(m_httpConfig, 0, sizeof(m_httpConfig));
	m_type = 0;
	m_engine = 0;
	m_normalSpeedOnly = false;
	m_tsEngine = new BeTsEngine;
	m_fileEngine = new BeMp4Engine;
	m_streamPlayer = new BeStreamPlayer;
	m_auEngine = new BeAuEngine;
	m_dataMap = 0;
	m_buffering = false;
	m_pauseRequested = false;
	m_bufferSeconds = BE_CORE_PLAYER_BUFFER_SECONDS;
	m_totalBytes = 0;
	m_bufferedBytes = 0;
	m_bufferStart = 0;
	m_bufferEnd = 0;
	m_bufferActive = false;
	m_bufferThread = 0;
	m_bufferRunning = false;
	m_bufferHistory = 0;
	m_readStart = 0;
	m_readStarted = false;
	m_sampleCount = 0;
	m_averageRate = 0;
	m_lastRate = 0;
	m_bufferHistory = new BeDownloadSample[BE_CORE_PLAYER_DOWNLOAD_SAMPLES];
	OnOpen();
	m_streamInfo = 0;
	m_ringbufInfo = static_cast<BeRingbufInfo *>(beCreateComponentInfo(BE_KIND_RINGBUF));
	m_tsInfo = static_cast<BeTsdecInfo *>(beCreateComponentInfo(BE_KIND_TSDEC));
	m_mp4Info = static_cast<BeIsobmfdecInfo *>(beCreateComponentInfo(BE_KIND_ISOBMFDEC));
	m_passThroughInfo = new BePassThroughInfo;
	m_aubufInfo[0] = static_cast<BeAubufInfo *>(beCreateComponentInfo(BE_KIND_AUBUF));
	m_aubufInfo[1] = static_cast<BeAubufInfo *>(beCreateComponentInfo(BE_KIND_AUBUF));
	m_aframebufInfo = static_cast<BeAframebufInfo *>(beCreateComponentInfo(BE_KIND_AFRAMEBUF));
	m_vframebufInfo = static_cast<BeVframebufInfo *>(beCreateComponentInfo(BE_KIND_VFRAMEBUF));
	m_eventListener = 0;
	m_streamListener = 0;
	m_profileListener = 0;
	m_liveOption = 0;
	m_decoderOffset = 0;
	m_decoderSize = 0;
}

BeCorePlayer::~BeCorePlayer()
{
	delete m_ringbufInfo;
	delete m_tsInfo;
	delete m_mp4Info;
	delete m_passThroughInfo;
	delete m_aubufInfo[0];
	delete m_aubufInfo[1];
	delete m_aframebufInfo;
	delete m_vframebufInfo;
	Reset();
	if (m_tsEngine) {
		delete m_tsEngine;
		m_tsEngine = 0;
	}
	if (m_fileEngine) {
		delete m_fileEngine;
		m_fileEngine = 0;
	}
	if (m_streamPlayer) {
		delete m_streamPlayer;
		m_streamPlayer = 0;
	}
	if (m_auEngine) {
		delete m_auEngine;
		m_auEngine = 0;
	}
	if (m_streamInfo) {
		delete m_streamInfo;
		m_streamInfo = 0;
	}
	if (m_bufferHistory)
		delete[] m_bufferHistory;
	if (m_frameBuffers)
		delete[] m_frameBuffers;
	if (m_liveOption) {
		delete m_liveOption;
		m_liveOption = 0;
	}
}

bool BeCorePlayer::IsActive()
{
	if (m_engine) {
		int state = m_engine->GetState();
		return state != 0 && !(state & BE_PLAYER_ENGINE_STATE_STOPPED);
	}
	if (HasStreamPlayer()) {
		int state = m_streamPlayer->GetState();
		return state != 0 && !(state & BE_PLAYER_ENGINE_STATE_STOPPED);
	}
	return false;
}

__attribute__((noinline))
bool BeCorePlayer::IsPlaying()
{
	if (m_engine)
		return (m_engine->GetState() & BE_PLAYER_ENGINE_STATE_PLAYING) != 0;
	if (HasStreamPlayer())
		return (m_streamPlayer->GetState() & BE_PLAYER_ENGINE_STATE_PLAYING) != 0;
	return false;
}

bool BeCorePlayer::IsSizeUnknown()
{
	if (m_engine) {
		if (m_engine->GetStream() && m_engine->GetStream()->GetSize() != -1)
			return false;
	} else if (HasStreamPlayer()) {
		if (m_streamPlayer->GetStream() && m_streamPlayer->GetStream()->GetSize() != -1)
			return false;
	}
	return true;
}

int BeCorePlayer::GetState()
{
	if (m_engine) {
		if (m_buffering)
			return m_engine->GetState() | 0x10;
		return m_engine->GetState();
	}
	if (HasStreamPlayer())
		return m_streamPlayer->GetState();
	return 0;
}

BePayload *BeCorePlayer::GetAudioInfo()
{
	BePayload *info = 0;
	if (m_engine)
		info = m_engine->GetAudioInfo();
	else if (HasStreamPlayer())
		info = m_streamPlayer->GetAudioInfo();
	return info;
}

SceUInt32 BeCorePlayer::GetPositionMs()
{
	if (m_engine)
		return m_engine->GetPosition() / 1000;
	if (HasStreamPlayer())
		return (SceUInt64)m_streamPlayer->GetPosition() / 1000;
	return 0;
}

SceUInt32 BeCorePlayer::GetDurationMs()
{
	if (m_engine)
		return m_engine->GetDuration() / 1000;
	if (HasStreamPlayer())
		return (SceUInt64)m_streamPlayer->GetDuration() / 1000;
	return 0;
}

int BeCorePlayer::GetPlaySpeed()
{
	if (!m_engine || m_buffering)
		return BE_PLAYER_ENGINE_SPEED_NORMAL;
	return m_engine->GetPlaySpeed();
}

bool BeCorePlayer::SeekSeconds(int seconds)
{
	if (!m_engine || m_buffering)
		return false;
	return m_engine->SeekSeconds(seconds);
}

bool BeCorePlayer::SetPlaySpeed(int speed, int position)
{
	if (!m_engine || m_buffering)
		return false;
	if (m_type == 1 && m_normalSpeedOnly)
		return m_engine->SetPlaySpeed(BE_PLAYER_ENGINE_SPEED_NORMAL, position);
	return m_engine->SetPlaySpeed(speed, position);
}

bool BeCorePlayer::SeekStopped(int position)
{
	if (!m_engine || m_buffering)
		return false;
	return m_engine->SeekStopped(position);
}

bool BeCorePlayer::IsPlayable()
{
	if (m_engine)
		return m_engine->IsPlayable();
	if (HasStreamPlayer())
		return m_streamPlayer->IsPlayable();
	return false;
}

bool BeCorePlayer::Start()
{
	if (m_engine)
		return m_engine->Start();
	if (HasStreamPlayer())
		return m_streamPlayer->Start();
	return false;
}

bool BeCorePlayer::Close()
{
	if (m_engine)
		return m_engine->Close();
	if (HasStreamPlayer())
		return m_streamPlayer->Close();
	return false;
}

bool BeCorePlayer::Stop()
{
	if (m_engine)
		return m_engine->Stop();
	if (HasStreamPlayer())
		return m_streamPlayer->Stop();
	return false;
}

bool BeCorePlayer::Resume()
{
	if (IsPlaying())
		return true;
	bool success = false;
	if (m_engine && !m_buffering)
		success = m_engine->Resume();
	else if (HasStreamPlayer())
		success = m_streamPlayer->Resume();
	if (success)
		m_pauseRequested = false;
	return success;
}

bool BeCorePlayer::Pause()
{
	if (!IsPlaying())
		return true;
	bool success = false;
	if (m_engine && !m_buffering)
		success = m_engine->Pause();
	else if (HasStreamPlayer())
		success = m_streamPlayer->Pause();
	if (success)
		m_pauseRequested = true;
	return success;
}

bool BeCorePlayer::TogglePause()
{
	return IsPlaying() ? Pause() : Resume();
}

SceInt64 BeCorePlayer::GetStreamSize()
{
	if (m_engine && m_engine->GetStream())
		return m_engine->GetStream()->GetSize();
	if (HasStreamPlayer() && m_streamPlayer->GetStream())
		return m_streamPlayer->GetStream()->GetSize();
	return -1;
}

bool BeCorePlayer::GetVideoInfo(BePlayerVideoInfo *info)
{
	info->data = 0;
	if (!m_engine)
		return false;
	bool success = m_engine->GetVideoInfo(info);
	if (m_monitorBuffer) {
		SceUInt64 position = m_engine->GetPosition();
		if (m_buffering) {
			if (m_bufferedBytes >= m_totalBytes || position + m_bufferSeconds * 1000000 <= m_bufferEnd) {
				m_buffering = false;
				if (m_pauseRequested)
					m_engine->Pause();
				else
					m_engine->Resume();
			}
		} else if (m_bufferedBytes < m_totalBytes && position + m_bufferSeconds * 1000000 > m_bufferEnd) {
			m_buffering = true;
			m_engine->Resume();
		}
	}
	return success;
}

int BeCorePlayer::Reset()
{
	m_pauseRequested = false;
	m_bufferActive = false;
	m_buffering = false;
	m_bufferEnd = 0;
	m_bufferStart = 0;
	if (m_bufferThread) {
		m_bufferRunning = false;
		beOsThreadJoin(m_bufferThread);
		m_bufferThread = 0;
	}
	m_dataMap = 0;
	if (m_tsEngine && m_tsEngine->GetState())
		m_tsEngine->Close();
	if (m_fileEngine && m_fileEngine->GetState())
		m_fileEngine->Close();
	if (m_streamPlayer && m_streamPlayer->GetState())
		m_streamPlayer->Close();
	if (m_auEngine && m_auEngine->GetState())
		m_auEngine->Close();
	if (m_streamInfo) {
		delete m_streamInfo;
		m_streamInfo = 0;
	}
	m_type = 0;
	m_engine = 0;
	m_normalSpeedOnly = false;
	return 0;
}

bool BeCorePlayer::SetFrameMemory(int width, int height, int count, void *memory)
{
	if (!memory)
		return false;
	if (m_frameBuffers)
		delete[] m_frameBuffers;
	m_frameMemory = memory;
	m_frameBuffers = 0;
	m_maxWidth = width;
	m_maxHeight = height;
	m_frameBufferCount = count;
	return true;
}

bool BeCorePlayer::SetFrameBuffers(int width, int height, int count, void *const *buffers)
{
	if (!buffers)
		return false;
	if (m_frameBuffers)
		delete[] m_frameBuffers;
	m_frameBuffers = new void *[count];
	m_maxWidth = width;
	m_maxHeight = height;
	m_frameBufferCount = count;
	for (int i = 0; i < count; ++i)
		m_frameBuffers[i] = buffers[i];
	return true;
}

bool BeCorePlayer::SetSourcePath(const char *path)
{
	if (!path || g_beClibStrlen(path) >= sizeof(m_sourcePath))
		return false;
	g_beClibMemset(m_sourcePath, 0, sizeof(m_sourcePath));
	g_beClibMemcpy(m_sourcePath, path, g_beClibStrlen(path));
	return true;
}

bool BeCorePlayer::SetCache(const char *path, SceInt64 size, int flags, int chunkSize, int priority)
{
	if (!path || g_beClibStrlen(path) >= sizeof(m_cachePath))
		return false;
	g_beClibMemset(m_cachePath, 0, sizeof(m_cachePath));
	g_beClibMemcpy(m_cachePath, path, g_beClibStrlen(path));
	m_cacheSize = size;
	m_cacheFlags = flags;
	m_chunkSize = chunkSize;
	m_priority = priority;
	return true;
}

bool BeCorePlayer::SetHttpConfig(const char *path)
{
	if (!path || g_beClibStrlen(path) >= sizeof(m_httpConfig))
		return false;
	g_beClibMemset(m_httpConfig, 0, sizeof(m_httpConfig));
	g_beClibMemcpy(m_httpConfig, path, g_beClibStrlen(path));
	return true;
}

bool BeCorePlayer::IsVideo(const char *url)
{
	if (!url || !g_beClibStrlen(url))
		return false;
	if (!g_beClibStrncmp(url, "ts://", 5) || !g_beClibStrncmp(url, "mp4://", 6))
		return true;
	if (!g_beClibStrncmp(url, "aac://", 6) || !g_beClibStrncmp(url, "mp3://", 6))
		return false;
	if (!g_beClibStrncmp(url, "pgdnmp4://", 10) && g_beClibStrlen(m_cachePath))
		return true;
	if (!g_beClibStrncmp(url, "dashmp4+", 8) || !g_beClibStrncmp(url, "gls_", 4))
		return true;
	if (!g_beClibStrncmp(url, "sw-", 3) || !g_beClibStrncmp(url, "swl-", 4) ||
	    !g_beClibStrncmp(url, "swh-", 4))
		return true;

	const char *slash = g_beClibStrrchr(url, '/');
	const char *query = g_beClibStrchr(slash, '?');
	char *name = 0;
	const char *extension = 0;
	if (slash) {
		if (query && query > slash + 1) {
			SceSize size = query - slash;
			name = (char *)beMalloc(size);
			if (name) {
				g_beClibMemset(name, 0, size);
				g_beClibMemcpy(name, slash + 1, size - 1);
				beLog(4, "[BECore] \x1b[32m\x1b[40msplit from query string [%s]\n\x1b[0m", name);
				extension = g_beClibStrrchr(name, '.');
			}
		}
		if (!extension)
			extension = g_beClibStrrchr(slash, '.');
	}
	if (extension && g_beClibStrncasecmp(extension, ".ts", 4) &&
	    g_beClibStrncasecmp(extension, ".mpg", 5) && g_beClibStrncasecmp(extension, ".m2ts", 6) &&
	    g_beClibStrncasecmp(extension, ".mp4", 5) && g_beClibStrncasecmp(extension, ".m4v", 5) &&
	    g_beClibStrncasecmp(extension, ".m4a", 5) && g_beClibStrncasecmp(extension, ".m3u8", 6)) {
		if (!g_beClibStrncasecmp(extension, ".aac", 5) || !g_beClibStrncasecmp(extension, ".mp3", 5)) {
			if (name)
				beFree(name);
			return false;
		}
		beLog(4, "[BECore] \x1b[32m\x1b[40munsupported video type [%s]\n\x1b[0m", extension);
	}
	if (name)
		beFree(name);
	return true;
}

bool BeCorePlayer::SetVariant(int mode, int argument, SceUInt32 minimum, SceUInt32 maximum)
{
	int variantMode;
	switch (mode) {
	case 0: variantMode = 0; break;
	case 1: variantMode = 1; break;
	case 2: variantMode = 3; break;
	default: return false;
	}
	if (!m_liveOption) {
		m_liveOption = new BeLsOption;
		if (!m_liveOption)
			return false;
		m_liveOption->owner = this;
		m_liveOption->chunkSize = 385024;
		m_liveOption->chunkCount = 8;
	}
	m_liveOption->variantMode = variantMode;
	m_liveOption->variantArg = argument;
	m_liveOption->minimum = minimum;
	m_liveOption->maximum = maximum;
	return true;
}

void BeCorePlayer::SetDecoderMemory(SceInt64 offset, SceUInt64 size)
{
	m_decoderOffset = offset;
	m_decoderSize = size;
}


void BeCorePlayer::OnPatParsed(BePlayerEngine *engine, int count, int *programNumbers)
{
	static_cast<BeTsEngine *>(engine)->SetProgram(programNumbers[0]);
}

void BeCorePlayer::OnProgramLost(BePlayerEngine *engine, int programNumber)
{
}

void BeCorePlayer::OnCaptionData(SceUInt16 service, SceUInt16 size, const void *data)
{
	if (m_eventListener) {
		struct Caption {
			SceUInt16 service;
			SceUInt16 size;
			const void *data;
		} caption = { service, size, data };
		LsEvent event;
		event.id = reinterpret_cast<int>(m_tsEngine);
		event.type = 5;
		event.code = reinterpret_cast<int>(&caption);
		m_eventListener->OnEvent(&event);
	}
}

void BeCorePlayer::OnHeaderParsed(BePlayerEngine *engine, bool parsed, SceUInt64 durationUs,
	BeIsobmfdecDataMap *map)
{
	if (m_fileEngine != engine)
		return;

	beLog(1, "[BECore] >>>> Movie header parse '%s'!, duration : %llu usec\n",
		parsed ? "OK" : "NG", durationUs);
	m_dataMap = map;
	if (!parsed && m_eventListener) {
		LsEvent event;
		event.id = reinterpret_cast<int>(m_fileEngine);
		event.type = 4;
		event.code = 0x80000006;
		m_eventListener->OnEvent(&event);
	}
}

void BeCorePlayer::OnNoMovieBox(BePlayerEngine *engine, SceUInt64 fileSize)
{
	if (m_fileEngine == engine && m_eventListener) {
		LsEvent event;
		event.id = reinterpret_cast<int>(engine);
		event.type = 4;
		event.code = 0x80000002;
		m_eventListener->OnEvent(&event);
	}
}

void BeCorePlayer::OnNoMemory(BePlayerEngine *engine, SceSize needed, SceSize available)
{
	if (m_fileEngine == engine && m_eventListener) {
		LsEvent event;
		event.id = reinterpret_cast<int>(engine);
		event.type = 4;
		event.code = 0x80000003;
		m_eventListener->OnEvent(&event);
	}
}

void BeCorePlayer::OnDecodeError(BePlayerEngine *engine, int streamKind, int error)
{
	if (m_fileEngine == engine && m_eventListener) {
		LsEvent event;
		event.id = reinterpret_cast<int>(engine);
		event.type = 4;
		event.code = 0x80000004;
		m_eventListener->OnEvent(&event);
	}
}

void BeCorePlayer::OnFileIoError(BePlayerEngine *engine, const char *url, int size)
{
	if (m_fileEngine == engine && m_eventListener) {
		struct FileError {
			const char *url;
			int size;
		} detail = { url, size };
		LsEvent event;
		event.id = reinterpret_cast<int>(engine);
		event.type = 6;
		event.code = reinterpret_cast<int>(&detail);
		m_eventListener->OnEvent(&event);
	}
}

bool BeCorePlayer::IsBuffered(BePlayerEngine *engine, SceUInt64 offset, SceUInt32 size)
{
	return m_dataMap && m_bufferedBytes >= offset + size;
}

void BeCorePlayer::SetDownloadedSize(SceUInt64 size)
{
	if (size != m_bufferedBytes) {
		m_bufferedBytes = size;
		m_bufferActive = true;
	}
}

bool BeCorePlayer::OnReadBegin()
{
	m_readStart = beOsGetTimeMs();
	m_readStarted = true;
	return true;
}

bool BeCorePlayer::OnReadEnd(SceInt64 size)
{
	if (!m_readStarted)
		return false;
	SceInt64 now = beOsGetTimeMs();
	for (int i = m_sampleCount; i > 0; --i)
		m_bufferHistory[i] = m_bufferHistory[i - 1];
	SceInt64 elapsed = now - m_readStart;
	m_bufferHistory[0].elapsed = elapsed;
	m_bufferHistory[0].bytes = size;
	/* The oldest sample is shifted into the tenth slot but excluded from the average. */
	if (++m_sampleCount == 10)
		--m_sampleCount;
	SceUInt64 totalTime = 0;
	SceUInt64 totalSize = 0;
	for (int i = 0; i < m_sampleCount; ++i) {
		totalTime += m_bufferHistory[i].elapsed;
		totalSize += m_bufferHistory[i].bytes;
	}
	m_lastRate = elapsed > 0 ? 1000000 * size / elapsed : 0;
	m_averageRate = totalTime ? 1000000 * totalSize / totalTime : 0;
	return true;
}

void BeCorePlayer::OnOpen()
{
	m_bufferedBytes = 0;
	m_totalBytes = 0;
	m_bufferEnd = 0;
	m_bufferStart = 0;
	m_bufferActive = true;
	m_sampleCount = 0;
	for (int i = 0; i < 10; ++i) {
		m_bufferHistory[i].elapsed = 0;
		m_bufferHistory[i].bytes = 0;
	}
	m_averageRate = 0;
	m_lastRate = 0;
}

int BeCorePlayer::GetBufferPercent()
{
	if (m_type == 2 && m_fileEngine && m_bufferSeconds > 0) {
		SceUInt64 position = m_fileEngine->GetPosition();
		SceUInt64 end = m_bufferEnd;
		int percent = 100 * (end - position) / (1000000 * m_bufferSeconds);
		if (percent < 0)
			percent = 0;
		else if (percent > 100)
			percent = 100;
		return end >= m_fileEngine->GetDuration() ? 100 : percent;
	}
	if (m_type == 1 && m_tsEngine && m_bufferSeconds > 0 && m_tsEngine->GetStream() &&
	    m_tsEngine->GetStream()->GetLiveStats()) {
		SceUInt64 position = m_tsEngine->GetPosition();
		SceUInt64 end = m_bufferEnd;
		int percent = 100 * (end - position) / (1000000 * m_bufferSeconds);
		if (percent < 0)
			percent = 0;
		else if (percent > 100)
			percent = 100;
		return end >= m_tsEngine->GetDuration() ? 100 : percent;
	}
	return 100;
}

bool BeCorePlayer::GetParam(const char *name, BeAvComponent *component, BeEvent *event, BePropertyValue *value)
{
	if (!component || !event || event->m_id != BE_EVENT_PORT_TO_CONNECT ||
	    static_cast<BePortEvent *>(event)->m_data.descKind != BE_KIND_AVCDEC)
		return false;
	if (g_beClibStrcmp(name, "avc-dmem-offset") == 0) {
		value->type = BE_PROPERTY_TYPE_INT64;
		value->value.int64Value = m_decoderOffset;
		return true;
	}
	if (g_beClibStrcmp(name, "avc-dmem-size") == 0) {
		value->type = BE_PROPERTY_TYPE_UINT64;
		value->value.uint64Value = m_decoderSize;
		return true;
	}
	return false;
}

bool BeCorePlayer::SetTracks(int audioId, int captionId)
{
	switch (m_type) {
	case 1:
		return m_tsEngine->SetAudioTrack(audioId);
	case 2:
		return static_cast<BeMp4Engine *>(m_fileEngine)->SetTracks(audioId, captionId);
	default:
		return false;
	}
}

int BeCorePlayer::GetCaptionDelay()
{
	if (m_type == 2 && m_fileEngine)
		return static_cast<BeMp4Engine *>(m_fileEngine)->GetCaptionDelay();
	return 0;
}

bool BeCorePlayer::SetCaptionDelay(int delayMs)
{
	if (m_type != 2 || !m_fileEngine)
		return false;
	static_cast<BeMp4Engine *>(m_fileEngine)->SetCaptionDelay(delayMs);
	return true;
}

int BeCorePlayer::GetCaptionTrackCount()
{
	int count = 0;
	if (m_type == 2 && m_fileEngine) {
		BeMp4Engine *engine = static_cast<BeMp4Engine *>(m_fileEngine);
		const BeMp4EngineTrack *tracks = engine->GetTracks();
		int total = engine->GetTrackCount();
		if (tracks && total > 0) {
			for (int i = 0; i < total; ++i)
				if (tracks[i].streamKind == BE_MP4_ENGINE_CAPTION_KIND)
					++count;
		}
	}
	return count;
}

int BeCorePlayer::GetCaptionTracks(BePlayerCaptionTrack *out, int capacity)
{
	int count = 0;
	if (!out || capacity <= 0)
		return -1;
	if (m_type == 2 && m_fileEngine) {
		BeMp4Engine *engine = static_cast<BeMp4Engine *>(m_fileEngine);
		int selected = engine->GetCaptionTrackId();
		const BeMp4EngineTrack *tracks = engine->GetTracks();
		int total = engine->GetTrackCount();
		if (tracks && total > 0) {
			for (int i = 0; i < total && count < capacity; ++i) {
				if (tracks[i].streamKind == BE_MP4_ENGINE_CAPTION_KIND) {
					out[count].id = tracks[i].id;
					g_beClibMemcpy(out[count].language, tracks[i].language, sizeof(out[count].language));
					out[count].selected = out[count].id == selected;
					++count;
				}
			}
		}
	}
	return count;
}

int BeCorePlayer::GetAudioTrackCount()
{
	int count = 0;
	switch (m_type) {
	case 1: {
		if (!m_tsEngine || !m_streamInfo)
			break;
		int pmtPid = m_tsEngine->GetProgramPmtPid();
		if (!m_streamInfo->IsPmtComplete(pmtPid)) {
			beLog(1, "[BECore] Program ID [%u] : PMT is not parsed\n", pmtPid);
			return 0;
		}
		int total = m_streamInfo->GetEsCount(pmtPid);
		if (total <= 1)
			return 0;
		BeMp2sysEsEntry *entries = new BeMp2sysEsEntry[total];
		if (!entries)
			break;
		int size = m_streamInfo->GetEsList(pmtPid, total, entries);
		if (size > total) {
			delete[] entries;
			return 0;
		}
		for (int i = 0; i < size; ++i) {
			if (beStreamKindIsDemux(entries[i].avStreamType)) {
				++count;
			}
		}
		delete[] entries;
		break;
	}
	case 2: {
		if (!m_fileEngine)
			break;
		BeMp4Engine *engine = static_cast<BeMp4Engine *>(m_fileEngine);
		const BeMp4EngineTrack *tracks = engine->GetTracks();
		int total = engine->GetTrackCount();
		if (tracks && total > 0) {
			for (int i = 0; i < total; ++i) {
				if (beStreamKindIsDemux(tracks[i].streamKind)) {
					++count;
				}
			}
		}
		break;
	}
	}
	return count;
}

int BeCorePlayer::GetAudioTracks(BePlayerAudioTrack *out, int capacity)
{
	int count = 0;
	if (!out || capacity <= 0)
		return -1;
	switch (m_type) {
	case 1: {
		if (!m_tsEngine || !m_streamInfo)
			break;
		int pmtPid = m_tsEngine->GetProgramPmtPid();
		int selected = m_tsEngine->GetSelectedAudioPid();
		if (!m_streamInfo->IsPmtComplete(pmtPid)) {
			beLog(1, "[BECore] Program ID [%u] : PMT is not parsed\n", pmtPid);
			return -1;
		}
		int total = m_streamInfo->GetEsCount(pmtPid);
		if (total <= 1)
			return -1;
		BeMp2sysEsEntry *entries = new BeMp2sysEsEntry[total];
		if (!entries)
			break;
		int size = m_streamInfo->GetEsList(pmtPid, total, entries);
		if (size > total) {
			delete[] entries;
			return -1;
		}
		for (int i = 0; i < size && count < capacity; ++i) {
			if (beStreamKindIsDemux(entries[i].avStreamType)) {
				out[count].id = entries[i].pid;
				out[count].streamKind = entries[i].avStreamType;
				g_beClibMemcpy(out[count].language, "und", sizeof(out[count].language));
				if (out[count].id == selected)
					out[count].selected = true;
				else
					out[count].selected = false;
				++count;
			}
		}
		delete[] entries;
		break;
	}
	case 2: {
		if (!m_fileEngine)
			break;
		BeMp4Engine *engine = static_cast<BeMp4Engine *>(m_fileEngine);
		int selected = engine->GetSelectedAudioTrack();
		const BeMp4EngineTrack *tracks = engine->GetTracks();
		int total = engine->GetTrackCount();
		if (tracks && total > 0) {
			for (int i = 0; i < total && count < capacity; ++i) {
				if (beStreamKindIsDemux(tracks[i].streamKind)) {
					out[count].id = tracks[i].id;
					out[count].streamKind = tracks[i].streamKind;
					g_beClibMemcpy(out[count].language, tracks[i].language, sizeof(out[count].language));
					if (out[count].id == selected)
						out[count].selected = true;
					else
						out[count].selected = false;
					++count;
				}
			}
		}
		break;
	}
	}
	return count;
}

BeRingbufInfo *BeCorePlayer::GetRingbufInfo()
{
	switch (m_type) {
	case 1:
		if (m_tsEngine && m_tsEngine->GetRingbufInfo(m_ringbufInfo))
			return m_ringbufInfo;
		break;
	case 2:
		if (m_fileEngine && static_cast<BeMp4Engine *>(m_fileEngine)->GetRingbufInfo(m_ringbufInfo))
			return m_ringbufInfo;
		break;
	}
	return 0;
}

BeComponentInfo *BeCorePlayer::GetDemuxInfo()
{
	switch (m_type) {
	case 1:
		if (m_tsEngine && m_tsEngine->GetDemuxInfo(m_tsInfo))
			return m_tsInfo;
		break;
	case 2:
		if (m_fileEngine && static_cast<BeMp4Engine *>(m_fileEngine)->GetDemuxInfo(m_mp4Info))
			return m_mp4Info;
		break;
	case 3:
	case 4:
		if (m_streamPlayer && m_streamPlayer->GetDemuxInfo(m_passThroughInfo))
			return m_passThroughInfo;
		break;
	}
	return 0;
}

BeAubufInfo *BeCorePlayer::GetAubufInfo(int index)
{
	if (index < 0 || index >= 2)
		return 0;
	switch (m_type) {
	case 1:
		if (m_tsEngine && m_tsEngine->GetAubufInfo(index, m_aubufInfo[index]))
			return m_aubufInfo[index];
		break;
	case 2:
		if (m_fileEngine && static_cast<BeMp4Engine *>(m_fileEngine)->GetAubufInfo(index, m_aubufInfo[index]))
			return m_aubufInfo[index];
		break;
	case 3:
	case 4:
		if (m_streamPlayer && index == 0 && m_streamPlayer->GetAubufInfo(m_aubufInfo[index]))
			return m_aubufInfo[index];
		break;
	case 5:
		if (m_auEngine && m_auEngine->GetAubufInfo(index, m_aubufInfo[index]))
			return m_aubufInfo[index];
		break;
	}
	return 0;
}

BeVframebufInfo *BeCorePlayer::GetVframebufInfo()
{
	switch (m_type) {
	case 1:
		if (m_tsEngine && m_tsEngine->GetVframebufInfo(m_vframebufInfo))
			return m_vframebufInfo;
		break;
	case 2:
		if (m_fileEngine && static_cast<BeMp4Engine *>(m_fileEngine)->GetVframebufInfo(m_vframebufInfo))
			return m_vframebufInfo;
		break;
	case 5:
		if (m_auEngine && m_auEngine->GetVframebufInfo(m_vframebufInfo))
			return m_vframebufInfo;
		break;
	}
	return 0;
}

BeAframebufInfo *BeCorePlayer::GetAframebufInfo()
{
	switch (m_type) {
	case 1:
		if (m_tsEngine && m_tsEngine->GetAframebufInfo(m_aframebufInfo))
			return m_aframebufInfo;
		break;
	case 2:
		if (m_fileEngine && static_cast<BeMp4Engine *>(m_fileEngine)->GetAframebufInfo(m_aframebufInfo))
			return m_aframebufInfo;
		break;
	case 3:
	case 4:
		if (m_streamPlayer && m_streamPlayer->GetAframebufInfo(m_aframebufInfo))
			return m_aframebufInfo;
		break;
	case 5:
		if (m_auEngine && m_auEngine->GetAframebufInfo(m_aframebufInfo))
			return m_aframebufInfo;
		break;
	}
	return 0;
}

bool BeCorePlayer::NextAudioTrack()
{
	switch (m_type) {
	case 1: {
		if (!m_tsEngine || !m_streamInfo)
			break;
		int pmtPid = m_tsEngine->GetProgramPmtPid();
		int selected = m_tsEngine->GetSelectedAudioPid();
		if (!m_streamInfo->IsPmtComplete(pmtPid)) {
			beLog(1, "[BECore] Program ID [%u] : PMT is not parsed\n", pmtPid);
			return false;
		}
		int total = m_streamInfo->GetEsCount(pmtPid);
		if (total <= 1)
			return false;
		BeMp2sysEsEntry *entries = new BeMp2sysEsEntry[total];
		if (!entries)
			break;
		int size = m_streamInfo->GetEsList(pmtPid, total, entries);
		if (size > total) {
			delete[] entries;
			return false;
		}
		int current = -1;
		for (int i = 0; i < size; ++i) {
			if (entries[i].pid == selected) {
				current = i;
				break;
			}
		}
		int pid = 0;
		for (int i = 0; i < size; ++i) {
			int index = (current + 1 + i) % size;
			if (beStreamKindIsDemux(entries[index].avStreamType)) {
				pid = entries[index].pid;
				break;
			}
		}
		delete[] entries;
		return m_tsEngine->SetAudioTrack(pid);
	}
	case 2:
		if (m_fileEngine)
			return static_cast<BeMp4Engine *>(m_fileEngine)->NextAudioTrack();
		break;
	}
	return false;
}

bool BeCorePlayer::PreviousAudioTrack()
{
	switch (m_type) {
	case 1: {
		if (!m_tsEngine || !m_streamInfo)
			break;
		int pmtPid = m_tsEngine->GetProgramPmtPid();
		int selected = m_tsEngine->GetSelectedAudioPid();
		if (!m_streamInfo->IsPmtComplete(pmtPid)) {
			beLog(1, "[BECore] Program ID [%u] : PMT is not parsed\n", pmtPid);
			return false;
		}
		int total = m_streamInfo->GetEsCount(pmtPid);
		if (total <= 1)
			return false;
		BeMp2sysEsEntry *entries = new BeMp2sysEsEntry[total];
		if (!entries)
			break;
		int size = m_streamInfo->GetEsList(pmtPid, total, entries);
		if (size > total) {
			delete[] entries;
			return false;
		}
		int current = -1;
		for (int i = 0; i < size; ++i) {
			if (entries[i].pid == selected) {
				current = i;
				break;
			}
		}
		int pid = 0;
		for (int i = 0; i < size; ++i) {
			int index = (current + 2 * size - 1 - i) % size;
			if (beStreamKindIsDemux(entries[index].avStreamType)) {
				pid = entries[index].pid;
				break;
			}
		}
		delete[] entries;
		return m_tsEngine->SetAudioTrack(pid);
	}
	case 2:
		if (m_fileEngine)
			return static_cast<BeMp4Engine *>(m_fileEngine)->PreviousAudioTrack();
		break;
	}
	return false;
}

bool BeCorePlayer::GetCaptionText(char *text, int size, SceUInt64 *pts)
{
	if (m_type == 2 && m_fileEngine)
		return static_cast<BeMp4Engine *>(m_fileEngine)->GetCaptionText(text, size, pts);
	return false;
}

bool BeCorePlayer::Open(int type, const char *url, const BePlayerEngineParam *param)
{
	bool success = false;
	switch (type) {
	case 0:
		break;
	case 1:
		if (m_tsEngine) {
			success = m_tsEngine->Open(url, param);
			if (success)
				m_engine = m_tsEngine;
		}
		break;
	case 2:
		if (m_fileEngine) {
			success = m_fileEngine->Open(url, param);
			if (success)
				m_engine = m_fileEngine;
		}
		break;
	case 3:
	case 4:
		if (m_streamPlayer) {
			success = m_streamPlayer->Open(url, param);
			m_engine = 0;
		}
		break;
	case 5:
		if (m_auEngine) {
			success = m_auEngine->Open(url, param);
			if (success)
				m_engine = m_auEngine;
		}
		break;
	}
	if (success) {
		m_type = type;
		if (g_beClibStrncmp("examLsStream://", url, 15) == 0)
			m_normalSpeedOnly = true;
		else
			m_normalSpeedOnly = false;
	}
	return success;
}

bool BeCorePlayer::Open(int type, BeStream *stream, bool closeStream, const BePlayerEngineParam *param)
{
	bool success = false;
	switch (type) {
	case 0:
		break;
	case 1:
		if (m_tsEngine) {
			success = m_tsEngine->Open(stream, closeStream, param);
			if (success)
				m_engine = m_tsEngine;
		}
		break;
	case 2:
		if (m_fileEngine) {
			success = m_fileEngine->Open(stream, closeStream, param);
			if (success)
				m_engine = m_fileEngine;
		}
		break;
	case 3:
	case 4:
		if (m_streamPlayer) {
			success = m_streamPlayer->Open(stream, closeStream);
			m_engine = 0;
		}
		break;
	case 5:
		if (m_auEngine) {
			success = m_auEngine->Open(stream, closeStream, param);
			if (success)
				m_engine = m_auEngine;
		}
		break;
	}
	if (success) {
		m_type = type;
	}
	return success;
}

/* the configuration of a request the player opens itself: the defaults and the host's user agent */
static inline void beCorePlayerInitHttpConfig(SimpleVITAHttpConfig *config, const char *userAgent)
{
	config->recvTimeout = BE_CORE_PLAYER_HTTP_TIMEOUT;
	config->sendTimeout = BE_CORE_PLAYER_HTTP_TIMEOUT;
	config->connectTimeout = BE_CORE_PLAYER_HTTP_TIMEOUT;
	config->method = 0;
	g_beClibMemset(config->userAgent, 0, sizeof(config->userAgent));
	config->postData = 0;
	config->contentType = 0;
	config->postDataSize = 0;
	config->autoRedirect = true;
	config->cookieEnabled = false;
	config->expectedStatus = BE_CORE_PLAYER_HTTP_STATUS_OK;
	g_beClibMemcpy(config->userAgent, userAgent, sizeof(config->userAgent));
}

static inline void beCorePlayerClearPgdnOption(BePgdnMp4Option *option)
{
	option->sourceOption = 0;
	option->sourceOptionSize = 0;
	option->writerOption = 0;
	option->writerOptionSize = 0;
	option->readerOption = 0;
	option->readerOptionSize = 0;
	g_beClibMemset(option->cachePath, 0, sizeof(option->cachePath));
	option->newCache = false;
	option->listener = 0;
	option->threadPriority = BE_PGDN_MP4_THREAD_PRIORITY;
	option->threadStackSize = BE_PGDN_MP4_THREAD_STACK_SIZE;
}

static inline bool beCorePlayerIsHttp(const char *url)
{
	return g_beClibStrncmp("http://", url, 7) == 0 || g_beClibStrncmp("https://", url, 8) == 0;
}

bool BeCorePlayer::OpenMp4(const char *url, bool start)
{
	if (!m_fileEngine)
		return false;
	Reset();
	BeStreamOption streamOption;
	BeMp4EngineParam param;
	SimpleVITAHttpConfig httpConfig;
	BePgdnMp4Option pgdnOption;
	param.audioOutput = true;
	param.maxWidth = m_maxWidth;
	param.maxHeight = m_maxHeight;
	param.vframebufCount = m_frameBufferCount;
	param.frameBufferMemory = m_frameMemory;
	param.frameBuffers = m_frameBuffers;
	param.paramProvider = this;
	param.autoRewind = false;
	param.listener = this;
	m_monitorBuffer = false;
	streamOption.listenerId = 0;
	streamOption.listener = 0;
	streamOption.httpConfig = 0;
	beCorePlayerInitHttpConfig(&httpConfig, m_httpConfig);
	beCorePlayerClearPgdnOption(&pgdnOption);
	if (beCorePlayerIsHttp(url)) {
		streamOption.listenerId = reinterpret_cast<int>(this);
		streamOption.listener = m_eventListener;
		streamOption.httpConfig = &httpConfig;
		param.streamOption = &streamOption;
	} else if (g_beClibStrncmp(BE_PGDN_MP4_SCHEME, url, 10) == 0) {
		const char *source = url + 10;
		if (g_beClibStrlen(m_cachePath) != 0 && m_cacheSize != -1) {
			url = source;
			if (beCorePlayerIsHttp(source)) {
				streamOption.listenerId = reinterpret_cast<int>(this);
				streamOption.listener = m_eventListener;
				streamOption.httpConfig = &httpConfig;
				param.streamOption = &streamOption;
			}
		} else {
			m_monitorBuffer = true;
			beCorePlayerClearPgdnOption(&pgdnOption);
			if (beCorePlayerIsHttp(source)) {
				streamOption.listenerId = reinterpret_cast<int>(this);
				streamOption.listener = m_eventListener;
				streamOption.httpConfig = &httpConfig;
				pgdnOption.sourceOption = &streamOption;
				pgdnOption.sourceOptionSize = sizeof(streamOption);
				g_beClibMemcpy(pgdnOption.cachePath, m_cachePath, g_beClibStrlen(m_cachePath));
				pgdnOption.newCache = true;
				pgdnOption.listener = this;
				param.streamOption = reinterpret_cast<const BeStreamOption *>(&pgdnOption);
			}
		}
	}

	if (m_monitorBuffer) {
		static_cast<BeMp4Engine *>(m_fileEngine)->SetRingbuf(false, BE_CORE_PLAYER_RINGBUF_CHUNK_SIZE,
			BE_CORE_PLAYER_RINGBUF_SIZE, BE_CORE_PLAYER_RINGBUF_CENTER, -1, 0);
	} else if (g_beClibStrlen(m_cachePath) != 0 && m_cacheSize != -1) {
		static_cast<BeMp4Engine *>(m_fileEngine)->SetRingbuf(true, m_chunkSize, m_cacheSize, m_cacheFlags,
			m_priority, m_cachePath);
	} else if (m_cacheSize == -1) {
		static_cast<BeMp4Engine *>(m_fileEngine)->SetRingbuf(true, BE_CORE_PLAYER_RINGBUF_CHUNK_SIZE,
			BE_CORE_PLAYER_RINGBUF_SIZE, BE_CORE_PLAYER_RINGBUF_CENTER, -1, 0);
	} else {
		static_cast<BeMp4Engine *>(m_fileEngine)->SetRingbuf(true, m_chunkSize, m_cacheSize, m_cacheFlags,
			m_priority, 0);
	}
	OnOpen();
	m_bufferRunning = true;
	if (m_bufferThread == 0) {
		SceSize stackSize = 0x4000;
		BeParam *value = beParamGet(BE_PARAM_PLAYABLE_TIME_THREAD_PRIORITY);
		int priority = 191;
		if (value != 0)
			priority = value->value;
		value = beParamGet(BE_PARAM_PLAYABLE_TIME_THREAD_STACK_SIZE);
		if (value != 0)
			stackSize = value->value;
		m_bufferThread = beOsThreadCreate("SceBePlayableTimeGetThread", PlayableTimeThreadEntry, this,
			stackSize);
		if (m_bufferThread < 0) {
			m_bufferRunning = false;
			return false;
		}
		beOsSetThreadPriority(m_bufferThread, priority);
	}
	if (!m_fileEngine->Open(url, &param) || !m_fileEngine->Start())
		return false;
	if (!start) {
		if (!m_fileEngine->Pause())
			return false;
		m_pauseRequested = true;
	}
	m_engine = m_fileEngine;
	m_type = 2;
	m_normalSpeedOnly = false;
	return true;
}

bool BeCorePlayer::OpenTs(const char *url, bool start, bool live, bool gls)
{
	if (!m_tsEngine)
		return false;
	Reset();
	BeTsEngineParam param;
	param.audioOutput = true;
	param.listener = this;
	param.maxWidth = m_maxWidth;
	param.maxHeight = m_maxHeight;
	param.bufferingMode = 2;
	param.vframebufCount = m_frameBufferCount;
	param.frameBufferMemory = m_frameMemory;
	param.frameBuffers = m_frameBuffers;
	param.defaultSequenceValue = 0;
	param.paramProvider = this;
	if (!m_streamInfo) {
		m_streamInfo = new BeStreamInfo;
		if (m_streamInfo && !m_streamInfo->Initialize()) {
			beLog(2, "[BECore] \x1b[31mCTSFilter::Initialize() failed\n\x1b[0m");
			if (m_streamInfo)
				delete m_streamInfo;
			m_streamInfo = 0;
		}
	}
	param.streamInfo = m_streamInfo;
	if (live) {
		BeLsOption lsOption;
		if (g_beClibStrncmp("examLsStream://", url, 15) == 0) {
			m_normalSpeedOnly = true;
			lsHttpSetUserAgent(m_httpConfig);
			if (m_liveOption) {
				m_liveOption->listener = m_eventListener;
				m_liveOption->engine = m_tsEngine;
				beLog(1, "[BECore] use custom hls bandwidth [first selection %d, target %d, min %d, max %d]\n",
					m_liveOption->variantMode, m_liveOption->variantArg, m_liveOption->minimum,
					m_liveOption->maximum);
				param.streamOption = reinterpret_cast<const BeStreamOption *>(m_liveOption);
			} else {
				lsOption.owner = this;
				lsOption.listener = m_eventListener;
				lsOption.engine = m_tsEngine;
				lsOption.chunkSize = 385024;
				lsOption.chunkCount = 8;
				beLog(1, "[BECore] use default hls bandwidth [first selection %d, target %d, min %d, max %d]\n",
					lsOption.variantMode, lsOption.variantArg, lsOption.minimum, lsOption.maximum);
				param.streamOption = reinterpret_cast<const BeStreamOption *>(&lsOption);
			}
		}
		if (!m_tsEngine->Open(url, &param))
			return false;
	} else {
		BeStreamOption streamOption;
		SimpleVITAHttpConfig httpConfig;

		streamOption.listenerId = 0;
		streamOption.listener = 0;
		streamOption.httpConfig = 0;
		beCorePlayerInitHttpConfig(&httpConfig, m_httpConfig);
		if (g_beClibStrlen(m_sourcePath) != 0) {
			BeTsIdxAdapterOption adapterOption;
			BeTsIdxStreamOption indexOption;
			char adapterUrl[0x400];

			indexOption.Clear();
			adapterOption.Clear();
			if (beCorePlayerIsHttp(url)) {
				streamOption.listenerId = reinterpret_cast<int>(this);
				streamOption.listener = m_eventListener;
				streamOption.httpConfig = &httpConfig;
				indexOption.sourceOption = &streamOption;
				indexOption.sourceOptionSize = sizeof(streamOption);
			}
			g_beClibSnprintf(indexOption.indexUrl, sizeof(indexOption.indexUrl), "%s%s.tsidx", m_sourcePath,
				g_beClibStrrchr(url, '/'));
			const char *extension = g_beClibStrrchr(url, '.');
			if (extension && g_beClibStrncasecmp(extension, ".m2ts", 6) == 0) {
				indexOption.packetHeaderSize = 4;
				param.extraHeaderSize = 4;
				indexOption.packetHeaderBeforeSync = true;
				param.extraHeaderBeforeSync = true;
				adapterOption.readSize = 98304;
				adapterOption.packetSize = 192;
			}
			adapterOption.streamOption = &indexOption;
			param.streamOption = reinterpret_cast<const BeStreamOption *>(&adapterOption);
			g_beClibSnprintf(adapterUrl, sizeof(adapterUrl), "%s%s", "tsidxadapter://", url);
			if (!m_tsEngine->Open(adapterUrl, &param))
				return false;
		} else {
			if (beCorePlayerIsHttp(url)) {
				streamOption.listenerId = reinterpret_cast<int>(this);
				streamOption.listener = m_eventListener;
				streamOption.httpConfig = &httpConfig;
				param.streamOption = &streamOption;
			}
			const char *extension = g_beClibStrrchr(url, '.');
			if (extension && g_beClibStrncasecmp(extension, ".m2ts", 6) == 0) {
				param.extraHeaderSize = 4;
				param.extraHeaderBeforeSync = true;
			}
			if (!m_tsEngine->Open(url, &param))
				return false;
		}
	}
	if (!m_tsEngine->Start())
		return false;
	if (!start) {
		if (!m_tsEngine->Pause())
			return false;
		m_pauseRequested = true;
	}
	m_engine = m_tsEngine;
	m_type = 1;
	return true;
}

/* The formats StartMovie has no engine for; nothing calls them. */
bool BeCorePlayer::OpenAudio(const char *url, bool start)
{
	return false;
}

bool BeCorePlayer::StartMovie(const char *url, bool start)
{
	if (!url || !g_beClibStrlen(url))
		return false;
	beLog(4, "[BECore] \x1b[32m\x1b[40mStart Movie[%s]\n\x1b[0m", url);
	bool success = false;
	bool gls = false;
	if (!g_beClibStrncmp(url, "ts://", 5)) {
		success = OpenTs(url + 5, start, true, false);
	} else if (!g_beClibStrncmp(url, "mp4://", 6)) {
		success = OpenMp4(url + 6, start);
	} else if (!g_beClibStrncmp(url, "aac://", 6) || !g_beClibStrncmp(url, "mp3://", 6)) {
		/* audio only: the stream player's */
	} else if (!g_beClibStrncmp(url, "pgdnmp4://", 10) && g_beClibStrlen(m_cachePath)) {
		success = OpenMp4(url, start);
	} else if (g_beClibStrncmp(url, "dashmp4+", 8)) {
		const char *path = url;
		if (!g_beClibStrncmp(url, "gls_", 4)) {
			gls = true;
			path = url + 4;
		} else if (!g_beClibStrncmp(url, "sw-", 3)) {
			path = url + 3;
			SetVariant(2, 1500, 0, 0);
		} else if (!g_beClibStrncmp(url, "swl-", 4)) {
			path = url + 4;
			SetVariant(0, 0, 0, 0);
		} else if (!g_beClibStrncmp(url, "swh-", 4)) {
			path = url + 4;
			SetVariant(1, 0, 0, 0);
		}
		if (!g_beClibStrlen(path))
			return false;

		const char *slash = g_beClibStrrchr(path, '/');
		const char *query = 0;
		if (slash)
			query = g_beClibStrchr(slash, '?');
		char *name = 0;
		const char *extension = 0;
		bool known = false;
		if (slash) {
			if (query && query > slash + 1) {
				SceSize size = query - slash;
				name = (char *)beMalloc(size);
				if (name) {
					g_beClibMemset(name, 0, size);
					g_beClibMemcpy(name, slash + 1, size - 1);
					beLog(4, "[BECore] \x1b[32m\x1b[40msplit from query string [%s]\n\x1b[0m", name);
					extension = g_beClibStrrchr(name, '.');
				}
			}
			if (!extension)
				extension = g_beClibStrrchr(slash, '.');
		}
		if (extension) {
			known = true;
			if (!g_beClibStrncasecmp(extension, ".ts", 4) || !g_beClibStrncasecmp(extension, ".mpg", 5) ||
			    !g_beClibStrncasecmp(extension, ".m2ts", 6)) {
				success = OpenTs(path, start, false, gls);
			} else if (!g_beClibStrncasecmp(extension, ".mp4", 5) ||
				   !g_beClibStrncasecmp(extension, ".m4v", 5) ||
				   !g_beClibStrncasecmp(extension, ".m4a", 5)) {
				success = OpenMp4(path, start);
			} else if (!g_beClibStrncasecmp(extension, ".m3u8", 6)) {
				char liveUrl[0x400];
				g_beClibSnprintf(liveUrl, sizeof(liveUrl), "examLsStream://%s", path);
				success = OpenTs(liveUrl, start, true, gls);
			} else if (g_beClibStrncasecmp(extension, ".aac", 5) && g_beClibStrncasecmp(extension, ".mp3", 5)) {
				beLog(4, "[BECore] \x1b[32m\x1b[40munsupported media type [%s]\n\x1b[0m", extension);
				known = false;
			}
		}
		if (name)
			beFree(name);
		if (!known) {
			SimpleVITAHttp http;
			if ((!g_beClibStrncasecmp(path, "http://", 7) || !g_beClibStrncasecmp(path, "https://", 8)) &&
			    http.Open(path, 0, 0, 0) == true) {
				char contentType[0x200];
				if (http.GetResponseHeader(contentType, sizeof(contentType), "Content-Type") > 0) {
					beLog(1, "[BECore] Content-Type:%s\n", contentType);
					http.Close();
					if (!g_beClibStrncmp(contentType, "application/x-mpegURL", sizeof(contentType)) ||
					    !g_beClibStrncmp(contentType, "application/vnd.apple.mpegurl", sizeof(contentType)))
						success = OpenTs(path, start, true, gls);
					else
						success = OpenMp4(path, start);
				} else {
					http.Close();
					success = OpenMp4(path, start);
				}
			}
		}
	}
	if (!success) {
		m_type = 0;
		m_engine = 0;
		m_normalSpeedOnly = false;
	}
	return success;
}

bool BeCorePlayer::OpenDash(const char *url, bool start)
{
	return false;
}

bool BeCorePlayer::StartMovie(int type, const char *url, bool start)
{
	if (!url || !g_beClibStrlen(url))
		return false;
	beLog(4, "[BECore] \x1b[32m\x1b[40mStart Movie With Type[%s]\n\x1b[0m", url);
	bool success = false;
	switch (type) {
	case 0:
		break;
	case 1:
		success = OpenTs(url, start, true, false);
		break;
	case 2:
		success = OpenMp4(url, start);
		break;
	case 3:
		if (m_streamPlayer)
			m_streamPlayer->SetStreamKind(BE_STREAM_KIND_AAC);
		break;
	case 4:
		if (m_streamPlayer)
			m_streamPlayer->SetStreamKind(BE_STREAM_KIND_MP3);
		break;
	case 5:
		break;
	}
	if (!success) {
		m_type = 0;
		m_engine = 0;
		m_normalSpeedOnly = false;
	}
	return success;
}

bool BeCorePlayer::IsSupportedSamplingRate(SceUInt32 rate)
{
	switch (rate) {
	case 8000:
	case 11025:
	case 12000:
	case 16000:
	case 22050:
	case 24000:
	case 32000:
	case 44100:
	case 48000:
		return true;
	}
	return false;
}

void BeCorePlayer::UpdatePlayableTime()
{
	SceUInt64 reportedBytes = 0;
	while (m_bufferRunning) {
		if (m_dataMap && m_fileEngine && m_type == 2 &&
		    m_fileEngine->GetPlaySpeed() == BE_PLAYER_ENGINE_SPEED_NORMAL &&
		    static_cast<BeMp4Engine *>(m_fileEngine)->GetRingbufInfo(m_ringbufInfo) && m_ringbufInfo) {
			m_bufferedBytes = m_ringbufInfo->m_windowOffset + (SceUInt32)m_ringbufInfo->m_level;
			SceInt64 time = m_dataMap->GetTimeForDataSize(m_ringbufInfo->m_windowOffset);
			if (time >= 0)
				m_bufferStart = time;
			time = m_dataMap->GetTimeForDataSize(m_bufferedBytes);
			if (time >= 0)
				m_bufferEnd = time;
		}
		if (m_dataMap && m_bufferActive) {
			m_bufferActive = false;
			if (m_bufferedBytes == 0 || m_bufferedBytes == m_totalBytes ||
			    reportedBytes + 0x100000 <= m_bufferedBytes) {
				SceInt64 time = m_dataMap->GetTimeForDataSize(m_bufferedBytes);
				beLog(1, "[BECore] playable time: %lld / size : %llu\n", time, m_bufferedBytes);
				if (time >= 0)
					m_bufferEnd = time;
				reportedBytes = m_bufferedBytes;
			}
		}
		beOsSleepMs(500);
	}
}

int BeCorePlayer::PlayableTimeThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BeCorePlayer **)argBlock)->UpdatePlayableTime();
	return sceKernelExitThread(0);
}

bool BeCorePlayer::SelectTracks(BePlayerEngine *engine, int count, BeIsobmfdecTrackInfo *tracks,
	BeTrackSelection *selections)
{
	if (m_fileEngine != engine || tracks == 0 || selections == 0)
		return false;

	LsEvent event;
	event.id = reinterpret_cast<int>(m_fileEngine);
	event.type = 4;
	event.code = 0;
	beLog(1, "[BECore] ========= TRACK INFO ===========\n");
	bool videoChosen = false;
	bool audioChosen = false;
	bool captionChosen = false;
	for (SceUInt32 index = 0; index < (SceUInt32)count; index++, tracks++, selections++) {
		selections->chosen = false;
		selections->offered = false;
		if (beStreamKindIsSource(tracks->streamKind)) {
			if (tracks->streamKind == BE_STREAM_KIND_AVC) {
				BeIsobmfdecAvcProfileMessage message;
				BeAvComponent *demux = static_cast<BeMp4Engine *>(m_fileEngine)->GetDemux();
				if (demux)
					demux->Dispatch(&message);
				float area = tracks->width * tracks->height;
				if (area > (float)(m_maxWidth * m_maxHeight) || area < 4096.0f) {
					beLog(2, "[BECore] \x1b[31mwidth(%.3f) x height(%.3f) area is too big or too small [min: 64x64, max: %dx%d]\n\x1b[0m",
						tracks->width, tracks->height, m_maxWidth, m_maxHeight);
					selections->offered = false;
					selections->chosen = false;
					event.code = 0x80000101;
					if (m_eventListener)
						m_eventListener->OnEvent(&event);
				} else if (m_profileListener && !m_profileListener->IsPlayable(tracks->avcLevel)) {
					beLog(2, "[BECore] \x1b[31mAVC profile level is too high [%u]\n\x1b[0m", tracks->avcLevel);
					selections->offered = false;
					selections->chosen = false;
					event.code = 0x80000102;
					if (m_eventListener)
						m_eventListener->OnEvent(&event);
				} else if (message.m_request.profile == 0) {
					selections->offered = true;
					if (!videoChosen) {
						selections->chosen = true;
						videoChosen = true;
					}
				} else {
					selections->offered = false;
					selections->chosen = false;
					switch (message.m_request.profile) {
					case 1:
						event.code = 0x80000110;
						break;
					case 2:
						event.code = 0x80000111;
						break;
					case 3:
						event.code = 0x80000112;
						break;
					default:
						event.code = 0x80000103;
						break;
					}
					if (m_eventListener)
						m_eventListener->OnEvent(&event);
				}
			} else {
				event.code = 0x80000001;
				if (m_eventListener)
					m_eventListener->OnEvent(&event);
			}
		}
		if (beStreamKindIsDemux(tracks->streamKind)) {
			if (tracks->streamKind == BE_STREAM_KIND_AAC) {
				if (tracks->maxBitrate > 0x90000) {
					beLog(2, "[BECore] \x1b[31mAAC max bitrate is too high [%u]\n\x1b[0m", tracks->maxBitrate);
					selections->offered = false;
					selections->chosen = false;
					event.code = 0x80000201;
					if (m_eventListener)
						m_eventListener->OnEvent(&event);
				} else if (tracks->avgBitrate > 0x40000) {
					beLog(2, "[BECore] \x1b[31mAAC avr bitrate is too high [%u]\n\x1b[0m", tracks->avgBitrate);
					selections->offered = false;
					selections->chosen = false;
					event.code = 0x80000202;
					if (m_eventListener)
						m_eventListener->OnEvent(&event);
				} else if (!IsSupportedSamplingRate(tracks->sampleRate)) {
					beLog(2, "[BECore] \x1b[31mnot supported AAC sampling frequency [%u Hz]\n\x1b[0m",
						tracks->sampleRate);
					selections->offered = false;
					selections->chosen = false;
					event.code = 0x80000203;
					if (m_eventListener)
						m_eventListener->OnEvent(&event);
				} else if (tracks->channels != 1 && tracks->channels != 2) {
					beLog(2, "[BECore] \x1b[31mnot supported AAC channel count [%u]\n\x1b[0m", tracks->channels);
					selections->offered = false;
					selections->chosen = false;
					event.code = 0x80000204;
					if (m_eventListener)
						m_eventListener->OnEvent(&event);
				} else {
					selections->offered = true;
					if (!audioChosen) {
						selections->chosen = true;
						audioChosen = true;
					}
				}
			} else {
				event.code = 0x80000001;
				if (m_eventListener)
					m_eventListener->OnEvent(&event);
			}
		}
		if (tracks->streamKind == BE_MP4_ENGINE_CAPTION_KIND) {
			selections->offered = true;
			if (!captionChosen) {
				selections->chosen = true;
				captionChosen = true;
			}
		}

		const char *type;
		if (beStreamKindIsSource(tracks->streamKind))
			type = "V";
		else if (beStreamKindIsDemux(tracks->streamKind))
			type = "A";
		else
			type = tracks->streamKind == BE_MP4_ENGINE_CAPTION_KIND ? "Subtitle" : "Unknown";
		beLog(1, "[BECore] [%u][%d] %s : track_idx[%u], track_id[%d] => decoder:[%s], playing target:[%s]\n",
			index, tracks->streamKind, type, tracks->index, tracks->trackId,
			selections->offered ? "Yes" : "No", selections->chosen ? "Yes" : "No");
		if (tracks->streamKind == BE_STREAM_KIND_AVC) {
			beLog(1, "[BECore] \t profile level idc [%u]\n", tracks->avcLevel);
		} else if (tracks->streamKind == BE_STREAM_KIND_AAC) {
			beLog(1, "[BECore] \t bitrate [max:%u, avr:%u], sampling frequency [%u Hz], channel [%u], SBR [%s]\n",
				tracks->maxBitrate, tracks->avgBitrate, tracks->sampleRate, tracks->channels,
				tracks->sbr ? "YES" : "NO");
		}
		if (tracks->flags & BE_ISOBMFDEC_TRACK_SIZE)
			beLog(1, "[BECore] \t track_width : %.3f, track_height : %.3f\n", tracks->width, tracks->height);
		if (tracks->flags & BE_ISOBMFDEC_TRACK_LANGUAGE)
			beLog(1, "[BECore] \t language : [%s]\n", tracks->language);
		if (tracks->flags & BE_ISOBMFDEC_TRACK_VIDEO_SIZE)
			beLog(1, "[BECore] \t max_width : %u, max_height: %u\n", tracks->videoWidth, tracks->videoHeight);
		if (tracks->flags & BE_ISOBMFDEC_TRACK_APERTURE) {
			beLog(1, "[BECore] \t CleanApertureInfo {\n");
			beLog(1, "[BECore] \t\t cleanApertureWidthN : %u, cleanApertureWidthD : %u",
				tracks->aperture.widthN, tracks->aperture.widthD);
			beLog(1, "[BECore] \t\t cleanApertureHeightN : %u, cleanApertureHeightD : %u",
				tracks->aperture.heightN, tracks->aperture.heightD);
			beLog(1, "[BECore] \t\t horizOffN : %u, horizOffD : %u", tracks->aperture.horizOffN,
				tracks->aperture.horizOffD);
			beLog(1, "[BECore] \t\t vertOffN : %u, vertOffD : %u", tracks->aperture.vertOffN,
				tracks->aperture.vertOffD);
			beLog(1, "[BECore] \t }\n");
		}
		if (tracks->flags & BE_ISOBMFDEC_TRACK_ASPECT) {
			beLog(1, "[BECore] \t PixelAspectRatioInfo {\n");
			beLog(1, "[BECore] \t\t hSpacing : %u, vSpacing : %u", tracks->aspect.hSpacing,
				tracks->aspect.vSpacing);
			beLog(1, "[BECore] \t }\n");
		}
	}
	if (!videoChosen && !audioChosen && m_eventListener) {
		event.code = 0x80000005;
		m_eventListener->OnEvent(&event);
	}
	return true;
}
