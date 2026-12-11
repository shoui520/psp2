/*
 * The AVC decoder component (kind BE_KIND_AVCDEC): access units come in through its input port
 * and its thread decodes each with SceAvcdec into a buffer the component after its output port
 * lends, then pushes the pictures on in display order. The decoder's frame memory is a memory
 * block of the kind "avc-memblock-type" names or, with "avc-initwith-unmapmem", memory of a
 * block the component opens for the codec engine, which then holds the library's memory too.
 *
 * The thread and memory block names and the property names are Sony's; the class, member,
 * message and constant names are ours.
 */
#ifndef BE_AVCDEC_H
#define BE_AVCDEC_H

#include <stdint.h>
#include <scetypes.h>
#include <videodec.h>
#include <avcdec.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_adec.h"
#include "be_vdec.h"
#include "be_component.h"
#include "be_component_desc.h"
#include "be_component_info.h"
#include "be_message.h"
#include "be_mutex.h"
#include "be_port.h"
#include "be_property.h"

#define BE_AVCDEC_COND_COUNT		5
#define BE_AVCDEC_THREAD_PRIORITY	170
#define BE_AVCDEC_THREAD_STACK_SIZE	0x4000
#define BE_AVCDEC_REF_FRAMES		3
#define BE_AVCDEC_MAX_WIDTH		960
#define BE_AVCDEC_MAX_HEIGHT		544
/* the access units waiting for their pictures: room for this many, and as many more when full */
#define BE_AVCDEC_AU_COUNT		5
/* how often a unit the decoder has no room for is offered again: "avc-au-insert-wait" */
#define BE_AVCDEC_AU_INSERT_WAIT	1200
/* BeSeekRequest's mode before any seek carried one */
#define BE_AVCDEC_SEEK_MODE		100
/* the time the bit rate is measured over, in microseconds */
#define BE_AVCDEC_BITRATE_PERIOD	500000

/* The alignment of the library's memory and of the frame memory in the codec engine's block. */
#define BE_AVCDEC_LIBRARY_ALIGN		0x40000
#define BE_AVCDEC_FRAME_ALIGN		0x100000

/* Asks the decoder to take, or to tell, its decode mode. */
#define BE_MESSAGE_AVCDEC_SET_MODE	10000
#define BE_MESSAGE_AVCDEC_GET_MODE	10001

/* m_flags */
#define BE_AVCDEC_RUNNING		0x00000001
#define BE_AVCDEC_PLAYING		0x00000002
#define BE_AVCDEC_PAUSE_REQUEST		0x00000100
#define BE_AVCDEC_PLAY_REQUEST		0x00000200
#define BE_AVCDEC_FLUSH_REQUEST		0x00010000
#define BE_AVCDEC_COMMAND		0x80000000	/* a request waits for the thread */

/* m_mutex's condition variables */
#define BE_AVCDEC_COND_PLAYING		0
#define BE_AVCDEC_COND_FLUSHING		2	/* the thread dropped what it held */
#define BE_AVCDEC_COND_FLUSHED		3	/* the ports are empty: the thread may go on */
#define BE_AVCDEC_COND_PAUSED		4

/* The capabilities of the component and of its ports. */
extern BePropertySet *g_beAvcdecCapabilities;
extern BePropertySet *g_beAvcdecInportCapabilities;
extern BePropertySet *g_beAvcdecOutportCapabilities;

class BeAvcdecInPort : public BeMport {
public:
	BeAvcdecInPort();
	virtual ~BeAvcdecInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAvcdecInportCapabilities == 0 || !g_beAvcdecInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAvcdecInportCapabilities == 0)
			return false;
		return g_beAvcdecInportCapabilities->AcceptsAll(properties);
	}
};

class BeAvcdecOutPort : public BeMport {
public:
	BeAvcdecOutPort();
	virtual ~BeAvcdecOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAvcdecOutportCapabilities == 0 || !g_beAvcdecOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAvcdecOutportCapabilities == 0)
			return false;
		return g_beAvcdecOutportCapabilities->AcceptsAll(properties);
	}
};

/* What BE_MESSAGE_AVCDEC_SET_MODE brings and BE_MESSAGE_AVCDEC_GET_MODE takes back. */
class BeAvcdecModeRequest {
public:
	virtual ~BeAvcdecModeRequest() {}

	int mode;
};

class BeAvcdecModeMessage : public BeMessage {
public:
	BeAvcdecModeRequest m_request;
};

/*
 * An access unit the decoder took and has not put a picture out for yet: its picture type and
 * a copy of its descriptors, which the picture's payload carries on.
 */
class BeAvcdecAu : public BeNamedObject {
public:
	BeAvcdecAu()
	{
		m_pictureType = 0;
		m_links = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAvcdecAu() {}

	/* Gives the unit's descriptors back and deletes it. */
	static void Delete(BeAvcdecAu *au)
	{
		if (au != 0) {
			if (au->m_links != 0 && g_beComponentDescRegistry != 0)
				g_beComponentDescRegistry->Release(au->m_links);
			delete au;
		}
	}

	uint8_t m_pictureType;
	BeComponentLink *m_links;
};

class BeAvcdec : public BeDecoderComponent<BE_KIND_AVCDEC> {
public:
	BeAvcdec();
	virtual bool Close();
	virtual ~BeAvcdec();
	/* Makes the decoder and its thread; the video decoder library is initialized already. */
	bool CreateDecoder(BeEventListener *owner);
	/* Initializes the video decoder library, then makes the decoder and its thread. */
	bool InitLibraryAndCreateDecoder(BeEventListener *owner);
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	virtual bool GetInfo(BeComponentInfo *info);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	/* The bytes a frame of the pixel type takes. */
	SceUInt32 GetFrameSize(SceUInt32 pitch, SceUInt32 height, SceUInt32 pixelType);
	/* The pitch of a frame that wide. */
	SceUInt32 GetFramePitch(SceUInt32 width, SceUInt32 pixelType);
	virtual bool HandleCommand(BeMessage *message);
	/* Sets frame's sample aspect ratio from what picture's stream says. */
	void SetSampleAspectRatio(const SceAvcdecPictureForInterlaced *picture, BeVideoFrameData *frame);
	void Run();

	BeAvcdecInPort *m_inPort;
	BeAvcdecOutPort *m_outPort;
	SceUID m_thread;
	SceUInt32 m_flags;
	BeMutex *m_mutex;
	bool m_keyFound;		/* an I picture came out since the last flush */
	BeArray<BeAvcdecAu *> m_aus;	/* in the order of their presentation times */
	SceAvcdecCtrl m_ctrl;
	SceAvcdecQueryDecoderInfo m_query;
	SceAvcdecDecoderInfo m_info;
	int m_seekMode;			/* negative: every unit's pictures are taken out at once */
	SceUID m_memBlock;
	SceUID m_unmapBlock;
	SceUIntVAddr m_frameMemory;	/* the codec engine's memory the frames are decoded in */
	SceInt64 m_bitrate;		/* bits per second over the last half second */
	int m_decodeMode;		/* negative: every unit is decoded on its own */
	bool m_libraryInitialized;
};

/* The component's ports, made for component. */
BeAvcdecInPort *beAvcdecInPortCreate(BeAvcdec *component);
BeAvcdecOutPort *beAvcdecOutPortCreate(BeAvcdec *component);

/* Registers the component kind; its creator, or 0 when it is registered already or fails. */
BeComponentCreator beAvcdecRegister(void);
void beAvcdecUnregister(void);
BeComponentCreator beAvcdecComponentRegister(void);
void beAvcdecComponentUnregister(void);

#endif
