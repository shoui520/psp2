#ifndef GAIKAI_TAKP_PACKET_CODEC_H
#define GAIKAI_TAKP_PACKET_CODEC_H

#include "AudioHeader.h"
#include "InputCodec.h"
#include "VideoHeader.h"
#include <google/protobuf/message_lite.h>
#include <stdint.h>
#include <string>

struct FeedbackPacketBase {
	FeedbackPacketBase() : m_controllerFlags(0) {}
	virtual ~FeedbackPacketBase() {}

	uint32_t m_controllerFlags;
};

struct RumbleFeedbackBase : public FeedbackPacketBase {
	virtual ~RumbleFeedbackBase() {}
	virtual FeedbackPacketBase *clone() const = 0;
	virtual uint8_t getControllerId() const { return 0; }
	virtual void setControllerId(uint8_t) {}
	virtual uint8_t getSmallMotor() const { return 0; }
	virtual uint8_t getLargeMotor() const { return 0; }
};

struct RumbleFeedbackV4 : public RumbleFeedbackBase {
	RumbleFeedbackV4()
	{
		m_rumbleData[0] = 0;
		m_rumbleData[1] = 0;
		m_rumbleData[2] = 0;
		m_rumbleData[3] = 0;
		m_rumbleData[4] = 0;
		m_rumbleData[5] = 0;
		m_rumbleData[6] = 0;
		m_rumbleData[7] = 0;
		m_rumbleData[8] = 0;
	}
	virtual ~RumbleFeedbackV4() {}
	virtual FeedbackPacketBase *clone() const
	{
		RumbleFeedbackV4 *copy = new RumbleFeedbackV4();
		if (copy) {
			copy->m_rumbleData[0] = m_rumbleData[0];
			copy->m_rumbleData[1] = m_rumbleData[1];
			copy->m_rumbleData[2] = m_rumbleData[2];
			copy->m_rumbleData[3] = m_rumbleData[3];
			copy->m_rumbleData[4] = m_rumbleData[4];
			copy->m_rumbleData[5] = m_rumbleData[5];
			copy->m_rumbleData[6] = m_rumbleData[6];
			copy->m_rumbleData[7] = m_rumbleData[7];
			copy->m_rumbleData[8] = m_rumbleData[8];
		}
		return copy;
	}

	uint8_t m_rumbleData[9];
};

struct RumbleFeedbackV6 : public RumbleFeedbackBase {
	RumbleFeedbackV6()
		: m_controllerId(0), m_smallMotor(0), m_largeMotor(0) {}
	virtual ~RumbleFeedbackV6() {}
	virtual FeedbackPacketBase *clone() const
	{
		RumbleFeedbackV6 *copy = new RumbleFeedbackV6();
		if (copy) {
			copy->m_controllerId = m_controllerId;
			copy->m_smallMotor = m_smallMotor;
			copy->m_largeMotor = m_largeMotor;
		}
		return copy;
	}
	virtual uint8_t getControllerId() const { return m_controllerId; }
	virtual void setControllerId(uint8_t id) { m_controllerId = id; }
	virtual uint8_t getSmallMotor() const { return m_smallMotor; }
	virtual uint8_t getLargeMotor() const { return m_largeMotor; }

	uint8_t m_controllerId;
	uint8_t m_smallMotor;
	uint8_t m_largeMotor;
};

struct LedFeedbackV6 : public FeedbackPacketBase {
	LedFeedbackV6()
	{
		for (int i = 0; i < 7; ++i)
			m_ledData[i] = 0;
	}
	virtual ~LedFeedbackV6() {}
	virtual FeedbackPacketBase *clone() const
	{
		LedFeedbackV6 *copy = new LedFeedbackV6();
		if (copy) {
			for (int i = 0; i < 7; ++i)
				copy->m_ledData[i] = m_ledData[i];
		}
		return copy;
	}

	uint8_t m_ledData[7];
};

struct CongestionPacket {
	uint16_t received;
	uint16_t lost;
	uint16_t delay;
	uint32_t timestamp;
};

struct PacketCodec {
public:
	PacketCodec();
	virtual ~PacketCodec();

	virtual void init();
	virtual bool supportsCryptoTag(int flag) const;

	virtual VideoPacketHeader *createVideoHeader() { return new VideoPacketHeader(); }
	virtual int decodeVideoHeader(const uint8_t *, unsigned int, VideoPacketHeader *) { return 0; }
	virtual int encodeVideoHeader(const VideoPacketHeader *, uint8_t *, unsigned int) { return 0; }
	virtual int getVideoHeaderWireSize(const VideoPacketHeader *) const { return 0; }
	virtual int decodeAudioHeader(const uint8_t *, unsigned int, AudioPacketHeader *) { return 0; }
	virtual int encodeAudioHeader(const AudioPacketHeader *, uint8_t *, unsigned int, bool) { return 0; }
	virtual AudioPacketHeader *createAudioHeader() { return new AudioPacketHeader(); }
	virtual int decodeInputEvent(const uint8_t *, unsigned int, InputEvent *) { return 0; }
	virtual int encodeInputEvent(const InputEvent *, uint8_t *, unsigned int) { return 0; }
	virtual RumbleFeedbackBase *createRumbleFeedback() { return 0; }
	virtual int decodeRumbleFeedback(const uint8_t *, unsigned int, RumbleFeedbackBase *) { return 0; }
	virtual int encodeRumbleFeedback(const RumbleFeedbackBase *, uint8_t *, unsigned int) { return 0; }
	virtual int encodeTextMessage(const std::string &, uint8_t *, unsigned int) { return 0; }
	virtual int decodeTextMessage(const uint8_t *, unsigned int, std::string &) { return 0; }
	virtual int encodeCongestion(const CongestionPacket *, uint8_t *, unsigned int) { return 0; }
	virtual int decodeCongestion(const uint8_t *, unsigned int, CongestionPacket *) { return 0; }
	virtual LedFeedbackV6 *createLedFeedback() { return 0; }
	virtual int encodeLedFeedback(const LedFeedbackV6 *, uint8_t *, unsigned int) { return 0; }
	virtual int decodeLedFeedback(const uint8_t *, unsigned int, LedFeedbackV6 *) { return 0; }

	uint32_t getVersion() const;

	static int getPacketType(const uint8_t *buf);
	static bool isVersionSupported(uint32_t version);
	static PacketCodec *create(uint32_t version);
	static unsigned int getVideoHeaderSize(uint32_t version);
	static unsigned int getVideoKeyFrameHeaderSize(uint32_t version);
	static unsigned int getVideoExtendedHeaderSize(uint32_t version);
	static unsigned int getVideoMaxPayloadSize(uint32_t version);
	static unsigned int getAudioHeaderSize(uint32_t version);
	static bool decodeControlMessage(const uint8_t *buf, unsigned int size, google::protobuf::MessageLite *msg);
	static void writePacketTag(uint8_t *buf, uint8_t type, bool extended);
	static unsigned int getControlMessageWireSize(const google::protobuf::MessageLite *msg);
	static int encodeControlMessage(const google::protobuf::MessageLite *msg, uint8_t *buf, unsigned int size, unsigned int wireSize);
	static bool decodeSenkushaMessage(const uint8_t *buf, unsigned int size, google::protobuf::MessageLite *msg);
	static int encodeSenkushaMessage(const google::protobuf::MessageLite *msg, uint8_t *buf, unsigned int size, unsigned int wireSize);
	static unsigned int getSenkushaMessageWireSize(const google::protobuf::MessageLite *msg);
	static bool hasExtendedFlag(const uint8_t *buf);

protected:
	uint32_t m_version;
	InputCodec *m_inputCodec;
};

class PacketCodecV4 : public PacketCodec {
public:
	PacketCodecV4();
	virtual ~PacketCodecV4();

	virtual void init();
	virtual VideoPacketHeader *createVideoHeader();
	virtual int decodeVideoHeader(const uint8_t *buf, unsigned int size, VideoPacketHeader *hdr);
	virtual int encodeVideoHeader(const VideoPacketHeader *hdr, uint8_t *buf, unsigned int size);
	virtual int getVideoHeaderWireSize(const VideoPacketHeader *hdr) const;
	virtual int decodeAudioHeader(const uint8_t *buf, unsigned int size, AudioPacketHeader *hdr);
	virtual int encodeAudioHeader(const AudioPacketHeader *hdr, uint8_t *buf, unsigned int size, bool isAudio);
	virtual AudioPacketHeader *createAudioHeader();
	virtual int decodeInputEvent(const uint8_t *buf, unsigned int size, InputEvent *ev);
	virtual int encodeInputEvent(const InputEvent *ev, uint8_t *buf, unsigned int size);
	virtual RumbleFeedbackBase *createRumbleFeedback();
	virtual int decodeRumbleFeedback(const uint8_t *buf, unsigned int size, RumbleFeedbackBase *fb);
	virtual int encodeRumbleFeedback(const RumbleFeedbackBase *fb, uint8_t *buf, unsigned int size);
	virtual int encodeTextMessage(const std::string &msg, uint8_t *buf, unsigned int size);
	virtual int decodeTextMessage(const uint8_t *buf, unsigned int size, std::string &msg);
	virtual int encodeCongestion(const CongestionPacket *pkt, uint8_t *buf, unsigned int size);
	virtual int decodeCongestion(const uint8_t *buf, unsigned int size, CongestionPacket *pkt);
};

class PacketCodecV5 : public PacketCodecV4 {
public:
	PacketCodecV5();
	virtual ~PacketCodecV5();

	virtual void init();
	virtual bool supportsCryptoTag(int flag) const;
	virtual VideoPacketHeader *createVideoHeader();
	virtual int decodeVideoHeader(const uint8_t *buf, unsigned int size, VideoPacketHeader *hdr);
	virtual int encodeVideoHeader(const VideoPacketHeader *hdr, uint8_t *buf, unsigned int size);
	virtual int getVideoHeaderWireSize(const VideoPacketHeader *hdr) const;
	virtual int decodeAudioHeader(const uint8_t *buf, unsigned int size, AudioPacketHeader *hdr);
	virtual int encodeAudioHeader(const AudioPacketHeader *hdr, uint8_t *buf, unsigned int size, bool isAudio);
	virtual AudioPacketHeader *createAudioHeader();
};

class PacketCodecV6 : public PacketCodecV5 {
public:
	PacketCodecV6();
	virtual ~PacketCodecV6();

	virtual void init();
	virtual RumbleFeedbackBase *createRumbleFeedback();
	virtual int decodeRumbleFeedback(const uint8_t *buf, unsigned int size, RumbleFeedbackBase *fb);
	virtual int encodeRumbleFeedback(const RumbleFeedbackBase *fb, uint8_t *buf, unsigned int size);
	virtual LedFeedbackV6 *createLedFeedback();
	virtual int encodeLedFeedback(const LedFeedbackV6 *fb, uint8_t *buf, unsigned int size);
	virtual int decodeLedFeedback(const uint8_t *buf, unsigned int size, LedFeedbackV6 *fb);
};

class PacketCodecV7 : public PacketCodecV6 {
public:
	PacketCodecV7();
	virtual ~PacketCodecV7();

	virtual void init();
	virtual VideoPacketHeader *createVideoHeader();
	virtual int decodeVideoHeader(const uint8_t *buf, unsigned int size, VideoPacketHeader *hdr);
	virtual int encodeVideoHeader(const VideoPacketHeader *hdr, uint8_t *buf, unsigned int size);
	virtual int getVideoHeaderWireSize(const VideoPacketHeader *hdr) const;
	virtual int decodeAudioHeader(const uint8_t *buf, unsigned int size, AudioPacketHeader *hdr);
	virtual int encodeAudioHeader(const AudioPacketHeader *hdr, uint8_t *buf, unsigned int size, bool isAudio);
	virtual AudioPacketHeader *createAudioHeader();
	virtual int encodeCongestion(const CongestionPacket *pkt, uint8_t *buf, unsigned int size);
	virtual int decodeCongestion(const uint8_t *buf, unsigned int size, CongestionPacket *pkt);
};

#endif
