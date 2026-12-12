/*
 * BECore's access-unit engine (see be_au_engine.h).
 */
#include <avcdec.h>
#include "be_au_engine.h"
#include "be_adec.h"
#include "be_avsync.h"
#include "be_avstream_desc.h"
#include "be_component_desc.h"
#include "be_istreamsrc.h"
#include "be_kind.h"
#include "be_mem.h"
#include "be_message.h"
#include "be_param.h"
#include "be_stream_kind.h"
#include "be_vframebuf_property.h"
#include "be_vdec.h"

BeAuEngine::BeAuEngine()
	: m_stream(0), m_videoTrack(0), m_audioTrack(0), m_state(0), m_width(0), m_height(0),
	  m_refFrames(BE_AU_ENGINE_REF_FRAMES), m_opened(false), m_started(false), m_audioEnabled(false),
	  m_closeStream(true), m_muted(false), m_discarded(false), m_noVideo(false), m_sbr(false),
	  m_videoTime(0)
{
	m_stateMutex = beOsMutexCreate();
	m_mutex = beOsMutexCreate();
	m_auman = 0;
	m_avsync = 0;
	m_source = 0;
	m_sourcePort = 0;
	ClearAudioTimes();
	m_components.Init(5, DeleteComponent);
	m_tracks.Init(5, FreeTrack);
	m_seeking = false;
	m_firstFrameShown = false;
	m_url = 0;
	m_openedStream = 0;
}

void BeAuEngine::Reset()
{
	BeAuEngineTrack *track;
	int index;

	beOsMutexLock(m_mutex);
	if (m_videoTrack != 0)
		m_videoTrack->port = 0;
	if (m_audioTrack != 0)
		m_audioTrack->port = 0;
	m_sourcePort = 0;
	if (m_avsync != 0) {
		m_avsync->Close();
		m_avsync = 0;
	}
	if (m_videoTrack != 0 && m_videoTrack->frame != 0) {
		delete m_videoTrack->frame;
		m_videoTrack->frame = 0;
	}
	if (m_audioTrack != 0 && m_audioTrack->frame != 0) {
		delete m_audioTrack->frame;
		m_audioTrack->frame = 0;
	}
	for (index = 0; index < m_tracks.Count(); index++) {
		track = m_tracks.Get(index);
		if (track == 0)
			continue;
		if (track->frame != 0) {
			delete track->frame;
			track->frame = 0;
		}
		track->port = 0;
		if (track->framebuf != 0) {
			track->framebuf->Close();
			track->framebuf = 0;
		}
		if (track->decoder != 0) {
			track->decoder->Close();
			track->decoder = 0;
		}
		if (track->aubuf != 0) {
			track->aubuf->Close();
			track->aubuf = 0;
		}
	}
	m_tracks.Empty();
	if (m_auman != 0) {
		m_auman->Close();
		m_auman = 0;
	}
	if (m_source != 0) {
		m_source->Close();
		m_source = 0;
	}
	m_components.Empty();
	m_discarded = false;
	m_videoTrack = 0;
	m_audioTrack = 0;
	beOsMutexUnlock(m_mutex);
}

bool BeAuEngine::Close()
{
	beOsMutexLock(m_mutex);
	if (m_source != 0) {
		BeIdMessage<BE_COMMAND_PAUSE> pause;

		m_source->Dispatch(&pause);
	}
	Reset();
	SetState(0);
	NotifyState();
	m_started = false;
	m_opened = false;
	m_firstFrameShown = false;
	m_videoTime = 0;
	ClearAudioTimes();
	m_noVideo = false;
	beOsMutexUnlock(m_mutex);
	return false;
}

BeAuEngine::~BeAuEngine()
{
	if (m_started)
		Close();
	m_tracks.Term(true);
	m_components.Term(true);
	m_stream = 0;
	beOsMutexDelete(m_stateMutex);
	beOsMutexDelete(m_mutex);
}

bool BeAuEngine::Open(const char *url, const BePlayerEngineParam *param)
{
	BeComponentFactoryRegistry *registry;
	BeComponentFactory *sourceFactory;
	BeComponentFactory *factory;
	BeStream *stream;
	BePortBase *input;

	if (m_started)
		Close();
	if (param == 0 || param->type != BE_PLAYER_ENGINE_TYPE_AU)
		return false;
	m_width = param->maxWidth;
	m_height = param->maxHeight;
	SetState(0);
	Reset();
	m_url = url;
	m_openedStream = 0;
	m_params = *static_cast<const BeAuEngineParam *>(param);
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
	if ((stream->GetOpenMode() & BE_STREAM_RANDOM_ACCESS) == 0) {
		Reset();
		return false;
	}
	if ((stream->GetOpenMode() & BE_STREAM_AU_SOURCE) == 0) {
		Reset();
		return false;
	}
	m_stream = stream;
	if (sourceFactory != 0)
		m_sourcePort = sourceFactory->createPort(m_source, 0, 0, this, this, 1);
	else
		m_sourcePort = beFactoryCreateIstreamsrcPort(m_source, 0, 0, this, this, 1);
	if (m_sourcePort == 0) {
		Reset();
		return false;
	}
	factory = 0;
	if (registry != 0)
		factory = registry->Find(BE_KIND_AUMAN);
	if (factory != 0)
		m_auman = factory->create(0, 0, this, this);
	else
		m_auman = beFactoryCreateAuman(0, 0, this, this);
	if (m_auman == 0) {
		Reset();
		return false;
	}
	m_components.Add(m_auman);
	if (factory != 0)
		input = factory->createPort(m_auman, 0, 0, this, this, 0);
	else
		input = beFactoryCreateAumanPort(m_auman, 0, 0, this, this, 0);
	if (input == 0) {
		Reset();
		return false;
	}
	if (!BePortBase::Connect(m_sourcePort, input)) {
		Reset();
		return false;
	}
	m_audioEnabled = param->audioEnabled;
	m_videoTrack = 0;
	m_audioTrack = 0;
	m_muted = false;
	m_closeStream = true;
	m_opened = true;
	if (m_params.listener != 0)
		m_refFrames = m_params.listener->GetRefFrames();
	else
		m_refFrames = -1;
	g_beClibMemset(&m_lastVideo, 0, sizeof(m_lastVideo));
	return true;
}

bool BeAuEngine::Open(BeStream *stream, bool closeStream, const BePlayerEngineParam *param)
{
	BeComponentFactoryRegistry *registry;
	BeComponentFactory *sourceFactory;
	BeComponentFactory *factory;
	BePortBase *input;

	if (m_started)
		Close();
	if (param == 0 || param->type != BE_PLAYER_ENGINE_TYPE_AU)
		return false;
	m_width = param->maxWidth;
	m_height = param->maxHeight;
	if (stream == 0 || (stream->GetOpenMode() & BE_STREAM_READ) == 0 ||
	    (stream->GetOpenMode() & BE_STREAM_RANDOM_ACCESS) == 0 ||
	    (stream->GetOpenMode() & BE_STREAM_AU_SOURCE) == 0 || !stream->IsAvailable())
		return false;
	SetState(0);
	Reset();
	m_url = 0;
	m_openedStream = stream;
	m_params = *static_cast<const BeAuEngineParam *>(param);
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
	if ((stream->GetCapabilities() & BE_STREAM_AU_SOURCE) == 0) {
		Reset();
		return false;
	}
	m_stream = stream;
	if (sourceFactory != 0)
		m_sourcePort = sourceFactory->createPort(m_source, 0, 0, this, this, 1);
	else
		m_sourcePort = beFactoryCreateIstreamsrcPort(m_source, 0, 0, this, this, 1);
	if (m_sourcePort == 0) {
		Reset();
		return false;
	}
	factory = 0;
	if (registry != 0)
		factory = registry->Find(BE_KIND_AUMAN);
	if (factory != 0)
		m_auman = factory->create(0, 0, this, this);
	else
		m_auman = beFactoryCreateAuman(0, 0, this, this);
	if (m_auman == 0) {
		Reset();
		return false;
	}
	m_components.Add(m_auman);
	if (factory != 0)
		input = factory->createPort(m_auman, 0, 0, this, this, 0);
	else
		input = beFactoryCreateAumanPort(m_auman, 0, 0, this, this, 0);
	if (input == 0) {
		Reset();
		return false;
	}
	if (!BePortBase::Connect(m_sourcePort, input)) {
		Reset();
		return false;
	}
	m_audioEnabled = param->audioEnabled;
	m_videoTrack = 0;
	m_audioTrack = 0;
	m_closeStream = closeStream;
	m_muted = false;
	m_opened = true;
	if (m_params.listener != 0)
		m_refFrames = m_params.listener->GetRefFrames();
	else
		m_refFrames = -1;
	g_beClibMemset(&m_lastVideo, 0, sizeof(m_lastVideo));
	return true;
}

bool BeAuEngine::Start()
{
	if (m_started || (m_params.audioEnabled && !m_params.audioOutput))
		return false;
	m_muted = false;
	m_started = true;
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
	{
		BeIdMessage<BE_COMMAND_PREPARE> prepare;

		if (!m_source->Dispatch(&prepare)) {
			beOsMutexUnlock(m_stateMutex);
			return false;
		}
	}
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	m_videoTime = 0;
	ClearAudioTimes();
	return true;
}

bool BeAuEngine::Pause()
{
	BeStream *stream;
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	if (!m_started || state == BE_PLAYER_ENGINE_STATE_PAUSED || state == 0) {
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

bool BeAuEngine::Resume()
{
	BeStream *stream;

	beOsMutexLock(m_stateMutex);
	if (!m_started || (m_state & BE_PLAYER_ENGINE_STATE_MASK) == 0) {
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
	    stream->GetLiveControl() != 0 && m_stream->GetLiveControl() != 0)
		m_stream->GetLiveControl()->PausePlayer();
	m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PLAYING;
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	return true;
}

bool BeAuEngine::Stop()
{
	bool ended;
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	if (!m_started || state == BE_PLAYER_ENGINE_STATE_STOPPED || state == 0) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	ended = (m_state & BE_PLAYER_ENGINE_STATE_ENDED) != 0;
	if (m_stream != 0 && m_stream->GetLiveControl() != 0)
		m_stream->GetLiveControl()->PausePlayer();
	state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_STOPPED;
	m_state = state;
	if (ended)
		m_state = state | BE_PLAYER_ENGINE_STATE_ENDED;
	beOsMutexUnlock(m_stateMutex);
	NotifyState();
	return true;
}

bool BeAuEngine::SetMute(int track, bool mute)
{
	if (!m_started)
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

bool BeAuEngine::SetPlaySpeed(int speed, int position)
{
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	beOsMutexUnlock(m_stateMutex);
	if (!m_started || !m_discarded || state == 0)
		return false;
	if (m_videoTrack == 0 || m_audioTrack == 0)
		return false;
	if (m_auman == 0)
		return false;
	if (position == -1 && speed == GetPlaySpeed())
		return true;
	if (position == -1)
		position = GetPosition() / 1000;
	if (position >= GetDuration() || position < 0 || m_source == 0)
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
	m_videoTime = (SceInt64)position * 1000;
	beOsMutexLock(m_stateMutex);
	ClearAudioTimes();
	m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PAUSED;
	m_state &= ~BE_PLAYER_ENGINE_STATE_ENDED;
	beOsMutexUnlock(m_stateMutex);
	return true;
}

int BeAuEngine::GetPlaySpeed()
{
	if (m_avsync != 0)
		return static_cast<BeAvsync *>(m_avsync)->m_speed;
	return BE_PLAYER_ENGINE_SPEED_NORMAL;
}

bool BeAuEngine::SeekSeconds(int seconds)
{
	return SetPlaySpeed(GetPlaySpeed(), seconds * 1000);
}

bool BeAuEngine::SeekStopped(int position)
{
	bool result = true;

	if (position < 0 || (result = SetPlaySpeed(GetPlaySpeed(), position)) != false) {
		m_discarded = false;
		m_seeking = true;
		m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PLAYING;
	}
	return result;
}

bool BeAuEngine::GetVideoInfo(BePlayerVideoInfo *info)
{
	BeVideoFrameDesc *frame;
	BeVframeSizeDesc *size;
	BeComponentDesc *end;
	BeAuDesc *au;
	BeVframeRepeatDesc *repeat;
	SceUInt64 playedTime;
	int count;
	BePayload *payload;
	int status;
	bool result = false;

	info->data = 0;
	info->payload = 0;
	info->available = false;
	info->pictureStatus = 2;
	if (m_avsync == 0 || m_videoTrack == 0 ||
	    (m_state & (BE_PLAYER_ENGINE_STATE_PAUSED | BE_PLAYER_ENGINE_STATE_PLAYING)) == 0)
		return false;
	{
		BeAvsyncVideoMessage sync;

		sync.m_request.streamId = m_videoTrack->id;
		sync.m_request.playedTime = &playedTime;
		m_avsync->Dispatch(&sync);
		status = sync.m_request.state;
		if ((GetPlaySpeed() > BE_PLAYER_ENGINE_SPEED_NORMAL || GetPlaySpeed() < 0 ||
		     !m_audioEnabled) && playedTime != 0)
			m_videoTime = playedTime;
	}
	if (m_videoTrack->decoder == 0 ||
	    (m_audioEnabled && (m_audioTrack == 0 || m_audioTrack->decoder == 0)))
		return false;
	if (!m_discarded) {
		BeIdMessage<BE_COMMAND_DISCARD> discard;

		if (m_source->Dispatch(&discard))
			m_discarded = true;
	}
	if (m_videoTrack->port == 0)
		return false;
	count = 0;
	payload = 0;
	if (!m_videoTrack->port->m_paused && m_videoTrack->port->GetPayloadCount(&count) && count > 0 &&
	    !m_videoTrack->port->m_paused)
		m_videoTrack->port->Pull(&payload, 0);
	if (payload == 0)
		payload = m_videoTrack->frame;
	if (payload == 0)
		return false;
	if (m_firstFrameShown && !m_seeking && (m_state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0)
		Resume();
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
		info->pictureFlags = info->pictureType == 0;
		if (repeat->m_data.times.invalidTime == repeat->m_data.times.pts) {
			info->hasPts = false;
			info->pts = (SceUInt64)-1;
		} else {
			info->pts = repeat->m_data.times.pts;
			info->hasPts = true;
		}
	} else {
		info->fieldCount = 1;
		info->pictureType = 0;
		info->pictureFlags = 1;
		if (au != 0) {
			info->hasPts = true;
			info->pts = au->m_data.times.pts;
		} else {
			info->hasPts = false;
			info->pts = (SceUInt64)-1;
		}
	}
	switch (status) {
	case 0:
		result = true;
		break;
	}
	info->pictureStatus = status;
	if (payload != m_videoTrack->frame) {
		if (m_videoTrack->frame != 0) {
			delete m_videoTrack->frame;
			m_videoTrack->frame = 0;
		}
		m_videoTrack->frame = payload;
		if (m_seeking) {
			m_seeking = false;
			if ((m_state & BE_PLAYER_ENGINE_STATE_PLAYING) != 0)
				Resume();
		}
	}
	g_beClibMemcpy(&m_lastVideo, info, sizeof(m_lastVideo));
	return result;
}

bool BeAuEngine::GetCaptionInfo(BePlayerCaptionInfo *info)
{
	return false;
}

BePayload *BeAuEngine::GetAudioInfo()
{
	BeComponentDesc *end;
	BeAuDesc *au;
	BePayload *payload;
	SceUInt64 playedTime;
	int count;

	if (m_avsync == 0 ||
	    (m_state & (BE_PLAYER_ENGINE_STATE_PAUSED | BE_PLAYER_ENGINE_STATE_PLAYING)) == 0 ||
	    m_audioTrack == 0)
		return 0;
	{
		BeAvsyncAudioMessage sync;

		sync.m_request.streamId = m_audioTrack->id;
		sync.m_request.playedTime = &playedTime;
		m_avsync->Dispatch(&sync);
		if (playedTime != 0)
			m_videoTime = playedTime;
	}
	if (m_audioTrack->port == 0)
		return 0;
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
	if (m_audioTrack->port->m_paused || !m_audioTrack->port->GetPayloadCount(&count) || count <= 0)
		return 0;
	payload = 0;
	if (m_audioTrack->port->m_paused || !m_audioTrack->port->Pull(&payload, 0) || payload == 0)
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
		g_beClibMemcpy(&m_audioTimes, &au->m_data.times, sizeof(m_audioTimes));
	if (payload != m_audioTrack->frame && m_audioTrack->frame != 0) {
		delete m_audioTrack->frame;
		m_audioTrack->frame = 0;
	}
	m_audioTrack->frame = payload;
	return payload;
}

bool BeAuEngine::SetSuspended(bool suspended)
{
	int state;

	beOsMutexLock(m_stateMutex);
	state = m_state;
	if (!m_started || (suspended && (state & BE_PLAYER_ENGINE_STATE_SUSPENDED) != 0) ||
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

bool BeAuEngine::GetVideoTrack(BePlayerVideoInfo *info, SceInt64 *position)
{
	BeVideoFrameDesc *frame;
	BeVframeSizeDesc *size;
	BeComponentDesc *end;
	BeAuDesc *au;
	BePayload *payload;

	info->data = 0;
	*position = -1;
	if (m_videoTrack == 0)
		return false;
	payload = m_videoTrack->frame;
	if (payload == 0)
		return false;
	info->data = payload->m_data;
	frame = 0;
	size = 0;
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
	if (size != 0) {
		info->aspectWidth = size->m_data.width;
		info->aspectHeight = size->m_data.height;
	} else {
		info->aspectWidth = 0;
		info->aspectHeight = 0;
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

bool BeAuEngine::GetAudioTrack(BePlayerVideoInfo *info, SceInt64 *position)
{
	info->data = 0;
	*position = -1;
	return false;
}

int BeAuEngine::GetHeight()
{
	return m_height;
}

int BeAuEngine::GetWidth()
{
	return m_width;
}

SceUInt64 BeAuEngine::GetPosition()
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

SceUInt64 BeAuEngine::GetDuration()
{
	if (m_stream == 0 || m_stream->GetLiveControl() == 0)
		return 0;
	if (m_stream->GetLiveControl()->GetDuration() <= 0)
		return 0;
	return 1000 * m_stream->GetLiveControl()->GetDuration();
}

BeObject *BeAuEngine::FindComponent(int kind, int index, BePropertySet *properties)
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

/* The stream the host added with id, or 0. */
inline BeAuEngineTrack *BeAuEngine::FindTrack(int id)
{
	BeAuEngineTrack *track;
	int index;

	for (index = 0; index < m_tracks.Count(); index++) {
		track = m_tracks.Get(index);
		if (track != 0 && track->id == id)
			return track;
	}
	return 0;
}

bool BeAuEngine::AddStream(const BeAuManStreamSpec *spec, bool select)
{
	BeAuEngineTrack *track;
	bool result = false;

	beOsMutexLock(m_stateMutex);
	if (m_opened && m_auman != 0) {
		track = FindTrack(spec->id);
		if (track != 0) {
			beOsMutexUnlock(m_stateMutex);
			return result;
		}
		track = static_cast<BeAuEngineTrack *>(beMalloc(sizeof(BeAuEngineTrack)));
		if (track == 0) {
			beOsMutexUnlock(m_stateMutex);
			return result;
		}
		track->id = -1;
		track->kind = -1;
		track->pluginTag = BE_AUMAN_TAG_INVALID;
		track->enabled = false;
		track->decoder = 0;
		track->framebuf = 0;
		track->aubuf = 0;
		track->port = 0;
		track->frame = 0;
		track->id = spec->id;
		track->kind = spec->kind;
		track->pluginTag = spec->pluginTag;
		track->enabled = spec->enabled;
		m_tracks.Add(track);
		BeAuManAddStreamMessage message;

		g_beClibMemcpy(&message.m_spec, spec, sizeof(BeAuManStreamSpec));
		result = m_auman->Dispatch(&message);
		if (!result) {
			m_tracks.Remove(track, false);
		} else if (select) {
			if (beStreamKindIsSource(spec->kind))
				m_videoTrack = track;
			else if (beStreamKindIsDemux(spec->kind))
				m_audioTrack = track;
		}
	}
	beOsMutexUnlock(m_stateMutex);
	return result;
}

bool BeAuEngine::RemoveStream(int id)
{
	BeAuEngineTrack *track;
	bool result = false;

	beOsMutexLock(m_stateMutex);
	if (m_opened && m_auman != 0) {
		track = FindTrack(id);
		if (track == 0) {
			beOsMutexUnlock(m_stateMutex);
			return false;
		}
		BeAuManRemoveStreamMessage message;

		message.m_removal.streamId = id;
		message.m_removal.component = 0;
		result = m_auman->Dispatch(&message);
		if (result) {
			if (track == m_videoTrack)
				m_videoTrack = 0;
			else if (track == m_audioTrack)
				m_audioTrack = 0;
			m_tracks.Remove(track, true);
		}
	}
	beOsMutexUnlock(m_stateMutex);
	return result;
}

int BeAuEngine::GetStreamCount()
{
	int count = -1;

	if (m_auman != 0) {
		BeAuManStreamCountMessage message;

		message.m_result.count = 0;
		if (m_auman->Dispatch(&message)) {
			count = message.m_result.count;
			m_tracks.Count();
		}
	}
	return count;
}

int BeAuEngine::GetStreams(BeAuManStreamSpec *specs, int capacity)
{
	int count = -1;

	if (m_auman != 0) {
		BeAuManGetStreamsMessage message;

		message.m_list.specs = specs;
		message.m_list.capacity = capacity;
		message.m_list.count = -1;
		if (m_auman->Dispatch(&message))
			count = message.m_list.count;
	}
	return count;
}

bool BeAuEngine::SetPluginParam(int id, const BeAuManPluginParam *param)
{
	bool result = false;

	if (m_auman != 0) {
		BeAuManPluginParamMessage message;

		message.m_param.streamId = id;
		g_beClibMemcpy(&message.m_param.param, param, sizeof(message.m_param.param));
		result = m_auman->Dispatch(&message);
	}
	return result;
}

/*
 * Audio track switching as the MP4 engine has it: the AU engine plays the streams the host adds
 * and cannot switch, and nothing calls these.
 */
bool BeAuEngine::SetAudioTrack(int id)
{
	return false;
}

bool BeAuEngine::PreviousAudioTrack()
{
	return false;
}

bool BeAuEngine::NextAudioTrack()
{
	return false;
}

/* The stream whose AU buffer is aubuf and whose kind is kind, or 0. */
inline BeAuEngineTrack *BeAuEngine::FindTrackByAubuf(BeAvComponent *aubuf, int kind)
{
	BeAuEngineTrack *track;
	int index;

	for (index = 0; index < m_tracks.Count(); index++) {
		track = m_tracks.Get(index);
		if (track != 0 && track->aubuf == aubuf && track->kind == kind)
			return track;
	}
	return 0;
}

/* Drops a component of the graph: closes it and deletes it from the component list. */
inline void BeAuEngine::DropComponent(BeAvComponent **slot)
{
	(*slot)->Close();
	m_components.Remove(*slot, true);
	*slot = 0;
}

/* Makes the component the port of event asks for; false, after telling the observer, if not. */
inline bool BeAuEngine::MakeComponent(BeAvComponent **slot, BeComponentFactory *factory,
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
inline bool BeAuEngine::PlugComponent(BeAvComponent **slot, BeComponentFactory *factory,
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
 * Makes a decoder of a kind the engine does not keep in its component list (the AC-3, DD+ and
 * MPEG-1/2 audio decoders) and plugs it in.
 */
inline bool BeAuEngine::PlugUnlisted(BeAvComponent **slot, BeComponentFactory *factory,
	BeFactoryCreator create, BeFactoryPortCreator createPort, BeAvComponent *sender,
	BePortEvent *event, int streamKind)
{
	if (factory != 0)
		*slot = factory->create(sender, event, this, this);
	else
		*slot = create(sender, event, this, this);
	if (*slot == 0) {
		beAvpNotifyCompInitFail(this, m_params.observer, streamKind, event->m_data.descKind, 0);
		return false;
	}
	return PlugComponent(slot, factory, createPort, sender, event);
}

/*
 * Makes the frame buffer behind the decoder of a stream. A port that will not plug in drops the
 * stream's decoder, not the frame buffer.
 */
inline bool BeAuEngine::PlugFramebuf(BeAuEngineTrack *track, BeComponentFactory *factory,
	BeFactoryCreator create, BeFactoryPortCreator createPort, BeAvComponent *sender,
	BePortEvent *event)
{
	BePortBase *input;

	if (factory != 0)
		track->framebuf = factory->create(sender, event, this, this);
	else
		track->framebuf = create(sender, event, this, this);
	if (track->framebuf == 0) {
		beAvpNotifyCompInitFail(this, m_params.observer, -1, event->m_data.descKind, 0);
		return false;
	}
	if (factory != 0)
		input = factory->createPort(track->framebuf, sender, event, this, this, 0);
	else
		input = createPort(track->framebuf, sender, event, this, this, 0);
	if (input != 0) {
		if (BePortBase::Connect(event->m_data.port, input))
			return true;
		beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
			event->m_data.descKind, BE_AVP_PLUG_NOT_CONNECTED);
	} else {
		beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
			event->m_data.descKind, BE_AVP_PLUG_NO_PORT);
	}
	DropComponent(&track->decoder);
	return false;
}

bool BeAuEngine::ConnectPort(BeAvComponent *sender, BePortEvent *event)
{
	BeComponentFactory *factory;
	BeAuEngineTrack *track;
	int index;

	if (event == 0)
		return false;
	factory = 0;
	if (g_beComponentFactoryRegistry != 0)
		factory = g_beComponentFactoryRegistry->Find(event->m_data.descKind);
	switch (event->m_data.descKind) {
	case BE_KIND_AVCDEC:
		track = FindTrackByAubuf(sender, BE_STREAM_KIND_AVC);
		if (track == 0)
			return false;
		if (!MakeComponent(&track->decoder, factory, beFactoryCreateAvcdec, sender, event,
		    BE_STREAM_KIND_AVC))
			return false;
		return PlugComponent(&track->decoder, factory, beFactoryCreateAvcdecPort, sender, event);
	case BE_KIND_M2VDEC:
		track = FindTrackByAubuf(sender, BE_STREAM_KIND_MPEG2_VIDEO);
		if (track == 0)
			return false;
		if (!MakeComponent(&track->decoder, factory, beFactoryCreateM2vdec, sender, event,
		    BE_STREAM_KIND_MPEG2_VIDEO))
			return false;
		return PlugComponent(&track->decoder, factory, beFactoryCreateM2vdecPort, sender, event);
	case BE_KIND_AACDEC:
		track = FindTrackByAubuf(sender, BE_STREAM_KIND_AAC);
		if (track == 0)
			return false;
		if (!MakeComponent(&track->decoder, factory, beFactoryCreateAacdec, sender, event,
		    BE_STREAM_KIND_AAC))
			return false;
		return PlugComponent(&track->decoder, factory, beFactoryCreateAacdecPort, sender, event);
	case BE_KIND_MP3DEC:
		track = FindTrackByAubuf(sender, BE_STREAM_KIND_MP3);
		if (track == 0)
			return false;
		if (!MakeComponent(&track->decoder, factory, beFactoryCreateMp3dec, sender, event,
		    BE_STREAM_KIND_MP3))
			return false;
		return PlugComponent(&track->decoder, factory, beFactoryCreateMp3decPort, sender, event);
	case BE_KIND_AC3DEC:
		track = FindTrackByAubuf(sender, BE_STREAM_KIND_AC3);
		if (track == 0)
			return false;
		return PlugUnlisted(&track->decoder, factory, beFactoryCreateAc3dec,
			beFactoryCreateAc3decPort, sender, event, BE_STREAM_KIND_AC3);
	case BE_KIND_DDPDEC:
		track = FindTrackByAubuf(sender, BE_STREAM_KIND_DDP);
		if (track == 0)
			return false;
		return PlugUnlisted(&track->decoder, factory, beFactoryCreateDdpdec,
			beFactoryCreateDdpdecPort, sender, event, BE_STREAM_KIND_DDP);
	case BE_KIND_M2BCDEC:
		track = 0;
		for (index = 0; index < m_tracks.Count(); index++) {
			BeAuEngineTrack *candidate = m_tracks.Get(index);

			if (candidate != 0 && candidate->aubuf == sender &&
			    (candidate->kind == BE_STREAM_KIND_MPEG1_AUDIO ||
			     candidate->kind == BE_STREAM_KIND_M2BC)) {
				track = candidate;
				break;
			}
		}
		if (track == 0)
			return false;
		return PlugUnlisted(&track->decoder, factory, beFactoryCreateM2bcdec,
			beFactoryCreateM2bcdecPort, sender, event, track->kind);
	case BE_KIND_AUBUF: {
		BeProperty *property;
		int id = -1;

		event->m_data.port->GetProperties()->Find("auman-outport-streamkind");
		property = event->m_data.port->GetProperties()->Find("auman-outport-id");
		if (property != 0)
			id = property->GetValue(0)->value.int32Value;
		track = FindTrack(id);
		if (track == 0)
			return false;
		if (!MakeComponent(&track->aubuf, factory, beFactoryCreateAubuf, sender, event, -1))
			return false;
		return PlugComponent(&track->aubuf, factory, beFactoryCreateAubufPort, sender, event);
	}
	case BE_KIND_VFRAMEBUF:
		track = 0;
		for (index = 0; index < m_tracks.Count(); index++) {
			BeAuEngineTrack *candidate = m_tracks.Get(index);

			if (candidate != 0 && candidate->decoder == sender &&
			    beStreamKindIsSource(candidate->kind)) {
				track = candidate;
				break;
			}
		}
		if (track == 0)
			return false;
		return PlugFramebuf(track, factory, beFactoryCreateVframebuf,
			beFactoryCreateVframebufPort, sender, event);
	case BE_KIND_AFRAMEBUF:
		track = 0;
		for (index = 0; index < m_tracks.Count(); index++) {
			BeAuEngineTrack *candidate = m_tracks.Get(index);

			if (candidate != 0 && candidate->decoder == sender &&
			    beStreamKindIsDemux(candidate->kind)) {
				track = candidate;
				break;
			}
		}
		if (track == 0)
			return false;
		return PlugFramebuf(track, factory, beFactoryCreateAframebuf,
			beFactoryCreateAframebufPort, sender, event);
	case BE_KIND_AVSYNC: {
		BePortBase *input;
		SceUInt64 dataId;

		dataId = event->m_data.port->GetProperties()->Find("avdataid")->GetValue(0)->value.uint64Value;
		if (dataId != BE_AU_ENGINE_AVDATAID_VFRAME && dataId != BE_AU_ENGINE_AVDATAID_AFRAME)
			return false;
		if (m_avsync == 0) {
			if (factory != 0)
				m_avsync = factory->create(sender, event, this, this);
			else
				m_avsync = beFactoryCreateAvsync(sender, event, this, this);
			if (m_avsync == 0) {
				beAvpNotifyCompInitFail(this, m_params.observer, -1, event->m_data.descKind, 0);
				return false;
			}
		}
		if (factory != 0)
			input = factory->createPort(m_avsync, sender, event, this, this, 0);
		else
			input = beFactoryCreateAvsyncPort(m_avsync, sender, event, this, this, 0);
		if (input == 0) {
			beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
				event->m_data.descKind, BE_AVP_PLUG_NO_PORT);
			return false;
		}
		if (!BePortBase::Connect(event->m_data.port, input)) {
			beAvpNotifyPlugMportFail(this, m_params.observer, sender != 0 ? sender->m_kind : 0,
				event->m_data.descKind, BE_AVP_PLUG_NOT_CONNECTED);
			return false;
		}
		return true;
	}
	case BE_KIND_CLOSED_CAPTION:
		return true;
	default:
		break;
	}
	return false;
}

bool BeAuEngine::OnEvent(BeObject *sender, BeEvent *event)
{
	bool result = false;
	uint32_t id;

	if (!m_opened)
		return false;
	id = 0;
	if (event != 0)
		id = event->m_id;
	switch (id) {
	case BE_EVENT_LASTFRAME_DECODED:
	case BE_EVENT_PROBE_CMD:
		result = true;
		break;
	case BE_EVENT_AVSYNC_READY_OUT: {
		BeAvsyncReady *ready = &static_cast<BeAvsyncReadyEvent *>(event)->m_data;
		BeComponentFactory *factory = 0;
		BeAuEngineTrack *track;

		if (g_beComponentFactoryRegistry != 0 && m_avsync != 0)
			factory = g_beComponentFactoryRegistry->Find(m_avsync->m_kind);
		track = FindTrack(ready->streamId);
		if (track != 0) {
			if (factory != 0)
				track->port = factory->createPort(m_avsync,
					static_cast<BeAvComponent *>(sender), event, this, this, 1);
			else
				track->port = beFactoryCreateAvsyncPort(m_avsync,
					static_cast<BeAvComponent *>(sender), event, this, this, 1);
			if (!m_firstFrameShown)
				m_firstFrameShown = true;
		}
		result = true;
		break;
	}
	case BE_EVENT_PORT_TO_CONNECT:
		ConnectPort(static_cast<BeAvComponent *>(sender), static_cast<BePortEvent *>(event));
		result = true;
		break;
	default:
		break;
	}
	return result;
}

bool BeAuEngine::GetAubufInfo(int index, BeComponentInfo *info)
{
	BeAuEngineTrack *track;

	if (index == 0)
		track = m_audioTrack;
	else if (index == 1)
		track = m_videoTrack;
	else
		return false;
	if (track == 0 || track->aubuf == 0)
		return false;
	return track->aubuf->GetInfo(info);
}

bool BeAuEngine::GetVframebufInfo(BeComponentInfo *info)
{
	if (m_videoTrack != 0 && m_videoTrack->framebuf != 0)
		return m_videoTrack->framebuf->GetInfo(info);
	return false;
}

bool BeAuEngine::GetAframebufInfo(BeComponentInfo *info)
{
	if (m_audioTrack != 0 && m_audioTrack->framebuf != 0)
		return m_audioTrack->framebuf->GetInfo(info);
	return false;
}

int BeAuEngine::GetFrameBufferSize()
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

bool BeAuEngine::GetComponentParam(const char *name, BeAvComponent *component, BePortEvent *event,
	BePropertyValue *value)
{
	switch (event->m_data.descKind) {
	case BE_KIND_AVCDEC:
		if (g_beClibStrcmp(name, "avc-refframes") == 0) {
			int refFrames = m_refFrames;

			if (refFrames == -1) {
				int macroblocks = ((SceUInt32)(m_width + 15) >> 4) *
					((SceUInt32)(m_height + 15) >> 4);

				refFrames = BE_AU_ENGINE_REF_FRAMES_UNSIZED;
				if (macroblocks != 0) {
					refFrames = BE_AU_ENGINE_DPB_MACROBLOCKS / macroblocks;
					if (refFrames >= BE_AU_ENGINE_REF_FRAMES_MAX)
						refFrames = BE_AU_ENGINE_REF_FRAMES_MAX;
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
			/* ADTS frames come out of an AU buffer whose "aubuf" is "ignbound" */
			value->type = BE_PROPERTY_TYPE_UINT32;
			value->value.uint32Value = 1;
			if (component != 0 && component->m_properties != 0 &&
			    component->m_properties->Find("aubuf") != 0 &&
			    component->m_properties->Find("aubuf")->GetValue(0) != 0) {
				value->value.uint32Value =
					component->m_properties->Find("aubuf")->GetValue(0)->value.uint64Value ==
					BE_PLUGIN_TAG_IGNBOUND;
				return true;
			}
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
			value->value.uint32Value = BE_AU_ENGINE_MP3_VERSION;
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
				"auman-outport-streamkind");

			if (property == 0 || property->GetValue(0) == 0)
				return false;
			value->type = BE_PROPERTY_TYPE_INT32;
			value->value.int32Value = property->GetValue(0)->value.int32Value;
			return true;
		}
		if (g_beClibStrcmp(name, "aubuf") == 0) {
			BeProperty *property;
			BeAuEngineTrack *track;
			int id = -1;

			property = event->m_data.port->GetProperties()->Find("auman-outport-id");
			if (property != 0)
				id = property->GetValue(0)->value.int32Value;
			track = FindTrack(id);
			if (track != 0) {
				value->type = BE_PROPERTY_TYPE_UINT64;
				value->value.uint64Value = track->pluginTag;
				return true;
			}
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

bool BeAuEngine::GetParam(const char *name, BeAvComponent *component, BeEvent *event,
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
	if (g_beClibStrcmp("auman-policy-au-accumulate", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_params.auAccumulate;
		return true;
	}
	if (g_beClibStrcmp("auman-policy-au-accumulate-time-gap", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_params.auAccumulateTimeGap;
		return true;
	}
	if (g_beClibStrcmp("auman-policy-au-buffering", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_params.auBuffering;
		return true;
	}
	if (g_beClibStrcmp("auman-policy-au-buffering-val", name) == 0) {
		value->type = BE_PROPERTY_TYPE_UINT32;
		value->value.uint32Value = m_params.auBufferingValue;
		return true;
	}
	return result;
}

int BeAuEngine::GetDpbMacroblocks()
{
	return BE_AU_ENGINE_DPB_MACROBLOCKS;
}
