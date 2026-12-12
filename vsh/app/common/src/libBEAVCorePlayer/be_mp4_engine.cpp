/*
 * BECore's MP4 engine (see be_mp4_engine.h).
 */
#include <avcdec.h>
#include "be_mp4_engine.h"
#include "be_adec.h"
#include "be_avsync.h"
#include "be_au_desc.h"
#include "be_avstream_desc.h"
#include "be_component_desc.h"
#include "be_istreamsrc.h"
#include "be_kind.h"
#include "be_mem.h"
#include "be_message.h"
#include "be_param.h"
#include "be_ringbuf.h"
#include "be_stream_kind.h"
#include "be_vframebuf_property.h"
#include "be_vdec.h"

BeMp4Engine::BeMp4Engine()
{
	m_opened = false;
	m_tracks = 0;
	m_stream = 0;
	m_trackCount = 0;
	m_videoTrackId = -1;
	m_audioTrackId = -1;
	m_state = 0;
	m_closeStream = true;
	m_audioEnabled = false;
	m_captionEnabled = false;
	m_muted = false;
	m_stateMutex = beOsMutexCreate();
	m_mutex = beOsMutexCreate();
	m_discarded = true;
	m_videoTime = 0;
	m_audioPts = 0;
	m_noVideo = false;
	m_refFrames = BE_MP4_ENGINE_REF_FRAMES;
	m_source = 0;
	m_ringbuf = 0;
	m_demux = 0;
	m_aubuf[0] = 0;
	m_aubuf[1] = 0;
	m_videoDecoder = 0;
	m_audioDecoder = 0;
	m_vframebuf = 0;
	m_aframebuf = 0;
	m_avsync = 0;
	m_demuxPort = 0;
	m_audioPort = 0;
	m_captionPort = 0;
	m_videoPort = 0;
	m_videoFrame = 0;
	m_audioFrame = 0;
	m_videoTrack = -1;
	m_audioTrack = -1;
	m_tracksChosen = false;
	m_components.Init(5, DeleteComponent);
	m_captions.Init(5, ReleaseCaption);
	m_useRingbuf = false;
	m_ringbufChunkSize = BE_MP4_ENGINE_RINGBUF_CHUNK;
	m_ringbufSize = BE_MP4_ENGINE_RINGBUF_SIZE;
	m_ringbufCenter = BE_MP4_ENGINE_RINGBUF_CENTER;
	m_ringbufFlushWait = -1;
	m_ringbufTempUrl = 0;
	m_isobmf = true;
	m_captionDelayMs = 0;
	m_sbr = false;
	m_channels = 2;
	m_sampleRate = 48000;
	m_avcLevel = 31;
	m_seeking = false;
	m_firstFrameShown = false;
	m_url = 0;
	m_openedStream = 0;
}

int BeMp4Engine::Reset()
{
	int index;

	if (m_captionPort != 0)
		m_captionPort->DropPayload();
	m_captions.Empty();
	m_demuxPort = 0;
	m_videoPort = 0;
	m_audioPort = 0;
	m_captionPort = 0;
	if (m_avsync != 0) {
		m_avsync->Close();
		m_avsync = 0;
	}
	if (m_videoFrame != 0) {
		delete m_videoFrame;
		m_videoFrame = 0;
	}
	if (m_audioFrame != 0) {
		delete m_audioFrame;
		m_audioFrame = 0;
	}
	if (m_aframebuf != 0) {
		m_aframebuf->Close();
		m_aframebuf = 0;
	}
	if (m_vframebuf != 0) {
		m_vframebuf->Close();
		m_vframebuf = 0;
	}
	if (m_audioDecoder != 0) {
		m_audioDecoder->Close();
		m_audioDecoder = 0;
	}
	if (m_videoDecoder != 0) {
		m_videoDecoder->Close();
		m_videoDecoder = 0;
	}
	for (index = 0; index < 2; index++) {
		if (m_aubuf[index] != 0) {
			m_aubuf[index]->Close();
			m_aubuf[index] = 0;
		}
	}
	if (m_demux != 0) {
		m_demux->Close();
		m_demux = 0;
	}
	if (m_ringbuf != 0) {
		m_ringbuf->Close();
		m_ringbuf = 0;
	}
	if (m_source != 0) {
		m_source->Close();
		m_source = 0;
	}
	m_components.Empty();
	m_discarded = false;
	m_audioTrack = -1;
	m_captionTrack = -1;
	m_videoTrack = -1;
	m_tracksChosen = false;
	return -1;
}

bool BeMp4Engine::Close()
{
	beOsMutexLock(m_mutex);
	if (m_source != 0) {
		BeIdMessage<BE_COMMAND_PAUSE> pause;

		m_source->Dispatch(&pause);
	}
	SetState(0);
	NotifyState();
	Reset();
	m_opened = false;
	m_noVideo = false;
	m_videoTime = 0;
	m_audioPts = 0;
	if (m_tracks != 0) {
		delete[] m_tracks;
		m_tracks = 0;
	}
	m_trackCount = 0;
	beOsMutexUnlock(m_mutex);
	return true;
}

BeMp4Engine::~BeMp4Engine()
{
	if (m_opened)
		Close();
	m_captions.Term(true);
	m_components.Term(true);
	m_stream = 0;
	if (m_tracks != 0) {
		delete[] m_tracks;
		m_tracks = 0;
	}
	m_trackCount = 0;
	beOsMutexDelete(m_stateMutex);
	beOsMutexDelete(m_mutex);
	if (m_ringbufTempUrl != 0) {
		beFree(m_ringbufTempUrl);
		m_ringbufTempUrl = 0;
	}
}

bool BeMp4Engine::Open(const char *url, const BePlayerEngineParam *param)
{
	BeComponentFactoryRegistry *registry;
	BeComponentFactory *sourceFactory;
	BeComponentFactory *factory;
	BeStream *stream;
	BePortBase *input;

	if (m_opened)
		Close();
	if (param == 0 || param->type != BE_PLAYER_ENGINE_TYPE_MP4)
		return false;
	m_params = *static_cast<const BeMp4EngineParam *>(param);
	m_width = param->maxWidth;
	m_height = param->maxHeight;
	SetState(0);
	Reset();
	m_url = url;
	m_openedStream = 0;
	m_closeStream = true;
	registry = g_beComponentFactoryRegistry;
	sourceFactory = 0;
	if (registry != 0)
		sourceFactory = registry->Find(BE_KIND_ISTREAMSRC);
	if (sourceFactory != 0)
		m_source = sourceFactory->create(0, 0, this, this);
	else
		m_source = beFactoryCreateIstreamsrc(0, 0, this, this);
	if (m_source == 0)
		return false;
	m_components.Add(m_source);
	stream = static_cast<BeIstreamsrc *>(m_source)->m_stream;
	if ((stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0) {
		Reset();
		return false;
	}
	m_stream = stream;
	if (m_useRingbuf) {
		BePortBase *output;

		if (sourceFactory != 0)
			output = sourceFactory->createPort(m_source, 0, 0, this, this, 1);
		else
			output = beFactoryCreateIstreamsrcPort(m_source, 0, 0, this, this, 1);
		if (output == 0) {
			Reset();
			return false;
		}
		factory = 0;
		if (registry != 0)
			factory = registry->Find(BE_KIND_RINGBUF);
		if (factory != 0)
			m_ringbuf = factory->create(0, 0, this, this);
		else
			m_ringbuf = beFactoryCreateRingbuf(0, 0, this, this);
		if (m_ringbuf == 0) {
			Reset();
			return false;
		}
		m_components.Add(m_ringbuf);
		if (factory != 0)
			input = factory->createPort(m_ringbuf, 0, 0, this, this, 0);
		else
			input = beFactoryCreateRingbufPort(m_ringbuf, 0, 0, this, this, 0);
		if (input == 0) {
			Reset();
			return false;
		}
		if (!BePortBase::Connect(output, input)) {
			Reset();
			return false;
		}
		if (factory != 0)
			m_demuxPort = factory->createPort(m_ringbuf, 0, 0, this, this, 1);
		else
			m_demuxPort = beFactoryCreateRingbufPort(m_ringbuf, 0, 0, this, this, 1);
	} else {
		if (sourceFactory != 0)
			m_demuxPort = sourceFactory->createPort(m_source, 0, 0, this, this, 1);
		else
			m_demuxPort = beFactoryCreateIstreamsrcPort(m_source, 0, 0, this, this, 1);
	}
	if (m_demuxPort == 0) {
		Reset();
		return false;
	}
	factory = 0;
	if (registry != 0)
		factory = registry->Find(BE_KIND_MP4DEC);
	if (factory != 0)
		m_demux = factory->create(0, 0, this, this);
	else
		m_demux = beFactoryCreateIsobmfdec(0, 0, this, this);
	if (m_demux == 0) {
		Reset();
		return false;
	}
	m_components.Add(m_demux);
	if (m_isobmf)
		static_cast<BeIsobmfdec *>(m_demux)->m_fileSize = static_cast<BeIstreamsrc *>(m_source)->m_size;
	else
		static_cast<BeMp4dec *>(m_demux)->m_fileSize = static_cast<BeIstreamsrc *>(m_source)->m_size;
	if (factory != 0)
		input = factory->createPort(m_demux, 0, 0, this, this, 0);
	else
		input = beFactoryCreateIsobmfdecPort(m_demux, 0, 0, this, this, 0);
	if (input == 0) {
		Reset();
		return false;
	}
	if (!BePortBase::Connect(m_demuxPort, input)) {
		Reset();
		return false;
	}
	m_audioEnabled = param->audioEnabled;
	m_captionEnabled = param->captionEnabled;
	m_videoTrackId = -1;
	m_audioTrackId = -1;
	m_videoTrack = -1;
	m_audioTrack = -1;
	m_captionTrack = -1;
	m_captionDelayMs = 0;
	m_muted = false;
	m_closeStream = true;
	if (m_params.listener != 0)
		m_refFrames = m_params.listener->GetRefFrames();
	g_beClibMemset(&m_lastVideo, 0, sizeof(m_lastVideo));
	return true;
}

bool BeMp4Engine::Open(BeStream *stream, bool closeStream, const BePlayerEngineParam *param)
{
	BeComponentFactoryRegistry *registry;
	BeComponentFactory *sourceFactory;
	BeComponentFactory *factory;
	BePortBase *input;

	if (m_opened)
		Close();
	if (param == 0 || param->type != BE_PLAYER_ENGINE_TYPE_MP4)
		return false;
	m_params = *static_cast<const BeMp4EngineParam *>(param);
	m_width = param->maxWidth;
	m_height = param->maxHeight;
	if (stream == 0 || (stream->GetOpenMode() & BE_STREAM_READ) == 0 ||
	    (stream->GetOpenMode() & BE_STREAM_RANDOM_ACCESS) == 0 || !stream->IsAvailable())
		return false;
	SetState(0);
	Reset();
	m_url = 0;
	m_openedStream = stream;
	m_closeStream = closeStream;
	registry = g_beComponentFactoryRegistry;
	sourceFactory = 0;
	if (registry != 0)
		sourceFactory = registry->Find(BE_KIND_ISTREAMSRC);
	if (sourceFactory != 0)
		m_source = sourceFactory->create(0, 0, this, this);
	else
		m_source = beFactoryCreateIstreamsrc(0, 0, this, this);
	if (m_source == 0)
		return false;
	m_components.Add(m_source);
	if ((stream->GetCapabilities() & BE_STREAM_RANDOM_ACCESS) == 0) {
		Reset();
		return false;
	}
	m_stream = stream;
	if (m_useRingbuf) {
		BePortBase *output;

		if (sourceFactory != 0)
			output = sourceFactory->createPort(m_source, 0, 0, this, this, 1);
		else
			output = beFactoryCreateIstreamsrcPort(m_source, 0, 0, this, this, 1);
		if (output == 0) {
			Reset();
			return false;
		}
		factory = 0;
		if (registry != 0)
			factory = registry->Find(BE_KIND_RINGBUF);
		if (factory != 0)
			m_ringbuf = factory->create(0, 0, this, this);
		else
			m_ringbuf = beFactoryCreateRingbuf(0, 0, this, this);
		if (m_ringbuf == 0) {
			Reset();
			return false;
		}
		m_components.Add(m_ringbuf);
		if (factory != 0)
			input = factory->createPort(m_ringbuf, 0, 0, this, this, 0);
		else
			input = beFactoryCreateRingbufPort(m_ringbuf, 0, 0, this, this, 0);
		if (input == 0) {
			Reset();
			return false;
		}
		if (!BePortBase::Connect(output, input)) {
			Reset();
			return false;
		}
		if (factory != 0)
			m_demuxPort = factory->createPort(m_ringbuf, 0, 0, this, this, 1);
		else
			m_demuxPort = beFactoryCreateRingbufPort(m_ringbuf, 0, 0, this, this, 1);
	} else {
		if (sourceFactory != 0)
			m_demuxPort = sourceFactory->createPort(m_source, 0, 0, this, this, 1);
		else
			m_demuxPort = beFactoryCreateIstreamsrcPort(m_source, 0, 0, this, this, 1);
	}
	if (m_demuxPort == 0) {
		Reset();
		return false;
	}
	factory = 0;
	if (registry != 0)
		factory = registry->Find(BE_KIND_MP4DEC);
	if (factory != 0)
		m_demux = factory->create(0, 0, this, this);
	else
		m_demux = beFactoryCreateIsobmfdec(0, 0, this, this);
	if (m_demux == 0) {
		Reset();
		return false;
	}
	m_components.Add(m_demux);
	if (m_isobmf)
		static_cast<BeIsobmfdec *>(m_demux)->m_fileSize = static_cast<BeIstreamsrc *>(m_source)->m_size;
	else
		static_cast<BeMp4dec *>(m_demux)->m_fileSize = static_cast<BeIstreamsrc *>(m_source)->m_size;
	if (factory != 0)
		input = factory->createPort(m_demux, 0, 0, this, this, 0);
	else
		input = beFactoryCreateIsobmfdecPort(m_demux, 0, 0, this, this, 0);
	if (input == 0) {
		Reset();
		return false;
	}
	if (!BePortBase::Connect(m_demuxPort, input)) {
		Reset();
		return false;
	}
	m_audioEnabled = param->audioEnabled;
	m_captionEnabled = param->captionEnabled;
	m_videoTrackId = -1;
	m_audioTrackId = -1;
	m_videoTrack = -1;
	m_audioTrack = -1;
	m_captionTrack = -1;
	m_captionDelayMs = 0;
	m_closeStream = closeStream;
	m_muted = false;
	if (m_params.listener != 0)
		m_refFrames = m_params.listener->GetRefFrames();
	g_beClibMemset(&m_lastVideo, 0, sizeof(m_lastVideo));
	return true;
}

bool BeMp4Engine::Start()
{
	BeStream *stream;

	if (m_opened || (m_params.audioEnabled && !m_params.audioOutput))
		return false;
	m_muted = false;
	m_opened = true;
	m_noVideo = false;
	beOsMutexLock(m_stateMutex);
	m_state = BE_PLAYER_ENGINE_STATE_PLAYING;
	{
		BeCommandMessage play(BE_COMMAND_PLAY);

		if (!m_source->Dispatch(&play)) {
			beOsMutexUnlock(m_stateMutex);
			return false;
		}
	}
	stream = m_stream;
	m_discarded = false;
	if (stream != 0 && (stream->GetCapabilities() & BE_STREAM_LIVE_CONTROL) != 0 &&
	    stream->GetLiveControl() != 0)
		m_stream->GetLiveControl()->ResumePlayer();
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	m_videoTime = 0;
	m_audioPts = 0;
	return true;
}

bool BeMp4Engine::Pause()
{
	BeStream *stream;
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	if (!m_opened || state == BE_PLAYER_ENGINE_STATE_PAUSED || state == 0) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	stream = m_stream;
	m_discarded = false;
	if (stream != 0 && (stream->GetCapabilities() & BE_STREAM_LIVE_CONTROL) != 0 &&
	    stream->GetLiveControl() != 0)
		m_stream->GetLiveControl()->ResumePlayer();
	m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PAUSED;
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	return true;
}

bool BeMp4Engine::Resume()
{
	BeStream *stream;

	beOsMutexLock(m_stateMutex);
	if (!m_opened || (m_state & BE_PLAYER_ENGINE_STATE_MASK) == 0) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	{
		BeIdMessage<BE_COMMAND_PREPARE> prepare;

		if (!m_source->Dispatch(&prepare)) {
			beOsMutexUnlock(m_stateMutex);
			return false;
		}
	}
	stream = m_stream;
	if (stream != 0 && (stream->GetCapabilities() & BE_STREAM_LIVE_CONTROL) != 0 &&
	    stream->GetLiveControl() != 0)
		m_stream->GetLiveControl()->PausePlayer();
	m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PLAYING;
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	return true;
}

bool BeMp4Engine::Stop()
{
	bool ended;
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	if (!m_opened || state == BE_PLAYER_ENGINE_STATE_STOPPED || state == 0) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	ended = (m_state & BE_PLAYER_ENGINE_STATE_ENDED) != 0;
	if (m_stream != 0 && m_stream->GetLiveControl() != 0 && m_stream->GetLiveControl() != 0)
		m_stream->GetLiveControl()->PausePlayer();
	state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_STOPPED;
	m_state = state;
	if (ended)
		m_state = state | BE_PLAYER_ENGINE_STATE_ENDED;
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	m_audioTrack = -1;
	m_captionTrack = -1;
	m_videoTrack = -1;
	m_tracksChosen = false;
	return true;
}

bool BeMp4Engine::SetMute(int track, bool mute)
{
	if (!m_opened)
		return false;
	switch (track) {
	case 0:
		break;
	default:
		return false;
	}
	if (m_muted == mute)
		return false;
	m_muted = mute;
	return true;
}

bool BeMp4Engine::SetPlaySpeed(int speed, int position)
{
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	beOsMutexUnlock(m_stateMutex);
	if (!m_opened || state == 0)
		return false;
	if (!m_discarded) {
		BeIdMessage<BE_COMMAND_DISCARD> discard;

		if (!m_source->Dispatch(&discard))
			return false;
		m_discarded = true;
	}
	if (m_demux == 0)
		return false;
	if (position == -1 && speed == GetPlaySpeed())
		return true;
	if (position == -1)
		position = GetPosition() / 1000;
	if (position >= GetDuration() || position < 0)
		return false;
	if (m_source == 0)
		return false;
	{
		BeIdMessage<BE_MESSAGE_PAUSE> pause;

		if (!m_source->Dispatch(&pause))
			return false;
	}
	{
		BeSeekMessage seek;

		seek.m_seek.fields = BE_SEEK_HAS_TIME;
		if (GetPlaySpeed() != speed)
			seek.m_seek.fields |= BE_SEEK_HAS_MODE;
		seek.m_seek.mode = speed;
		seek.m_seek.timeMs = position;
		if (!m_source->Dispatch(&seek))
			return false;
	}
	{
		BeIdMessage<BE_MESSAGE_RESUME> resume;

		if (!m_source->Dispatch(&resume))
			return false;
	}
	m_videoTime = (SceUInt64)position * 1000;
	beOsMutexLock(m_stateMutex);
	if (m_captionPort != 0)
		m_captionPort->DropPayload();
	m_audioPts = 0;
	m_captions.Empty();
	m_state = (m_state & ~(BE_PLAYER_ENGINE_STATE_MASK | BE_PLAYER_ENGINE_STATE_ENDED)) |
		BE_PLAYER_ENGINE_STATE_PAUSED;
	beOsMutexUnlock(m_stateMutex);
	return true;
}

int BeMp4Engine::GetPlaySpeed()
{
	if (m_avsync != 0)
		return static_cast<BeAvsync *>(m_avsync)->m_speed;
	return BE_PLAYER_ENGINE_SPEED_NORMAL;
}

bool BeMp4Engine::SeekSeconds(int seconds)
{
	return SetPlaySpeed(GetPlaySpeed(), seconds * 1000);
}

bool BeMp4Engine::SeekStopped(int position)
{
	bool result = true;

	if (position < 0 || (result = SetPlaySpeed(GetPlaySpeed(), position)) != false) {
		beOsMutexLock(m_stateMutex);
		m_seeking = true;
		m_discarded = false;
		m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PLAYING;
		beOsMutexUnlock(m_stateMutex);
	}
	return result;
}

/* Whether the time a has come at the clock time b, the low words compared across a wrap of the high word. */
static inline bool beMp4EngineTimeReached(SceUInt64 a, SceUInt64 b)
{
	SceUInt32 aHigh = (SceUInt32)(a >> 32);
	SceUInt32 bHigh = (SceUInt32)(b >> 32);

	return (aHigh == bHigh && (SceUInt32)a <= (SceUInt32)b) ||
	       (aHigh != bHigh && (SceUInt32)a > (SceUInt32)b);
}

/* Whether the time a comes after the time b, the low words compared across a wrap of the high word. */
static inline bool beMp4EngineTimeAfter(SceUInt64 a, SceUInt64 b)
{
	SceUInt32 aHigh = (SceUInt32)(a >> 32);
	SceUInt32 bHigh = (SceUInt32)(b >> 32);

	return (aHigh == bHigh && (SceUInt32)a > (SceUInt32)b) ||
	       (aHigh != bHigh && (SceUInt32)a < (SceUInt32)b);
}

bool BeMp4Engine::QueueCaptions()
{
	BePayload *first;
	BePayload *second;
	BePayload *payload;
	BePayload *queued;
	BeAuDesc *desc;
	int count;
	int index;
	int position;
	bool result;

	if (m_captionPort == 0)
		return false;
	result = true;
	first = m_captions.Get(0);
	second = m_captions.Get(1);
	if (first != 0 && second != 0) {
		/* the first caption is done once the audio reached the second */
		if (second->m_links != 0 && second->m_links->FindByKind(BE_DESC_KIND_AU) != 0 &&
		    (desc = static_cast<BeAuDesc *>(
			     second->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc)) != 0) {
			if (beMp4EngineTimeReached(desc->m_data.times.pts, m_audioPts))
				m_captions.Remove(first, true);
		} else {
			m_captions.Remove(second, true);
		}
	}
	if (!m_captionPort->m_paused) {
		count = 0;
		if (m_captionPort->GetPayloadCount(&count) && count > 0) {
			payload = 0;
			result = false;
			if (!m_captionPort->m_paused && m_captionPort->Pull(&payload, 0) && payload != 0) {
				if (payload->m_links == 0 ||
				    payload->m_links->FindByKind(BE_DESC_KIND_AU) == 0 ||
				    (desc = static_cast<BeAuDesc *>(
					     payload->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc)) == 0) {
					delete payload;
				} else {
					desc->m_data.times.pts += 90 * m_captionDelayMs;
					position = m_captions.Count();
					for (index = 0; index < m_captions.Count(); index++) {
						queued = m_captions.Get(index);
						if (queued != 0 && queued->m_links != 0 &&
						    queued->m_links->FindByKind(BE_DESC_KIND_AU) != 0 &&
						    queued->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc != 0 &&
						    beMp4EngineTimeAfter(static_cast<BeAuDesc *>(queued->m_links->FindByKind(
							    BE_DESC_KIND_AU)->m_desc)->m_data.times.pts, desc->m_data.times.pts)) {
							position = index;
							break;
						}
					}
					result = m_captions.Insert(position, payload);
				}
			}
		}
	}
	return result;
}

bool BeMp4Engine::GetVideoInfo(BePlayerVideoInfo *info)
{
	BeVideoFrameDesc *frame;
	BeVframeSizeDesc *size;
	BeComponentDesc *end;
	BeAuDesc *au;
	BeVframeRepeatDesc *repeat;
	BePayload *payload;
	SceUInt64 playedTime;
	int count;
	int state;
	int status;
	bool result = false;

	info->pictureStatus = 2;
	info->available = false;
	info->data = 0;
	info->payload = 0;
	beOsMutexLock(m_stateMutex);
	QueueCaptions();
	beOsMutexUnlock(m_stateMutex);
	if (m_avsync == 0)
		return false;
	state = m_state;
	if ((state & (BE_PLAYER_ENGINE_STATE_PAUSED | BE_PLAYER_ENGINE_STATE_PLAYING)) == 0)
		return false;
	status = 2;
	if ((state & BE_PLAYER_ENGINE_STATE_PAUSED) != 0 ||
	    ((state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0 &&
	     (!m_discarded || m_seeking || !m_firstFrameShown))) {
		BeAvsyncVideoMessage sync;

		sync.m_request.streamId = m_videoTrack;
		sync.m_request.playedTime = &playedTime;
		m_avsync->Dispatch(&sync);
		status = sync.m_request.state;
		if ((GetPlaySpeed() > BE_PLAYER_ENGINE_SPEED_NORMAL || GetPlaySpeed() < 0 ||
		     !m_audioEnabled) && playedTime != 0)
			m_videoTime = playedTime;
	}
	if (m_videoDecoder == 0 || (m_audioEnabled && m_audioDecoder == 0))
		return false;
	if (!m_discarded) {
		BeIdMessage<BE_COMMAND_DISCARD> discard;

		if (m_source->Dispatch(&discard))
			m_discarded = true;
	}
	if (m_videoPort == 0)
		return false;
	count = 0;
	payload = 0;
	if (!m_videoPort->m_paused && m_videoPort->GetPayloadCount(&count) && count > 0 &&
	    !m_videoPort->m_paused)
		m_videoPort->Pull(&payload, 0);
	if (payload == 0)
		payload = m_videoFrame;
	if (payload == 0)
		return false;
	if (!m_firstFrameShown) {
		m_firstFrameShown = true;
		if (!m_seeking && (m_state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0)
			Resume();
	}
	info->data = payload->m_data;
	frame = 0;
	size = 0;
	repeat = 0;
	end = 0;
	au = 0;
	if (payload->m_links != 0) {
		if (payload->m_links->FindByKind(BE_DESC_KIND_VFRAME) != 0)
			frame = static_cast<BeVideoFrameDesc *>(
				payload->m_links->FindByKind(BE_DESC_KIND_VFRAME)->m_desc);
		if (payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_SIZE) != 0)
			size = static_cast<BeVframeSizeDesc *>(
				payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_SIZE)->m_desc);
		if (payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END) != 0)
			end = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END)->m_desc;
		if (payload->m_links->FindByKind(BE_DESC_KIND_AU) != 0)
			au = static_cast<BeAuDesc *>(payload->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
		if (payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_REPEAT) != 0)
			repeat = static_cast<BeVframeRepeatDesc *>(
				payload->m_links->FindByKind(BE_DESC_KIND_VFRAME_REPEAT)->m_desc);
	}
	if (frame != 0) {
		info->pitch = frame->m_data.pitch;
		info->width = frame->m_data.horizontalSize;
		info->height = frame->m_data.verticalSize;
		info->displayWidth = frame->m_data.horizontalSize - frame->m_data.cropRight;
		info->displayHeight = frame->m_data.verticalSize - frame->m_data.cropBottom;
		info->sarWidth = frame->m_data.sarWidth;
		info->sarHeight = frame->m_data.sarHeight;
		info->fieldOrder = frame->m_data.fieldOrder;
		info->interlaced = frame->m_data.fieldOrder != BE_FIELD_ORDER_NONE;
	} else if (m_lastVideo.data != 0 && m_lastVideo.payload != 0 &&
		   m_lastVideo.payload->m_size == payload->m_size) {
		/* the frame the decoder handed out again: the last one's picture */
		info->pitch = m_lastVideo.pitch;
		info->width = m_lastVideo.width;
		info->height = m_lastVideo.height;
		info->displayWidth = m_lastVideo.displayWidth;
		info->displayHeight = m_lastVideo.displayHeight;
		info->sarWidth = m_lastVideo.sarWidth;
		info->sarHeight = m_lastVideo.sarHeight;
		info->interlaced = m_lastVideo.interlaced;
	} else {
		info->data = 0;
	}
	if (size != 0) {
		info->aspectWidth = size->m_data.width;
		info->aspectHeight = size->m_data.height;
	} else {
		info->aspectWidth = 0;
		info->aspectHeight = 0;
	}
	m_width = info->width;
	m_height = info->height;
	if (end != 0 && (repeat == 0 || repeat->m_data.count == repeat->m_data.index + 1)) {
		info->available = true;
		if (!m_audioEnabled)
			m_state |= BE_PLAYER_ENGINE_STATE_STOPPED | BE_PLAYER_ENGINE_STATE_ENDED;
	}
	info->payload = payload;
	if (repeat != 0) {
		info->fieldCount = repeat->m_data.count;
		info->pictureType = repeat->m_data.index;
		info->pictureFlags = repeat->m_data.index == 0;
		if (repeat->m_data.invalidTime == repeat->m_data.pts) {
			info->hasPts = false;
			info->pts = (SceUInt64)-1;
		} else {
			info->pts = repeat->m_data.pts;
			info->hasPts = true;
		}
	} else {
		info->pictureFlags = 1;
		info->fieldCount = 1;
		info->pictureType = 0;
		if (au != 0) {
			info->hasPts = true;
			info->pts = au->m_data.times.pts;
		} else {
			info->hasPts = false;
			info->pts = (SceUInt64)-1;
		}
	}
	if (status == 0)
		result = true;
	info->pictureStatus = status;
	if (payload != m_videoFrame) {
		if (m_videoFrame != 0)
			delete m_videoFrame;
		m_videoFrame = payload;
		if (m_seeking) {
			m_seeking = false;
			if ((m_state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0)
				Resume();
		}
	}
	g_beClibMemcpy(&m_lastVideo, info, sizeof(m_lastVideo));
	return result;
}

bool BeMp4Engine::GetCaptionInfo(BePlayerCaptionInfo *info)
{
	return false;
}

BePayload *BeMp4Engine::GetAudioInfo()
{
	BeComponentDesc *end;
	BeAuDesc *au;
	BePayload *payload;
	SceUInt64 playedTime;
	int count;

	if (m_avsync == 0 ||
	    (m_state & (BE_PLAYER_ENGINE_STATE_PAUSED | BE_PLAYER_ENGINE_STATE_PLAYING)) == 0)
		return 0;
	beOsMutexLock(m_stateMutex);
	QueueCaptions();
	beOsMutexUnlock(m_stateMutex);
	if (m_audioPort == 0)
		return 0;
	count = 0;
	if (m_audioPort->m_paused || !m_audioPort->GetPayloadCount(&count)) {
		BeAvsyncAudioMessage sync;

		sync.m_request.streamId = m_audioTrack;
		sync.m_request.playedTime = &playedTime;
		m_avsync->Dispatch(&sync);
		if (playedTime != 0)
			m_videoTime = playedTime;
	}
	if (m_muted || m_noVideo) {
		if (!m_discarded) {
			BeIdMessage<BE_COMMAND_DISCARD> discard;

			if (m_source->Dispatch(&discard))
				m_discarded = true;
		}
		if (m_seeking) {
			m_seeking = false;
			if ((m_state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0)
				Resume();
		}
	}
	if ((m_state & BE_PLAYER_ENGINE_STATE_PAUSED) == 0)
		return 0;
	count = 0;
	if (m_audioPort->m_paused || !m_audioPort->GetPayloadCount(&count) || count <= 0)
		return 0;
	payload = 0;
	if (m_audioPort->m_paused || !m_audioPort->Pull(&payload, 0) || payload == 0)
		return 0;
	end = 0;
	if (payload->m_links != 0 && payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END) != 0)
		end = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END)->m_desc;
	au = 0;
	if (payload->m_links->FindByKind(BE_DESC_KIND_AU) != 0)
		au = static_cast<BeAuDesc *>(payload->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
	if (end != 0)
		m_state |= BE_PLAYER_ENGINE_STATE_STOPPED | BE_PLAYER_ENGINE_STATE_ENDED;
	if (au != 0)
		m_audioPts = au->m_data.times.pts;
	if (payload != m_audioFrame && m_audioFrame != 0)
		delete m_audioFrame;
	m_audioFrame = payload;
	return payload;
}

bool BeMp4Engine::GetCaptionText(char *text, int size, SceUInt64 *pts)
{
	BePayload *payload;
	BeAuDesc *desc;
	const uint8_t *data;
	int length;
	bool found;

	if (m_captionPort == 0)
		return false;
	if (text == 0 || size <= 0)
		return false;
	g_beClibMemset(text, 0, size);
	*pts = 0;
	found = false;
	payload = m_captions.Get(0);
	if (payload == 0)
		return found;
	if (payload->m_links != 0 && payload->m_links->FindByKind(BE_DESC_KIND_AU) != 0) {
		desc = static_cast<BeAuDesc *>(payload->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
		if (desc != 0 && beMp4EngineTimeReached(desc->m_data.times.pts, m_audioPts)) {
			found = true;
			*pts = desc->m_data.times.pts;
		}
	}
	if (payload->m_size >= 2) {
		/* a 3GPP timed text sample: the text's length, then the text */
		data = static_cast<const uint8_t *>(payload->m_data);
		length = data[1] | data[0] << 8;
		if (size <= length)
			length = size - 1;
		if (found && length > 0)
			g_beClibMemcpy(text, data + 2, length);
	}
	return true;
}

bool BeMp4Engine::SetSuspended(bool suspended)
{
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state;
	if (!m_opened || (suspended && (state & BE_PLAYER_ENGINE_STATE_SUSPENDED) != 0) ||
	    (!suspended && (m_state & BE_PLAYER_ENGINE_STATE_SUSPENDED) == 0)) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	if (suspended)
		m_state = state | BE_PLAYER_ENGINE_STATE_SUSPENDED;
	else
		m_state = state & ~BE_PLAYER_ENGINE_STATE_SUSPENDED;
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	return true;
}

bool BeMp4Engine::GetVideoTrack(BePlayerVideoInfo *info, SceInt64 *position)
{
	BeVideoFrameDesc *frame;
	BeComponentDesc *end;
	BeAuDesc *au;
	BePayload *payload;

	info->data = 0;
	*position = -1;
	payload = m_videoFrame;
	if (payload == 0)
		return false;
	info->data = payload->m_data;
	frame = 0;
	end = 0;
	au = 0;
	if (payload->m_links != 0) {
		if (payload->m_links->FindByKind(BE_DESC_KIND_VFRAME) != 0)
			frame = static_cast<BeVideoFrameDesc *>(
				payload->m_links->FindByKind(BE_DESC_KIND_VFRAME)->m_desc);
		if (payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END) != 0)
			end = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END)->m_desc;
		if (payload->m_links->FindByKind(BE_DESC_KIND_AU) != 0)
			au = static_cast<BeAuDesc *>(payload->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);
	}
	if (frame != 0) {
		info->pitch = frame->m_data.pitch;
		info->width = frame->m_data.horizontalSize;
		info->height = frame->m_data.verticalSize;
		info->displayWidth = frame->m_data.horizontalSize - frame->m_data.cropRight;
		info->displayHeight = frame->m_data.verticalSize - frame->m_data.cropBottom;
		info->sarWidth = frame->m_data.sarWidth;
		info->sarHeight = frame->m_data.sarHeight;
	} else {
		info->pitch = m_params.maxWidth;
		info->width = m_params.maxWidth;
		info->height = m_params.maxHeight;
		info->displayWidth = m_params.maxWidth;
		info->displayHeight = m_params.maxHeight;
		info->sarWidth = 0;
		info->sarHeight = 0;
	}
	m_width = info->width;
	m_height = info->height;
	if (end != 0) {
		info->available = true;
		if (!m_audioEnabled)
			m_state |= BE_PLAYER_ENGINE_STATE_STOPPED | BE_PLAYER_ENGINE_STATE_ENDED;
	}
	info->payload = payload;
	if (au != 0) {
		info->hasPts = true;
		info->pts = au->m_data.times.pts;
	}
	*position = m_videoTime;
	return true;
}

bool BeMp4Engine::GetAudioTrack(BePlayerVideoInfo *info, SceInt64 *position)
{
	info->data = 0;
	*position = -1;
	return false;
}

int BeMp4Engine::GetHeight()
{
	return m_height;
}

int BeMp4Engine::GetWidth()
{
	return m_width;
}

SceUInt64 BeMp4Engine::GetPosition()
{
	SceUInt64 position = m_videoTime;
	SceUInt64 duration = GetDuration();

	/* past the end: the end, unless the clock is still before the start */
	if (position > duration && duration > 0) {
		BeAvsyncStartTimesMessage start;
		BeAvsyncClockMessage clock;

		position = duration;
		if (m_avsync != 0 && m_avsync->Dispatch(&start) && m_avsync->Dispatch(&clock)) {
			BeAuTimes *startTimes = &start.m_request.times;
			BeAuTimes *clockTimes = &clock.m_clock.times;

			if (startTimes->timescale == clockTimes->timescale && startTimes->timescale != 0 &&
			    startTimes->ptsBits == clockTimes->ptsBits) {
				if (startTimes->pts > clockTimes->pts)
					position = 0;
			} else {
				SceUInt64 startUs = startTimes->pts / startTimes->timescale * 1000000 +
					startTimes->pts % startTimes->timescale * 1000000 / startTimes->timescale;
				SceUInt64 clockUs = clockTimes->pts / clockTimes->timescale * 1000000 +
					clockTimes->pts % clockTimes->timescale * 1000000 / clockTimes->timescale;

				if (clockUs < startUs)
					position = 0;
			}
		}
	}
	return position;
}

SceUInt64 BeMp4Engine::GetDuration()
{
	SceInt64 duration;

	if (m_demux == 0)
		return 0;
	if (m_isobmf) {
		duration = static_cast<BeIsobmfdec *>(m_demux)->m_durationUs;
		if (duration != -1)
			return duration;
		return 0;
	}
	return 100 * static_cast<BeMp4dec *>(m_demux)->m_duration;
}

BeObject *BeMp4Engine::FindComponent(int kind, int index, BePropertySet *properties)
{
	BeAvComponent *found = 0;
	BeAvComponent *component;
	int position;

	beOsMutexLock(m_mutex);
	for (position = 0; position < m_components.Count(); position++) {
		component = m_components.Get(position);
		if (component != 0 && component->m_kind == kind) {
			found = component;
			if (properties != 0 && found != 0 &&
			    (found->m_properties == 0 || !found->m_properties->MatchesNone(properties)))
				found = 0;
			if (found != 0)
				break;
		}
	}
	beOsMutexUnlock(m_mutex);
	return found;
}

/* Drops a component of the graph: closes it and deletes it from the component list. */
inline void BeMp4Engine::DropComponent(BeAvComponent **slot)
{
	if (*slot != 0) {
		(*slot)->Close();
		m_components.Remove(*slot, true);
		*slot = 0;
	}
}

/* Makes the component the port of event asks for; false, after telling the observer, if not. */
inline bool BeMp4Engine::MakeComponent(BeAvComponent **slot, BeComponentFactory *factory,
	BeFactoryCreator create, BeAvComponent *sender, BePortEvent *event, int streamKind)
{
	if (factory != 0)
		*slot = factory->create(sender, event, this, this);
	else
		*slot = create(sender, event, this, this);
	if (*slot == 0) {
		beAvpNotifyCompInitFail(this, m_params.observer, streamKind, event->m_data.descKind, 0);
		return false;
	}
	m_components.Add(*slot);
	return true;
}

/* Connects the port of event to a new input port of the component; drops the component if not. */
inline bool BeMp4Engine::PlugComponent(BeAvComponent **slot, BeComponentFactory *factory,
	BeFactoryPortCreator createPort, BeAvComponent *sender, BePortEvent *event)
{
	BePortBase *input;

	if (factory != 0)
		input = factory->createPort(*slot, sender, event, this, this, 0);
	else
		input = createPort(*slot, sender, event, this, this, 0);
	if (input != 0) {
		if (BePortBase::Connect(event->m_data.port, input))
			return true;
		beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
			event->m_data.descKind, BE_AVP_PLUG_NOT_CONNECTED);
	} else {
		beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
			event->m_data.descKind, BE_AVP_PLUG_NO_PORT);
	}
	DropComponent(slot);
	return false;
}

bool BeMp4Engine::ConnectPort(BeAvComponent *sender, BePortEvent *event)
{
	BeComponentFactory *factory;

	if (event == 0)
		return false;
	factory = 0;
	if (g_beComponentFactoryRegistry != 0)
		factory = g_beComponentFactoryRegistry->Find(event->m_data.descKind);
	switch (event->m_data.descKind) {
	case BE_KIND_AUBUF: {
		BeProperty *property;
		int streamKind = -1;
		BeAvComponent **slot;

		if (m_isobmf)
			property = event->m_data.port->GetProperties()->Find("isobmfdec-outport-streamkind");
		else
			property = event->m_data.port->GetProperties()->Find("mp4dec-outport-streamkind");
		if (property != 0)
			streamKind = property->GetValue(0)->value.int32Value;
		if (streamKind == BE_MP4_ENGINE_CAPTION_KIND) {
			m_captionPort = event->m_data.port;
			return true;
		}
		slot = &m_aubuf[beStreamKindIsSource(streamKind) ? 1 : 0];
		if (*slot == 0 && !MakeComponent(slot, factory, beFactoryCreateAubuf, sender, event, -1))
			return false;
		return PlugComponent(slot, factory, beFactoryCreateAubufPort, sender, event);
	}
	case BE_KIND_VFRAMEBUF:
		if (m_vframebuf == 0 &&
		    !MakeComponent(&m_vframebuf, factory, beFactoryCreateVframebuf, sender, event, -1))
			return false;
		return PlugComponent(&m_vframebuf, factory, beFactoryCreateVframebufPort, sender, event);
	case BE_KIND_AFRAMEBUF:
		if (m_aframebuf == 0 &&
		    !MakeComponent(&m_aframebuf, factory, beFactoryCreateAframebuf, sender, event, -1))
			return false;
		return PlugComponent(&m_aframebuf, factory, beFactoryCreateAframebufPort, sender, event);
	case BE_KIND_AVSYNC:
		if (m_avsync == 0 &&
		    !MakeComponent(&m_avsync, factory, beFactoryCreateAvsync, sender, event, -1))
			return false;
		return PlugComponent(&m_avsync, factory, beFactoryCreateAvsyncPort, sender, event);
	case BE_KIND_CLOSED_CAPTION:
		return true;
	case BE_KIND_AACDEC:
		if (m_audioDecoder == 0 && !MakeComponent(&m_audioDecoder, factory, beFactoryCreateAacdec,
		    sender, event, BE_STREAM_KIND_AAC))
			return false;
		return PlugComponent(&m_audioDecoder, factory, beFactoryCreateAacdecPort, sender, event);
	case BE_KIND_MP3DEC:
		if (m_audioDecoder != 0)
			return false;
		if (!MakeComponent(&m_audioDecoder, factory, beFactoryCreateMp3dec, sender, event,
		    BE_STREAM_KIND_MP3))
			return false;
		return PlugComponent(&m_audioDecoder, factory, beFactoryCreateMp3decPort, sender, event);
	case BE_KIND_AC3DEC:
		if (m_audioDecoder == 0 && !MakeComponent(&m_audioDecoder, factory, beFactoryCreateAc3dec,
		    sender, event, BE_STREAM_KIND_AC3))
			return false;
		return PlugComponent(&m_audioDecoder, factory, beFactoryCreateAc3decPort, sender, event);
	case BE_KIND_DDPDEC:
		if (m_audioDecoder == 0 && !MakeComponent(&m_audioDecoder, factory, beFactoryCreateDdpdec,
		    sender, event, BE_STREAM_KIND_DDP))
			return false;
		return PlugComponent(&m_audioDecoder, factory, beFactoryCreateDdpdecPort, sender, event);
	case BE_KIND_M2BCDEC:
		if (m_audioDecoder == 0 && !MakeComponent(&m_audioDecoder, factory,
		    beFactoryCreateM2bcdec, sender, event, BE_STREAM_KIND_M2BC))
			return false;
		return PlugComponent(&m_audioDecoder, factory, beFactoryCreateM2bcdecPort, sender, event);
	case BE_KIND_M2VDEC:
		if (m_videoDecoder == 0 && !MakeComponent(&m_videoDecoder, factory, beFactoryCreateM2vdec,
		    sender, event, BE_STREAM_KIND_MPEG2_VIDEO))
			return false;
		return PlugComponent(&m_videoDecoder, factory, beFactoryCreateM2vdecPort, sender, event);
	case BE_KIND_AVCDEC:
		if (m_videoDecoder != 0)
			return false;
		if (!MakeComponent(&m_videoDecoder, factory, beFactoryCreateAvcdec, sender, event,
		    BE_STREAM_KIND_AVC))
			return false;
		return PlugComponent(&m_videoDecoder, factory, beFactoryCreateAvcdecPort, sender, event);
	default:
		break;
	}
	return false;
}

/* Takes the track as the video or the audio track unless another one of its kind was taken. */
inline void BeMp4Engine::ChooseMp4decTrack(BeMp4decTrackInfo *track)
{
	if (beStreamKindIsSource(track->streamKind)) {
		if (m_videoTrack == -1 || m_videoTrack == track->id) {
			m_videoTrack = track->id;
			track->chosen = true;
			m_noVideo = false;
		}
	} else if (beStreamKindIsDemux(track->streamKind)) {
		if (m_audioTrack == -1 || m_audioTrack == track->id) {
			m_audioTrack = track->id;
			track->chosen = m_audioEnabled;
		}
	}
}

/* Takes the track as the video, the audio or the caption track unless another one was taken. */
inline void BeMp4Engine::ChooseIsobmfdecTrack(BeIsobmfdecTrackChoice *choice)
{
	BeIsobmfdecTrackInfo *info = choice->info;

	if (beStreamKindIsSource(info->streamKind)) {
		if (m_videoTrack == -1 || m_videoTrack == info->index) {
			SceUInt32 width = 0;
			SceUInt32 height = 0;

			m_videoTrack = info->index;
			choice->chosen = true;
			m_noVideo = false;
			m_avcLevel = info->avcLevel;
			if ((info->flags & BE_ISOBMFDEC_TRACK_VIDEO_SIZE) != 0) {
				width = info->videoWidth;
				height = info->videoHeight;
			}
			if ((info->flags & BE_ISOBMFDEC_TRACK_SIZE) != 0) {
				if (width == 0)
					width = info->width;
				if (height == 0)
					height = info->height;
			}
			if (width != 0)
				m_width = width;
			if (height != 0)
				m_height = height;
		}
	} else if (beStreamKindIsDemux(info->streamKind)) {
		if (m_audioTrack == -1 || m_audioTrack == info->index) {
			m_audioTrack = info->index;
			choice->chosen = m_audioEnabled;
			m_sbr = info->sbr;
			m_channels = info->channels;
			m_sampleRate = info->sampleRate;
		}
	} else if (info->streamKind == BE_MP4_ENGINE_CAPTION_KIND) {
		if (m_captionTrack == -1 || m_captionTrack == info->index) {
			m_captionTrack = info->index;
			choice->chosen = m_captionEnabled;
		}
	}
}

/* Keeps the movie's tracks to switch audio tracks by (m_tracks). */
inline void BeMp4Engine::KeepTracks(BeIsobmfdecTrackData *data)
{
	if (m_tracks != 0) {
		delete[] m_tracks;
		m_tracks = 0;
	}
	m_trackCount = 0;
	if (data->choices.Count() > 0)
		m_tracks = new BeMp4EngineTrack[data->choices.Count()];
	if (m_tracks != 0)
		m_trackCount = data->choices.Count();
}

/* Notes the track in m_tracks; false for a choice without a track. */
inline bool BeMp4Engine::KeepTrack(int index, BeIsobmfdecTrackChoice *choice)
{
	BeIsobmfdecTrackInfo *info = choice->info;

	if (info == 0) {
		choice->chosen = false;
		return false;
	}
	if (m_tracks != 0) {
		m_tracks[index].id = info->index;
		m_tracks[index].streamKind = info->streamKind;
		g_beClibMemcpy(m_tracks[index].language, info->language, sizeof(m_tracks[index].language));
	}
	choice->chosen = false;
	return true;
}

void BeMp4Engine::SelectMp4decTracks(BeMp4decInfoData *info)
{
	BeTrackSelection *selections;
	BeIsobmfdecTrackInfo *tracks;
	BeMp4decTrackInfo *track;
	int count;
	int index;

	if (info == 0)
		return;
	count = info->tracks.Count();
	if (count == 0)
		return;
	selections = new BeTrackSelection[count];
	tracks = new BeIsobmfdecTrackInfo[count];
	if (selections == 0 || tracks == 0) {
		if (selections != 0)
			delete[] selections;
		if (tracks != 0)
			delete[] tracks;
		return;
	}
	for (index = 0; index < count; index++) {
		g_beClibMemset(&tracks[index], 0, sizeof(tracks[index]));
		track = info->tracks.Get(index);
		if (track == 0)
			continue;
		tracks[index].index = index;
		tracks[index].streamKind = track->streamKind;
		tracks[index].width = 0;
		tracks[index].avcLevel = 0;
		tracks[index].height = 0;
		if (beStreamKindIsSource(track->streamKind)) {
			tracks[index].flags |= BE_ISOBMFDEC_TRACK_SIZE;
			tracks[index].width = track->width;
			tracks[index].height = track->height;
		}
		g_beClibMemcpy(tracks[index].language, track->language, sizeof(tracks[index].language));
		tracks[index].flags |= BE_ISOBMFDEC_TRACK_LANGUAGE;
		tracks[index].videoHeight = 0;
		tracks[index].videoWidth = 0;
		if (tracks[index].streamKind == BE_STREAM_KIND_AVC)
			tracks[index].avcLevel = track->avcLevel;
	}
	for (index = 0; index < count; index++) {
		selections[index].chosen = false;
		selections[index].offered = false;
	}
	beOsMutexLock(m_mutex);
	if (m_params.listener->SelectTracks(this, count, tracks, selections)) {
		m_noVideo = true;
		for (index = 0; index < info->tracks.Count(); index++) {
			track = info->tracks.Get(index);
			if (track == 0)
				continue;
			track->chosen = false;
			if (selections[index].offered && selections[index].chosen)
				ChooseMp4decTrack(track);
		}
	} else {
		m_noVideo = true;
		for (index = 0; index < info->tracks.Count(); index++) {
			track = info->tracks.Get(index);
			if (track == 0)
				continue;
			track->chosen = false;
			ChooseMp4decTrack(track);
		}
	}
	if (m_audioTrack == -1)
		m_audioEnabled = false;
	if (m_captionTrack == -1)
		m_captionEnabled = false;
	beOsMutexUnlock(m_mutex);
	delete[] selections;
	delete[] tracks;
}

void BeMp4Engine::SelectIsobmfdecTracks(BeIsobmfdecTrackData *data)
{
	BeTrackSelection *selections;
	BeIsobmfdecTrackInfo *tracks;
	BeIsobmfdecTrackChoice *choice;
	int count;
	int index;

	if (data == 0)
		return;
	count = data->choices.Count();
	if (count == 0)
		return;
	selections = new BeTrackSelection[count];
	tracks = new BeIsobmfdecTrackInfo[count];
	if (selections == 0 || tracks == 0) {
		if (selections != 0)
			delete[] selections;
		if (tracks != 0)
			delete[] tracks;
		return;
	}
	for (index = 0; index < count; index++) {
		g_beClibMemset(&tracks[index], 0, sizeof(tracks[index]));
		choice = data->choices.Get(index);
		if (choice != 0 && choice->info != 0)
			g_beClibMemcpy(&tracks[index], choice->info, sizeof(tracks[index]));
	}
	for (index = 0; index < count; index++) {
		selections[index].chosen = false;
		selections[index].offered = false;
	}
	if (beOsMutexTryLock(m_mutex) == 0) {
		delete[] selections;
		delete[] tracks;
		return;
	}
	if (!m_tracksChosen && m_params.listener->SelectTracks(this, count, tracks, selections)) {
		m_tracksChosen = true;
		m_noVideo = true;
		KeepTracks(data);
		for (index = 0; index < data->choices.Count(); index++) {
			choice = data->choices.Get(index);
			if (choice == 0 || !KeepTrack(index, choice))
				continue;
			if (selections[index].offered && selections[index].chosen)
				ChooseIsobmfdecTrack(choice);
		}
	} else {
		m_tracksChosen = true;
		m_noVideo = true;
		KeepTracks(data);
		for (index = 0; index < data->choices.Count(); index++) {
			choice = data->choices.Get(index);
			if (choice == 0 || !KeepTrack(index, choice))
				continue;
			ChooseIsobmfdecTrack(choice);
		}
	}
	if (m_audioTrack == -1)
		m_audioEnabled = false;
	if (m_captionTrack == -1)
		m_captionEnabled = false;
	beOsMutexUnlock(m_mutex);
	delete[] selections;
	delete[] tracks;
}

bool BeMp4Engine::OnEvent(BeObject *sender, BeEvent *event)
{
	bool result;
	uint32_t id;

	if (!m_opened)
		return false;
	result = false;
	id = 0;
	if (event != 0)
		id = event->m_id;
	switch (id) {
	case BE_EVENT_PORT_TO_CONNECT:
		ConnectPort(static_cast<BeAvComponent *>(sender), static_cast<BePortEvent *>(event));
		return true;
	case BE_EVENT_DECODE_ERROR: {
		BeDecodeError *error = &static_cast<BeDecodeErrorEvent *>(event)->m_data;

		if (error != 0 && m_params.listener != 0)
			m_params.listener->OnDecodeError(this, error->streamKind, error->error);
		return true;
	}
	case BE_EVENT_FILEIO_ERROR: {
		BeFileIoError *error = &static_cast<BeFileIoErrorEvent *>(event)->m_data;

		if (error != 0 && m_params.listener != 0)
			m_params.listener->OnFileIoError(this, error->url, error->size);
		return true;
	}
	case BE_EVENT_MP4DEC_INFO_PARSED:
		SelectMp4decTracks(&static_cast<BeMp4decInfoEvent *>(event)->m_data);
		result = true;
		break;
	case BE_EVENT_BMFDEC_HDR_PARSED:
		if (m_params.listener != 0) {
			BeIsobmfdecHeaderData *header = &static_cast<BeIsobmfdecHeaderEvent *>(event)->m_data;

			m_params.listener->OnHeaderParsed(this, header->parsed, header->durationUs);
		}
		result = true;
		break;
	case BE_EVENT_BMFDEC_TRK_PARSED:
		SelectIsobmfdecTracks(&static_cast<BeIsobmfdecTrackEvent *>(event)->m_data);
		result = true;
		break;
	case BE_EVENT_BMFDEC_NO_MOOV_BOX: {
		BeIsobmfdecNoMovieData *noMovie = &static_cast<BeIsobmfdecNoMovieEvent *>(event)->m_data;

		if (noMovie != 0 && m_params.listener != 0)
			m_params.listener->OnNoMovieBox(this, noMovie->fileSize);
		result = true;
		break;
	}
	case BE_EVENT_BMFDEC_NO_MEM: {
		BeIsobmfdecNoMemoryData *noMemory = &static_cast<BeIsobmfdecNoMemoryEvent *>(event)->m_data;

		if (noMemory != 0 && m_params.listener != 0)
			m_params.listener->OnNoMemory(this, noMemory->needed, noMemory->available);
		result = true;
		break;
	}
	case BE_EVENT_AVSYNC_READY_OUT: {
		BeAvsyncReady *ready = &static_cast<BeAvsyncReadyEvent *>(event)->m_data;
		BeComponentFactory *factory = 0;

		if (g_beComponentFactoryRegistry != 0 && m_avsync != 0)
			factory = g_beComponentFactoryRegistry->Find(m_avsync->m_kind);
		if (beStreamKindIsSource(ready->streamKind)) {
			if (factory != 0)
				m_videoPort = factory->createPort(m_avsync, static_cast<BeAvComponent *>(sender),
					event, this, this, 1);
			else
				m_videoPort = beFactoryCreateAvsyncPort(m_avsync,
					static_cast<BeAvComponent *>(sender), event, this, this, 1);
		} else if (beStreamKindIsDemux(ready->streamKind)) {
			if (factory != 0)
				m_audioPort = factory->createPort(m_avsync, static_cast<BeAvComponent *>(sender),
					event, this, this, 1);
			else
				m_audioPort = beFactoryCreateAvsyncPort(m_avsync,
					static_cast<BeAvComponent *>(sender), event, this, this, 1);
			if (m_noVideo) {
				m_firstFrameShown = true;
				if ((m_state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0)
					Resume();
			}
		}
		return true;
	}
	case BE_EVENT_LASTFRAME_DECODED:
	case BE_EVENT_PROBE_CMD:
		return true;
	default:
		break;
	}
	return result;
}

/*
 * Rebuilds the audio part of the graph after a track change: stops the source at the video
 * clock, drops the components after the demultiplexer, has it report its ports again and resumes.
 */
inline bool BeMp4Engine::RestartTracks()
{
	{
		BeIdMessage<BE_MESSAGE_PAUSE> pause;

		if (!m_source->Dispatch(&pause))
			return false;
	}
	{
		BeSeekMessage seek;

		seek.m_seek.fields = BE_SEEK_HAS_MODE | BE_SEEK_HAS_TIME;
		seek.m_seek.mode = BE_PLAYER_ENGINE_SPEED_NORMAL;
		seek.m_seek.timeMs = m_videoTime / 1000;
		if (!m_source->Dispatch(&seek))
			return false;
	}
	beOsMutexLock(m_stateMutex);
	if (m_captionPort != 0)
		m_captionPort->DropPayload();
	m_audioPort = 0;
	m_captionPort = 0;
	m_videoPort = 0;
	m_audioPts = 0;
	m_captions.Empty();
	beOsMutexUnlock(m_stateMutex);
	if (m_avsync != 0)
		m_avsync->Flush();
	DropComponent(&m_aframebuf);
	DropComponent(&m_vframebuf);
	DropComponent(&m_audioDecoder);
	DropComponent(&m_videoDecoder);
	for (int index = 0; index < 2; index++)
		DropComponent(&m_aubuf[index]);
	{
		BeIdMessage<BE_MESSAGE_ISOBMFDEC_REPORT_TRACKS> report;

		if (m_demux != 0)
			m_demux->Dispatch(&report);
	}
	m_discarded = false;
	{
		BeIdMessage<BE_MESSAGE_RESUME> resume;

		if (!m_source->Dispatch(&resume))
			return false;
	}
	return true;
}

bool BeMp4Engine::SetAudioTrack(int id)
{
	int found;
	int index;

	if (!m_opened || m_audioTrack == -1 || id == m_audioTrack || m_tracks == 0 ||
	    m_trackCount <= 0)
		return false;
	found = -1;
	for (index = 0; index < m_trackCount; index++) {
		if (m_tracks[index].id == id && beStreamKindIsDemux(m_tracks[index].streamKind)) {
			found = index;
			break;
		}
	}
	if (found < 0)
		return false;
	m_audioTrack = id;
	return RestartTracks();
}

bool BeMp4Engine::PreviousAudioTrack()
{
	int current;
	int id;
	int index;
	int step;

	if (!m_opened || m_audioTrack == -1 || m_tracks == 0 || m_trackCount <= 0)
		return false;
	current = -1;
	for (index = 0; index < m_trackCount; index++) {
		if (m_tracks[index].id == m_audioTrack) {
			current = index;
			break;
		}
	}
	id = -1;
	for (step = 0; step < m_trackCount; step++) {
		if (beStreamKindIsDemux(m_tracks[(current - step + 2 * m_trackCount - 1) % m_trackCount].streamKind)) {
			id = m_tracks[(current - step + 2 * m_trackCount - 1) % m_trackCount].id;
			break;
		}
	}
	return SetAudioTrack(id);
}

bool BeMp4Engine::NextAudioTrack()
{
	int current;
	int id;
	int index;
	int step;

	if (!m_opened || m_audioTrack == -1 || m_tracks == 0 || m_trackCount <= 0)
		return false;
	current = -1;
	for (index = 0; index < m_trackCount; index++) {
		if (m_tracks[index].id == m_audioTrack) {
			current = index;
			break;
		}
	}
	id = -1;
	for (step = 0; step < m_trackCount; step++) {
		if (beStreamKindIsDemux(m_tracks[(current + 1 + step) % m_trackCount].streamKind)) {
			id = m_tracks[(current + 1 + step) % m_trackCount].id;
			break;
		}
	}
	return SetAudioTrack(id);
}

bool BeMp4Engine::SetTracks(int audioId, int captionId)
{
	int found;
	int index;

	if (!m_opened || m_audioTrack == -1 || m_tracks == 0 || m_trackCount <= 0)
		return false;
	found = -1;
	for (index = 0; index < m_trackCount; index++) {
		if (m_tracks[index].id == audioId && beStreamKindIsDemux(m_tracks[index].streamKind)) {
			found = index;
			break;
		}
	}
	if (found < 0)
		return false;
	m_audioTrack = audioId;
	if (captionId == 0) {
		m_captionEnabled = false;
		m_captionTrack = -1;
	} else {
		found = -1;
		for (index = 0; index < m_trackCount; index++) {
			if (m_tracks[index].id == captionId &&
			    m_tracks[index].streamKind == BE_MP4_ENGINE_CAPTION_KIND) {
				found = index;
				break;
			}
		}
		if (found < 0)
			return false;
		m_captionEnabled = true;
		m_captionTrack = captionId;
	}
	return RestartTracks();
}

bool BeMp4Engine::GetRingbufInfo(BeComponentInfo *info)
{
	if (m_ringbuf == 0)
		return false;
	return m_ringbuf->GetInfo(info);
}

bool BeMp4Engine::GetDemuxInfo(BeComponentInfo *info)
{
	if (m_demux == 0)
		return false;
	return m_demux->GetInfo(info);
}

bool BeMp4Engine::GetAubufInfo(int index, BeComponentInfo *info)
{
	if (index < 0 || index >= 2)
		return false;
	if (m_aubuf[index] != 0)
		return m_aubuf[index]->GetInfo(info);
	return false;
}

bool BeMp4Engine::GetVframebufInfo(BeComponentInfo *info)
{
	if (m_vframebuf == 0)
		return false;
	return m_vframebuf->GetInfo(info);
}

bool BeMp4Engine::GetAframebufInfo(BeComponentInfo *info)
{
	if (m_aframebuf == 0)
		return false;
	return m_aframebuf->GetInfo(info);
}

int BeMp4Engine::GetFrameBufferSize()
{
	BeParam *pixelType = beParamGet(BE_PARAM_AVCDEC_PIXEL_TYPE);
	int size = m_params.maxWidth * m_params.maxHeight;

	if (pixelType != 0) {
		switch (pixelType->value) {
		case SCE_AVCDEC_PIXEL_YUV420_RASTER:
		case SCE_AVCDEC_PIXEL_YUV420_PACKED_RASTER:
			return 3 * size / 2;
		default:
			break;
		}
	}
	return 4 * size;
}

int BeMp4Engine::GetDpbMacroblocks()
{
	return BE_MP4_ENGINE_DPB_MACROBLOCKS;
}

/* The decoders' "vdec-max-frate" of a frame rate: frames a 1001 seconds, or a 1000 for 24 and 25. */
static inline SceUInt32 beMp4EngineMaxFrameRate(int rate)
{
	if (rate < 24)
		return 23976;
	if (rate < 25)
		return 24000;
	if (rate == 25)
		return 25000;
	if (rate < 30)
		return 29971;
	if (rate == 30)
		return 30001;
	if (rate <= 50)
		return 50001;
	if (rate < 60)
		return 59971;
	return 60001;
}

bool BeMp4Engine::GetComponentParam(const char *name, BeAvComponent *component, BePortEvent *event,
	BePropertyValue *value)
{
	switch (event->m_data.descKind) {
	case BE_KIND_AVCDEC:
		if (g_beClibStrcmp(name, "avc-refframes") == 0) {
			int refFrames = m_refFrames;

			if (refFrames == -1) {
				int macroblocks = ((SceUInt32)(m_width + 15) >> 4) *
					((SceUInt32)(m_height + 15) >> 4);

				refFrames = BE_MP4_ENGINE_REF_FRAMES_UNSIZED;
				if (macroblocks != 0) {
					refFrames = BE_MP4_ENGINE_DPB_MACROBLOCKS / macroblocks;
					if (refFrames >= BE_MP4_ENGINE_REF_FRAMES_MAX)
						refFrames = BE_MP4_ENGINE_REF_FRAMES_MAX;
				}
				m_refFrames = refFrames;
			}
			value->value.uint32Value = refFrames;
			value->type = BE_PROPERTY_TYPE_UINT32;
			return true;
		}
		if (g_beClibStrcmp(name, "avc-max-width") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_width;
			if (m_params.maxDecodeWidth > 0 && m_params.maxFrameRate > 0 &&
			    m_params.maxDecodeHeight > 0)
				value->value.uint32Value = m_params.maxDecodeWidth;
			return true;
		}
		if (g_beClibStrcmp(name, "avc-max-height") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_height;
			if (m_params.maxDecodeWidth > 0 && m_params.maxFrameRate > 0 &&
			    m_params.maxDecodeHeight > 0)
				value->value.uint32Value = m_params.maxDecodeHeight;
			return true;
		}
		if (g_beClibStrcmp(name, "vdec-max-frate") == 0 && m_params.maxDecodeWidth > 0 &&
		    m_params.maxFrameRate > 0 && m_params.maxDecodeHeight > 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = beMp4EngineMaxFrameRate(m_params.maxFrameRate);
			return true;
		}
		if (g_beClibStrcmp(name, "avc-profile") == 0 && m_params.avcProfileLevel != -1) {
			value->value.uint16Value = m_params.avcProfileLevel >> 16;
			value->type = BE_PROPERTY_TYPE_UINT16;
			return true;
		}
		if (g_beClibStrcmp(name, "avc-level") == 0 && m_params.avcProfileLevel != -1) {
			value->value.uint16Value = m_params.avcProfileLevel;
			value->type = BE_PROPERTY_TYPE_UINT16;
			return true;
		}
		if (g_beClibStrcmp(name, "avc-dmem-offset") == 0 && m_params.decoderMemoryOffset != 0 &&
		    m_params.decoderMemorySize != 0) {
			value->value.int64Value = m_params.decoderMemoryOffset;
			value->type = BE_PROPERTY_TYPE_INT64;
			return true;
		}
		if (g_beClibStrcmp(name, "avc-dmem-size") == 0 && m_params.decoderMemoryOffset != 0 &&
		    m_params.decoderMemorySize != 0) {
			value->value.uint64Value = m_params.decoderMemorySize;
			value->type = BE_PROPERTY_TYPE_UINT64;
			return true;
		}
		return false;
	case BE_KIND_M2VDEC:
		if (g_beClibStrcmp(name, "m2v-refframes") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_refFrames;
			return true;
		}
		if (g_beClibStrcmp(name, "m2v-max-width") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_width;
			if (m_params.maxDecodeWidth > 0 && m_params.maxFrameRate > 0 &&
			    m_params.maxDecodeHeight > 0)
				value->value.uint32Value = m_params.maxDecodeWidth;
			return true;
		}
		if (g_beClibStrcmp(name, "m2v-max-height") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_height;
			if (m_params.maxDecodeWidth > 0 && m_params.maxFrameRate > 0 &&
			    m_params.maxDecodeHeight > 0)
				value->value.uint32Value = m_params.maxDecodeHeight;
			return true;
		}
		if (g_beClibStrcmp(name, "vdec-max-frate") == 0 && m_params.maxDecodeWidth > 0 &&
		    m_params.maxFrameRate > 0 && m_params.maxDecodeHeight > 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = beMp4EngineMaxFrameRate(m_params.maxFrameRate);
			return true;
		}
		if (g_beClibStrcmp(name, "m2v-profile") == 0 && m_params.m2vProfileLevel != -1) {
			value->value.uint16Value = m_params.m2vProfileLevel >> 16;
			value->type = BE_PROPERTY_TYPE_UINT16;
			return true;
		}
		if (g_beClibStrcmp(name, "m2v-level") == 0 && m_params.m2vProfileLevel != -1) {
			value->value.uint16Value = m_params.m2vProfileLevel;
			value->type = BE_PROPERTY_TYPE_UINT16;
			return true;
		}
		if (g_beClibStrcmp(name, "m2v-dmem-offset") == 0 && m_params.decoderMemoryOffset != 0 &&
		    m_params.decoderMemorySize != 0) {
			value->value.int64Value = m_params.decoderMemoryOffset;
			value->type = BE_PROPERTY_TYPE_INT64;
			return true;
		}
		if (g_beClibStrcmp(name, "m2v-dmem-size") == 0 && m_params.decoderMemoryOffset != 0 &&
		    m_params.decoderMemorySize != 0) {
			value->value.uint64Value = m_params.decoderMemorySize;
			value->type = BE_PROPERTY_TYPE_UINT64;
			return true;
		}
		return false;
	case BE_KIND_AACDEC:
		if (g_beClibStrcmp(name, "a-bs-bypass") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint8Value = 0;
			return true;
		}
		if (g_beClibStrcmp(name, "aac-adts-flag") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = 0;
			return true;
		}
		if (g_beClibStrcmp(name, "aac-initwith-sbrflag") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT8;
			value->value.uint8Value = m_sbr != 0;
			return true;
		}
		return false;
	case BE_KIND_MP3DEC:
		if (g_beClibStrcmp(name, "a-bs-bypass") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint8Value = 0;
			return true;
		}
		if (g_beClibStrcmp(name, "mp3-version") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = BE_MP4_ENGINE_MP3_VERSION;
			return true;
		}
		return false;
	case BE_KIND_AC3DEC:
		if (g_beClibStrcmp(name, "a-bs-bypass") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint8Value = 0;
			return true;
		}
		if (g_beClibStrcmp(name, "ac3-version") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = 0;
			return true;
		}
		return false;
	case BE_KIND_DDPDEC:
	case BE_KIND_M2BCDEC:
		if (g_beClibStrcmp(name, "a-bs-bypass") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint8Value = 0;
			return true;
		}
		return false;
	case BE_KIND_AUBUF:
		if (g_beClibStrcmp(name, "aubuf-elemtype") == 0) {
			BeProperty *property = event->m_data.port->GetProperties()->Find(
				"isobmfdec-outport-streamkind");

			if (property == 0 || property->GetValue(0) == 0)
				return false;
			value->type = BE_PROPERTY_TYPE_INT32;
			value->value.int32Value = property->GetValue(0)->value.int32Value;
			return true;
		}
		if (g_beClibStrcmp(name, "aubuf") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT64;
			value->value.uint64Value = BE_MP4_ENGINE_AUBUF_TAG;
			return true;
		}
		return false;
	case BE_KIND_VFRAMEBUF:
		if (g_beClibStrcmp(name, "vframebuf-size") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = GetFrameBufferSize();
			return true;
		}
		if (g_beClibStrcmp(name, "vframebuf-count") == 0) {
			value->type = BE_PROPERTY_TYPE_INT32;
			value->value.int32Value = m_params.vframebufCount;
			return true;
		}
		if (g_beClibStrcmp(name, "vframebuf-hold-cnt") == 0) {
			value->type = BE_PROPERTY_TYPE_INT32;
			value->value.int32Value = m_params.vframebufHoldCount;
			return true;
		}
		if (g_beClibStrcmp(name, "vframebuf-extbuf") == 0) {
			BeVframebufExtBufProperty *property;

			value->type = BE_PROPERTY_TYPE_OBJECT;
			property = new BeVframebufExtBufProperty;
			if (property == 0)
				return false;
			int count = m_params.vframebufCount;
			int size = GetFrameBufferSize();
			void *buffers[count];

			if (m_params.frameBufferMemory != 0) {
				int offset = 0;

				for (int index = 0; index < count; index++) {
					buffers[index] = &static_cast<char *>(m_params.frameBufferMemory)[offset];
					offset += size;
				}
			} else if (m_params.frameBuffers != 0) {
				for (int index = 0; index < count; index++)
					buffers[index] = m_params.frameBuffers[index];
			}
			if (property->Set(buffers, count)) {
				value->value.object = property;
				return true;
			}
			delete property;
		}
		return false;
	case BE_KIND_AFRAMEBUF:
		if (g_beClibStrcmp(name, "aframebuf-count") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_params.aframebufCount;
			return true;
		}
		if (g_beClibStrcmp(name, "aframebuf-hold-cnt") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_params.aframebufHoldCount;
			return true;
		}
		return false;
	case BE_KIND_AVSYNC:
	case BE_KIND_CLOSED_CAPTION:
	default:
		break;
	}
	return false;
}

bool BeMp4Engine::GetParam(const char *name, BeAvComponent *component, BeEvent *event,
	BePropertyValue *value)
{
	bool result = false;

	if (m_params.paramProvider != 0) {
		result = m_params.paramProvider->GetParam(name, component, event, value);
		if (result)
			return result;
	}
	if (component != 0 || event != 0) {
		if (component != 0 && event != 0) {
			switch (event->m_id) {
			case BE_EVENT_PORT_TO_CONNECT:
				result = GetComponentParam(name, component,
					static_cast<BePortEvent *>(event), value);
				break;
			default:
				break;
			}
		}
		return result;
	}
	if (g_beClibStrcmp("istreamurl", name) == 0) {
		if (m_url != 0) {
			value->value.string = const_cast<char *>(m_url);
			value->type = BE_PROPERTY_TYPE_STRING;
			return true;
		}
		if (m_openedStream != 0) {
			value->type = BE_PROPERTY_TYPE_STRING;
			value->value.string = const_cast<char *>(m_openedStream->GetUrl());
			return true;
		}
	}
	if (g_beClibStrcmp("istreamperm", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = 1;
		if (m_openedStream != 0)
			value->value.uint32Value = m_openedStream->GetCapabilities();
		return true;
	}
	if (g_beClibStrcmp("istreamoption", name) == 0) {
		value->value.binary.data = &m_params;
		value->type = BE_PROPERTY_TYPE_BINARY;
		value->value.binary.size = sizeof(m_params);
		return true;
	}
	if (g_beClibStrcmp("istreaminstance", name) == 0) {
		value->type = BE_PROPERTY_TYPE_BINARY;
		value->value.binary.size = 0;
		value->value.binary.data = m_openedStream;
		return true;
	}
	if (g_beClibStrcmp("istreamcloseopt", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT8;
		value->value.uint8Value = m_closeStream != 0;
		return true;
	}
	if (g_beClibStrcmp("ringbuf-rchunksize", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_ringbufChunkSize;
		return true;
	}
	if (g_beClibStrcmp("ringbuf-size", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_ringbufSize;
		return true;
	}
	if (g_beClibStrcmp("ringbuf-center", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_ringbufCenter;
		return true;
	}
	if (g_beClibStrcmp("ringbuf-flushwait", name) == 0) {
		value->type = BE_PROPERTY_TYPE_INT32;
		value->value.int32Value = m_ringbufFlushWait;
		return true;
	}
	if (g_beClibStrcmp("ringbuf-temppurl", name) == 0 && m_ringbufTempUrl != 0) {
		value->value.string = m_ringbufTempUrl;
		value->type = BE_PROPERTY_TYPE_STRING;
		return true;
	}
	if (g_beClibStrcmp("isobmf-pagesize", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_params.pageSize;
		return true;
	}
	if (g_beClibStrcmp("isobmfdec-auto-rewind", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT8;
		value->value.uint8Value = m_params.autoRewind != 0;
		return true;
	}
	return result;
}
