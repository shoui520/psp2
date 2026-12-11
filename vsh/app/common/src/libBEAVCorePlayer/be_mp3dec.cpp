/*
 * The MP3 decoder component: see be_mp3dec.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include <audiodec.h>
#include <codecengine.h>
#include <kernel/sysmem/memblock.h>
#include "be_mp3dec.h"
#include "be_aframebuf_property.h"
#include "be_au_desc.h"
#include "be_auman.h"
#include "be_codec_property.h"
#include "be_mp3_unmapmem_property.h"
#include "be_mport_property.h"

BePropertySet *g_beMp3decCapabilities;

static BeAvComponent *beMp3decCreate(int kind, BePropertySet *properties);
static int beMp3decThreadEntry(SceSize argSize, void *argBlock);

BeMp3dec::BeMp3dec()
{
	m_inPort = 0;
	m_outPort = 0;
	m_mutex = 0;
	m_flags = 0;
	m_thread = 0;
	m_memBlock = -1;
	m_unmapBlock = -1;
	m_context = 0;
	m_kind = BE_KIND_MP3DEC;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeMp3dec::DeleteDecoderExternal()
{
	SceUIntVAddr context = 0;
	int result;

	result = sceAudiodecDeleteDecoderExternal(&m_ctrl, &context);
	if (m_unmapBlock > 0) {
		if (m_context != 0)
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_context);
		result = sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
		m_unmapBlock = -1;
		m_context = 0;
	}
	if (m_memBlock > 0) {
		sceKernelFreeMemBlock(m_memBlock);
		m_memBlock = -1;
	}
	return result == 0;
}

bool BeMp3dec::Close()
{
	SceUInt8 unmapMem = 0;

	if (m_properties != 0 && m_properties->Find("mp3-initwith-unmapmem") != 0)
		unmapMem = m_properties->Find("mp3-initwith-unmapmem")->GetValue(0)->value.uint8Value;
	if (m_thread != 0) {
		m_flags = 0;
		m_mutex->Lock();
		m_mutex->Signal(BE_MP3DEC_COND_PLAYING);
		m_mutex->Signal(BE_MP3DEC_COND_FLUSHING);
		m_mutex->Signal(BE_MP3DEC_COND_FLUSHED);
		m_mutex->Signal(1);
		m_mutex->Signal(BE_MP3DEC_COND_PAUSED);
		m_mutex->Unlock();
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	if (m_outPort != 0) {
		delete m_outPort;
		m_outPort = 0;
	}
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	m_owner = 0;
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	if (unmapMem == 1)
		return DeleteDecoderExternal();
	if (sceAudiodecDeleteDecoder(&m_ctrl) == 0)
		return true;
	return false;
}

BeMp3dec::~BeMp3dec()
{
	Close();
}

bool BeMp3dec::CreateDecoderExternal()
{
	int contextSize;
	void *base;

	contextSize = sceAudiodecGetContextSize(&m_ctrl, SCE_AUDIODEC_TYPE_MP3);
	if (contextSize <= 0 ||
	    (m_memBlock = sceKernelAllocMemBlock("SceBeMp3DecBufBlock",
						 SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW,
						 BE_MP3DEC_BLOCK_SIZE(contextSize), 0)) < 0)
		return false;
	base = 0;
	if (sceKernelGetMemBlockBase(m_memBlock, &base) < 0) {
		/* Sony's: the freed block's id stays in m_memBlock */
		sceKernelFreeMemBlock(m_memBlock);
		m_unmapBlock = -1;
		return false;
	}
	m_unmapBlock = sceCodecEngineOpenUnmapMemBlock(base, BE_MP3DEC_BLOCK_SIZE(contextSize));
	if (m_unmapBlock < 0) {
		sceKernelFreeMemBlock(m_memBlock);
		m_memBlock = -1;
		return false;
	}
	m_context = sceCodecEngineAllocMemoryFromUnmapMemBlock(m_unmapBlock, contextSize,
							       BE_MP3DEC_CONTEXT_ALIGN);
	if (m_context == 0) {
		sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
		m_unmapBlock = -1;
		sceKernelFreeMemBlock(m_memBlock);
		m_memBlock = -1;
		return false;
	}
	if (sceAudiodecCreateDecoderExternal(&m_ctrl, SCE_AUDIODEC_TYPE_MP3, m_context, contextSize) < 0) {
		sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
		m_unmapBlock = -1;
		sceKernelFreeMemBlock(m_memBlock);
		m_memBlock = -1;
		return false;
	}
	return true;
}

bool BeMp3dec::Open(BePropertySet *properties, BeEventListener *owner)
{
	BeProperty *versionProperty;
	BeProperty *channelsProperty;
	BeProperty *unmapMemProperty;
	BeProperty *priorityProperty;
	BeProperty *stackSizeProperty;
	SceUInt32 version;
	SceUInt32 channels;
	SceUInt8 unmapMem;
	int priority;
	SceSize stackSize;

	if (g_beMp3decCapabilities != 0)
		g_beMp3decCapabilities->AcceptsAll(properties);
	m_inPort = 0;
	m_outPort = 0;
	m_properties = new BePropertySet;
	if (m_properties == 0)
		return false;
	if (!m_properties->Init()) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	if (!properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create(BE_MP3DEC_COND_COUNT) < 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	versionProperty = properties->Find("mp3-version");
	channelsProperty = properties->Find("a-chcnt");
	unmapMemProperty = properties->Find("mp3-initwith-unmapmem");
	if (versionProperty == 0 || versionProperty->GetValue(0) == 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	version = versionProperty->GetValue(0)->value.uint32Value;
	channels = BE_MP3DEC_CHANNELS;
	if (channelsProperty != 0 && channelsProperty->GetValue(0) != 0)
		channels = channelsProperty->GetValue(0)->value.uint32Value;
	unmapMem = 0;
	if (unmapMemProperty != 0 && unmapMemProperty->GetValue(0) != 0)
		unmapMem = unmapMemProperty->GetValue(0)->value.uint8Value;
	g_beClibMemset(&m_ctrl, 0, sizeof(m_ctrl));
	g_beClibMemset(&m_info, 0, sizeof(m_info));
	m_ctrl.pInfo = &m_info;
	m_info.mp3.ch = channels;
	m_info.mp3.size = sizeof(m_info.mp3);
	m_info.mp3.version = version;
	m_ctrl.size = sizeof(m_ctrl);
	m_ctrl.wordLength = BE_MP3DEC_SAMPLE_SIZE;
	if (unmapMem == 0) {
		if (sceAudiodecCreateDecoder(&m_ctrl, SCE_AUDIODEC_TYPE_MP3) < 0) {
			if (m_mutex != 0) {
				delete m_mutex;
				m_mutex = 0;
			}
			if (m_properties != 0)
				delete m_properties;
			m_properties = 0;
			return false;
		}
		priorityProperty = properties->Find("thread-prio");
		stackSizeProperty = properties->Find("thread-stacksize");
		priority = BE_MP3DEC_THREAD_PRIORITY;
		stackSize = BE_MP3DEC_THREAD_STACK_SIZE;
		if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
			priority = priorityProperty->GetValue(0)->value.int32Value;
		if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
			stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
		m_owner = owner;
		m_flags = BE_MP3DEC_RUNNING;
		m_thread = beOsThreadCreate("SceBeMp3DecThread", beMp3decThreadEntry, this, stackSize);
		if (m_thread < 0) {
			sceAudiodecDeleteDecoder(&m_ctrl);
			if (m_mutex != 0) {
				delete m_mutex;
				m_mutex = 0;
			}
			if (m_properties != 0)
				delete m_properties;
			m_properties = 0;
			m_thread = 0;
			m_flags = 0;
			return false;
		}
		beOsSetThreadPriority(m_thread, priority);
	} else if (unmapMem == 1) {
		if (!CreateDecoderExternal()) {
			if (m_mutex != 0) {
				delete m_mutex;
				m_mutex = 0;
			}
			if (m_properties != 0)
				delete m_properties;
			m_properties = 0;
			return false;
		}
		priorityProperty = properties->Find("thread-prio");
		stackSizeProperty = properties->Find("thread-stacksize");
		priority = BE_MP3DEC_THREAD_PRIORITY;
		stackSize = BE_MP3DEC_THREAD_STACK_SIZE;
		if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
			priority = priorityProperty->GetValue(0)->value.int32Value;
		if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
			stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
		m_owner = owner;
		m_flags = BE_MP3DEC_RUNNING;
		m_thread = beOsThreadCreate("SceBeMp3DecThread", beMp3decThreadEntry, this, stackSize);
		if (m_thread < 0) {
			DeleteDecoderExternal();
			if (m_mutex != 0) {
				delete m_mutex;
				m_mutex = 0;
			}
			if (m_properties != 0)
				delete m_properties;
			m_properties = 0;
			m_thread = 0;
			m_flags = 0;
			return false;
		}
		beOsSetThreadPriority(m_thread, priority);
	} else {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	return true;
}

bool BeMp3dec::OnPayloadArrived(int count, BePortBase *port)
{
	return port == m_inPort || port == 0;
}

bool BeMp3dec::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BeMp3dec::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BePortBase *BeMp3dec::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeMportNoProperty *number;
	BeMp3decInPort *inPort;
	BeMp3decOutPort *outPort;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
		inPort = 0;
		if (m_inPort == 0) {
			inPort = beMp3decInPortCreate(this);
			if (inPort != 0) {
				if (!inPort->Open(this, properties)) {
					delete inPort;
					return 0;
				}
				number = new BeMportNoProperty;
				if (number != 0 && number->Set(0) && inPort->AddProperty(number)) {
					m_inPort = inPort;
				} else {
					delete inPort;
					inPort = 0;
					if (number != 0)
						delete number;
				}
			}
		}
		return inPort;
	}
	outPort = 0;
	if (m_outPort == 0) {
		outPort = beMp3decOutPortCreate(this);
		if (outPort != 0) {
			if (!outPort->Open(this, properties)) {
				delete outPort;
				return 0;
			}
			number = new BeMportNoProperty;
			if (number != 0 && number->Set(0) && outPort->AddProperty(number)) {
				m_outPort = outPort;
			} else {
				delete outPort;
				outPort = 0;
				if (number != 0)
					delete number;
			}
		}
	}
	return outPort;
}

BePortBase *BeMp3dec::GetPort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *number;
	BePortBase *port = 0;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	number = properties->Find("mportno");
	if (number != 0 && kind->GetValueCount() == 1 && number->GetValueCount() == 1 &&
	    kind->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32 &&
	    number->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32) {
		if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT &&
		    number->GetValue(0)->value.uint32Value == 0) {
			port = m_inPort;
			if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
				return 0;
		} else if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_OUTPUT &&
			   number->GetValue(0)->value.uint32Value == 0) {
			port = m_outPort;
			if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
				return 0;
		}
	}
	return port;
}

static inline void beMp3decInportCapabilitiesDestroy(void)
{
	if (g_beMp3decInportCapabilities != 0) {
		delete g_beMp3decInportCapabilities;
		g_beMp3decInportCapabilities = 0;
	}
}

static inline void beMp3decOutportCapabilitiesDestroy(void)
{
	if (g_beMp3decOutportCapabilities != 0) {
		delete g_beMp3decOutportCapabilities;
		g_beMp3decOutportCapabilities = 0;
	}
}

/*
 * The input port's capabilities, made on first use: any port number and kind, access units,
 * no data cap.
 */
static inline BePropertySet *beMp3decInportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beMp3decInportCapabilities == 0) {
		g_beMp3decInportCapabilities = new BePropertySet;
		if (g_beMp3decInportCapabilities == 0)
			return 0;
		if (!g_beMp3decInportCapabilities->Init()) {
			beMp3decInportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beMp3decInportCapabilities;
		if (capabilities == 0)
			return 0;
		do {
			number = new BeMportNoProperty;
			if (number == 0)
				break;
			if (!number->SetSupported() || !capabilities->Add(number)) {
				delete number;
				break;
			}
			kind = new BeMportKindProperty;
			if (kind == 0)
				break;
			if (!kind->SetSupported() || !capabilities->Add(kind)) {
				delete kind;
				break;
			}
			dataId = new BeAvDataIdProperty;
			if (dataId == 0)
				break;
			if (!dataId->Set(BE_AVDATAID_ACESUNIT) || !capabilities->Add(dataId)) {
				delete dataId;
				break;
			}
			dataCap = new BeMportDataCapProperty;
			if (dataCap == 0)
				break;
			if (!dataCap->Set(0) || !capabilities->Add(dataCap)) {
				delete dataCap;
				break;
			}
			return g_beMp3decInportCapabilities;
		} while (0);
		beMp3decInportCapabilitiesDestroy();
		return 0;
	}
	return g_beMp3decInportCapabilities;
}

/*
 * The output port's capabilities, made on first use: any port number, kind, channel count,
 * sample rate, sample size and frame buffer size; audio frames, no data cap.
 */
static inline BePropertySet *beMp3decOutportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeProperty *portProperty;
	BeProperty *property;

	if (g_beMp3decOutportCapabilities == 0) {
		g_beMp3decOutportCapabilities = new BePropertySet;
		do {
			if (g_beMp3decOutportCapabilities == 0)
				break;
			if (!g_beMp3decOutportCapabilities->Init()) {
				beMp3decOutportCapabilitiesDestroy();
				break;
			}
			capabilities = g_beMp3decOutportCapabilities;
			do {
				if (capabilities == 0)
					break;
				portProperty = new BeMportNoProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportNoProperty *>(portProperty)->SetSupported() ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeMportKindProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportKindProperty *>(portProperty)->SetSupported() ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeAvDataIdProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_AFRAME) ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeMportDataCapProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportDataCapProperty *>(portProperty)->Set(0) ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				do {
					property = new BeAudioChannelCountProperty;
					if (property == 0 ||
					    !static_cast<BeAudioChannelCountProperty *>(property)->SetSupported() ||
					    !g_beMp3decOutportCapabilities->Add(property))
						break;
					property = new BeAudioSampleRateProperty;
					if (property == 0 ||
					    !static_cast<BeAudioSampleRateProperty *>(property)->SetSupported() ||
					    !g_beMp3decOutportCapabilities->Add(property))
						break;
					property = new BeAudioSampleSizeProperty;
					if (property == 0 ||
					    !static_cast<BeAudioSampleSizeProperty *>(property)->SetSupported() ||
					    !g_beMp3decOutportCapabilities->Add(property))
						break;
					property = new BeAframebufSizeProperty;
					if (property == 0 ||
					    !static_cast<BeAframebufSizeProperty *>(property)->SetSupported() ||
					    !g_beMp3decOutportCapabilities->Add(property))
						break;
					return g_beMp3decOutportCapabilities;
				} while (0);
				beMp3decOutportCapabilitiesDestroy();
				if (property != 0)
					delete property;
				return 0;
			} while (0);
			beMp3decOutportCapabilitiesDestroy();
		} while (0);
		return 0;
	}
	return g_beMp3decOutportCapabilities;
}

BeComponentCreator beMp3decComponentRegister(void)
{
	BePropertyValue priorities[2];
	BePropertyValue stackSizes[2];
	BeProperty *property;

	if (beMp3decInportCapabilitiesGet() == 0)
		return 0;
	if (beMp3decOutportCapabilitiesGet() == 0) {
		beMp3decInportCapabilitiesDestroy();
		return 0;
	}
	if (g_beMp3decCapabilities == 0) {
		g_beMp3decCapabilities = new BePropertySet;
		if (g_beMp3decCapabilities == 0 || !g_beMp3decCapabilities->Init()) {
			if (g_beMp3decCapabilities != 0)
				delete g_beMp3decCapabilities;
			g_beMp3decCapabilities = 0;
			return 0;
		}
		/* the decoder id, the stream's format, thread priority and stack size ranges, the context's place */
		do {
			property = new BeMp3AdecProperty;
			if (property == 0 || !g_beMp3decCapabilities->Add(property))
				break;
			property = new BeAudioChannelCountProperty;
			if (property == 0 ||
			    !static_cast<BeAudioChannelCountProperty *>(property)->SetSupported() ||
			    !g_beMp3decCapabilities->Add(property))
				break;
			property = new BeMp3VersionProperty;
			if (property == 0 || !static_cast<BeMp3VersionProperty *>(property)->SetSupported() ||
			    !g_beMp3decCapabilities->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (property == 0)
				break;
			priorities[0].type = BE_PROPERTY_TYPE_INT32;
			priorities[0].value.int32Value = 191;
			priorities[1].type = BE_PROPERTY_TYPE_INT32;
			priorities[1].value.int32Value = 1;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_RANGE_REVERSED, priorities, 2) ||
			    !g_beMp3decCapabilities->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (property == 0)
				break;
			stackSizes[0].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[0].value.uint32Value = 0x2000;
			stackSizes[1].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[1].value.uint32Value = 0x40000;
			if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_RANGE, stackSizes, 2) ||
			    !g_beMp3decCapabilities->Add(property))
				break;
			property = new BeMp3InitWithUnmapMemProperty;
			if (property == 0 ||
			    !static_cast<BeMp3InitWithUnmapMemProperty *>(property)->SetSupported() ||
			    !g_beMp3decCapabilities->Add(property))
				break;
			if (beComponentRegister(BE_KIND_MP3DEC, beMp3decCreate, g_beMp3decCapabilities) == true)
				return beMp3decCreate;
			return 0;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beMp3decCapabilities != 0)
			delete g_beMp3decCapabilities;
		g_beMp3decCapabilities = 0;
		return 0;
	}
	return 0;
}

void beMp3decComponentUnregister(void)
{
	beComponentUnregister(BE_KIND_MP3DEC);
	if (g_beMp3decCapabilities != 0) {
		delete g_beMp3decCapabilities;
		g_beMp3decCapabilities = 0;
	}
	if (g_beMp3decInportCapabilities != 0) {
		delete g_beMp3decInportCapabilities;
		g_beMp3decInportCapabilities = 0;
	}
	if (g_beMp3decOutportCapabilities != 0) {
		delete g_beMp3decOutportCapabilities;
		g_beMp3decOutportCapabilities = 0;
	}
}

bool BeMp3dec::HandleMessage(BeMessage *message, BePortBase *port)
{
	if (message == 0)
		return false;
	if (message->GetId() == BE_MESSAGE_REPORT_PORTS && m_outPort != 0 && m_outPort->m_peer == 0) {
		BePortEvent event;

		event.m_data.port = m_outPort;
		event.m_data.descKind = BE_DESC_KIND_AFRAME;
		beComponentSendEvent(this, &event);
	}
	return true;
}

bool BeMp3dec::HandleCommand(BeMessage *message)
{
	BeSeekMessage *seek;
	SceUInt32 frameSize;
	bool result;
	int id;

	if (message != 0) {
		result = true;
		id = message->GetId();
		switch (id) {
		case BE_COMMAND_PLAY:
			if (m_mutex != 0) {
				if ((m_flags & BE_MP3DEC_PLAYING) == 0) {
					m_mutex->Lock();
					m_flags |= BE_MP3DEC_COMMAND | BE_MP3DEC_PLAY_REQUEST;
					m_mutex->Wait(BE_MP3DEC_COND_PLAYING, 0);
					m_mutex->Unlock();
					if ((m_flags & BE_MP3DEC_PLAYING) == 0) {
						result = false;
						break;
					}
				}
				if (m_outPort == 0 && m_properties != 0) {
					/* the output port: frames of the stream's format, room for the largest */
					BePropertySet *portProperties = new BePropertySet;
					BePortEvent event;
					BeProperty *portProperty;
					BeProperty *property;
					SceUInt32 channels = BE_MP3DEC_CHANNELS;
					bool created = false;
					bool added = false;

					if (m_properties != 0 && m_properties->Find("a-chcnt") != 0)
						channels = m_properties->Find("a-chcnt")->GetValue(0)->value.uint32Value;
					frameSize = BE_MP3DEC_FRAME_SIZE * channels;
					do {
						if (portProperties == 0)
							break;
						if (!portProperties->Init())
							break;
						portProperty = new BeMportKindProperty;
						if (portProperty == 0)
							break;
						if (!static_cast<BeMportKindProperty *>(portProperty)->Set(BE_MPORT_KIND_OUTPUT) ||
						    !portProperties->Add(portProperty)) {
							delete portProperty;
							break;
						}
						portProperty = new BeAvDataIdProperty;
						if (portProperty == 0)
							break;
						if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_AFRAME) ||
						    !portProperties->Add(portProperty)) {
							delete portProperty;
							break;
						}
						portProperty = new BeMportDataCapProperty;
						if (portProperty == 0)
							break;
						if (!static_cast<BeMportDataCapProperty *>(portProperty)->Set(0) ||
						    !portProperties->Add(portProperty)) {
							delete portProperty;
							break;
						}
						do {
							property = new BeAudioChannelCountProperty;
							if (property == 0 ||
							    !static_cast<BeAudioChannelCountProperty *>(property)->Set(channels) ||
							    !portProperties->Add(property))
								break;
							property = new BeAudioSampleRateProperty;
							if (property == 0 ||
							    !static_cast<BeAudioSampleRateProperty *>(property)->Set(BE_MP3DEC_SAMPLE_RATE) ||
							    !portProperties->Add(property))
								break;
							property = new BeAudioSampleSizeProperty;
							if (property == 0 ||
							    !static_cast<BeAudioSampleSizeProperty *>(property)->Set(BE_MP3DEC_SAMPLE_SIZE) ||
							    !portProperties->Add(property))
								break;
							property = new BeAframebufSizeProperty;
							if (property == 0 ||
							    !static_cast<BeAframebufSizeProperty *>(property)->Set(frameSize) ||
							    !portProperties->Add(property))
								break;
							added = true;
						} while (0);
						if (!added) {
							if (property != 0)
								delete property;
							break;
						}
						if (CreatePort(portProperties) != 0 && m_outPort != 0) {
							event.m_data.port = m_outPort;
							event.m_data.descKind = BE_DESC_KIND_AFRAME;
							beComponentSendEvent(this, &event);
							created = true;
						}
					} while (0);
					if (!created) {
						if (m_outPort != 0) {
							delete m_outPort;
							m_outPort = 0;
						}
						result = false;
					}
					if (portProperties != 0)
						delete portProperties;
				}
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_PAUSE:
			if (m_mutex != 0) {
				if (m_flags & BE_MP3DEC_PLAYING) {
					m_mutex->Lock();
					m_flags |= BE_MP3DEC_COMMAND | BE_MP3DEC_PAUSE_REQUEST;
					m_mutex->Wait(BE_MP3DEC_COND_PAUSED, 0);
					m_mutex->Unlock();
					if (m_flags & BE_MP3DEC_PLAYING)
						result = false;
				}
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_PREPARE:
		case BE_COMMAND_DISCARD:
			break;
		case BE_COMMAND_FLUSH:
			if (m_mutex != 0) {
				m_mutex->Lock();
				m_flags |= BE_MP3DEC_COMMAND | BE_MP3DEC_FLUSH_REQUEST;
				m_mutex->Wait(BE_MP3DEC_COND_FLUSHING, 0);
				m_mutex->Unlock();
			} else {
				result = false;
			}
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
			break;
		case BE_COMMAND_SEEK:
			seek = static_cast<BeSeekMessage *>(message);
			if ((seek->m_seek.fields & BE_SEEK_HAS_TIME) || (seek->m_seek.fields & BE_SEEK_HAS_OTHER) ||
			    (seek->m_seek.fields & BE_SEEK_HAS_MODE)) {
				if (m_mutex != 0) {
					m_mutex->Lock();
					m_flags |= BE_MP3DEC_COMMAND | BE_MP3DEC_FLUSH_REQUEST;
					m_mutex->Wait(BE_MP3DEC_COND_FLUSHING, 0);
					m_mutex->Unlock();
				} else {
					result = false;
				}
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
			}
			break;
		default:
			break;
		}
		if (m_outPort != 0 && result && m_outPort->m_peer != 0)
			result = BePortBase::SendThrough(m_outPort, message->AddRef());
		switch (id) {
		case BE_COMMAND_PLAY:
		case BE_COMMAND_PAUSE:
		case BE_COMMAND_PREPARE:
		case BE_COMMAND_DISCARD:
			break;
		case BE_COMMAND_FLUSH:
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
			if (m_mutex != 0) {
				m_mutex->Lock();
				m_mutex->Signal(BE_MP3DEC_COND_FLUSHED);
				m_mutex->Unlock();
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_SEEK:
			seek = static_cast<BeSeekMessage *>(message);
			if ((seek->m_seek.fields & BE_SEEK_HAS_TIME) || (seek->m_seek.fields & BE_SEEK_HAS_OTHER) ||
			    (seek->m_seek.fields & BE_SEEK_HAS_MODE)) {
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
				if (m_mutex != 0) {
					m_mutex->Lock();
					m_mutex->Signal(BE_MP3DEC_COND_FLUSHED);
					m_mutex->Unlock();
				} else {
					result = false;
				}
			}
			break;
		default:
			break;
		}
	} else {
		result = false;
	}
	return result;
}

static BeAvComponent *beMp3decCreate(int kind, BePropertySet *properties)
{
	if (g_beMp3decCapabilities != 0 && kind == BE_KIND_MP3DEC &&
	    g_beMp3decCapabilities->AcceptsAll(properties))
		return new BeMp3dec;
	return 0;
}

void BeMp3dec::Run()
{
	void *buffer = 0;
	BePayloadOwner *bufferOwner = 0;
	BePayload *payload;
	int freeCount;
	BeComponentDescRegistry *registry;
	BeComponentLink *links;
	BeComponentLink *link;
	BeAuMp3FormatDesc *format;
	BeAudioFrameDesc *frame;
	BePayload *out;
	SceUInt32 channels;
	SceUInt32 sampleRate;
	SceUInt32 frameSize;
	SceUInt32 pcmSize;
	SceUInt32 streamChannels;
	SceUInt32 streamSampleRate;
	SceUInt32 version;
	SceUInt32 sampleSize;
	SceUInt8 unmapMem;
	bool changed;
	bool ended;
	int error;

	channels = BE_MP3DEC_CHANNELS;
	if (m_properties != 0 && m_properties->Find("a-chcnt") != 0)
		channels = m_properties->Find("a-chcnt")->GetValue(0)->value.uint32Value;
	unmapMem = 0;
	if (m_properties != 0 && m_properties->Find("mp3-initwith-unmapmem") != 0)
		unmapMem = m_properties->Find("mp3-initwith-unmapmem")->GetValue(0)->value.uint8Value;
	payload = 0;
	frameSize = BE_MP3DEC_FRAME_SIZE * channels;
	registry = g_beComponentDescRegistry;
	sampleRate = BE_MP3DEC_SAMPLE_RATE;
	ended = false;
	while ((m_flags & BE_MP3DEC_RUNNING) && registry != 0) {
		m_mutex->Lock();
		if ((m_flags & BE_MP3DEC_COMMAND) == BE_MP3DEC_COMMAND) {
			if (m_flags & BE_MP3DEC_PLAY_REQUEST) {
				m_flags &= ~BE_MP3DEC_PLAY_REQUEST;
				m_flags |= BE_MP3DEC_PLAYING;
				m_mutex->Signal(BE_MP3DEC_COND_PLAYING);
			}
			if (m_flags & BE_MP3DEC_FLUSH_REQUEST) {
				m_flags &= ~BE_MP3DEC_FLUSH_REQUEST;
				sceAudiodecClearContext(&m_ctrl);
				m_mutex->Signal(BE_MP3DEC_COND_FLUSHING);
				if (payload != 0) {
					delete payload;
					payload = 0;
				}
				m_mutex->Wait(BE_MP3DEC_COND_FLUSHED, 0);
				ended = false;
			}
			if (m_flags & BE_MP3DEC_PAUSE_REQUEST) {
				m_flags &= ~(BE_MP3DEC_PAUSE_REQUEST | BE_MP3DEC_PLAYING);
				m_mutex->Signal(BE_MP3DEC_COND_PAUSED);
			}
			m_flags &= ~BE_MP3DEC_COMMAND;
		}
		m_mutex->Unlock();
		beOsSleepMs(1);
		freeCount = 0;
		if (m_outPort != 0 && !m_outPort->GetFreeCount(&freeCount))
			m_outPort->Flush();
		if ((m_flags & BE_MP3DEC_PLAYING) == 0)
			continue;
		if (m_outPort == 0 || !m_outPort->GetFreeCount(&freeCount))
			continue;
		if (buffer == 0 && m_outPort->m_peer != 0 && m_outPort->m_peer->m_component != 0) {
			BeAudioFrameBufferMessage message;

			message.m_request.channels = channels;
			message.m_request.sampleRate = sampleRate;
			message.m_request.size = frameSize;
			message.m_request.buffer = &buffer;
			message.m_request.owner = &bufferOwner;
			BePortBase::SendThrough(m_outPort, &message);
		}
		if (!ended && payload == 0) {
			m_inPort->Fetch();
			if (!m_inPort->m_paused)
				m_inPort->Pull(&payload, 0);
		}
		if (buffer == 0 || payload == 0)
			continue;
		if (payload->m_links != 0) {
			/* the stream's format changes with this unit: a new decoder */
			links = payload->m_links;
			link = links->FindByKind(BE_DESC_KIND_AU_MP3_FORMAT);
			links->FindByKind(BE_DESC_KIND_AU_SEQUENCE);
			if (link != 0) {
				format = static_cast<BeAuMp3FormatDesc *>(link->m_desc);
				if (format != 0 && format->m_data.fields != 0) {
					streamChannels = m_ctrl.pInfo->mp3.ch;
					changed = false;
					streamSampleRate = sampleRate;
					version = m_ctrl.pInfo->mp3.version;
					if ((format->m_data.fields & BE_AU_MP3_FORMAT_VERSION) &&
					    version != format->m_data.version) {
						changed = true;
						version = format->m_data.version;
					}
					/* only Layer III streams go on */
					if ((format->m_data.fields & BE_AU_MP3_FORMAT_LAYER) &&
					    format->m_data.layer != BE_MP3DEC_LAYER3)
						break;
					if ((format->m_data.fields & BE_AU_MP3_FORMAT_SAMPLE_RATE) &&
					    sampleRate != format->m_data.sampleRate) {
						changed = true;
						streamSampleRate = format->m_data.sampleRate;
					}
					if ((format->m_data.fields &
					     (BE_AU_MP3_FORMAT_VERSION | BE_AU_MP3_FORMAT_SAMPLE_RATE)) ==
					    (BE_AU_MP3_FORMAT_VERSION | BE_AU_MP3_FORMAT_SAMPLE_RATE) &&
					    streamChannels != format->m_data.channels) {
						streamChannels = format->m_data.channels;
						changed = true;
					}
					if (changed) {
						if (unmapMem == 0) {
							sceAudiodecDeleteDecoder(&m_ctrl);
							m_ctrl.pInfo->mp3.ch = streamChannels;
							sampleRate = streamSampleRate;
							m_ctrl.pInfo->mp3.version = version;
							sceAudiodecCreateDecoder(&m_ctrl, SCE_AUDIODEC_TYPE_MP3);
						} else if (unmapMem == 1) {
							DeleteDecoderExternal();
							m_ctrl.pInfo->mp3.ch = streamChannels;
							sampleRate = streamSampleRate;
							m_ctrl.pInfo->mp3.version = version;
							CreateDecoderExternal();
						}
					}
				}
			}
		}
		error = 0;
		if (payload->m_data != 0) {
			m_ctrl.pEs = (SceUInt8 *)payload->m_data;
			m_ctrl.pPcm = buffer;
			error = sceAudiodecDecode(&m_ctrl);
		}
		if (error < 0) {
			BeDecodeErrorEvent event;

			event.m_data.streamKind = BE_STREAM_KIND_MP3;
			event.m_data.error = error;
			event.m_data.payload = payload;
			beComponentSendEvent(this, &event);
			if (payload->m_links != 0 && payload->m_links->FindByKind(BE_DESC_KIND_END) != 0) {
				/* the stream's last unit: a silent frame carries its descriptors on */
				out = new BePayload;
				link = registry->Duplicate(payload->m_links);
				if (out != 0 && link != 0 && link->m_desc != 0) {
					g_beClibMemset(buffer, 0, frameSize);
					if (out->Set(buffer, frameSize, BE_PAYLOAD_FLAG_BORROWED, BE_PAYLOAD_TAG_AFRAME,
						     link, bufferOwner) &&
					    m_outPort->Push(out, 0)) {
						out->m_length = frameSize;
						m_outPort->Flush();
					} else {
						delete out;
						registry->Release(link);
					}
				}
			}
			if (payload != 0) {
				delete payload;
				payload = 0;
			}
		} else {
			out = new BePayload;
			link = registry->Create(BE_DESC_KIND_AFRAME);
			if (payload->m_links != 0 && payload->m_links->FindByKind(BE_DESC_KIND_END) != 0)
				ended = true;
			if (out != 0 && link != 0 && link->m_desc != 0) {
				frame = static_cast<BeAudioFrameDesc *>(link->m_desc);
				pcmSize = m_ctrl.outputPcmSize;
				streamChannels = m_ctrl.pInfo->mp3.ch;
				frame->m_data.channels = streamChannels;
				sampleSize = m_ctrl.wordLength;
				frame->m_data.sampleSize = sampleSize;
				frame->m_data.sampleCount = pcmSize / ((sampleSize >> 3) * streamChannels);
				frame->m_data.sampleRate = sampleRate;
				frame->m_data.capacity = m_ctrl.maxPcmSize;
				if (payload->m_links != 0)
					link->Append(registry->Duplicate(payload->m_links));
				if (pcmSize == 0) {
					/* nothing came out: a silent frame */
					pcmSize = frameSize;
					g_beClibMemset(buffer, 0, frameSize);
				}
				if (out->Set(buffer, pcmSize, BE_PAYLOAD_FLAG_BORROWED, BE_PAYLOAD_TAG_AFRAME, link,
					     bufferOwner) &&
				    m_outPort->Push(out, 0)) {
					out->m_length = pcmSize;
					m_outPort->Flush();
					buffer = 0;
				} else {
					delete out;
					registry->Release(link);
				}
			} else {
				if (out != 0)
					delete out;
				if (link != 0)
					registry->Release(link);
			}
			if (payload != 0) {
				delete payload;
				payload = 0;
			}
		}
	}
	if (payload != 0)
		delete payload;
	m_flags = 0;
}

static int beMp3decThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BeMp3dec **)argBlock)->Run();
	return 0;
}
