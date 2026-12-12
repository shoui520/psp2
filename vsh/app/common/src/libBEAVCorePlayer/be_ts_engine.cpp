/*
 * BECore's transport stream engine (see be_ts_engine.h).
 */
#include <avcdec.h>
#include "be_ts_engine.h"
#include "be_avsync.h"
#include "be_au_desc.h"
#include "be_avstream_desc.h"
#include "be_component_desc.h"
#include "be_component_info.h"
#include "be_istreamsrc.h"
#include "be_kind.h"
#include "be_mem.h"
#include "be_message.h"
#include "be_param.h"
#include "be_stream_kind.h"
#include "be_vframebuf_property.h"
#include "be_cc_data.h"
#include "be_mport_property.h"
#include "be_ts_demuxer.h"
#include "be_adec.h"
#include "be_ringbuf.h"
#include "be_vdec.h"

BeTsEngine::BeTsEngine()
{
	m_stream = 0;
	m_opened = false;
	m_programs.Init(BE_TSDEC_LIST_GROWTH, DeleteProgram);
	m_stateMutex = beOsMutexCreate();
	m_mutex = beOsMutexCreate();
	m_state = 0;
	m_videoTrackId = -1;
	m_audioTrackId = -1;
	m_programNumber = -1;
	m_muted = false;
	m_closeStream = true;
	m_sequenceStarted = false;
	m_sequenceIdle = true;
	m_markPending = false;
	m_marks.Reset();
	m_discarded = true;
	m_noVideo = false;
	m_videoTime = 0;
	m_refFrames = BE_TS_ENGINE_REF_FRAMES;
	m_captionDecoder = 0;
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
	m_videoPort = 0;
	m_audioPort = 0;
	m_videoFrame = 0;
	m_audioFrame = 0;
	m_audioTrack = 0;
	m_requestedAudioPid = 0;
	m_videoTrack = 0;
	m_tracksChosen = false;
	m_components.Init(5, DeleteComponent);
	m_useRingbuf = false;
	m_ringbufChunkSize = BE_TS_ENGINE_RINGBUF_CHUNK;
	m_ringbufSize = BE_TS_ENGINE_RINGBUF_SIZE;
	m_ringbufCenter = BE_TS_ENGINE_RINGBUF_CENTER;
	m_seeking = false;
	m_firstFrameShown = false;
	m_buffering[1] = true;
	m_buffering[0] = true;
	m_lastFrameDecoded = false;
	m_firstPts = 0;
	m_url = 0;
	m_openedStream = 0;
}

bool BeTsEngine::Reset()
{
	int index;

	m_demuxPort = 0;
	m_videoPort = 0;
	m_audioPort = 0;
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
	if (m_captionDecoder != 0) {
		m_captionDecoder->Close();
		m_captionDecoder = 0;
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
	m_audioTrack = 0;
	m_discarded = true;
	m_requestedAudioPid = 0;
	m_videoTrack = 0;
	m_tracksChosen = false;
	return true;
}

bool BeTsEngine::Close()
{
	beOsMutexLock(m_mutex);
	if (m_source != 0) {
		BeIdMessage<BE_COMMAND_PAUSE> pause;

		m_source->Dispatch(&pause);
	}
	Reset();
	SetState(0);
	NotifyState();
	m_opened = false;
	m_sequenceStarted = false;
	m_sequenceIdle = true;
	m_markPending = false;
	m_marks.Reset();
	m_noVideo = false;
	m_videoTime = 0;
	beOsMutexUnlock(m_mutex);
	return true;
}

BeTsEngine::~BeTsEngine()
{
	if (m_opened)
		Close();
	m_components.Term(true);
	m_stream = 0;
	m_programs.Term(true);
	beOsMutexDelete(m_stateMutex);
	beOsMutexDelete(m_mutex);
	m_marks.Clear();
}

bool BeTsEngine::Open(const char *url, const BePlayerEngineParam *param)
{
	BeComponentFactoryRegistry *registry;
	BeComponentFactory *sourceFactory;
	BeComponentFactory *factory;
	BePortBase *input;

	if (m_opened)
		Close();
	if (param == 0 || param->type != BE_PLAYER_ENGINE_TYPE_TS ||
	    static_cast<const BeTsEngineParam *>(param)->listener == 0)
		return false;
	m_params = *static_cast<const BeTsEngineParam *>(param);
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
	m_stream = static_cast<BeIstreamsrc *>(m_source)->m_stream;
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
		if (input == 0 || !BePortBase::Connect(output, input)) {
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
		factory = registry->Find(BE_KIND_TSDEC);
	if (factory != 0)
		m_demux = factory->create(0, 0, this, this);
	else
		m_demux = beFactoryCreateTsdec(0, 0, this, this);
	if (m_demux == 0) {
		Reset();
		return false;
	}
	m_components.Add(m_demux);
	if (factory != 0)
		input = factory->createPort(m_demux, 0, 0, this, this, 0);
	else
		input = beFactoryCreateTsdecPort(m_demux, 0, 0, this, this, 0);
	if (input == 0 || !BePortBase::Connect(m_demuxPort, input)) {
		Reset();
		return false;
	}
	m_audioEnabled = param->audioEnabled;
	m_sequenceValue = static_cast<const BeTsEngineParam *>(param)->defaultSequenceValue;
	m_videoTrackId = -1;
	m_audioTrackId = -1;
	m_videoTrack = 0;
	m_audioTrack = 0;
	m_requestedAudioPid = 0;
	m_programNumber = -1;
	m_programs.Empty();
	m_muted = false;
	m_closeStream = true;
	m_sequenceStarted = false;
	m_sequenceIdle = true;
	m_markPending = false;
	m_marks.Reset();
	if (m_params.listener != 0)
		m_refFrames = m_params.listener->GetRefFrames();
	g_beClibMemset(&m_lastVideo, 0, sizeof(m_lastVideo));
	m_buffering[1] = true;
	m_buffering[0] = true;
	m_lastFrameDecoded = false;
	m_firstPts = 0;
	return true;
}

bool BeTsEngine::Open(BeStream *stream, bool closeStream, const BePlayerEngineParam *param)
{
	BeComponentFactoryRegistry *registry;
	BeComponentFactory *sourceFactory;
	BeComponentFactory *factory;
	BePortBase *input;

	if (m_opened)
		Close();
	if (param == 0 || param->type != BE_PLAYER_ENGINE_TYPE_TS ||
	    static_cast<const BeTsEngineParam *>(param)->listener == 0)
		return false;
	m_params = *static_cast<const BeTsEngineParam *>(param);
	m_width = param->maxWidth;
	m_height = param->maxHeight;
	if (stream == 0 || (stream->GetOpenMode() & BE_STREAM_READ) == 0 || !stream->IsAvailable())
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
	m_stream = static_cast<BeIstreamsrc *>(m_source)->m_stream;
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
		if (input == 0 || !BePortBase::Connect(output, input)) {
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
		factory = registry->Find(BE_KIND_TSDEC);
	if (factory != 0)
		m_demux = factory->create(0, 0, this, this);
	else
		m_demux = beFactoryCreateTsdec(0, 0, this, this);
	if (m_demux == 0) {
		Reset();
		return false;
	}
	m_components.Add(m_demux);
	if (factory != 0)
		input = factory->createPort(m_demux, 0, 0, this, this, 0);
	else
		input = beFactoryCreateTsdecPort(m_demux, 0, 0, this, this, 0);
	if (input == 0 || !BePortBase::Connect(m_demuxPort, input)) {
		Reset();
		return false;
	}
	m_audioEnabled = param->audioEnabled;
	m_sequenceValue = static_cast<const BeTsEngineParam *>(param)->defaultSequenceValue;
	m_videoTrackId = -1;
	m_audioTrackId = -1;
	m_videoTrack = 0;
	m_audioTrack = 0;
	m_requestedAudioPid = 0;
	m_programNumber = -1;
	m_programs.Empty();
	m_muted = false;
	m_closeStream = closeStream;
	m_sequenceStarted = false;
	m_sequenceIdle = true;
	m_markPending = false;
	m_marks.Reset();
	if (m_params.listener != 0)
		m_refFrames = m_params.listener->GetRefFrames();
	g_beClibMemset(&m_lastVideo, 0, sizeof(m_lastVideo));
	m_buffering[1] = true;
	m_buffering[0] = true;
	m_lastFrameDecoded = false;
	m_firstPts = 0;
	return true;
}

bool BeTsEngine::Start()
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
	m_sequenceStarted = false;
	m_sequenceIdle = true;
	m_markPending = false;
	m_marks.Reset();
	m_videoTime = 0;
	return true;
}

bool BeTsEngine::Pause()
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

bool BeTsEngine::Resume()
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

bool BeTsEngine::Stop()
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
	if (m_stream != 0 && (m_stream->GetCapabilities() & BE_STREAM_LIVE_CONTROL) != 0)
		m_stream->GetLiveControl()->PausePlayer();
	state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_STOPPED;
	m_state = state;
	if (ended)
		m_state = state | BE_PLAYER_ENGINE_STATE_ENDED;
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	m_videoTrack = 0;
	m_audioTrack = 0;
	m_requestedAudioPid = 0;
	m_tracksChosen = false;
	return true;
}

bool BeTsEngine::SetMute(int track, bool mute)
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

bool BeTsEngine::SetPlaySpeed(int speed, int position)
{
	BeLiveControl *live;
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
	if (m_stream == 0 || (live = m_stream->GetLiveControl()) == 0)
		return false;
	if (position == -1 && speed == live->GetSpeed())
		return true;
	if (position == -1)
		position = GetPosition() / 1000;
	if (position >= live->GetDuration() || position < 0)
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
		if (live->GetSpeed() != speed)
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
	m_videoTime = (SceInt64)position * 1000;
	beOsMutexLock(m_stateMutex);
	m_state = (m_state & ~(BE_PLAYER_ENGINE_STATE_MASK | BE_PLAYER_ENGINE_STATE_ENDED)) |
		BE_PLAYER_ENGINE_STATE_PAUSED;
	beOsMutexUnlock(m_stateMutex);
	if (speed == BE_PLAYER_ENGINE_SPEED_NORMAL) {
		m_lastFrameDecoded = false;
		m_buffering[1] = true;
		m_buffering[0] = true;
		m_firstPts = 0;
	}
	return true;
}

int BeTsEngine::GetPlaySpeed()
{
	if (m_avsync != 0)
		return static_cast<BeAvsync *>(m_avsync)->m_speed;
	return BE_PLAYER_ENGINE_SPEED_NORMAL;
}

bool BeTsEngine::SeekSeconds(int seconds)
{
	return SetPlaySpeed(GetPlaySpeed(), seconds * 1000);
}

bool BeTsEngine::SeekStopped(int position)
{
	bool result = false;

	if (m_stream == 0 || (m_stream->GetCapabilities() & BE_STREAM_LIVE_CONTROL) != 0) {
		result = true;
		if (position < 0 || (result = SetPlaySpeed(GetPlaySpeed(), position)) != false) {
			m_discarded = false;
			m_seeking = true;
			m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PLAYING;
		}
	}
	return result;
}

bool BeTsEngine::IsBuffering(SceUInt32 index)
{
	BeAubufInfo *info;
	BeParam *level;
	int threshold;

	if (index >= 2)
		return false;
	if (index != 0)
		level = beParamGet(BE_PARAM_VIDEO_START_LEVEL);
	else
		level = beParamGet(BE_PARAM_AUDIO_START_LEVEL);
	if (level != 0 && (threshold = level->value) > 0 && m_buffering[index]) {
		info = static_cast<BeAubufInfo *>(beCreateComponentInfo(BE_KIND_AUBUF));
		if (info != 0) {
			if (m_aubuf[index] != 0 && m_aubuf[index]->GetInfo(info)) {
				if ((info->m_capacity + info->m_dataSize - info->m_readOffset) % info->m_capacity <
					    threshold && !info->m_drained) {
					delete info;
					return true;
				}
				m_buffering[index] = false;
			}
			delete info;
		}
	} else {
		m_buffering[index] = false;
	}
	if (m_tracksChosen) {
		if (m_audioTrack == 0)
			m_buffering[0] = false;
		if (m_videoTrack == 0)
			m_buffering[1] = false;
	}
	return m_buffering[0] || m_buffering[1];
}

bool BeTsEngine::GetVideoInfo(BePlayerVideoInfo *info)
{
	BeVideoFrameDesc *frame;
	BeVframeSizeDesc *size;
	BeComponentDesc *end;
	BeAuDesc *au;
	BeVframeRepeatDesc *repeat;
	BePayload *payload;
	SceUInt64 playedTime;
	int count;
	int status;
	bool result = false;

	info->data = 0;
	info->payload = 0;
	info->pictureStatus = 2;
	info->available = false;
	if (m_avsync == 0 ||
	    (m_state & (BE_PLAYER_ENGINE_STATE_PAUSED | BE_PLAYER_ENGINE_STATE_PLAYING)) == 0 ||
	    IsBuffering(1))
		return false;
	{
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
		if (repeat->m_data.times.invalidTime == repeat->m_data.times.pts) {
			info->hasPts = false;
			info->pts = (SceUInt64)-1;
		} else {
			info->pts = repeat->m_data.times.pts;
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
		if (m_firstPts == 0 && info->hasPts)
			m_firstPts = info->pts;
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

bool BeTsEngine::GetCaptionInfo(BePlayerCaptionInfo *info)
{
	return false;
}

BePayload *BeTsEngine::GetAudioInfo()
{
	BeComponentDesc *end;
	BeAuDesc *au;
	BePayload *payload;
	BeParam *param;
	SceUInt64 playedTime;
	SceUChar8 waitForVideo;
	int count;

	if (m_avsync == 0 ||
	    (m_state & (BE_PLAYER_ENGINE_STATE_PAUSED | BE_PLAYER_ENGINE_STATE_PLAYING)) == 0 ||
	    IsBuffering(0))
		return 0;
	{
		BeAvsyncAudioMessage sync;

		sync.m_request.streamId = m_audioTrack;
		sync.m_request.playedTime = &playedTime;
		m_avsync->Dispatch(&sync);
		if (m_lastFrameDecoded && playedTime != 0)
			m_videoTime = playedTime;
	}
	param = beParamGet(BE_PARAM_AUDIO_WAIT_FOR_VIDEO);
	waitForVideo = 0;
	if (param != 0)
		waitForVideo = param->flag;
	if (m_audioPort == 0)
		return 0;
	if (m_videoFrame == 0 && (m_muted || m_noVideo)) {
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
		m_lastFrameDecoded = true;
	} else if (waitForVideo) {
		if (!m_lastFrameDecoded) {
			/* drop the audio before the first video frame */
			if (m_firstPts != 0) {
				for (;;) {
					count = 0;
					if (m_audioPort->m_paused || !m_audioPort->GetPayloadCount(&count) ||
					    count <= 0)
						break;
					payload = 0;
					if (!m_audioPort->m_paused && m_audioPort->Pull(&payload, 0) &&
					    payload != 0) {
						end = 0;
						au = 0;
						if (payload->m_links != 0) {
							if (payload->m_links->FindByKind(BE_DESC_KIND_AU) != 0)
								au = static_cast<BeAuDesc *>(payload->m_links->FindByKind(
									BE_DESC_KIND_AU)->m_desc);
							if (payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END) != 0)
								end = payload->m_links->FindByKind(
									BE_DESC_KIND_AVSTREAM_END)->m_desc;
						}
						if (end != 0)
							m_state |= BE_PLAYER_ENGINE_STATE_STOPPED |
								BE_PLAYER_ENGINE_STATE_ENDED;
						if (m_audioFrame != 0)
							delete m_audioFrame;
						m_audioFrame = payload;
						if (au != 0 && m_firstPts < au->m_data.times.pts + 9000) {
							m_lastFrameDecoded = true;
							return payload;
						}
					}
					{
						BeAvsyncAudioMessage sync;

						sync.m_request.streamId = m_audioTrack;
						sync.m_request.playedTime = &playedTime;
						m_avsync->Dispatch(&sync);
						if (m_lastFrameDecoded && playedTime != 0)
							m_videoTime = playedTime;
					}
				}
			}
			return 0;
		}
	} else {
		m_lastFrameDecoded = true;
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
	if (end != 0)
		m_state |= BE_PLAYER_ENGINE_STATE_STOPPED | BE_PLAYER_ENGINE_STATE_ENDED;
	if (payload != m_audioFrame && m_audioFrame != 0)
		delete m_audioFrame;
	m_audioFrame = payload;
	return payload;
}

bool BeTsEngine::SetSuspended(bool suspended)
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

bool BeTsEngine::GetVideoTrack(BePlayerVideoInfo *info, SceInt64 *position)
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
	info->aspectWidth = 0;
	info->aspectHeight = 0;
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

bool BeTsEngine::GetAudioTrack(BePlayerVideoInfo *info, SceInt64 *position)
{
	info->data = 0;
	*position = -1;
	return false;
}

SceUInt64 BeTsEngine::GetPosition()
{
	SceUInt64 position = m_videoTime;
	SceUInt64 duration = GetDuration();

	/* past the end: the end, unless the clock is still before the start */
	if (m_lastFrameDecoded && position > duration && duration != 0) {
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

SceUInt64 BeTsEngine::GetDuration()
{
	if (m_stream == 0 || m_stream->GetLiveControl() == 0)
		return 0;
	if (m_stream->GetLiveControl()->GetDuration() <= 0)
		return 0;
	return 1000 * m_stream->GetLiveControl()->GetDuration();
}

bool BeTsEngine::SetProgram(int programNumber)
{
	BeTsEngineProgram *program;
	bool changed;
	int index;

	if (!m_opened)
		return false;
	for (index = 0;; index++) {
		if (index >= m_programs.Count())
			return false;
		if (m_programs.Get(index) != 0 && m_programs.Get(index)->programNumber == programNumber)
			break;
	}
	program = m_programs.Get(index);
	if (program == 0)
		return false;
	changed = m_programNumber != programNumber;
	m_programNumber = programNumber;
	if (changed && program->pmtPid != 0) {
		BeTsdecProgramMessage report;

		report.m_request.programNumber = programNumber;
		report.m_request.pid = program->pmtPid;
		if (m_demux != 0)
			m_demux->Dispatch(&report);
	}
	return true;
}

int BeTsEngine::GetProgramPmtPid()
{
	BeTsEngineProgram *program;
	int index;

	if (!m_opened)
		return 0;
	for (index = 0;; index++) {
		if (index >= m_programs.Count())
			return 0;
		if (m_programs.Get(index) != 0 && m_programs.Get(index)->programNumber == m_programNumber)
			break;
	}
	program = m_programs.Get(index);
	if (program == 0)
		return 0;
	return program->pmtPid;
}

/* Empty in Sony's release build, which calls it nowhere; the name is ours. */
void BeTsEngine::DumpPrograms()
{
}

BeObject *BeTsEngine::FindComponent(int kind, int index, BePropertySet *properties)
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

int BeTsEngine::CountVideoStreams(int programNumber)
{
	if (!m_opened)
		return 0;
	BeTsdecStreamCountMessage<BE_MESSAGE_TSDEC_COUNT_VIDEO> query;

	query.m_request.programNumber = programNumber;
	query.m_request.count = 0;
	if (m_demux != 0)
		m_demux->Dispatch(&query);
	return query.m_request.count;
}

int BeTsEngine::CountAudioStreams(int programNumber)
{
	if (!m_opened)
		return 0;
	BeTsdecStreamCountMessage<BE_MESSAGE_TSDEC_COUNT_AUDIO> query;

	query.m_request.programNumber = programNumber;
	query.m_request.count = 0;
	if (m_demux != 0)
		m_demux->Dispatch(&query);
	return query.m_request.count;
}

int BeTsEngine::GetVideoPids(int programNumber, BeTsdecStreamId *pids, int max)
{
	if (!m_opened)
		return 0;
	BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_VIDEO_PIDS, BeTsdecStreamId> query;

	query.m_request.programNumber = programNumber;
	query.m_request.list = pids;
	query.m_request.max = max;
	query.m_request.count = 0;
	if (m_demux != 0)
		m_demux->Dispatch(&query);
	return query.m_request.count;
}

int BeTsEngine::GetAudioPids(int programNumber, BeTsdecStreamId *pids, int max)
{
	if (!m_opened)
		return 0;
	BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_AUDIO_PIDS, BeTsdecStreamId> query;

	query.m_request.programNumber = programNumber;
	query.m_request.list = pids;
	query.m_request.max = max;
	query.m_request.count = 0;
	if (m_demux != 0)
		m_demux->Dispatch(&query);
	return query.m_request.count;
}

int BeTsEngine::GetVideoStreams(int programNumber, BeTsdecStream *streams, int max)
{
	if (!m_opened)
		return 0;
	BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_VIDEO_STREAMS, BeTsdecStream> query;

	query.m_request.programNumber = programNumber;
	query.m_request.list = streams;
	query.m_request.max = max;
	query.m_request.count = 0;
	if (m_demux != 0)
		m_demux->Dispatch(&query);
	return query.m_request.count;
}

int BeTsEngine::GetAudioStreams(int programNumber, BeTsdecStream *streams, int max)
{
	if (!m_opened)
		return 0;
	BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_AUDIO_STREAMS, BeTsdecStream> query;

	query.m_request.programNumber = programNumber;
	query.m_request.list = streams;
	query.m_request.max = max;
	query.m_request.count = 0;
	if (m_demux != 0)
		m_demux->Dispatch(&query);
	return query.m_request.count;
}

bool BeTsEngine::QueueSequenceMark()
{
	int number;

	if (m_demux == 0 || m_stream == 0 || m_markPending || !m_marks.Add(0, &number))
		return false;
	m_markPending = true;
	return true;
}

bool BeTsEngine::QueueSequenceMark(int *number, BeSequenceMarkSource *source)
{
	if (m_demux == 0 || m_stream == 0 || m_markPending || !m_marks.Add(source, number))
		return false;
	m_markPending = true;
	return true;
}

/*
 * Rebuilds the decoding graph from the demultiplexer on: drops every component after it and asks
 * the PMT again. The library calls it nowhere; the name is ours.
 */
bool BeTsEngine::RestartStreams()
{
	int state;
	int index;

	beOsMutexLock(m_stateMutex);
	state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	beOsMutexUnlock(m_stateMutex);
	if (!m_opened || !m_discarded || state == 0)
		return false;
	{
		BeIdMessage<BE_MESSAGE_PAUSE> pause;

		if (!m_source->Dispatch(&pause))
			return false;
	}
	if (m_videoFrame != 0) {
		delete m_videoFrame;
		m_videoFrame = 0;
	}
	if (m_audioFrame != 0) {
		delete m_audioFrame;
		m_audioFrame = 0;
	}
	m_videoPort = 0;
	m_audioPort = 0;
	DropComponent(&m_avsync);
	DropComponent(&m_aframebuf);
	DropComponent(&m_vframebuf);
	DropComponent(&m_audioDecoder);
	DropComponent(&m_videoDecoder);
	DropComponent(&m_captionDecoder);
	for (index = 0; index < 2; index++)
		DropComponent(&m_aubuf[index]);
	m_discarded = false;
	m_programNumber = BE_TS_ENGINE_NO_PROGRAM;
	m_audioTrack = 0;
	m_requestedAudioPid = 0;
	m_videoTrack = 0;
	{
		BeIdMessage<BE_MESSAGE_RESUME> resume;

		if (!m_source->Dispatch(&resume))
			return false;
	}
	return true;
}

/*
 * Switches the played program to the audio stream on PID pid: stops the source, seeks it back to
 * the video clock, drops the decoders behind the demultiplexer and asks the PMT again, where
 * SelectStreams takes the requested stream.
 */
bool BeTsEngine::SetAudioTrack(int pid)
{
	BeTsEngineProgram *program;
	int index;

	if (!m_opened || m_audioTrack == 0 || pid == m_audioTrack)
		return false;
	for (index = 0;; index++) {
		if (index >= m_programs.Count())
			return false;
		if (m_programs.Get(index) != 0 && m_programs.Get(index)->programNumber == m_programNumber)
			break;
	}
	program = m_programs.Get(index);
	if (program == 0)
		return false;
	m_requestedAudioPid = pid;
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
	m_videoPort = 0;
	m_audioPort = 0;
	if (m_avsync != 0)
		m_avsync->Flush();
	DropComponent(&m_aframebuf);
	DropComponent(&m_vframebuf);
	DropComponent(&m_audioDecoder);
	DropComponent(&m_videoDecoder);
	DropComponent(&m_captionDecoder);
	for (index = 0; index < 2; index++)
		DropComponent(&m_aubuf[index]);
	{
		BeTsdecProgramMessage report;

		report.m_request.programNumber = program->programNumber;
		report.m_request.pid = program->pmtPid;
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

/* Sets the allocator of the demultiplexer's tables; all three functions or nothing. */
void BeTsEngine::SetAllocator(BeAllocFunc allocFunc, BeMemalignFunc memalignFunc,
	BeFreeFunc freeFunc)
{
	if (allocFunc != 0 && memalignFunc != 0 && freeFunc != 0)
		BeTsDemuxer::SetAllocator(allocFunc, memalignFunc, freeFunc);
}

/* Maps a PMT stream type to an AV stream type in the demultiplexer. */
bool BeTsEngine::SetStreamTypeMap(uint8_t streamType, int avStreamType)
{
	BeTsDemuxer *demuxer;

	if (m_demux == 0)
		return false;
	demuxer = static_cast<BeTsdec *>(m_demux)->m_demuxer;
	if (demuxer == 0)
		return false;
	return demuxer->SetStreamTypeMap(streamType, avStreamType);
}

/* The AV stream type the demultiplexer maps a PMT stream type to, -1 without one. */
bool BeTsEngine::GetStreamTypeMap(uint8_t streamType, int *avStreamType)
{
	BeTsDemuxer *demuxer;

	*avStreamType = -1;
	if (m_demux == 0)
		return false;
	demuxer = static_cast<BeTsdec *>(m_demux)->m_demuxer;
	if (demuxer == 0)
		return false;
	*avStreamType = demuxer->GetStreamTypeMap(streamType);
	return true;
}

/* Drops a component of the graph: closes it and deletes it from the component list. */
inline void BeTsEngine::DropComponent(BeAvComponent **slot)
{
	if (*slot != 0) {
		(*slot)->Close();
		m_components.Remove(*slot, true);
		*slot = 0;
	}
}

/* Makes the component the port of event asks for; false, after telling the observer, if not. */
inline bool BeTsEngine::MakeComponent(BeAvComponent **slot, BeComponentFactory *factory,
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
inline bool BeTsEngine::PlugComponent(BeAvComponent **slot, BeComponentFactory *factory,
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

/*
 * Another input port of an AU buffer the stream already feeds: port 0 of kind 0, elementary
 * stream data, data cap 0.
 */
inline BePortBase *BeTsEngine::GetAubufPort(BeAvComponent *aubuf)
{
	BePortBase *input = 0;
	BePropertySet *properties;
	BeProperty *property;
	BeMportNoProperty *number;

	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		if (!properties->Init())
			break;
		property = new BeMportKindProperty;
		if (property == 0)
			break;
		if (static_cast<BeMportKindProperty *>(property)->Set(0) && properties->Add(property)) {
			property = new BeAvDataIdProperty;
			if (property == 0)
				break;
			if (static_cast<BeAvDataIdProperty *>(property)->Set(BE_AVDATAID_ESSTREAM) &&
			    properties->Add(property)) {
				property = new BeMportDataCapProperty;
				if (property == 0)
					break;
				if (static_cast<BeMportDataCapProperty *>(property)->Set(0) &&
				    properties->Add(property)) {
					number = new BeMportNoProperty;
					if (number != 0 && number->Set(0) && properties->Add(number))
						input = aubuf->GetPort(properties);
					break;
				}
			}
		}
		delete property;
	} while (0);
	delete properties;
	return input;
}

bool BeTsEngine::ConnectPort(BeAvComponent *sender, BePortEvent *event)
{
	BeComponentFactory *factory;

	if (event == 0)
		return false;
	factory = 0;
	if (g_beComponentFactoryRegistry != 0)
		factory = g_beComponentFactoryRegistry->Find(event->m_data.descKind);
	switch (event->m_data.descKind) {
	case BE_KIND_AVCDEC:
		if (m_videoDecoder == 0 && !MakeComponent(&m_videoDecoder, factory, beFactoryCreateAvcdec,
		    sender, event, BE_STREAM_KIND_AVC))
			return false;
		return PlugComponent(&m_videoDecoder, factory, beFactoryCreateAvcdecPort, sender, event);
	case BE_KIND_M2VDEC:
		if (m_videoDecoder == 0 && !MakeComponent(&m_videoDecoder, factory, beFactoryCreateM2vdec,
		    sender, event, BE_STREAM_KIND_MPEG2_VIDEO))
			return false;
		return PlugComponent(&m_videoDecoder, factory, beFactoryCreateM2vdecPort, sender, event);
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
	case BE_KIND_AUBUF: {
		int streamKind = event->m_data.port->GetProperties()->Find(
			"tsdec-outport-streamkind")->GetValue(0)->value.int32Value;
		bool video = beStreamKindIsSource(streamKind);
		BeAvComponent **slot = &m_aubuf[video];
		bool created = false;
		BePortBase *input;

		if (*slot == 0) {
			if (!MakeComponent(slot, factory, beFactoryCreateAubuf, sender, event, -1))
				return false;
			created = true;
		}
		if (factory != 0)
			input = factory->createPort(*slot, sender, event, this, this, 0);
		else
			input = beFactoryCreateAubufPort(*slot, sender, event, this, this, 0);
		if (input != 0) {
			if (BePortBase::Connect(event->m_data.port, input)) {
				if (video)
					m_videoTrackId = streamKind;
				else
					m_audioTrackId = streamKind;
				return true;
			}
			beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
				event->m_data.descKind, BE_AVP_PLUG_NOT_CONNECTED);
		} else if (*slot != 0 && ((video && streamKind == m_videoTrackId) ||
		    (!video && m_audioTrackId == streamKind))) {
			/* the stream feeds the buffer already: take another of its input ports */
			input = GetAubufPort(*slot);
			if (input != 0) {
				if (BePortBase::Connect(event->m_data.port, input)) {
					if (video)
						m_videoTrackId = streamKind;
					else
						m_audioTrackId = streamKind;
					return true;
				}
				beAvpNotifyPlugMportFail(this, m_params.observer,
					sender != 0 ? sender->m_kind : 0, event->m_data.descKind,
					BE_AVP_PLUG_NOT_CONNECTED);
			}
			beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
				event->m_data.descKind, BE_AVP_PLUG_NO_PORT);
		} else {
			beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
				event->m_data.descKind, BE_AVP_PLUG_NO_PORT);
		}
		if (*slot != 0) {
			(*slot)->Close();
			if (created) {
				m_components.Remove(*slot, true);
				*slot = 0;
			}
		}
		return false;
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
		if (m_captionDecoder == 0 && !MakeComponent(&m_captionDecoder, factory,
		    beFactoryCreateClosedCaption, sender, event, BE_TS_ENGINE_CAPTION_KIND))
			return false;
		return PlugComponent(&m_captionDecoder, factory, beFactoryCreateClosedCaptionPort, sender,
			event);
	default:
		break;
	}
	return false;
}

void BeTsEngine::SelectStreams(BeTsdecPmtData *data)
{
	BeTsStreamSelector *selector;
	BeTsdecStream *streams;
	BeTsdecStream *stream;
	int videoPid;
	int audioPid;
	bool noVideo;
	int count;
	int found;
	int index;
	int i;

	if (data == 0 || data->streams.Count() == 0)
		return;
	noVideo = true;
	selector = 0;
	if (m_params.listener != 0 && m_params.listener->GetStreamSelector() != 0)
		selector = m_params.listener->GetStreamSelector();
	beOsMutexLock(m_mutex);
	audioPid = 0;
	videoPid = 0;
	if (m_programNumber == data->programNumber) {
		if (!m_tracksChosen && selector != 0) {
			m_tracksChosen = true;
			found = 0;
			{
				BeTsdecStreamCountMessage<BE_MESSAGE_TSDEC_COUNT_VIDEO> query;

				count = 0;
				query.m_request.programNumber = m_programNumber;
				if (m_demux != 0 && m_demux->Dispatch(&query))
					count = query.m_request.count;
			}
			if (count > 0) {
				streams = new BeTsdecStream[count];
				if (streams != 0) {
					for (index = 0; index < count; index++) {
						streams[index].chosen = false;
						streams[index].enabled = false;
					}
					{
						BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_VIDEO_STREAMS,
							BeTsdecStream> query;

						query.m_request.programNumber = m_programNumber;
						query.m_request.list = streams;
						query.m_request.max = count;
						if (m_demux != 0 && m_demux->Dispatch(&query))
							found = query.m_request.count;
					}
					if (found > 0) {
						index = selector->SelectStream(true, streams, found);
						if (index >= 0 && index < found) {
							for (i = 0; i < data->streams.Count(); i++) {
								stream = data->streams.Get(i);
								if (stream == 0 ||
								    !beStreamKindIsSource(stream->avStreamType))
									continue;
								if (stream->pid == streams[index].pid &&
								    streams[index].enabled && streams[index].chosen) {
									stream->enabled = true;
									videoPid = stream->pid;
									noVideo = false;
								} else {
									stream->enabled = false;
								}
							}
						}
					}
					delete[] streams;
				}
			}
			{
				BeTsdecStreamCountMessage<BE_MESSAGE_TSDEC_COUNT_AUDIO> query;

				count = 0;
				query.m_request.programNumber = m_programNumber;
				if (m_demux != 0 && m_demux->Dispatch(&query))
					count = query.m_request.count;
			}
			if (count > 0) {
				streams = new BeTsdecStream[count];
				if (streams != 0) {
					for (index = 0; index < count; index++) {
						streams[index].chosen = false;
						streams[index].enabled = false;
					}
					{
						BeTsdecStreamListMessage<BE_MESSAGE_TSDEC_GET_AUDIO_STREAMS,
							BeTsdecStream> query;

						query.m_request.programNumber = m_programNumber;
						query.m_request.list = streams;
						query.m_request.max = count;
						if (m_demux != 0 && m_demux->Dispatch(&query))
							found = query.m_request.count;
					}
					if (found > 0) {
						index = selector->SelectStream(false, streams, found);
						if (index >= 0 && index < found) {
							for (i = 0; i < data->streams.Count(); i++) {
								stream = data->streams.Get(i);
								if (stream == 0 ||
								    !beStreamKindIsDemux(stream->avStreamType))
									continue;
								if (stream->pid == streams[index].pid &&
								    streams[index].enabled && streams[index].chosen) {
									audioPid = stream->pid;
									stream->enabled = m_audioEnabled;
								} else {
									stream->enabled = false;
								}
							}
						}
					}
					delete[] streams;
				}
			}
		} else {
			m_tracksChosen = true;
			if (m_programNumber == data->programNumber) {
				for (i = data->streams.Count() - 1; i >= 0; i--) {
					stream = data->streams.Get(i);
					if (beStreamKindIsSource(stream->avStreamType)) {
						stream->enabled = true;
						videoPid = stream->pid;
						noVideo = false;
					} else if (beStreamKindIsDemux(stream->avStreamType)) {
						if (audioPid != 0 && m_requestedAudioPid != stream->pid) {
							stream->enabled = false;
						} else {
							audioPid = stream->pid;
							m_requestedAudioPid = 0;
							stream->enabled = m_audioEnabled;
						}
					} else {
						stream->enabled = false;
					}
				}
			}
		}
	}
	beOsMutexUnlock(m_mutex);
	m_noVideo = noVideo;
	m_videoTrack = videoPid;
	m_audioTrack = audioPid;
	if (audioPid == 0)
		m_audioEnabled = false;
}

bool BeTsEngine::OnEvent(BeObject *sender, BeEvent *event)
{
	BeComponentFactory *factory;
	SceUInt32 id = 0;
	bool result = false;

	if (event != 0)
		id = event->m_id;
	switch (id) {
	case BE_EVENT_PORT_TO_CONNECT:
		ConnectPort(static_cast<BeAvComponent *>(sender), static_cast<BePortEvent *>(event));
		return true;
	case BE_EVENT_TSDEC_PAT_PARSED: {
		BeTsdecPatData *data = &static_cast<BeTsdecPatEvent *>(event)->m_data;
		BeTsdecProgram *program;
		BeTsEngineProgram *entry;
		int *numbers;
		int count;
		int index;
		bool lost;

		count = data->programs.Count();
		if (count == 0)
			return true;
		numbers = (int *)beMalloc(count * sizeof(int));
		if (numbers == 0)
			return true;
		lost = m_programNumber != BE_TS_ENGINE_NO_PROGRAM;
		m_programs.Empty();
		for (index = 0; index < count; index++) {
			program = data->programs.Get(index);
			numbers[index] = program->programNumber;
			if (numbers[index] == m_programNumber)
				lost = false;
			entry = (BeTsEngineProgram *)beMalloc(sizeof(BeTsEngineProgram));
			if (entry != 0) {
				entry->programNumber = program->programNumber;
				entry->pmtPid = program->pid;
				m_programs.Add(entry);
			}
		}
		if (m_params.listener != 0) {
			if (lost)
				m_params.listener->OnProgramLost(this, m_programNumber);
			m_params.listener->OnPatParsed(this, count, numbers);
		}
		beFree(numbers);
		return true;
	}
	case BE_EVENT_TSDEC_PMT_PARSED:
		SelectStreams(&static_cast<BeTsdecPmtEvent *>(event)->m_data);
		return true;
	case BE_EVENT_TSDEC_CHK_STRTYPE:
		if (m_params.listener != 0) {
			BeTsdecStreamTypeData *data = &static_cast<BeTsdecStreamTypeEvent *>(event)->m_data;

			m_params.listener->CheckStreamType(data->streamType, &data->avStreamType);
		}
		return true;
	case BE_EVENT_TSDEC_CHK_STRTYP_EX:
		if (m_params.listener != 0) {
			BeTsdecStreamTypeExData *data =
				&static_cast<BeTsdecStreamTypeExEvent *>(event)->m_data;

			m_params.listener->CheckStreamTypeEx(data->streamType, &data->avStreamType,
				data->pid, data->descriptors, data->descriptorLength);
		}
		return true;
	case BE_EVENT_AVSYNC_READY_OUT: {
		int streamKind;

		factory = 0;
		if (g_beComponentFactoryRegistry != 0 && m_avsync != 0)
			factory = g_beComponentFactoryRegistry->Find(m_avsync->m_kind);
		streamKind = static_cast<BeAvsyncReadyEvent *>(event)->m_data.streamKind;
		if (beStreamKindIsSource(streamKind)) {
			if (factory != 0)
				m_videoPort = factory->createPort(m_avsync, static_cast<BeAvComponent *>(sender),
					static_cast<BePortEvent *>(event), this, this, 1);
			else
				m_videoPort = beFactoryCreateAvsyncPort(m_avsync, static_cast<BeAvComponent *>(sender),
					static_cast<BePortEvent *>(event), this, this, 1);
		} else if (beStreamKindIsDemux(streamKind)) {
			if (factory != 0)
				m_audioPort = factory->createPort(m_avsync, static_cast<BeAvComponent *>(sender),
					static_cast<BePortEvent *>(event), this, this, 1);
			else
				m_audioPort = beFactoryCreateAvsyncPort(m_avsync, static_cast<BeAvComponent *>(sender),
					static_cast<BePortEvent *>(event), this, this, 1);
			if (m_noVideo) {
				m_firstFrameShown = true;
				if ((m_state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0)
					Resume();
			}
		}
		return true;
	}
	case BE_EVENT_LASTFRAME_DECODED:
		if (!m_lastFrameDecoded)
			m_lastFrameDecoded = true;
		return true;
	case BE_EVENT_CC_DATA_READY:
		if (m_params.listener != 0) {
			BeCcData *data = &static_cast<BeCcDataEvent *>(event)->m_ccData;

			m_params.listener->OnCaptionData(data->m_id, data->m_size, data->m_data);
		}
		return result;
	case BE_EVENT_PROBE_CMD:
		return true;
	default:
		return result;
	}
}

bool BeTsEngine::GetRingbufInfo(BeComponentInfo *info)
{
	if (m_ringbuf == 0)
		return false;
	return m_ringbuf->GetInfo(info);
}

bool BeTsEngine::GetDemuxInfo(BeComponentInfo *info)
{
	if (m_demux == 0)
		return false;
	return m_demux->GetInfo(info);
}

bool BeTsEngine::GetAubufInfo(int index, BeComponentInfo *info)
{
	if (index < 0 || index >= 2)
		return false;
	if (m_aubuf[index] != 0)
		return m_aubuf[index]->GetInfo(info);
	return false;
}

bool BeTsEngine::GetVframebufInfo(BeComponentInfo *info)
{
	if (m_vframebuf == 0)
		return false;
	return m_vframebuf->GetInfo(info);
}

bool BeTsEngine::GetAframebufInfo(BeComponentInfo *info)
{
	if (m_aframebuf == 0)
		return false;
	return m_aframebuf->GetInfo(info);
}

int BeTsEngine::GetFrameBufferSize()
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

bool BeTsEngine::GetComponentParam(const char *name, BeAvComponent *component, BePortEvent *event,
	BePropertyValue *value)
{
	switch (event->m_data.descKind) {
	case BE_KIND_AVCDEC:
		if (g_beClibStrcmp(name, "avc-refframes") == 0) {
			int refFrames = m_refFrames;

			if (refFrames == -1) {
				int macroblocks = ((SceUInt32)(m_width + 15) >> 4) *
					((SceUInt32)(m_height + 15) >> 4);

				refFrames = BE_TS_ENGINE_REF_FRAMES_UNSIZED;
				if (macroblocks != 0) {
					refFrames = BE_TS_ENGINE_DPB_MACROBLOCKS / macroblocks;
					if (refFrames >= BE_TS_ENGINE_REF_FRAMES_MAX)
						refFrames = BE_TS_ENGINE_REF_FRAMES_MAX;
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
			value->value.uint32Value = bePlayerEngineMaxFrameRate(m_params.maxFrameRate);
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
			value->value.uint32Value = m_params.maxWidth;
			if (m_params.maxDecodeWidth > 0 && m_params.maxFrameRate > 0 &&
			    m_params.maxDecodeHeight > 0)
				value->value.uint32Value = m_params.maxDecodeWidth;
			return true;
		}
		if (g_beClibStrcmp(name, "m2v-max-height") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = m_params.maxHeight;
			if (m_params.maxDecodeWidth > 0 && m_params.maxFrameRate > 0 &&
			    m_params.maxDecodeHeight > 0)
				value->value.uint32Value = m_params.maxDecodeHeight;
			return true;
		}
		if (g_beClibStrcmp(name, "vdec-max-frate") == 0 && m_params.maxDecodeWidth > 0 &&
		    m_params.maxFrameRate > 0 && m_params.maxDecodeHeight > 0) {
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = bePlayerEngineMaxFrameRate(m_params.maxFrameRate);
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
			value->value.uint8Value = false;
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
			value->value.uint32Value = BE_TS_ENGINE_MP3_VERSION;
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
				"tsdec-outport-streamkind");

			if (property == 0 || property->GetValue(0) == 0)
				return false;
			value->type = BE_PROPERTY_TYPE_INT32;
			value->value.int32Value = property->GetValue(0)->value.int32Value;
			return true;
		}
		if (g_beClibStrcmp(name, "aubuf") == 0) {
			value->type = BE_PROPERTY_TYPE_UINT64;
			value->value.uint64Value = BE_TS_ENGINE_AUBUF_TAG;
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

bool BeTsEngine::GetParam(const char *name, BeAvComponent *component, BeEvent *event,
	BePropertyValue *value)
{
	bool result = false;

	if (m_params.paramProvider != 0) {
		result = m_params.paramProvider->GetParam(name, component, event, value);
		if (result)
			return result;
	}
	if (component != 0 || event != 0) {
		if (component != 0 && event != 0 && event->m_id == BE_EVENT_PORT_TO_CONNECT)
			return GetComponentParam(name, component, static_cast<BePortEvent *>(event), value);
		return result;
	}
	if (g_beClibStrcmp("istreamurl", name) == 0) {
		if (m_url != 0) {
			value->type = BE_PROPERTY_TYPE_STRING;
			value->value.string = const_cast<char *>(m_url);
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
		value->type = BE_PROPERTY_TYPE_BINARY;
		value->value.binary.size = sizeof(m_params);
		value->value.binary.data = &m_params;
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
		value->value.int32Value = -1;
		return true;
	}
	if (g_beClibStrcmp("ringbuf-temppurl", name) == 0) {
	}
	if (g_beClibStrcmp("tsdecopt", name) == 0) {
		m_tsdecOption.userData = this;
		m_tsdecOption.extraHeaderSize = m_params.extraHeaderSize;
		m_tsdecOption.extraHeaderBeforeSync = m_params.extraHeaderBeforeSync;
		m_tsdecOption.streamInfo = m_params.streamInfo;
		value->type = BE_PROPERTY_TYPE_BINARY;
		value->value.binary.size = sizeof(m_tsdecOption);
		value->value.binary.data = &m_tsdecOption;
		return true;
	}
	return result;
}

void BeTsEngine::OnSuspend()
{
}

void BeTsEngine::OnResume()
{
}

void BeTsEngine::DeleteProgram(BeTsEngineProgram *program)
{
	if (program != 0)
		beFree(program);
}

bool BeTsEngine::SendSequenceMark()
{
	BeSequenceMarkMessage mark;
	bool result = true;
	int index;

	for (index = 0; index < 2; index++) {
		if (m_aubuf[index] != 0 && !m_aubuf[index]->Dispatch(&mark))
			result = false;
	}
	return result;
}
