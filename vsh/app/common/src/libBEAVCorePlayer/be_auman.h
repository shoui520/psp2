/*
 * The AU manager component (kind BE_KIND_AUMAN): one input port the demultiplexer's access units
 * come through and an output port per elementary stream. Its thread pulls one AU at a time for
 * each enabled stream, hands it to the stream's plugin, which pushes it on through the stream's
 * output port, keeps the streams' times within a gap of each other, and stops the demultiplexer
 * while the decoders hold enough.
 *
 * The thread name "SceBeAuManThread" and the property names are Sony's; the class, member,
 * message and constant names are ours.
 */
#ifndef BE_AUMAN_H
#define BE_AUMAN_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_kind.h"
#include "be_component.h"
#include "be_message.h"
#include "be_mutex.h"
#include "be_port.h"
#include "be_plugin.h"
#include "be_property.h"

#define BE_AUMAN_STREAM_GROWTH		5
#define BE_AUMAN_COND_COUNT		4
#define BE_AUMAN_THREAD_PRIORITY	165
#define BE_AUMAN_THREAD_STACK_SIZE	0x4000
#define BE_AUMAN_SPEED_NORMAL		100

#define BE_AUMAN_TAG_INVALID		0x696E76616C617500ULL	/* "invalau" */

/* The kind of descriptor that marks a stream's last AU. */
#define BE_DESC_KIND_END		2

/* m_flags */
#define BE_AUMAN_RUNNING		0x00000001
#define BE_AUMAN_PLAYING		0x00000002
#define BE_AUMAN_END			0x00000004	/* the last AU went out */
#define BE_AUMAN_PAUSE_REQUEST		0x00000100
#define BE_AUMAN_PLAY_REQUEST		0x00000200
#define BE_AUMAN_FLUSH_REQUEST		0x00001000
#define BE_AUMAN_SEEK_REQUEST		0x00002000
#define BE_AUMAN_DISCARD_REQUEST	0x00004000
#define BE_AUMAN_COMMAND		0x80000000	/* a request waits for the thread */

/* m_mutex's condition variables */
#define BE_AUMAN_COND_END		1
#define BE_AUMAN_COND_FLUSHED		2
#define BE_AUMAN_COND_PAUSED		3

/* Messages the AU manager takes. */
#define BE_AUMAN_MESSAGE_ADD_STREAM		1300
#define BE_AUMAN_MESSAGE_REMOVE_STREAM		1301
#define BE_AUMAN_MESSAGE_GET_STREAM_COUNT	1302
#define BE_AUMAN_MESSAGE_GET_STREAMS		1303
#define BE_AUMAN_MESSAGE_SET_PLUGIN_PARAM	1304

/* Messages the AU manager sends. */
#define BE_AUMAN_MESSAGE_GET_AU			1320	/* through the input port */
#define BE_AUMAN_MESSAGE_AU_NOT_TAKEN		1321	/* to its own component */
#define BE_AUMAN_MESSAGE_STREAM_END		1323	/* through a stream's output port */

/* Which stream an output port carries and whether the thread serves it. */
class BeAuManStreamInfo {
public:
	BeAuManStreamInfo()
	{
		id = -1;
		kind = -1;
		pluginTag = BE_AUMAN_TAG_INVALID;
		enabled = true;
	}

	virtual ~BeAuManStreamInfo() {}

	int id;
	int kind;
	SceUInt64 pluginTag;
	bool enabled;
};

/* The tag of a plugin parameter that sets no particular one: "default". */
#define BE_AUMAN_PLUGIN_TAG_DEFAULT	0x64656661756C7400ULL

/* A parameter for a stream's plugin, as the AU manager's senders hand it over (BePluginParam). */
class BeAuManPluginParam {
public:
	BeAuManPluginParam()
	{
		tag = BE_AUMAN_PLUGIN_TAG_DEFAULT;
		data = 0;
		size = 0;
	}

	virtual ~BeAuManPluginParam() {}

	int streamKind;
	SceUInt64 tag;
	const void *data;
	uint32_t size;
};

/* A stream to add, and the plugin parameter the new plugin starts with. */
class BeAuManStreamSpec : public BeAuManStreamInfo, public BeAuManPluginParam {
};

class BeAuManStream : public BeNamedObject {
public:
	BeAuManStream()
	{
		m_port = 0;
		m_plugin = 0;
		m_bufferedCount = 0;
		m_bufferedDuration = 0;
		m_times.dts = -1;
		m_times.pts = -1;
		m_times.invalidTime = -1;
	}

	virtual ~BeAuManStream() {}

	/* The stream array's delete function: the output port goes with the stream. */
	static void Delete(BeAuManStream *stream)
	{
		if (stream != 0) {
			if (stream->m_port != 0) {
				delete stream->m_port;
				stream->m_port = 0;
			}
			delete stream;
		}
	}

	BeAuManStreamInfo m_info;
	BePortBase *m_port;
	BePlugin *m_plugin;
	BeAuTimes m_times;		/* the decoder side's, from its last buffer report */
	SceUInt32 m_bufferedCount;
	SceUInt32 m_bufferedDuration;
};

/* What the AU manager asks the demultiplexer for, and what comes back with the AU. */
class BeAuManAuRequest {
public:
	BeAuManAuRequest()
	{
		streamId = -1;
		streamKind = -1;
		position = 0;
		size = 0;
		isKey = false;
		hasTimes = true;
		times.pts = -1;
		times.dts = -1;
		times.invalidTime = -1;
	}

	virtual ~BeAuManAuRequest() {}

	int streamId;
	int streamKind;
	BeAuTimes times;
	SceUInt64 position;
	SceUInt32 size;
	bool isKey;
	bool hasTimes;
};

class BeAuManAuRequestMessage : public BeMessage {
public:
	BeAuManAuRequestMessage()
	{
		Renew(BE_AUMAN_MESSAGE_GET_AU);
	}

	BeAuManAuRequest m_au;
};

/* An AU the demultiplexer gave that no plugin took. */
class BeAuManAuNotice {
public:
	BeAuManAuNotice()
	{
		streamId = -1;
		streamKind = -1;
		position = 0;
		size = 0;
		times.pts = -1;
		times.dts = -1;
		times.invalidTime = -1;
	}

	virtual ~BeAuManAuNotice() {}

	int streamId;
	int streamKind;
	BeAuTimes times;
	SceUInt64 position;
	SceUInt32 size;
};

class BeAuManAuNoticeMessage : public BeMessage {
public:
	BeAuManAuNoticeMessage()
	{
		Renew(BE_AUMAN_MESSAGE_AU_NOT_TAKEN);
	}

	BeAuManAuNotice m_au;
};

class BeAuManStreamEnd {
public:
	BeAuManStreamEnd()
	{
		streamId = -1;
		streamKind = -1;
		times.pts = -1;
		times.dts = -1;
		times.invalidTime = -1;
	}

	virtual ~BeAuManStreamEnd() {}

	int streamId;
	int streamKind;
	BeAuTimes times;
};

class BeAuManStreamEndMessage : public BeMessage {
public:
	BeAuManStreamEndMessage()
	{
		Renew(BE_AUMAN_MESSAGE_STREAM_END);
	}

	BeAuManStreamEnd m_end;
};

/* A decoder side's answer to BE_MESSAGE_BUFFER_QUERY. */
class BeBufferStatus {
public:
	BeBufferStatus()
	{
		count = 0;
		duration = 0;
		full = false;
		times.dts = -1;
		times.pts = -1;
		times.invalidTime = -1;
	}

	virtual ~BeBufferStatus() {}

	SceUInt32 count;
	SceUInt32 duration;
	bool full;
	BeAuTimes times;	/* of the AU it plays next */
};

class BeBufferQueryMessage : public BeMessage {
public:
	BeBufferQueryMessage()
	{
		Renew(BE_MESSAGE_BUFFER_QUERY);
	}

	BeBufferStatus m_status;
};

/* The messages the AU manager takes, as their senders fill them. */
class BeAuManAddStreamMessage : public BeMessage {
public:
	BeAuManAddStreamMessage()
	{
		Renew(BE_AUMAN_MESSAGE_ADD_STREAM);
	}

	BeAuManStreamSpec m_spec;
};

class BeAuManStreamRemoval {
public:
	BeAuManStreamRemoval()
	{
		streamId = -1;
		component = 0;
	}

	virtual ~BeAuManStreamRemoval() {}

	int streamId;
	BeComponent *component;		/* out: the component the stream went to */
};

class BeAuManRemoveStreamMessage : public BeMessage {
public:
	BeAuManRemoveStreamMessage()
	{
		Renew(BE_AUMAN_MESSAGE_REMOVE_STREAM);
	}

	BeAuManStreamRemoval m_removal;
};

class BeAuManStreamCount {
public:
	BeAuManStreamCount()
	{
		count = 0;
	}

	virtual ~BeAuManStreamCount() {}

	int count;			/* out */
};

class BeAuManStreamCountMessage : public BeMessage {
public:
	BeAuManStreamCountMessage()
	{
		Renew(BE_AUMAN_MESSAGE_GET_STREAM_COUNT);
	}

	BeAuManStreamCount m_result;
};

class BeAuManStreamList {
public:
	BeAuManStreamList()
	{
		specs = 0;
		capacity = 0;
		count = 0;
	}

	virtual ~BeAuManStreamList() {}

	BeAuManStreamSpec *specs;	/* filled with each stream's id, kind and tag */
	int capacity;
	int count;			/* the engine's out value; the AU manager never sets it */
};

class BeAuManGetStreamsMessage : public BeMessage {
public:
	BeAuManGetStreamsMessage()
	{
		Renew(BE_AUMAN_MESSAGE_GET_STREAMS);
	}

	BeAuManStreamList m_list;
};

class BeAuManStreamParam {
public:
	BeAuManStreamParam()
	{
		streamId = -1;
	}

	virtual ~BeAuManStreamParam() {}

	int streamId;
	BeAuManPluginParam param;	/* the stream's kind replaces streamKind */
};

class BeAuManPluginParamMessage : public BeMessage {
public:
	BeAuManPluginParamMessage()
	{
		Renew(BE_AUMAN_MESSAGE_SET_PLUGIN_PARAM);
	}

	BeAuManStreamParam m_param;
};

class BeAuTicketRequest {
public:
	virtual ~BeAuTicketRequest() {}

	int request;
	int ticketId;			/* out */
};

class BeAuTicketMessage : public BeMessage {
public:
	BeAuTicketRequest m_ticket;
};

/* The capabilities of the component and of its ports. */
extern BePropertySet *g_beAumanCapabilities;
extern BePropertySet *g_beAumanInportCapabilities;
extern BePropertySet *g_beAumanOutportCapabilities;

class BeAuManInPort : public BeMport {
public:
	BeAuManInPort();
	virtual ~BeAuManInPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAumanInportCapabilities == 0 || !g_beAumanInportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAumanInportCapabilities == 0)
			return false;
		return g_beAumanInportCapabilities->AcceptsAll(properties);
	}
};

class BeAuManOutPort : public BeMport {
public:
	BeAuManOutPort();
	virtual ~BeAuManOutPort();

	virtual bool AddProperty(BeProperty *property)
	{
		if (g_beAumanOutportCapabilities == 0 || !g_beAumanOutportCapabilities->Accepts(property))
			return false;
		return m_properties->Add(property);
	}

	virtual bool Accepts(BePropertySet *properties)
	{
		if (g_beAumanOutportCapabilities == 0)
			return false;
		return g_beAumanOutportCapabilities->AcceptsAll(properties);
	}
};

class BeAuman : public BeAvComponent {
public:
	BeAuman();
	virtual bool Close();
	virtual ~BeAuman();
	virtual bool Open(BePropertySet *properties, BeEventListener *owner);
	virtual bool OnPayloadArrived(int count, BePortBase *port);
	virtual bool OnPayloadTaken(int count, BePortBase *port);
	virtual bool OnPortMessage(BePortBase *port);
	virtual BePortBase *CreatePort(BePropertySet *properties);
	virtual BePortBase *GetPort(BePropertySet *properties);
	bool AddTicket(BeAuTicketMessage *message);
	bool SetPluginParam(BeAuManPluginParamMessage *message);
	bool RemoveStream(BeAuManRemoveStreamMessage *message);
	/* Tells output port index (-1: every one) to feed; every one when the ports are stopped. */
	bool Feed(int index);
	bool AddStream(BeAuManAddStreamMessage *message);
	virtual bool HandleMessage(BeMessage *message, BePortBase *port);
	virtual bool HandleCommand(BeMessage *message);
	/* Tells every output port to stop feeding. */
	bool Stop();
	void Run();

	BeAuManInPort *m_inPort;
	BeArray<BeAuManStream *> m_streams;
	SceUID m_thread;
	SceUInt32 m_flags;
	BeMutex *m_mutex;
	int m_speed;			/* percent; below 0 plays backwards */
	SceUInt64 m_seekTime;		/* microseconds */
	int m_seekMode;
	bool m_feeding;
	bool m_ticketPending;
};

/* Registers the component kind; its creator, or 0 when it is registered already or fails. */
BeComponentCreator beAumanRegister(void);
void beAumanUnregister(void);

#endif
