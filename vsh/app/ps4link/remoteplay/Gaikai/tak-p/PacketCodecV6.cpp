#include "PacketCodec.h"

PacketCodecV6::PacketCodecV6()
{
	m_version = 6;
}

PacketCodecV6::~PacketCodecV6()
{
}

void PacketCodecV6::init()
{
	m_inputCodec = new InputCodecV6();
}

RumbleFeedbackBase *PacketCodecV6::createRumbleFeedback()
{
	return new RumbleFeedbackV6();
}

int PacketCodecV6::decodeRumbleFeedback(const uint8_t *buf, unsigned int size, RumbleFeedbackBase *fb)
{
	if (size < 4)
		return -1;
	RumbleFeedbackV6 *rumble = static_cast<RumbleFeedbackV6 *>(fb);
	rumble->m_controllerId = buf[1];
	rumble->m_smallMotor = buf[2];
	rumble->m_largeMotor = buf[3];
	return 4;
}

int PacketCodecV6::encodeRumbleFeedback(const RumbleFeedbackBase *fb, uint8_t *buf, unsigned int size)
{
	if (size < 4)
		return -1;
	const RumbleFeedbackV6 *rumble = static_cast<const RumbleFeedbackV6 *>(fb);
	writePacketTag(buf, 7, false);
	buf[1] = rumble->m_controllerId;
	buf[2] = rumble->m_smallMotor;
	buf[3] = rumble->m_largeMotor;
	return 4;
}

LedFeedbackV6 *PacketCodecV6::createLedFeedback()
{
	return new LedFeedbackV6();
}

int PacketCodecV6::encodeLedFeedback(const LedFeedbackV6 *fb, uint8_t *buf, unsigned int size)
{
	if (size < 8)
		return -1;
	writePacketTag(buf, 9, false);
	for (int i = 0; i < 7; ++i)
		buf[i + 1] = fb->m_ledData[i];
	return 8;
}

int PacketCodecV6::decodeLedFeedback(const uint8_t *buf, unsigned int size, LedFeedbackV6 *fb)
{
	if (size < 4)
		return -1;
	for (int i = 0; i < 7; ++i)
		fb->m_ledData[i] = buf[i + 1];
	return 8;
}
