#include "be_core_player.h"
#include "be_component.h"
#include "be_adec.h"
#include "be_aubuf_property.h"
#include "be_mp3_unmapmem_property.h"
#include "be_stream_kind.h"
#include "be_aframebuf_property.h"
#include "be_avsync_property.h"
#include "be_codec_property.h"
#include "be_component_factory.h"
#include "be_param.h"
#include "be_avsync.h"
#include "be_avstream_desc.h"
#include "be_stream.h"
#include "be_avsrc_property.h"
#include "be_istreamsrc.h"
#include "be_mport_property.h"
#include "be_passthrough_property.h"
#include "be_vdec.h"

/* The MP3 decoder's "mp3-version" for a stream of MPEG audio. */
#define BE_STREAM_PLAYER_MP3_VERSION	3

BeStreamPlayer::BeStreamPlayer()
{
	m_stream = 0;
	m_opened = false;
	m_stateMutex = beOsMutexCreate();
	m_mutex = beOsMutexCreate();
	m_state = 0;
	m_closeStream = true;
	m_discarded = true;
	m_position = 0;
	m_source = 0;
	m_demux = 0;
	m_aubuf = 0;
	m_decoder = 0;
	m_aframebuf = 0;
	m_avsync = 0;
	m_sourcePort = 0;
	m_audioPort = 0;
	m_audioFrame = 0;
	m_components.Init(5, DeleteComponent);
	m_streamKind = BE_STREAM_KIND_AAC;
}

BeStreamPlayer::~BeStreamPlayer()
{
	if (m_opened)
		Close();
	m_components.Term(true);
	m_stream = 0;
	beOsMutexDelete(m_stateMutex);
	beOsMutexDelete(m_mutex);
}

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

static inline BePortBase *beCreateStreamPort(BeAvComponent *component, SceUInt32 kind,
					    SceUInt64 dataId = BE_AVDATAID_AVSTREAM, bool reuse = false)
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
			if (!property || !static_cast<BeAvDataIdProperty *>(property)->Set(dataId) ||
			    !properties->Add(property))
				break;
			property = new BeMportDataCapProperty;
			if (!property || !static_cast<BeMportDataCapProperty *>(property)->Set(0) ||
			    !properties->Add(property))
				break;
			property = 0;
			BePortBase *port = component->CreatePort(properties);
			if (!port && reuse) {
				BeMportNoProperty *number = new BeMportNoProperty;
				if (number && number->Set(0) && properties->Add(number))
					port = component->GetPort(properties);
			}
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

BePortBase *BeStreamPlayer::CreateAvsyncPort(BeAvComponent *avsync, SceUInt64 dataId)
{
	return beCreateStreamPort(avsync, BE_MPORT_KIND_INPUT, dataId);
}

BePortBase *BeStreamPlayer::CreateAframebufPort(BeAvComponent *aframebuf)
{
	return beCreateStreamPort(aframebuf, BE_MPORT_KIND_INPUT, BE_AVDATAID_AFRAME);
}

BePortBase *BeStreamPlayer::CreateDecoderPort(BeAvComponent *decoder)
{
	return beCreateStreamPort(decoder, BE_MPORT_KIND_INPUT, BE_AVDATAID_ACESUNIT);
}

BePortBase *BeStreamPlayer::CreateAubufPort(BeAvComponent *aubuf)
{
	return beCreateStreamPort(aubuf, BE_MPORT_KIND_INPUT, BE_AVDATAID_ESSTREAM, true);
}

BeAvComponent *BeStreamPlayer::CreateAvsync(BeEventListener *owner)
{
	BeAvComponent *component = 0;
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	if (properties->Init()) {
		BeProperty *property;
		do {
			property = new BeAvsyncProperty;
			if (!property || !properties->Add(property))
				break;
			property = new BeAvsyncRtcProperty;
			if (!property || !static_cast<BeAvsyncRtcProperty *>(property)->Set(0) ||
			    !properties->Add(property))
				break;
			property = 0;
			component = beCreateComponent(BE_KIND_AVSYNC, properties);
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

BeAvComponent *BeStreamPlayer::CreateAframebuf(SceUInt32 count, SceUInt32 holdCount, BeEventListener *owner)
{
	SceUInt32 size = 0x2000;
	BeParam *param = beParamGet(BE_PARAM_AFRAMEBUF_SIZE);
	if (param)
		size = param->value;
	BeAvComponent *component = 0;
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	if (properties->Init()) {
		BeProperty *property;
		do {
			property = new BeFramebufProperty;
			if (!property || !properties->Add(property))
				break;
			property = new BeAframebufSizeProperty;
			if (!property || !static_cast<BeAframebufSizeProperty *>(property)->Set(size) ||
			    !properties->Add(property))
				break;
			property = new BeAframebufCountProperty;
			if (!property || !static_cast<BeAframebufCountProperty *>(property)->Set(count) ||
			    !properties->Add(property))
				break;
			property = new BeAframebufHoldCountProperty;
			if (!property || !static_cast<BeAframebufHoldCountProperty *>(property)->Set(holdCount) ||
			    !properties->Add(property))
				break;
			property = new BeAudioChannelCountProperty;
			if (!property || !static_cast<BeAudioChannelCountProperty *>(property)->Set(2) ||
			    !properties->Add(property))
				break;
			property = new BeAudioSampleSizeProperty;
			if (!property || !static_cast<BeAudioSampleSizeProperty *>(property)->Set(16) ||
			    !properties->Add(property))
				break;
			property = new BeAframebufAlignProperty;
			if (!property || !static_cast<BeAframebufAlignProperty *>(property)->Set(0x100) ||
			    !properties->Add(property))
				break;
			property = new BeAframebufExtBufProperty;
			if (!property || !static_cast<BeAframebufExtBufProperty *>(property)->Set(0) ||
			    !properties->Add(property))
				break;
			property = 0;
			component = beCreateComponent(BE_KIND_AFRAMEBUF, properties);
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

BeAvComponent *BeStreamPlayer::CreateAubuf(int kind, SceUInt64 id, BeEventListener *owner)
{
	SceUInt32 size = 0;
	SceUInt32 maxRecursion = 50;
	BeParam *param;
	if (beStreamKindIsDemux(kind)) {
		param = beParamGet(BE_PARAM_DEMUX_BUFFER_SIZE);
		if (param != 0)
			size = param->value;
	} else if (beStreamKindIsSource(kind)) {
		param = beParamGet(BE_PARAM_SOURCE_BUFFER_SIZE);
		if (param != 0)
			size = param->value;
	} else {
		return 0;
	}
	param = beParamGet(BE_PARAM_AUBUF_PROC_AU_MAX_RECUR);
	if (param != 0)
		maxRecursion = param->value;
	if (size < BE_AUBUF_SIZE_MIN)
		size = BE_AUBUF_SIZE_MIN;
	else if (size > BE_AUBUF_SIZE_MAX)
		size = BE_AUBUF_SIZE_MAX;
	BeAvComponent *component = 0;
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	if (properties->Init()) {
		BeProperty *property;
		do {
			property = new BeAubufProperty;
			if (!property || !static_cast<BeAubufProperty *>(property)->Set(id) ||
			    !properties->Add(property))
				break;
			property = new BeAubufElemTypeProperty;
			if (!property || !static_cast<BeAubufElemTypeProperty *>(property)->Set(kind) ||
			    !properties->Add(property))
				break;
			property = new BeAubufSizeProperty;
			if (!property || !static_cast<BeAubufSizeProperty *>(property)->Set(size) ||
			    !properties->Add(property))
				break;
			property = new BeAubufAlignProperty;
			if (!property || !static_cast<BeAubufAlignProperty *>(property)->Set(0x100) ||
			    !properties->Add(property))
				break;
			property = new BeAubufExtBufProperty;
			if (!property || !static_cast<BeAubufExtBufProperty *>(property)->Set(0) ||
			    !properties->Add(property))
				break;
			property = new BeAubufProcAuMaxRecurProperty;
			if (!property || !static_cast<BeAubufProcAuMaxRecurProperty *>(property)->Set(maxRecursion) ||
			    !properties->Add(property))
				break;
			property = 0;
			component = beCreateComponent(BE_KIND_AUBUF, properties);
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

BeAvComponent *BeStreamPlayer::CreateMp3Dec(SceUInt32 version, BeEventListener *owner)
{
	int threadPriority = 170;
	SceUInt32 threadStackSize = 0x4000;
	bool unmap = false;
	BeParam *param = beParamGet(BE_PARAM_MP3DEC_THREAD_PRIORITY);
	if (param)
		threadPriority = param->value;
	param = beParamGet(BE_PARAM_MP3DEC_THREAD_STACK_SIZE);
	if (param)
		threadStackSize = param->value;
	param = beParamGet(BE_PARAM_MP3DEC_INIT_WITH_UNMAP_MEM);
	if (param)
		unmap = param->flag != 0;
	BePropertyValue stackSize, priority;
	BeAvComponent *component = 0;
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	if (properties->Init()) {
		BeProperty *property;
		do {
			property = new BeMp3AdecProperty;
			if (!property || !properties->Add(property))
				break;
			property = new BeAudioChannelCountProperty;
			if (!property || !static_cast<BeAudioChannelCountProperty *>(property)->Set(2) ||
			    !properties->Add(property))
				break;
			property = new BeMp3VersionProperty;
			if (!property || !static_cast<BeMp3VersionProperty *>(property)->Set(version) ||
			    !properties->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (!property)
				break;
			priority.type = BE_PROPERTY_TYPE_INT32;
			priority.value.int32Value = threadPriority;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_VALUE, &priority, 1) ||
			    !properties->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (!property)
				break;
			stackSize.type = BE_PROPERTY_TYPE_UINT32;
			stackSize.value.uint32Value = threadStackSize;
			if (threadStackSize < BE_FACTORY_STACK_SIZE_MIN || threadStackSize > BE_FACTORY_STACK_SIZE_MAX ||
			    !property->Set("thread-stacksize", BE_PROPERTY_KIND_VALUE, &stackSize, 1) ||
			    !properties->Add(property))
				break;
			property = new BeMp3InitWithUnmapMemProperty;
			if (!property || !static_cast<BeMp3InitWithUnmapMemProperty *>(property)->Set(unmap) ||
			    !properties->Add(property))
				break;
			property = 0;
			component = beCreateComponent(BE_KIND_MP3DEC, properties);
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

BeAvComponent *BeStreamPlayer::CreateAacDec(SceUInt32 adts, BeEventListener *owner)
{
	int threadPriority = 170;
	SceUInt32 threadStackSize = 0x4000;
	bool unmap = false;
	BeParam *param = beParamGet(BE_PARAM_AACDEC_THREAD_PRIORITY);
	if (param)
		threadPriority = param->value;
	param = beParamGet(BE_PARAM_AACDEC_THREAD_STACK_SIZE);
	if (param)
		threadStackSize = param->value;
	param = beParamGet(BE_PARAM_AACDEC_INIT_WITH_UNMAP_MEM);
	if (param)
		unmap = param->flag != 0;
	BePropertyValue stackSize, priority;
	BeAvComponent *component = 0;
	BePropertySet *properties = new BePropertySet;
	if (!properties)
		return 0;
	if (properties->Init()) {
		BeProperty *property;
		do {
			property = new BeAacAdecProperty;
			if (!property || !properties->Add(property))
				break;
			property = new BeAacAdtsFlagProperty;
			if (!property || !static_cast<BeAacAdtsFlagProperty *>(property)->Set(adts) ||
			    !properties->Add(property))
				break;
			property = new BeAudioChannelCountProperty;
			if (!property || !static_cast<BeAudioChannelCountProperty *>(property)->Set(2) ||
			    !properties->Add(property))
				break;
			property = new BeAudioSampleRateProperty;
			if (!property || !static_cast<BeAudioSampleRateProperty *>(property)->Set(48000) ||
			    !properties->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (!property)
				break;
			priority.type = BE_PROPERTY_TYPE_INT32;
			priority.value.int32Value = threadPriority;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_VALUE, &priority, 1) ||
			    !properties->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (!property)
				break;
			stackSize.type = BE_PROPERTY_TYPE_UINT32;
			stackSize.value.uint32Value = threadStackSize;
			if (threadStackSize < BE_FACTORY_STACK_SIZE_MIN || threadStackSize > BE_FACTORY_STACK_SIZE_MAX ||
			    !property->Set("thread-stacksize", BE_PROPERTY_KIND_VALUE, &stackSize, 1) ||
			    !properties->Add(property))
				break;
			property = new BeAacInitWithUnmapMemProperty;
			if (!property || !static_cast<BeAacInitWithUnmapMemProperty *>(property)->Set(unmap) ||
			    !properties->Add(property))
				break;
			property = new BeAacInitWithSbrFlagProperty;
			if (!property || !static_cast<BeAacInitWithSbrFlagProperty *>(property)->Set(false) ||
			    !properties->Add(property))
				break;
			property = 0;
			component = beCreateComponent(BE_KIND_AACDEC, properties);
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

BePortBase *BeStreamPlayer::CreateAvsyncOutputPort(BeAvComponent *component, BeAvsyncReady *ready)
{
	BePropertySet *properties;
	BeProperty *dataIdProperty;
	BeMportKindProperty *kindProperty;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;
	BeProperty *property;
	uint64_t dataIdValue;
	BePortBase *port;
	int streamKind;
	int streamId;
	BePortBase *input;

	if (ready == 0 || ready->port == 0)
		return 0;
	dataIdProperty = ready->port->GetProperties()->Find("avdataid");
	if (dataIdProperty == 0)
		return 0;
	dataIdValue = dataIdProperty->GetValue(0)->value.uint64Value;
	properties = new BePropertySet;
	if (properties == 0)
		return 0;
	do {
		BeAvsyncElemIdProperty *elemId;
		BeAvsyncElemKindProperty *elemKind;
		BeAvsyncInportPtrProperty *inport;

		if (!properties->Init())
			break;
		streamKind = ready->streamKind;
		streamId = ready->streamId;
		input = ready->port;
		kindProperty = new BeMportKindProperty;
		if (kindProperty == 0)
			break;
		if (!kindProperty->Set(BE_MPORT_KIND_OUTPUT) || !properties->Add(kindProperty)) {
			delete kindProperty;
			break;
		}
		dataId = new BeAvDataIdProperty;
		if (dataId == 0)
			break;
		if (!dataId->Set(dataIdValue) || !properties->Add(dataId)) {
			delete dataId;
			break;
		}
		dataCap = new BeMportDataCapProperty;
		if (dataCap == 0)
			break;
		property = dataCap;
		if (dataCap->Set(0) && properties->Add(dataCap)) {
			elemId = new BeAvsyncElemIdProperty;
			property = elemId;
			if (elemId != 0 && elemId->Set(streamId) && properties->Add(elemId)) {
				elemKind = new BeAvsyncElemKindProperty;
				property = elemKind;
				if (elemKind != 0 && elemKind->Set(streamKind) && properties->Add(elemKind)) {
					inport = new BeAvsyncInportPtrProperty;
					property = inport;
					if (inport != 0 && inport->Set(static_cast<BeMport *>(input)) &&
					    properties->Add(inport)) {
						port = component->CreatePort(properties);
						if (port == 0)
							break;
						delete properties;
						BeAvsyncPortMessage enable(BE_AVSYNC_MESSAGE_ENABLE);

						enable.m_request.port = port;
						beComponentDeliver(component, &enable);
						return port;
					}
				}
			}
			if (property == 0)
				break;
		}
		delete property;
	} while (0);
	delete properties;
	return 0;
}

bool BeStreamPlayer::ConnectPort(BeAvComponent *sender, BePortEventData *data)
{
	BePortBase *input;

	switch (data->descKind) {
	case BE_KIND_AVSYNC: {
		SceUInt64 dataId = data->port->GetProperties()->Find("avdataid")->GetValue(0)->value.uint64Value;

		if (dataId != BE_AVDATAID_VFRAME && dataId != BE_AVDATAID_AFRAME)
			return false;
		if (m_avsync == 0) {
			m_avsync = CreateAvsync(this);
			if (m_avsync == 0)
				return false;
		}
		input = CreateAvsyncPort(m_avsync, dataId);
		if (input != 0 && BePortBase::Connect(data->port, input))
			return true;
		DropComponent(&m_avsync);
		break;
	}
	case BE_KIND_AFRAMEBUF:
		if (m_aframebuf == 0) {
			m_aframebuf = CreateAframebuf(m_params.aframebufCount, m_params.aframebufHoldCount, this);
			if (m_aframebuf == 0)
				return false;
		}
		input = CreateAframebufPort(m_aframebuf);
		if (input != 0 && BePortBase::Connect(data->port, input))
			return true;
		DropComponent(&m_aframebuf);
		break;
	case BE_KIND_AUBUF:
		if (m_aubuf == 0) {
			m_aubuf = CreateAubuf(m_streamKind, BE_AVDATAID_IGNBOUND, this);
			if (m_aubuf == 0)
				return false;
		}
		input = CreateAubufPort(m_aubuf);
		if (input != 0 && BePortBase::Connect(data->port, input))
			return true;
		DropComponent(&m_aubuf);
		break;
	case BE_KIND_MP3DEC:
		if (m_decoder == 0) {
			m_decoder = CreateMp3Dec(BE_STREAM_PLAYER_MP3_VERSION, this);
			if (m_decoder != 0) {
				input = CreateDecoderPort(m_decoder);
				if (input != 0 && BePortBase::Connect(data->port, input))
					return true;
				DropComponent(&m_decoder);
			}
		}
		break;
	case BE_KIND_AACDEC:
		if (m_decoder == 0) {
			BeProperty *aubuf;

			/* An AU buffer that keeps the access units' bounds hands on raw AAC, the rest ADTS. */
			if (sender != 0 && sender->m_properties != 0 &&
			    sender->m_properties->Find("aubuf") != 0 &&
			    sender->m_properties->Find("aubuf")->GetValue(0) != 0 &&
			    sender->m_properties->Find("aubuf")->GetValue(0)->value.uint64Value != BE_AVDATAID_IGNBOUND)
				m_decoder = CreateAacDec(0, this);
			else
				m_decoder = CreateAacDec(1, this);
			if (m_decoder == 0)
				return false;
		}
		input = CreateDecoderPort(m_decoder);
		if (input != 0 && BePortBase::Connect(data->port, input))
			return true;
		DropComponent(&m_decoder);
		break;
	default:
		break;
	}
	return false;
}

bool BeStreamPlayer::OnEvent(BeObject *sender, BeEvent *event)
{
	bool result = false;
	uint32_t id = 0;

	if (event != 0)
		id = event->m_id;
	switch (id) {
	case BE_EVENT_LASTFRAME_DECODED:
	case BE_EVENT_PROBE_CMD:
		return true;
	case BE_EVENT_AVSYNC_READY_OUT: {
		BeAvsyncReady *ready = &static_cast<BeAvsyncReadyEvent *>(event)->m_data;

		if (beStreamKindIsDemux(ready->streamKind))
			m_audioPort = CreateAvsyncOutputPort(m_avsync, ready);
		result = true;
		break;
	}
	case BE_EVENT_PORT_TO_CONNECT:
		ConnectPort(static_cast<BeAvComponent *>(sender), &static_cast<BePortEvent *>(event)->m_data);
		return true;
	default:
		break;
	}
	return result;
}

BePortBase *BeStreamPlayer::CreateStreamOutputPort(BeAvComponent *component)
{
	return beCreateStreamPort(component, BE_MPORT_KIND_OUTPUT);
}

BePortBase *BeStreamPlayer::CreateVframebufPort(BeAvComponent *vframebuf)
{
	return beCreateStreamPort(vframebuf, BE_MPORT_KIND_INPUT, BE_AVDATAID_VFRAME);
}
