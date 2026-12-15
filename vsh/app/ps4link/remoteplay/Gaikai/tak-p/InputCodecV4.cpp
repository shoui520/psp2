#include "InputCodec.h"
#include "ByteOrder.h"
#include <math.h>
#include <stdlib.h>

int InputCodecV4::getEventType(const uint8_t *buf)
{
	switch (*buf >> 5) {
	case 0:
		return 0;
	case 1:
		return 1;
	case 2:
		return 2;
	case 3:
		return 3;
	case 4:
		return 4;
	case 5:
		return 5;
	case 6:
		return 6;
	case 7:
		return 8;
	default:
		abort();
	}
}

int InputCodecV4::encodeKey(uint8_t *buf, unsigned int size, const KeyEvent *ev)
{
	if (size < 2)
		return -1;
	buf[0] = (uint8_t)(((ev->keyCode >> 8) & 0xFU) | (ev->pressed ? 0x10U : 0U));
	buf[1] = (uint8_t)ev->keyCode;
	return 2;
}

int InputCodecV4::decodeKey(const uint8_t *buf, unsigned int size, KeyEvent *ev)
{
	if (size < 2)
		return -1;
	ev->keyCode = (uint16_t)(buf[1] | ((buf[0] & 0xFU) << 8));
	ev->pressed = (buf[0] & 0x10U) != 0;
	return 2;
}

int InputCodecV4::encodeMouseButton(uint8_t *buf, unsigned int size, const MouseButtonEvent *ev)
{
	if (size == 0)
		return -1;
	buf[0] = (uint8_t)((ev->button & 0xFU) | (ev->pressed ? 0x10U : 0U) | 0x20U);
	return 1;
}

int InputCodecV4::decodeMouseButton(const uint8_t *buf, unsigned int size, MouseButtonEvent *ev)
{
	if (size == 0)
		return -1;
	ev->button = (uint8_t)(buf[0] & 0xFU);
	ev->pressed = (buf[0] & 0x10U) != 0;
	return 1;
}

int InputCodecV4::encodeMouseMove(uint8_t *buf, unsigned int size, const MouseMoveEvent *ev)
{
	if (size < 4)
		return -1;
	int dx = ev->dx;
	int dy = ev->dy;
	uint8_t flags = (uint8_t)(0x40U | (ev->relative ? 0x10U : 0U));
	if (dx < 0) {
		flags |= 8U;
		dx = -dx;
	}
	if (dy < 0) {
		flags |= 4U;
		dy = -dy;
	}
	buf[0] = (uint8_t)(flags | ((dx >> 11) & 3));
	buf[1] = (uint8_t)(dx >> 3);
	buf[2] = (uint8_t)(((dx & 7) << 5) | ((dy >> 8) & 0x1F));
	buf[3] = (uint8_t)dy;
	return 4;
}

int InputCodecV4::decodeMouseMove(const uint8_t *buf, unsigned int size, MouseMoveEvent *ev)
{
	if (size < 4)
		return -1;
	int dx = ((buf[0] & 3) << 11) | ((int)buf[1] << 3) | ((buf[2] >> 5) & 7);
	if (buf[0] & 8U)
		dx = -dx;
	ev->dx = (int16_t)dx;
	int dy = ((buf[2] & 0x1F) << 8) | buf[3];
	if (buf[0] & 4U)
		dy = -dy;
	ev->dy = (int16_t)dy;
	ev->relative = (buf[0] & 0x10U) != 0;
	return 4;
}

int InputCodecV4::encodeMouseWheel(uint8_t *buf, unsigned int size, const MouseWheelEvent *ev)
{
	if (size == 0)
		return -1;
	int delta = ev->delta;
	uint8_t sign = delta < 0 ? 0x10U : 0U;
	if (delta < 0)
		delta = -delta;
	buf[0] = (uint8_t)((delta & 0xF) | sign | 0x60U);
	return 1;
}

int InputCodecV4::decodeMouseWheel(const uint8_t *buf, unsigned int size, MouseWheelEvent *ev)
{
	if (size == 0)
		return -1;
	int delta = buf[0] & 0xF;
	if (buf[0] & 0x10U)
		delta = -delta;
	ev->delta = (int8_t)delta;
	return 1;
}

int InputCodecV4::encodeGamepad(uint8_t *buf, unsigned int size, const GamepadEvent *ev)
{
	uint32_t mask = ev->changedMask;
	if (mask == 0)
		return 0;

	uint8_t digitalIds[16];
	uint8_t digitalVals[16];
	int digitalCount = 0;

	if (mask & 0x3F000U) {
		for (int bit = 12; bit <= 17; ++bit) {
			uint32_t bitMask = 1U << bit;
			if (mask & bitMask) {
				digitalIds[digitalCount] = (uint8_t)bit;
				digitalVals[digitalCount] = (ev->digitalButtons & bitMask) ? 1 : 0;
				++digitalCount;
			}
		}
	}

	int remaining = digitalCount;
	if (mask & 0xFFFU) {
		for (int i = 0; i < 12; ++i) {
			if (mask & (1U << i))
				++remaining;
		}
	}
	bool hasSpecial = (mask & 0x40000000U) != 0;
	if (hasSpecial)
		++remaining;

	if (size == 0)
		return -1;

	buf[0] = (uint8_t)(ev->controllerId | 0x80U);
	unsigned int offset = 1;
	unsigned int avail = size - 1;

	if (hasSpecial) {
		--remaining;
		if (avail == 0)
			return -1;
		uint8_t byteVal = ev->specialPressed ? 63 : 31;
		if (remaining == 0)
			byteVal |= 0x80U;
		buf[offset++] = byteVal;
		--avail;
	}

	for (int i = 0; i < digitalCount; ++i) {
		--remaining;
		if (avail == 0)
			return -1;
		uint8_t byteVal = digitalIds[i];
		if (digitalVals[i])
			byteVal |= 0x20U;
		if (remaining == 0)
			byteVal |= 0x80U;
		buf[offset++] = byteVal;
		--avail;
	}

	for (int i = 0; i < 12; ++i) {
		if (mask & (1U << i)) {
			--remaining;
			if (avail < 2)
				return -1;
			uint8_t byteVal = (uint8_t)i;
			if (remaining == 0)
				byteVal |= 0x80U;
			buf[offset] = byteVal;
			buf[offset + 1] = ev->analogValues[i];
			offset += 2;
			avail -= 2;
		}
	}

	return (int)offset;
}

int InputCodecV4::decodeGamepad(const uint8_t *buf, unsigned int size, GamepadEvent *ev)
{
	if (size < 2)
		return -1;

	ev->controllerId = (uint8_t)(buf[0] & 3U);
	ev->changedMask = 0;
	ev->digitalButtons = 0;
	ev->analogMask = 0;

	unsigned int pos = 1;
	for (;;) {
		if (pos >= size)
			return -1;

		uint8_t tag = buf[pos];
		uint8_t id = (uint8_t)(tag & 0x1FU);
		uint32_t bit;
		if (id <= 17)
			bit = 1U << id;
		else if (id == 31)
			bit = 0x40000000U;
		else
			bit = 0x80000000U;

		if (bit & 0x3F000U) {
			if (tag & 0x20U)
				ev->digitalButtons |= bit;
			++pos;
		} else if (bit & 0xFFFU) {
			if (size - pos < 2)
				return -1;
			ev->analogMask |= bit;
			ev->analogValues[id] = buf[pos + 1];
			pos += 2;
		} else if (bit == 0x40000000U) {
			ev->specialPressed = (tag & 0x20U) != 0;
			++pos;
		} else {
			return -1;
		}

		ev->changedMask |= bit;
		if (tag & 0x80U)
			return (int)pos;
	}
}

int InputCodecV4::encodeMotion(uint8_t *buf, unsigned int size, const MotionEvent *ev)
{
	if (size < 25)
		return -1;

	buf[0] = (uint8_t)(ev->controllerId | 0xA0U);

	uint16_t gx = (uint16_t)m_gyroQuantizer.quantize(ev->gyroX);
	uint16_t gy = (uint16_t)m_gyroQuantizer.quantize(ev->gyroY);
	uint16_t gz = (uint16_t)m_gyroQuantizer.quantize(ev->gyroZ);
	uint16_t ax = (uint16_t)m_accelQuantizer.quantize(ev->accelX);
	uint16_t ay = (uint16_t)m_accelQuantizer.quantize(ev->accelY);
	uint16_t az = (uint16_t)m_accelQuantizer.quantize(ev->accelZ);

	float q[4] = { ev->orientX, ev->orientY, ev->orientZ, ev->orientW };
	float aq[4] = {
		q[0] < 0.0f ? -q[0] : q[0],
		q[1] < 0.0f ? -q[1] : q[1],
		q[2] < 0.0f ? -q[2] : q[2],
		q[3] < 0.0f ? -q[3] : q[3]
	};

	int maxIdx = 0;
	float maxVal = aq[0];
	for (int i = 1; i < 4; ++i) {
		if (aq[i] > maxVal) {
			maxVal = aq[i];
			maxIdx = i;
		}
	}

	uint32_t packed = ((uint32_t)maxIdx << 1) | (q[maxIdx] < 0.0f ? 1U : 0U);
	int shift = 3;
	for (int i = 0; i < 4; ++i) {
		if (i == maxIdx)
			continue;
		packed |= (quantizer.quantize(q[i]) << shift);
		shift += 9;
	}

	buf[1] = (uint8_t)gx;
	buf[2] = (uint8_t)(gx >> 8);
	buf[3] = (uint8_t)gy;
	buf[4] = (uint8_t)(gy >> 8);
	buf[5] = (uint8_t)gz;
	buf[6] = (uint8_t)(gz >> 8);
	buf[7] = (uint8_t)ax;
	buf[8] = (uint8_t)(ax >> 8);
	buf[9] = (uint8_t)ay;
	buf[10] = (uint8_t)(ay >> 8);
	buf[11] = (uint8_t)az;
	buf[12] = (uint8_t)(az >> 8);
	buf[13] = (uint8_t)packed;
	buf[14] = (uint8_t)(packed >> 8);
	buf[15] = (uint8_t)(packed >> 16);
	buf[16] = (uint8_t)(packed >> 24);

	gk_writeBE16(buf + 17, ev->stickLX);
	gk_writeBE16(buf + 19, ev->stickLY);
	gk_writeBE16(buf + 21, ev->stickRX);
	gk_writeBE16(buf + 23, ev->stickRY);
	return 25;
}

int InputCodecV4::decodeMotion(const uint8_t *buf, unsigned int size, MotionEvent *ev)
{
	if (size < 25)
		return -1;

	ev->controllerId = (uint8_t)(buf[0] & 3U);

	uint16_t gx = (uint16_t)(buf[1] | ((uint16_t)buf[2] << 8));
	uint16_t gy = (uint16_t)(buf[3] | ((uint16_t)buf[4] << 8));
	uint16_t gz = (uint16_t)(buf[5] | ((uint16_t)buf[6] << 8));
	uint16_t ax = (uint16_t)(buf[7] | ((uint16_t)buf[8] << 8));
	uint16_t ay = (uint16_t)(buf[9] | ((uint16_t)buf[10] << 8));
	uint16_t az = (uint16_t)(buf[11] | ((uint16_t)buf[12] << 8));

	ev->gyroX = m_gyroQuantizer.dequantize(gx);
	ev->gyroY = m_gyroQuantizer.dequantize(gy);
	ev->gyroZ = m_gyroQuantizer.dequantize(gz);
	ev->accelX = m_accelQuantizer.dequantize(ax);
	ev->accelY = m_accelQuantizer.dequantize(ay);
	ev->accelZ = m_accelQuantizer.dequantize(az);

	uint32_t packed = (uint32_t)buf[13]
		| ((uint32_t)buf[14] << 8)
		| ((uint32_t)buf[15] << 16)
		| ((uint32_t)buf[16] << 24);

	float compA = quantizer.dequantize((packed >> 3) & 0x1FFU);
	float compB = quantizer.dequantize((packed >> 12) & 0x1FFU);
	float compC = quantizer.dequantize((packed >> 21) & 0x1FFU);
	float missing = sqrtf(1.0f - compA * compA - compB * compB - compC * compC);
	if (packed & 1U)
		missing = -missing;

	int maxIdx = (int)((packed >> 1) & 3U);
	switch (maxIdx) {
	case 0:
		ev->orientX = missing;
		ev->orientY = compA;
		ev->orientZ = compB;
		ev->orientW = compC;
		break;
	case 1:
		ev->orientX = compA;
		ev->orientY = missing;
		ev->orientZ = compB;
		ev->orientW = compC;
		break;
	case 2:
		ev->orientX = compA;
		ev->orientY = compB;
		ev->orientZ = missing;
		ev->orientW = compC;
		break;
	case 3:
		ev->orientX = compA;
		ev->orientY = compB;
		ev->orientZ = compC;
		ev->orientW = missing;
		break;
	}

	ev->stickLX = gk_readBE16(buf + 17);
	ev->stickLY = gk_readBE16(buf + 19);
	ev->stickRX = gk_readBE16(buf + 21);
	ev->stickRY = gk_readBE16(buf + 23);
	return 25;
}

int InputCodecV4::encodeTouch(uint8_t *, unsigned int, const TouchEvent *)
{
	return -1;
}

int InputCodecV4::decodeTouch(const uint8_t *, unsigned int, TouchEvent *)
{
	return -1;
}
