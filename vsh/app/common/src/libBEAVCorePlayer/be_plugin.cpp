/*
 * BECore's plugins: the registry of the host's plugin creators by kind and tag, and the plugins
 * that hand access units on to an output port ("usebound", "ignbound" and the H.264 filter).
 */
#include "be_kind.h"
#include "be_stream_kind.h"
#include "be_object_manager.h"
#include "be_plugin.h"
#include "be_avc_config.h"
#include "be_mem.h"

BePluginRegistry *g_bePluginRegistry;
SceUChar8 g_bePluginRegistryIsShared;

static uint32_t bePluginKindHash(const int &kind);
static uint32_t bePluginTagHash(const SceUInt64 &tag);

BePlugin *BePluginRegistry::Create(int kind, SceUInt64 tag)
{
	BePlugin *plugin = 0;
	BePluginCreator creator = Find(kind, tag);

	if (creator == 0) {
		bool source;

		switch (kind) {
		case BE_KIND_FILESRC ... BE_KIND_ISTREAMSRC:
			source = true;
			break;
		default:
			source = g_beIsSourceStreamKind != 0 && g_beIsSourceStreamKind(kind);
			break;
		}
		if (source) {
			creator = Find(BE_PLUGIN_ANY_SOURCE, tag);
		} else {
			bool demux;

			switch (kind) {
			case BE_KIND_MP4DEC ... BE_PLUGIN_LAST_DEMUX_KIND:
				demux = true;
				break;
			default:
				demux = g_beIsDemuxStreamKind != 0 && g_beIsDemuxStreamKind(kind);
				break;
			}
			if (demux)
				creator = Find(BE_PLUGIN_ANY_DEMUX, tag);
		}
	}
	if (creator != 0)
		plugin = creator(kind, tag);
	return plugin;
}

BePlugin *beCreatePlugin(int kind, SceUInt64 tag)
{
	BePlugin *plugin = 0;

	if (g_bePluginRegistry != 0) {
		plugin = g_bePluginRegistry->Create(kind, tag);
		if (plugin != 0)
			plugin->m_tag = tag;
	}
	return plugin;
}

BePluginRegistry::BePluginRegistry()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_interfaceKind = BE_PLUGIN_REGISTRY_KIND;
	m_kinds.Init(BE_PLUGIN_REGISTRY_BUCKETS, bePluginKindHash, DeleteTags);
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(m_interfaceKind, this);
}

bool bePluginRegistryCreate(void)
{
	if (g_beObjectManager != 0) {
		g_bePluginRegistry = static_cast<BePluginRegistry *>(
			g_beObjectManager->Find(BE_PLUGIN_REGISTRY_KIND));
		if (g_bePluginRegistry == 0)
			g_bePluginRegistry = new BePluginRegistry;
		if (g_bePluginRegistry != 0)
			g_bePluginRegistryIsShared = g_beObjectManagerIsHost;
	} else if (g_bePluginRegistry == 0) {
		g_bePluginRegistry = new BePluginRegistry;
		if (g_bePluginRegistry != 0)
			g_bePluginRegistryIsShared = 0;
	}
	return g_bePluginRegistry != 0;
}

bool bePluginRegistryDestroy(void)
{
	if (g_beObjectManager == 0 || !g_beObjectManagerIsHost) {
		if (g_bePluginRegistry != 0 && !g_bePluginRegistryIsShared) {
			delete g_bePluginRegistry;
			g_bePluginRegistry = 0;
		} else {
			g_bePluginRegistry = 0;
		}
	} else {
		g_bePluginRegistry = 0;
	}
	g_bePluginRegistryIsShared = 0;
	return true;
}

BePluginRegistry::~BePluginRegistry()
{
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
	m_kinds.Term(true);
}

bool BePluginRegistry::Register(int kind, SceUInt64 tag, BePluginCreator creator)
{
	bool result = false;
	BePluginTagMap *tags;

	if (creator == 0)
		return result;
	tags = m_kinds.Get(kind);
	if (tags == 0) {
		tags = new BePluginTagMap;
		if (tags == 0)
			return result;
		if (!tags->Init(BE_PLUGIN_TAG_BUCKETS, bePluginTagHash, ReleaseCreator) ||
		    !m_kinds.Put(kind, tags)) {
			delete tags;
			return result;
		}
	}
	result = tags->Put(tag, creator);
	return result;
}

bool BePluginRegistry::Unregister(int kind, SceUInt64 tag)
{
	bool result = false;
	BePluginTagMap *tags = m_kinds.Get(kind);

	if (tags != 0) {
		result = tags->Remove(tag, false);
		if (tags->IsEmpty())
			m_kinds.Remove(kind, true);
	}
	return result;
}

static uint32_t bePluginKindHash(const int &kind)
{
	return (uint32_t)kind % BE_PLUGIN_REGISTRY_BUCKETS;
}

static uint32_t bePluginTagHash(const SceUInt64 &tag)
{
	return (uint32_t)(tag ^ (tag >> 32)) % BE_PLUGIN_TAG_BUCKETS;
}

bool BeIgnboundPlugin::Run(BePluginInput *input)
{
	BeComponentDescRegistry *registry = g_beComponentDescRegistry;
	BePortBase *port;
	BePayload *payload;
	BeComponentLink *link;
	int count;

	if (registry == 0)
		return false;
	port = input->port;
	if (port == 0)
		return false;
	count = 0;
	if (!port->GetFreeCount(&count) || count <= 0)
		return false;
	payload = new BePayload;
	if (payload == 0)
		return false;
	link = 0;
	if (input->hasTimes) {
		link = registry->Create(BE_DESC_KIND_AU);
		if (link != 0) {
			BeAuDesc *desc = (BeAuDesc *)link->m_desc;
			BeComponentLink *next;

			if (desc != 0) {
				desc->m_data.streamKind = m_streamKind;
				desc->m_data.streamId = input->streamId;
				g_beOsClib.memcpy(&desc->m_data.times, &input->times, sizeof(desc->m_data.times));
			}
			if (input->hasSequence) {
				next = registry->Create(BE_DESC_KIND_AU_SEQUENCE);
				if (next != 0) {
					BeAuSequenceDesc *sequence = (BeAuSequenceDesc *)next->m_desc;

					if (sequence != 0) {
						sequence->m_data.sequence = input->sequence;
						link->Append(next);
					} else {
						registry->Release(next);
					}
				}
			}
			if (!m_started) {
				next = registry->Create(BE_DESC_KIND_AU_FIRST);
				if (next != 0) {
					if (next->m_desc != 0)
						link->Append(next);
					else
						registry->Release(next);
				}
			}
		}
	}
	if (payload->Set(input->data, input->size, 0, BE_PAYLOAD_TAG_ESSTREAM, link, 0) &&
	    input->port->Push(payload, 0)) {
		if (input->port->Flush()) {
			m_started = true;
			return true;
		}
	} else {
		if (link != 0)
			registry->Release(link);
		delete payload;
	}
	return false;
}

/* A NAL unit's length field, read big-endian into the low bytes of value. */
typedef union BeNalLength {
	uint32_t value;
	uint8_t bytes[4];
} BeNalLength;

static inline void beNalLengthToHost(BeNalLength *length)
{
	length->bytes[0] ^= length->bytes[3];
	length->bytes[3] ^= length->bytes[0];
	length->bytes[0] ^= length->bytes[3];
	length->bytes[1] ^= length->bytes[2];
	length->bytes[2] ^= length->bytes[1];
	length->bytes[1] ^= length->bytes[2];
}

BeAvcBsfPlugin::~BeAvcBsfPlugin()
{
	if (m_config != 0) {
		beFree(m_config);
		m_config = 0;
		m_configSize = 0;
		m_configCapacity = 0;
	}
	if (m_buffer != 0) {
		beFree(m_buffer);
		m_buffer = 0;
		m_bufferCapacity = 0;
	}
}

void BeAvcBsfPlugin::SetParam(const BePluginParam *param)
{
	if (param != 0 && param->streamKind == BE_PLUGIN_STREAM_AVC) {
		if (param->tag == BE_PLUGIN_PARAM_AVCBSFC && param->size == sizeof(BeAvcBsfConfig)) {
			const BeAvcBsfConfig *bsf = (const BeAvcBsfConfig *)param->data;

			m_nalLengthSize = bsf->nalLengthSize;
			if (m_configCapacity < bsf->configSize) {
				uint8_t *config = (uint8_t *)beMalloc(bsf->configSize);
				uint8_t *old = m_config;

				if (config != 0) {
					m_config = config;
					g_beOsClib.memcpy(config, bsf->config, bsf->configSize);
					m_configSize = bsf->configSize;
					m_configCapacity = bsf->configSize;
					if (old != 0)
						beFree(old);
				}
			} else {
				g_beOsClib.memcpy(m_config, bsf->config, bsf->configSize);
				m_configSize = bsf->configSize;
			}
		} else if (param->tag == BE_PLUGIN_PARAM_AVCCMP4 && param->size == sizeof(IsoBox *) &&
			   *(IsoBox *const *)param->data != 0) {
			BeAvcConfig avc(*(IsoBox *const *)param->data);
			int spsCount = avc.GetSpsCount();
			int ppsCount = avc.GetPpsCount();
			uint8_t startCode[4];
			uint32_t size;
			uint32_t offset;
			int index;

			startCode[0] = 0;
			startCode[1] = 0;
			startCode[2] = 0;
			startCode[3] = 1;
			size = avc.GetSpsTotalLength() + 4 * spsCount + 4 * ppsCount + avc.GetPpsTotalLength();
			if (m_configCapacity < size) {
				uint8_t *config = (uint8_t *)beMalloc(size);
				uint8_t *old = m_config;

				if (config == 0)
					return;
				m_config = config;
				m_configCapacity = size;
				if (old != 0)
					beFree(old);
			}
			offset = 0;
			for (index = 0; index < spsCount && offset < size; index++) {
				int length = 0;

				g_beOsClib.memcpy(&m_config[offset], startCode, sizeof(startCode));
				offset += sizeof(startCode);
				g_beOsClib.memcpy(&m_config[offset], avc.GetSps(index, &length), length);
				offset += length;
			}
			for (index = 0; index < ppsCount && offset < size; index++) {
				int length = 0;

				g_beOsClib.memcpy(&m_config[offset], startCode, sizeof(startCode));
				offset += sizeof(startCode);
				g_beOsClib.memcpy(&m_config[offset], avc.GetPps(index, &length), length);
				offset += length;
			}
			m_configSize = offset;
			m_nalLengthSize = avc.GetNalLengthSize();
		}
	}
	m_configSent = false;
	m_started = false;
}

bool BeAvcBsfPlugin::Run(BePluginInput *input)
{
	BeComponentDescRegistry *registry = g_beComponentDescRegistry;
	uint8_t startCode[4];
	BeNalLength length;
	uint32_t lengthSize;
	uint32_t inOffset;
	uint32_t outOffset;
	uint32_t outSize;
	bool idr;

	if (registry == 0 || input->port == 0)
		return false;
	lengthSize = m_nalLengthSize;
	startCode[0] = 0;
	startCode[1] = 0;
	startCode[2] = 0;
	startCode[3] = 1;
	if (lengthSize < 1 || lengthSize > sizeof(length))
		return false;

	/* the size of the byte stream: a start code in place of each length field */
	outSize = 0;
	idr = false;
	if (input->size != 0) {
		inOffset = 0;
		do {
			length.value = 0;
			g_beOsClib.memcpy(&length.bytes[sizeof(length) - lengthSize], &input->data[inOffset],
				lengthSize);
			beNalLengthToHost(&length);
			lengthSize = m_nalLengthSize;
			if ((input->data[inOffset + lengthSize] & BE_AVC_NAL_TYPE_MASK) == BE_AVC_NAL_IDR)
				idr = true;
			inOffset += lengthSize + length.value;
			outSize += length.value + sizeof(startCode);
			if (inOffset > input->size)
				outSize -= inOffset - input->size;
		} while (inOffset < input->size);
	}
	if (idr || !m_configSent)
		outSize += m_configSize;
	if (m_buffer == 0 || outSize > m_bufferCapacity) {
		if (m_buffer != 0) {
			beFree(m_buffer);
			m_buffer = 0;
		}
		m_buffer = (uint8_t *)beMalloc(outSize);
		if (m_buffer == 0)
			return false;
		m_bufferCapacity = outSize;
	}

	/* the SPS and PPS units go first, after an access unit delimiter */
	inOffset = 0;
	outOffset = 0;
	if (idr || !m_configSent) {
		uint32_t prefix = 0;

		length.value = 0;
		g_beOsClib.memcpy(&length.bytes[sizeof(length) - m_nalLengthSize], input->data, m_nalLengthSize);
		beNalLengthToHost(&length);
		lengthSize = m_nalLengthSize;
		if ((input->data[lengthSize] & BE_AVC_NAL_TYPE_MASK) == BE_AVC_NAL_AUD) {
			g_beOsClib.memcpy(m_buffer, startCode, sizeof(startCode));
			g_beOsClib.memcpy(&m_buffer[sizeof(startCode)], &input->data[lengthSize], length.value);
			prefix = length.value + sizeof(startCode);
			inOffset = length.value + lengthSize;
		}
		g_beOsClib.memcpy(&m_buffer[prefix], m_config, m_configSize);
		m_configSent = true;
		outOffset = prefix + m_configSize;
	}
	while (inOffset < input->size) {
		uint32_t start;

		length.value = 0;
		g_beOsClib.memcpy(&length.bytes[sizeof(length) - m_nalLengthSize],
			&input->data[inOffset], m_nalLengthSize);
		beNalLengthToHost(&length);
		start = inOffset + m_nalLengthSize;
		g_beOsClib.memcpy(&m_buffer[outOffset], startCode, sizeof(startCode));
		outOffset += sizeof(startCode);
		if (start + length.value > input->size)
			length.value = input->size - start;
		g_beOsClib.memcpy(&m_buffer[outOffset], &input->data[start], length.value);
		inOffset = start + length.value;
		outOffset += length.value;
	}

	if (registry != 0 && input->port != 0) {
		BePortBase *port = input->port;
		int count = 0;

		if (port->GetFreeCount(&count) && count > 0) {
			BePayload *payload = new BePayload;

			if (payload != 0) {
				BeComponentLink *link = 0;

				if (input->hasTimes) {
					link = registry->Create(BE_DESC_KIND_AU);
					if (link != 0) {
						BeAuDesc *desc = (BeAuDesc *)link->m_desc;
						BeComponentLink *next;

						if (desc != 0) {
							desc->m_data.streamKind = BE_PLUGIN_STREAM_AVC;
							desc->m_data.streamId = input->streamId;
							g_beOsClib.memcpy(&desc->m_data.times, &input->times,
								sizeof(desc->m_data.times));
						}
						if (input->hasSequence) {
							next = registry->Create(BE_DESC_KIND_AU_SEQUENCE);
							if (next != 0) {
								BeAuSequenceDesc *sequence = (BeAuSequenceDesc *)next->m_desc;

								if (sequence != 0) {
									sequence->m_data.sequence = input->sequence;
									link->Append(next);
								} else {
									registry->Release(next);
								}
							}
						}
						if (!m_started) {
							next = registry->Create(BE_DESC_KIND_AU_FIRST);
							if (next != 0) {
								if (next->m_desc != 0)
									link->Append(next);
								else
									registry->Release(next);
							}
						}
					}
				}
				if (payload->Set(m_buffer, outOffset, 0, BE_PAYLOAD_TAG_ESSTREAM, link, 0) &&
				    input->port->Push(payload, 0)) {
					if (input->port->Flush()) {
						m_started = true;
						return true;
					}
				} else {
					if (link != 0)
						registry->Release(link);
					delete payload;
				}
			}
		}
	}
	return false;
}

BeAvcBsfPlugin::BeAvcBsfPlugin()
{
	m_nalLengthSize = 4;
	m_config = 0;
	m_configSize = 0;
	m_configCapacity = 0;
	m_buffer = 0;
	m_bufferCapacity = 0;
	m_configSent = false;
	m_started = false;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}
