#pragma once

#include <stdint.h>

#include "chara.h"

class WpCamera;

struct CFirstTouchTimer {
	void load();
	void init();
	void cleanup();
	void update();
	void render();

	WpCamera *m_camera;           /* 0x00000 */
	uint32_t m_reserved;          /* 0x00004 */
	CharaObject m_protoDigits[10];/* 0x00008 (28880B) */
	CharaObject m_dot;            /* 0x070D8 (2888B) */
	CharaObject m_colon;          /* 0x07C20 (2888B) */
	CharaObject m_digits[7][10];  /* 0x08768 (202160B) */
	uint8_t m_state;              /* 0x39D18 */
	uint8_t m_released;           /* 0x39D19 */
	uint8_t m_visible;            /* 0x39D1A */
	uint8_t m_flagPad[5];         /* 0x39D1B */
	uint64_t m_elapsedUsec;       /* 0x39D20 */
};
