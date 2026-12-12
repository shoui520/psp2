#include "be_core_player.h"
#include "be_component.h"
#include "be_avsync.h"
#include "be_avstream_desc.h"
#include "be_stream.h"
#include "be_avsrc_property.h"
#include "be_istreamsrc.h"
#include "be_mport_property.h"
#include "be_passthrough_property.h"

bool BeStreamPlayer::GetDemuxInfo(BeComponentInfo *info)
{
	if (m_demux)
		return m_demux->GetInfo(info);
	return false;
}

bool BeStreamPlayer::GetAubufInfo(BeComponentInfo *info)
{
	if (m_aubuf)
		return m_aubuf->GetInfo(info);
	return false;
}

bool BeStreamPlayer::GetAframebufInfo(BeComponentInfo *info)
{
	if (m_aframebuf)
		return m_aframebuf->GetInfo(info);
	return false;
}

bool BeStreamPlayer::CloseComponents()
{
	if (m_audioFrame) {
		delete m_audioFrame;
		m_audioFrame = 0;
	}
	m_sourcePort = 0;
	m_audioPort = 0;
	if (m_avsync) {
		m_avsync->Close();
		m_avsync = 0;
	}
	if (m_aframebuf) {
		m_aframebuf->Close();
		m_aframebuf = 0;
	}
	if (m_decoder) {
		m_decoder->Close();
		m_decoder = 0;
	}
	if (m_aubuf) {
		m_aubuf->Close();
		m_aubuf = 0;
	}
	if (m_demux) {
		m_demux->Close();
		m_demux = 0;
	}
	if (m_source) {
		m_source->Close();
		m_source = 0;
	}
	m_components.Empty();
	m_discarded = true;
	return true;
}

bool BeStreamPlayer::Close()
{
	beOsMutexLock(m_mutex);
	if (m_source) {
		BeIdMessage<BE_COMMAND_PAUSE> pause;
		/* The failure path unlocks here and again after resetting the state. */
		if (!m_source->Dispatch(&pause))
			beOsMutexUnlock(m_mutex);
	}
	CloseComponents();
	beOsMutexLock(m_stateMutex);
	m_state = 0;
	beOsMutexUnlock(m_stateMutex);
	m_opened = false;
	m_position = 0;
	beOsMutexUnlock(m_mutex);
	return true;
}

bool BeStreamPlayer::Start()
{
	if (m_opened)
		return false;
	m_opened = true;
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
	m_position = 0;
	return true;
}

bool BeStreamPlayer::Pause()
{
	beOsMutexLock(m_stateMutex);
	int state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	if (!m_opened || state == BE_PLAYER_ENGINE_STATE_PAUSED || !state) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	BeStream *stream = m_stream;
	bool ended = state == BE_PLAYER_ENGINE_STATE_STOPPED && (m_state & BE_PLAYER_ENGINE_STATE_ENDED);
	m_discarded = false;
	if (stream && (stream->GetCapabilities() & BE_STREAM_LIVE_CONTROL) && stream->GetLiveControl())
		m_stream->GetLiveControl()->ResumePlayer();
	m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PAUSED;
	if (ended)
		m_state &= ~BE_PLAYER_ENGINE_STATE_ENDED;
	beOsMutexUnlock(m_stateMutex);
	return true;
}

bool BeStreamPlayer::Resume()
{
	beOsMutexLock(m_stateMutex);
	int state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	if (!m_opened || state != BE_PLAYER_ENGINE_STATE_PAUSED || state == 0) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	BeIdMessage<BE_COMMAND_PREPARE> prepare;
	if (!m_source->Dispatch(&prepare)) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_PLAYING;
	beOsMutexUnlock(m_stateMutex);
	return true;
}

bool BeStreamPlayer::Stop()
{
	beOsMutexLock(m_stateMutex);
	int state = m_state & BE_PLAYER_ENGINE_STATE_MASK;
	if (!m_opened || state == BE_PLAYER_ENGINE_STATE_STOPPED || state == 0) {
		beOsMutexUnlock(m_stateMutex);
		return false;
	}
	bool ended = (m_state & BE_PLAYER_ENGINE_STATE_ENDED) != 0;
	m_state = (m_state & ~BE_PLAYER_ENGINE_STATE_MASK) | BE_PLAYER_ENGINE_STATE_STOPPED;
	if (ended)
		m_state |= BE_PLAYER_ENGINE_STATE_ENDED;
	beOsMutexUnlock(m_stateMutex);
	return true;
}

bool BeStreamPlayer::SetMute(int track, bool mute)
{
	return false;
}

BePayload *BeStreamPlayer::GetAudioInfo()
{
	if (!m_avsync || !(m_state & (BE_PLAYER_ENGINE_STATE_PAUSED | BE_PLAYER_ENGINE_STATE_PLAYING)))
		return 0;
	{
		SceUInt64 playedTime;
		BeAvsyncAudioMessage sync;
		sync.m_request.streamId = AUDIO_STREAM_ID;
		sync.m_request.playedTime = &playedTime;
		m_avsync->Dispatch(&sync);
		if (playedTime)
			m_position = playedTime;
	}
	if (!m_audioPort)
		return 0;
	if (!m_discarded) {
		BeIdMessage<BE_COMMAND_DISCARD> discard;
		m_source->Dispatch(&discard);
		m_discarded = true;
	}
	if (!(m_state & BE_PLAYER_ENGINE_STATE_PAUSED))
		return 0;
	int count = 0;
	if (m_audioPort->m_paused || !m_audioPort->GetPayloadCount(&count) || count <= 0)
		return 0;
	BePayload *payload = 0;
	if (m_audioPort->m_paused || !m_audioPort->Pull(&payload, 0) || !payload)
		return 0;
	BeComponentDesc *end = 0;
	if (payload->m_links && payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END))
		end = payload->m_links->FindByKind(BE_DESC_KIND_AVSTREAM_END)->m_desc;
	if (end)
		m_state |= BE_PLAYER_ENGINE_STATE_ENDED | BE_PLAYER_ENGINE_STATE_STOPPED;
	else
		m_state &= ~BE_PLAYER_ENGINE_STATE_ENDED;
	delete m_audioFrame;
	m_audioFrame = payload;
	return payload;
}

SceInt64 BeStreamPlayer::GetDuration()
{
	if (!m_stream || !m_stream->GetLiveControl() || m_stream->GetLiveControl()->GetDuration() <= 0)
		return 0;
	return (SceInt64)m_stream->GetLiveControl()->GetDuration() * 1000;
}

static inline BePortBase *beCreateStreamPort(BeAvComponent *component, SceUInt32 kind)
{
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	if (properties->Init()) {
		BeProperty *property;
		do {
			property = new BeMportKindProperty;
			if (!property || !static_cast<BeMportKindProperty *>(property)->Set(kind) ||
			    !properties->Add(property))
				break;
			property = new BeAvDataIdProperty;
			if (!property || !static_cast<BeAvDataIdProperty *>(property)->Set(BE_AVDATAID_AVSTREAM) ||
			    !properties->Add(property))
				break;
			property = new BeMportDataCapProperty;
			if (!property || !static_cast<BeMportDataCapProperty *>(property)->Set(0) ||
			    !properties->Add(property))
				break;
			property = 0;
			BePortBase *port = component->CreatePort(properties);
			if (port) {
				delete properties;
				return port;
			}
		} while (0);
		delete property;
	}
	delete properties;
	return 0;
}

BePortBase *BeStreamPlayer::CreateSourcePort(BeAvComponent *source)
{
	return beCreateStreamPort(source, BE_MPORT_KIND_OUTPUT);
}

BePortBase *BeStreamPlayer::CreateDemuxPort(BeAvComponent *demux)
{
	return beCreateStreamPort(demux, BE_MPORT_KIND_INPUT);
}

BeAvComponent *BeStreamPlayer::CreateDemux(BeEventListener *owner)
{
	BeAvComponent *component = 0;
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	if (properties->Init()) {
		int kind = m_streamKind;
		BeProperty *property;
		BePropertyValue stackSize, priority;
		do {
			property = new BePassThroughProperty;
			if (!property || !properties->Add(property))
				break;
			property = new BePassThroughElemIdProperty;
			if (!property || !static_cast<BePassThroughElemIdProperty *>(property)->Set(AUDIO_STREAM_ID) ||
			    !properties->Add(property))
				break;
			property = new BePassThroughElemKindProperty;
			if (!property || !static_cast<BePassThroughElemKindProperty *>(property)->Set(kind) ||
			    !properties->Add(property))
				break;
			property = new BePassThroughRChunkSizeProperty;
			if (!property || !static_cast<BePassThroughRChunkSizeProperty *>(property)->Set(0x1000) ||
			    !properties->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (!property)
				break;
			priority.type = BE_PROPERTY_TYPE_INT32;
			priority.value.int32Value = 165;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_VALUE, &priority, 1) ||
			    !properties->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (!property)
				break;
			stackSize.type = BE_PROPERTY_TYPE_UINT32;
			stackSize.value.uint32Value = 0x4000;
			if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_VALUE, &stackSize, 1) ||
			    !properties->Add(property))
				break;
			property = 0;
			component = beCreateComponent(BE_KIND_USERDEF + 1, properties);
			if (!component || !component->Open(properties, owner))
				break;
			delete properties;
			m_components.Add(component);
			return component;
		} while (0);
		delete property;
	}
	delete properties;
	if (component) {
		component->Close();
		delete component;
	}
	return 0;
}

static inline bool beSetSourceProperties(BePropertySet *properties, const char *url,
					 SceUInt32 permission, void *option, SceSize size)
{
	BeAvsrcProperty *source = new BeAvsrcProperty;
	if (!source)
		return false;
	if (!properties->Add(source)) {
		delete source;
		return false;
	}
	BeIstreamUrlProperty *path = new BeIstreamUrlProperty;
	if (!path)
		return false;
	if (!path->Set(url) || !properties->Add(path)) {
		delete path;
		return false;
	}
	BeIstreamPermProperty *perm = new BeIstreamPermProperty;
	if (!perm)
		return false;
	if (!perm->Set(permission) || !properties->Add(perm)) {
		delete perm;
		return false;
	}
	if (option) {
		BeIstreamOptionProperty *options = new BeIstreamOptionProperty;
		if (!options)
			return false;
		if (!options->Set(option, size) || !properties->Add(options)) {
			delete options;
			return false;
		}
	}
	BeIstreamCloseOptProperty *close = new BeIstreamCloseOptProperty;
	if (!close)
		return false;
	if (!close->Set(true) || !properties->Add(close)) {
		delete close;
		return false;
	}
	return true;
}

BeAvComponent *BeStreamPlayer::CreateSource(const char *url, SceUInt32 permission,
					    BeEventListener *owner, void *option, SceSize size)
{
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	BeAvComponent *source = 0;
	if (properties->Init() && beSetSourceProperties(properties, url, permission, option, size)) {
		source = beCreateComponent(BE_KIND_ISTREAMSRC, properties);
		if (source && source->Open(properties, owner)) {
			delete properties;
			m_components.Add(source);
			return source;
		}
	}
	delete properties;
	if (source) {
		source->Close();
		delete source;
	}
	return 0;
}

BeAvComponent *BeStreamPlayer::CreateSource(BeStream *stream, bool closeStream,
					    BeEventListener *owner, void *option, SceSize size)
{
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	BeIstreamsrc *source = 0;
	if (properties->Init() &&
	    beSetSourceProperties(properties, stream->GetUrl(), stream->GetCapabilities(), option, size)) {
		source = static_cast<BeIstreamsrc *>(beCreateComponent(BE_KIND_ISTREAMSRC, properties));
		if (source && source->OpenStream(stream, closeStream, option, size, owner)) {
			delete properties;
			m_components.Add(source);
			return source;
		}
	}
	delete properties;
	if (source) {
		source->Close();
		delete source;
	}
	return 0;
}

inline bool BeStreamPlayer::ConnectSource(bool closeStream)
{
	if (!m_source)
		return false;
	m_stream = static_cast<BeIstreamsrc *>(m_source)->m_stream;
	m_sourcePort = CreateSourcePort(m_source);
	if (!m_sourcePort) {
		CloseComponents();
		return false;
	}
	m_demux = CreateDemux(this);
	if (!m_demux) {
		CloseComponents();
		return false;
	}
	BePortBase *input = CreateDemuxPort(m_demux);
	if (!input) {
		CloseComponents();
		return false;
	}
	if (!BePortBase::Connect(m_sourcePort, input)) {
		CloseComponents();
		return false;
	}
	m_closeStream = closeStream;
	return true;
}

bool BeStreamPlayer::Open(const char *url, const BePlayerEngineParam *param)
{
	if (m_opened)
		Close();
	if (param)
		m_params = *param;
	beOsMutexLock(m_stateMutex);
	m_state = 0;
	beOsMutexUnlock(m_stateMutex);
	CloseComponents();
	m_source = CreateSource(url, BE_STREAM_READ, this, 0, 0);
	return ConnectSource(true);
}

bool BeStreamPlayer::Open(BeStream *stream, bool closeStream)
{
	if (m_opened)
		Close();
	if (!stream || !(stream->GetOpenMode() & BE_STREAM_READ) || !stream->IsAvailable())
		return false;
	beOsMutexLock(m_stateMutex);
	m_state = 0;
	beOsMutexUnlock(m_stateMutex);
	CloseComponents();
	m_source = CreateSource(stream, closeStream, this, 0, 0);
	return ConnectSource(closeStream);
}
