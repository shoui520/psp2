/*
 * BECore's component factories: the functions a player engine builds its pipeline with. Each
 * component kind has a pair, one that creates and opens the component with the properties its
 * settings make, and one that creates one of its ports for the event that asked for it (a port
 * to connect, a stream the synchroniser got ready). A factory asks the engine for each setting
 * through the engine's BeParamProvider; the parameter table gives the threads' priorities and
 * stack sizes. The engines find the pairs by component kind in the factory registry.
 *
 * Sony's binary names none of these: the class, function and constant names are ours.
 */
#ifndef BE_COMPONENT_FACTORY_H
#define BE_COMPONENT_FACTORY_H

#include <scetypes.h>
#include "be_component.h"
#include "be_property.h"
#include "be_hash_map.h"
#include "be_mem.h"

class BeEventListener;
class BeEvent;
class BePortBase;

/*
 * Answers a factory's request for a setting by name; component is the upstream one the new
 * component is to connect to and event the event that asks for it, or 0. False when the setting
 * has no value.
 */
class BeParamProvider {
public:
	virtual ~BeParamProvider() {}
	virtual bool GetParam(const char *name, BeAvComponent *component, BeEvent *event,
		BePropertyValue *value) = 0;
};

/* The parameter table's thread settings of the components the factories make. */
#define BE_PARAM_TSDEC_RBUF_PACKET_SIZE		0
#define BE_PARAM_TSDEC_THREAD_PRIORITY		1
#define BE_PARAM_TSDEC_THREAD_STACK_SIZE	2
#define BE_PARAM_ISOBMFDEC_THREAD_PRIORITY	3
#define BE_PARAM_ISOBMFDEC_THREAD_STACK_SIZE	4
#define BE_PARAM_DEMUX_BUFFER_SIZE		5
#define BE_PARAM_SOURCE_BUFFER_SIZE		6
#define BE_PARAM_AACDEC_THREAD_PRIORITY		7
#define BE_PARAM_AACDEC_THREAD_STACK_SIZE	8
#define BE_PARAM_MP3DEC_THREAD_PRIORITY		9
#define BE_PARAM_MP3DEC_THREAD_STACK_SIZE	10
#define BE_PARAM_AVCDEC_THREAD_PRIORITY		11
#define BE_PARAM_AVCDEC_THREAD_STACK_SIZE	12
#define BE_PARAM_RINGBUF_THREAD_PRIORITY	13
#define BE_PARAM_RINGBUF_THREAD_STACK_SIZE	14
#define BE_PARAM_AVCDEC_PIXEL_TYPE		15
#define BE_PARAM_AVCDEC_MEM_BLOCK_TYPE		16
#define BE_PARAM_AUBUF_PROC_AU_MAX_RECUR	17
#define BE_PARAM_AVCDEC_INIT_WITH_UNMAP_MEM	18
#define BE_PARAM_AACDEC_INIT_WITH_UNMAP_MEM	19
#define BE_PARAM_MP3DEC_INIT_WITH_UNMAP_MEM	20
#define BE_PARAM_AFRAMEBUF_SIZE			21
#define BE_PARAM_ISOBMFDEC_DMUX_ORDER		22
#define BE_PARAM_PLAYABLE_TIME_THREAD_PRIORITY	23	/* the core player's playable-time thread */
#define BE_PARAM_PLAYABLE_TIME_THREAD_STACK_SIZE 24
#define BE_PARAM_ISOBMFDEC_START_TIMEOUT	26
#define BE_PARAM_AUDIO_START_LEVEL		29	/* the TS engine's AU buffer levels to play from */
#define BE_PARAM_VIDEO_START_LEVEL		30
#define BE_PARAM_AVCDEC_AU_INSERT_WAIT		31
#define BE_PARAM_AUDIO_WAIT_FOR_VIDEO		32	/* a flag: the TS engine drops audio before the video */

/* The range the MP4 demultiplexer's stream buffer is kept in. */
#define BE_STREAM_BUFFER_SIZE_MIN	0x40000
#define BE_STREAM_BUFFER_SIZE_MAX	0x4000000

/* The range an access-unit buffer's size is kept in. */
#define BE_AUBUF_SIZE_MIN	0x20000
#define BE_AUBUF_SIZE_MAX	0x2000000

/* The range a factory accepts for a component thread's stack size. */
#define BE_FACTORY_STACK_SIZE_MIN	0x2000
#define BE_FACTORY_STACK_SIZE_MAX	0x40000

BeAvComponent *beFactoryCreateIstreamsrc(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateIstreamsrcPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateRingbuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateRingbufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateTsdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateTsdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateIsobmfdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateIsobmfdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateAuman(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateAumanPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateAubuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateAubufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateAvcdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
/* The input port every decoder's port function makes: one taking coded access units. */
BePortBase *beFactoryCreateDecoderPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BePortBase *beFactoryCreateAvcdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
/* BECore has no MPEG-2 video decoder: its creator makes nothing. */
BeAvComponent *beFactoryCreateM2vdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateM2vdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);

BeAvComponent *beFactoryCreateAacdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateAacdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateMp3dec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateMp3decPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);

/* BECore has no AC-3, E-AC-3 or M2BC decoder: their creators make nothing. */
BeAvComponent *beFactoryCreateAc3dec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateAc3decPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateDdpdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateDdpdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateM2bcdec(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateM2bcdecPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateVframebuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);

BePortBase *beFactoryCreateVframebufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);
BeAvComponent *beFactoryCreateAframebuf(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateAframebufPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);

BeAvComponent *beFactoryCreateAvsync(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
/* Input ports for the video and audio frames, output ports for the streams it got ready. */
BePortBase *beFactoryCreateAvsyncPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);

BeAvComponent *beFactoryCreateClosedCaption(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
BePortBase *beFactoryCreateClosedCaptionPort(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);

typedef BeAvComponent *(*BeFactoryCreator)(BeAvComponent *component, BeEvent *event,
	BeEventListener *owner, BeParamProvider *provider);
typedef BePortBase *(*BeFactoryPortCreator)(BeAvComponent *component, BeAvComponent *peer,
	BeEvent *event, BeEventListener *owner, BeParamProvider *provider, SceUInt32 kind);

/* A component kind's factory pair. */
struct BeComponentFactory {
	BeFactoryCreator create;
	BeFactoryPortCreator createPort;
};

#define BE_COMPONENT_FACTORY_REGISTRY_KIND	1001001
#define BE_COMPONENT_FACTORY_REGISTRY_BUCKETS	16

/*
 * The factory pairs by component kind, shared through the object manager under
 * BE_COMPONENT_FACTORY_REGISTRY_KIND: the library's own and a second map Find looks in first.
 */
class BeComponentFactoryRegistry : public BeNamedObject {
public:
	virtual ~BeComponentFactoryRegistry();
	BeComponentFactoryRegistry();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_FACTORY_REGISTRY_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_FACTORY_REGISTRY_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/* Stores the library's factory pairs. */
	void RegisterBuiltins();
	/* Stores a copy of factory; the key is the input stream source's kind whatever kind says. */
	bool Register(int kind, const BeComponentFactory *factory);
	/* Drops kind from the map Find looks in first, copying its pair to factory. */
	bool Unregister(int kind, BeComponentFactory *factory);
	/* The pair of kind, or 0. */
	BeComponentFactory *Find(int kind);

	/* The maps' delete function: the pairs are copies. */
	static void ReleaseFactory(BeComponentFactory *factory)
	{
		if (factory != 0)
			beFree(factory);
	}

	int m_interfaceKind;
	BeHashMap<int, BeComponentFactory *> m_overrides;
	BeHashMap<int, BeComponentFactory *> m_factories;
};

/* The library's registry, 0 before beComponentFactoryRegistryCreate. */
extern BeComponentFactoryRegistry *g_beComponentFactoryRegistry;
/* Whether the registry is the host's (the library then leaves it alone). */
extern SceUChar8 g_beComponentFactoryRegistryIsShared;

/* Takes the host's registry from the object manager, otherwise makes the library's own. */
BeComponentFactoryRegistry *beComponentFactoryRegistryCreate(void);
void beComponentFactoryRegistryDestroy(void);

#endif
