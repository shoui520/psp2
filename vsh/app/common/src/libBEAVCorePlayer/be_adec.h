/*
 * What the player's audio decoder components share: the data ids of their ports, the descriptor
 * of a decoded audio frame, the message that asks the component after the decoder for a frame
 * buffer and the event a failed decode is reported with.
 *
 * The class, member, message and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_ADEC_H
#define BE_ADEC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_component.h"
#include "be_kind.h"
#include "be_component_desc.h"
#include "be_event.h"
#include "be_message.h"
#include "be_payload.h"

/* The data ids of a decoder's ports: access units in, audio frames out. */
#define BE_AVDATAID_ACESUNIT	0x61636573756E6974ULL	/* "acesunit" */
#define BE_AVDATAID_AFRAME	0x616672616D650000ULL	/* "aframe" */

#define BE_PAYLOAD_TAG_AFRAME	BE_AVDATAID_AFRAME

#define BE_DESC_KIND_AFRAME	17000

/* Asks the component after a decoder for the buffer the next frame goes to. */
#define BE_MESSAGE_AFRAME_BUFFER	15002

/* The audio stream kinds: decode errors and failed decoders are reported with them. */
#define BE_STREAM_KIND_AC3	10001
#define BE_STREAM_KIND_MPEG1_AUDIO	10005
#define BE_STREAM_KIND_M2BC	10006
#define BE_STREAM_KIND_MP3	10007
#define BE_STREAM_KIND_AAC	10008
#define BE_STREAM_KIND_DDP	10010

/* A decoder component; each component kind has its own. */
template <int kind>
class BeDecoderComponent : public BeAvComponent {
public:
	virtual ~BeDecoderComponent() {}
};

/* The data of BE_DESC_KIND_AFRAME: the PCM a payload carries. */
class BeAudioFrameData {
public:
	BeAudioFrameData()
	{
		sampleCount = 0;
		sampleRate = 0;
		channels = 0;
		sampleSize = 0;
		capacity = 0;
	}

	virtual ~BeAudioFrameData() {}

	SceUInt32 sampleCount;		/* per channel */
	SceUInt32 sampleRate;
	SceUInt32 channels;
	SceUInt32 sampleSize;		/* bits */
	SceUInt32 capacity;		/* the most PCM bytes a frame of the stream takes */
};

class BeAudioFrameDesc : public BeComponentDesc {
public:
	BeAudioFrameDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AFRAME;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAudioFrameDesc() {}

	BeAudioFrameData m_data;
};

/* What BE_MESSAGE_AFRAME_BUFFER asks for and where the answer goes. */
class BeAudioFrameBufferRequest {
public:
	BeAudioFrameBufferRequest()
	{
		size = 0;
		channels = 0;
		sampleRate = 0;
		buffer = 0;
		owner = 0;
	}

	virtual ~BeAudioFrameBufferRequest() {}

	SceUInt32 size;
	SceUInt32 channels;
	SceUInt32 sampleRate;
	void **buffer;			/* out: the buffer, 0 while none is free */
	BePayloadOwner **owner;		/* out: the object to tell when the frame's payload goes */
};

class BeAudioFrameBufferMessage : public BeMessage {
public:
	BeAudioFrameBufferMessage()
	{
		Renew(BE_MESSAGE_AFRAME_BUFFER);
	}

	BeAudioFrameBufferRequest m_request;
};

/* The data of BE_EVENT_DECODE_ERROR. */
class BeDecodeError {
public:
	BeDecodeError()
	{
		streamKind = -1;
		error = 0;
		payload = 0;
	}

	virtual ~BeDecodeError() {}

	int streamKind;
	int error;			/* the decoder's */
	BePayload *payload;		/* the access unit that failed */
};

class BeDecodeErrorEvent : public BeEvent {
public:
	BeDecodeErrorEvent()
	{
		m_id = BE_EVENT_DECODE_ERROR;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	BeDecodeError m_data;
};

#endif
