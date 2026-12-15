#ifndef GAIKAI_TAKP_INPUT_CODEC_H
#define GAIKAI_TAKP_INPUT_CODEC_H

#include "Quantizer.h"
#include <stdint.h>

struct KeyEvent {
	bool pressed;
	uint16_t keyCode;
};

struct MouseButtonEvent {
	bool pressed;
	uint8_t button;
};

struct MouseMoveEvent {
	bool relative;
	int16_t dx;
	int16_t dy;
};

struct MouseWheelEvent {
	int8_t delta;
};

struct GamepadEvent {
	uint8_t controllerId;
	uint32_t changedMask;
	uint32_t digitalButtons;
	uint32_t analogMask;
	uint8_t analogValues[12];
	bool specialPressed;
};

struct MotionEvent {
	uint8_t controllerId;
	float accelX;
	float accelY;
	float accelZ;
	float gyroX;
	float gyroY;
	float gyroZ;
	float orientX;
	float orientY;
	float orientZ;
	float orientW;
	uint16_t stickLX;
	uint16_t stickLY;
	uint16_t stickRX;
	uint16_t stickRY;
};

struct TouchEvent {
	uint8_t fingerId;
	bool active;
	uint8_t touchIndex;
	uint16_t posX;
	uint16_t posY;
};

struct InputEvent {
	int type;
	union {
		KeyEvent key;
		MouseButtonEvent mouseButton;
		MouseMoveEvent mouseMove;
		MouseWheelEvent mouseWheel;
		GamepadEvent gamepad;
		MotionEvent motion;
		TouchEvent touch;
	} data;
};

class InputCodec {
public:
	virtual ~InputCodec() {}

	virtual int getEventType(const uint8_t *buf) = 0;
	virtual int encodeKey(uint8_t *buf, unsigned int size, const KeyEvent *ev) = 0;
	virtual int decodeKey(const uint8_t *buf, unsigned int size, KeyEvent *ev) = 0;
	virtual int encodeMouseButton(uint8_t *buf, unsigned int size, const MouseButtonEvent *ev) = 0;
	virtual int decodeMouseButton(const uint8_t *buf, unsigned int size, MouseButtonEvent *ev) = 0;
	virtual int encodeMouseMove(uint8_t *buf, unsigned int size, const MouseMoveEvent *ev) = 0;
	virtual int decodeMouseMove(const uint8_t *buf, unsigned int size, MouseMoveEvent *ev) = 0;
	virtual int encodeMouseWheel(uint8_t *buf, unsigned int size, const MouseWheelEvent *ev) = 0;
	virtual int decodeMouseWheel(const uint8_t *buf, unsigned int size, MouseWheelEvent *ev) = 0;
	virtual int encodeGamepad(uint8_t *buf, unsigned int size, const GamepadEvent *ev) = 0;
	virtual int decodeGamepad(const uint8_t *buf, unsigned int size, GamepadEvent *ev) = 0;
	virtual int encodeMotion(uint8_t *buf, unsigned int size, const MotionEvent *ev) = 0;
	virtual int decodeMotion(const uint8_t *buf, unsigned int size, MotionEvent *ev) = 0;
	virtual int encodeTouch(uint8_t *buf, unsigned int size, const TouchEvent *ev) = 0;
	virtual int decodeTouch(const uint8_t *buf, unsigned int size, TouchEvent *ev) = 0;
};

class InputCodecV4 : public InputCodec {
public:
	InputCodecV4()
		: m_gyroQuantizer(-30.0f, 30.0f, 16),
		  m_accelQuantizer(-4.0f, 4.0f, 16) {}
	virtual ~InputCodecV4() {}

	virtual int getEventType(const uint8_t *buf);
	virtual int encodeKey(uint8_t *buf, unsigned int size, const KeyEvent *ev);
	virtual int decodeKey(const uint8_t *buf, unsigned int size, KeyEvent *ev);
	virtual int encodeMouseButton(uint8_t *buf, unsigned int size, const MouseButtonEvent *ev);
	virtual int decodeMouseButton(const uint8_t *buf, unsigned int size, MouseButtonEvent *ev);
	virtual int encodeMouseMove(uint8_t *buf, unsigned int size, const MouseMoveEvent *ev);
	virtual int decodeMouseMove(const uint8_t *buf, unsigned int size, MouseMoveEvent *ev);
	virtual int encodeMouseWheel(uint8_t *buf, unsigned int size, const MouseWheelEvent *ev);
	virtual int decodeMouseWheel(const uint8_t *buf, unsigned int size, MouseWheelEvent *ev);
	virtual int encodeGamepad(uint8_t *buf, unsigned int size, const GamepadEvent *ev);
	virtual int decodeGamepad(const uint8_t *buf, unsigned int size, GamepadEvent *ev);
	virtual int encodeMotion(uint8_t *buf, unsigned int size, const MotionEvent *ev);
	virtual int decodeMotion(const uint8_t *buf, unsigned int size, MotionEvent *ev);
	virtual int encodeTouch(uint8_t *buf, unsigned int size, const TouchEvent *ev);
	virtual int decodeTouch(const uint8_t *buf, unsigned int size, TouchEvent *ev);

protected:
	Quantizer m_gyroQuantizer;
	Quantizer m_accelQuantizer;
};

class InputCodecV6 : public InputCodecV4 {
public:
	InputCodecV6();
	virtual ~InputCodecV6() {}

	virtual int encodeTouch(uint8_t *buf, unsigned int size, const TouchEvent *ev);
	virtual int decodeTouch(const uint8_t *buf, unsigned int size, TouchEvent *ev);
};

#endif
