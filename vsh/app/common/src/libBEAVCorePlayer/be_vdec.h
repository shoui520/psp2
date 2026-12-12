/*
 * What the player's video decoder components share: the data id of their output ports, the
 * descriptors of a decoded video frame, the descriptor of an access unit's picture type and the
 * message that asks the component after the decoder for a frame buffer.
 *
 * The class, member, message and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_VDEC_H
#define BE_VDEC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_component.h"
#include "be_component_desc.h"
#include "be_au_desc.h"
#include "be_message.h"
#include "be_payload.h"
#include "be_mem.h"

/* The data id of a video decoder's output port: video frames. */
#define BE_AVDATAID_VFRAME	0x766672616D650000ULL	/* "vframe" */

#define BE_PAYLOAD_TAG_VFRAME	BE_AVDATAID_VFRAME

#define BE_DESC_KIND_AU_PICTURE		15001
#define BE_DESC_KIND_VFRAME		16000
#define BE_DESC_KIND_VFRAME_SIZE	16001
#define BE_DESC_KIND_VFRAME_SIGNAL	16002
#define BE_DESC_KIND_VFRAME_FIELDS	16003
#define BE_DESC_KIND_AU_VIDEO_SIZE	16004
#define BE_DESC_KIND_VFRAME_CROP	16005
#define BE_DESC_KIND_AU_CODEC_CONFIG	16500
#define BE_DESC_KIND_VFRAME_REPEAT	19000

/* Asks the component after a decoder for the buffer the next frame goes to. */
#define BE_MESSAGE_VFRAME_BUFFER	15001

/* The video stream kinds: decode errors and failed decoders are reported with them. */
#define BE_STREAM_KIND_MPEG2_VIDEO	2
#define BE_STREAM_KIND_AVC	4

/* BeAuPictureData's picture types. */
#define BE_PICTURE_TYPE_I	'I'
#define BE_PICTURE_TYPE_UNKNOWN	'U'

/* BeVideoFrameData's field orders. */
#define BE_FIELD_ORDER_NONE		0	/* a progressive frame */
#define BE_FIELD_ORDER_TOP_FIRST	1
#define BE_FIELD_ORDER_BOTTOM_FIRST	2

/* The signal descriptions a BE_DESC_KIND_VFRAME_SIGNAL descriptor has room for. */
#define BE_VIDEO_SIGNAL_MAX	2

/* The data of BE_DESC_KIND_AU_PICTURE: the type of the picture the access unit codes. */
class BeAuPictureData {
public:
	BeAuPictureData()
	{
		pictureType = BE_PICTURE_TYPE_UNKNOWN;
	}

	virtual ~BeAuPictureData() {}

	uint8_t pictureType;
};

class BeAuPictureDesc : public BeComponentDesc {
public:
	BeAuPictureDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_PICTURE;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuPictureDesc() {}

	BeAuPictureData m_data;
};

/*
 * The data of BE_DESC_KIND_VFRAME: the picture a payload carries. The crop offsets are the
 * decoder's right and bottom ones; fieldCount is how many fields' time the frame is shown for.
 */
class BeVideoFrameData {
public:
	BeVideoFrameData()
	{
		pitch = 0;
		cropRight = 0;
		cropBottom = 0;
		horizontalSize = 0;
		verticalSize = 0;
		numUnitsInTick = 0;
		timeScale = 0;
		pixelType = 0;
		sarWidth = 0;
		sarHeight = 0;
		fieldOrder = BE_FIELD_ORDER_NONE;
		fieldCount = 0;
	}

	virtual ~BeVideoFrameData() {}

	SceUInt32 pitch;
	SceUInt32 cropRight;
	SceUInt32 cropBottom;
	SceUInt32 horizontalSize;
	SceUInt32 verticalSize;
	SceUInt32 numUnitsInTick;
	SceUInt32 timeScale;
	SceUInt32 pixelType;
	uint16_t sarWidth;		/* the sample aspect ratio; 0:0 when the stream gives none */
	uint16_t sarHeight;
	uint8_t fieldOrder;
	uint8_t fieldCount;
};

class BeVideoFrameDesc : public BeComponentDesc {
public:
	BeVideoFrameDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_VFRAME;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeVideoFrameDesc() {}

	BeVideoFrameData m_data;
};

/*
 * One signal description of a BE_DESC_KIND_VFRAME_SIGNAL descriptor: the frame rate, the
 * aspect ratio and colour description of the stream's video usability information and the
 * time the picture is shown at. No code we have sets the two flags after videoFullRange or
 * the last field.
 */
class BeVideoSignal {
public:
	BeVideoSignal()
	{
		numUnitsInTick = 0;
		timeScale = 0;
		aspectRatioIdc = 0;
		colourPrimaries = 0xFF;
		transferCharacteristics = 0xFF;
		matrixCoefficients = 0xFF;
		pts = (SceUInt64)-1;
		videoFullRange = 0;
		otherFlags = 0;
	}

	SceUInt32 numUnitsInTick;
	SceUInt32 timeScale;
	uint8_t aspectRatioIdc;
	uint8_t colourPrimaries;
	uint8_t transferCharacteristics;
	uint8_t matrixCoefficients;
	SceUInt32 videoFullRange : 1;
	SceUInt32 otherFlags : 2;
	SceUInt64 pts;
	SceUInt64 reserved;
};

/* The data of BE_DESC_KIND_VFRAME_SIGNAL. */
class BeVideoSignalData {
public:
	BeVideoSignalData()
	{
		count = 0;
	}

	virtual ~BeVideoSignalData() {}

	uint8_t count;
	BeVideoSignal signals[BE_VIDEO_SIGNAL_MAX];
};

class BeVideoSignalDesc : public BeComponentDesc {
public:
	BeVideoSignalDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_VFRAME_SIGNAL;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeVideoSignalDesc() {}

	BeVideoSignalData m_data;
};

/*
 * The data of BE_DESC_KIND_VFRAME_FIELDS, which only the frames of an interlaced stream
 * carry: the picture structure of the frame's two fields and the decoder's field type bits.
 */
class BeVideoFieldsData {
public:
	BeVideoFieldsData()
	{
		picStruct[1] = 0;
		picStruct[0] = 0;
		ctType = 0;
	}

	virtual ~BeVideoFieldsData() {}

	uint8_t picStruct[2];
	uint8_t ctType;
};

class BeVideoFieldsDesc : public BeComponentDesc {
public:
	BeVideoFieldsDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_VFRAME_FIELDS;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeVideoFieldsDesc() {}

	BeVideoFieldsData m_data;
};

/* The data of BE_DESC_KIND_VFRAME_CROP: the frame's four crop offsets. */
class BeVideoCropData {
public:
	BeVideoCropData()
	{
		left = 0;
		right = 0;
		top = 0;
		bottom = 0;
	}

	virtual ~BeVideoCropData() {}

	SceUInt32 left;
	SceUInt32 right;
	SceUInt32 top;
	SceUInt32 bottom;
};

class BeVideoCropDesc : public BeComponentDesc {
public:
	BeVideoCropDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_VFRAME_CROP;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeVideoCropDesc() {}

	BeVideoCropData m_data;
};

/* The data of BE_DESC_KIND_VFRAME_SIZE: the size of the frames the stream decodes to. */
class BeVframeSizeData {
public:
	BeVframeSizeData()
	{
		width = 0;
		height = 0;
	}

	virtual ~BeVframeSizeData() {}

	uint16_t width;
	uint16_t height;
};

class BeVframeSizeDesc : public BeComponentDesc {
public:
	BeVframeSizeDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_VFRAME_SIZE;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeVframeSizeDesc() {}

	BeVframeSizeData m_data;
};

/*
 * The data of BE_DESC_KIND_VFRAME_REPEAT: a frame handed out more than once, which of its count
 * outputs the payload is and the time it is shown at (equal to invalidTime when it has none).
 */
class BeVframeRepeatData {
public:
	BeVframeRepeatData()
	{
		index = 0;
		count = 0;
		repeated = false;
		times.dts = (SceUInt64)-1;
		times.pts = (SceUInt64)-1;
		times.invalidTime = (SceUInt64)-1;
	}

	virtual ~BeVframeRepeatData() {}

	uint8_t index;
	uint8_t count;
	bool repeated;
	BeAuTimes times;
};

class BeVframeRepeatDesc : public BeComponentDesc {
public:
	BeVframeRepeatDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_VFRAME_REPEAT;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeVframeRepeatDesc() {}

	BeVframeRepeatData m_data;
};

/* The data of BE_DESC_KIND_AU_VIDEO_SIZE: the size the access units' sequence codes, in pixels. */
class BeAuVideoSizeData {
public:
	BeAuVideoSizeData()
	{
		width = 0;
		height = 0;
	}

	virtual ~BeAuVideoSizeData() {}

	uint16_t width;
	uint16_t height;
};

class BeAuVideoSizeDesc : public BeComponentDesc {
public:
	BeAuVideoSizeDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_VIDEO_SIZE;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuVideoSizeDesc() {}

	BeAuVideoSizeData m_data;
};

/*
 * The data of BE_DESC_KIND_AU_CODEC_CONFIG: the decoder configuration an access unit needs but
 * does not carry, such as the AVC parameter sets it refers to. The data is the descriptor's own.
 */
class BeAuCodecConfigData {
public:
	BeAuCodecConfigData()
	{
		data = 0;
		size = 0;
	}

	virtual ~BeAuCodecConfigData()
	{
		if (data) {
			beFree(data);
			data = 0;
		}
	}

	/* Replaces the data with size bytes of room; false when they cannot be had. */
	bool Allocate(SceSize newSize)
	{
		if (data != 0) {
			beFree(data);
			data = 0;
		}
		data = static_cast<uint8_t *>(beMalloc(newSize));
		size = data != 0 ? newSize : 0;
		return data != 0;
	}

	uint8_t *data;
	SceSize size;
};

class BeAuCodecConfigDesc : public BeComponentDesc {
public:
	BeAuCodecConfigDesc()
	{
		m_upstream = 0;
		beOsAtomicExchange32(&m_refCount, 1);
		m_kind = BE_DESC_KIND_AU_CODEC_CONFIG;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeAuCodecConfigDesc() {}

	BeAuCodecConfigData m_data;
};

/* What BE_MESSAGE_VFRAME_BUFFER asks for and where the answer goes. */
class BeVideoFrameBufferRequest {
public:
	BeVideoFrameBufferRequest()
	{
		size = 0;
		pixelType = 0;
		pitch = 0;
		width = 0;
		height = 0;
		buffer = 0;
		owner = 0;
	}

	virtual ~BeVideoFrameBufferRequest() {}

	SceUInt32 size;
	SceUInt32 pixelType;
	SceUInt32 pitch;
	SceUInt32 width;
	SceUInt32 height;
	void **buffer;			/* out: the buffer, 0 while none is free */
	BePayloadOwner **owner;		/* out: the object to tell when the frame's payload goes */
};

class BeVideoFrameBufferMessage : public BeMessage {
public:
	BeVideoFrameBufferMessage()
	{
		Renew(BE_MESSAGE_VFRAME_BUFFER);
	}

	BeVideoFrameBufferRequest m_request;
};

#endif
