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
	if (m_mp4Engine && m_mp4Engine->GetState())
		m_mp4Engine->Close();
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
		if (m_streamPlayer && m_streamPlayer->GetDemuxInfo(m_streamDemuxInfo))
			return m_streamDemuxInfo;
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
		if (m_mp4Engine && m_mp4Engine->GetAubufInfo(index, m_aubufInfo[index]))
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
		if (m_mp4Engine && m_mp4Engine->GetVframebufInfo(m_vframebufInfo))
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
		if (m_mp4Engine && m_mp4Engine->GetAframebufInfo(m_aframebufInfo))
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
		if (m_mp4Engine) {
			success = m_mp4Engine->Open(url, param);
			if (success)
				m_engine = m_mp4Engine;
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
		if (m_mp4Engine) {
			success = m_mp4Engine->Open(stream, closeStream, param);
			if (success)
				m_engine = m_mp4Engine;
		}
		break;
	}
	if (success) {
		m_type = type;
	}
	return success;
}
