#include "InputCodec.h"

InputCodecV6::InputCodecV6()
{
	m_accelQuantizer = Quantizer(-5.0f, 5.0f, 16);
}

int InputCodecV6::encodeTouch(uint8_t *buf, unsigned int size, const TouchEvent *ev)
{
	if (size < 5)
		return -1;
	buf[0] = (uint8_t)((ev->active ? 0x10U : 0U) | 0xC0U | ev->fingerId);
	buf[1] = (uint8_t)(ev->touchIndex & 0x7FU);
	buf[2] = (uint8_t)(ev->posX >> 4);
	buf[3] = (uint8_t)(((ev->posX & 0xFU) << 4) | ((ev->posY >> 8) & 0xFU));
	buf[4] = (uint8_t)ev->posY;
	return 5;
}

int InputCodecV6::decodeTouch(const uint8_t *buf, unsigned int size, TouchEvent *ev)
{
	if (size < 5)
		return -1;
	ev->fingerId = (uint8_t)(buf[0] & 3U);
	ev->touchIndex = (uint8_t)(buf[1] & 0x7FU);
	ev->posX = (uint16_t)(((uint16_t)buf[2] << 4) | (buf[3] >> 4));
	ev->posY = (uint16_t)((((uint16_t)(buf[3] & 0xFU)) << 8) | buf[4]);
	ev->active = (buf[0] & 0x10U) != 0;
	return 5;
}
