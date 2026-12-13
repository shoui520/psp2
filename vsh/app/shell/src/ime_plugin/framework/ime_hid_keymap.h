#ifndef IME_PLUGIN_FRAMEWORK_IME_HID_KEYMAP_H
#define IME_PLUGIN_FRAMEWORK_IME_HID_KEYMAP_H

#include <stdint.h>
#include "ime_hid.h"
#include "ime_hid_keymap_tables.h"

/*
 * USB keyboard layouts. ImeHidKeymap turns a HID usage into a character for the
 * selected layout; the four language keymaps keep the per-keyboard input mode of the
 * layouts that switch between a native and a Latin table (Japanese kana/romaji,
 * Korean, Russian, Chinese Zhuyin/Cangjie). Each keymap is a lazily allocated
 * singleton with one entry per keyboard; the plugin only drives keyboard 1.
 */
#define IME_HID_KEYMAP_KEYBOARDS 1

/* ImeHidKeymap shift state bits */
#define IME_HID_SHIFT_FORCED	0x01	/* the bits below override the language keymaps */
#define IME_HID_SHIFT_NATIVE	0x02
#define IME_HID_SHIFT_RAW	0x04
#define IME_HID_SHIFT_KATAKANA	0x08
#define IME_HID_SHIFT_KANA_ALT	0x10

class ImeHidKeymap {
public:
	static ImeHidKeymap *GetInstance();

	void Init();
	int GetShiftState(int keyboard);
	int Translate(int keyboard, int reserved, int layoutId, uint32_t leds, uint32_t modifiers,
		      uint16_t rawKeyCode, ImeHidTranslateResult *result, int *keyFlags, int action);
	void Attach(int keyboard);
	void SetShiftState(int keyboard, int state);
	int HandleModifier(int keyboard, int layoutId, const ImeHidKeyModifierState *state,
			   uint8_t action);
	void Reset(int keyboard);

private:
	struct Entry {
		int keyboard;
		uint8_t shiftState;
		uint16_t pendingDeadKey;
	};

	int ApplyDeadKey(int keyboard, ImeHidTranslateResult *result,
			 const HidDeadKeyGroup *deadKeys, int *keyFlags);
	const HidKeyLayout *SelectKeyLayout(int keyboard, int layoutId);

	Entry m_entries[IME_HID_KEYMAP_KEYBOARDS];
};

/* Chinese Zhuyin and Cangjie (layouts 26 and 29): mode 1 = Chinese, 2 = Latin */
class ImeHidZhKeymap {
public:
	static ImeHidZhKeymap *GetInstance();

	void Init();
	void Attach(int keyboard);
	uint8_t GetMode(int keyboard);
	int HandleModifier(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);
	void SetShiftState(int keyboard, int state);

private:
	struct Entry {
		int keyboard;
		uint8_t mode;
		uint8_t toggleHold;
	};

	int CheckToggle(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);

	Entry m_entries[IME_HID_KEYMAP_KEYBOARDS];
};

/* Japanese (layout 23): mode 1 = hiragana, 2 = katakana, 8 = romaji */
class ImeHidJaKeymap {
public:
	static ImeHidJaKeymap *GetInstance();

	void Init();
	void Attach(int keyboard);
	void Reset(int keyboard);
	uint8_t GetMode(int keyboard);
	int HandleModifier(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);
	int CombineKana(int keyboard, uint16_t rawKeyCode, ImeHidTranslateResult *result,
			int *keyFlags);
	void SetShiftState(int keyboard, int state);

private:
	struct Entry {
		int keyboard;
		uint8_t mode;
		uint16_t lastChar;
		uint8_t toggleHold;
	};

	int CheckToggle(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);
	void SetMode(int keyboard, uint8_t mode)
	{
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].mode = mode;
				break;
			}
		}
	}

	Entry m_entries[IME_HID_KEYMAP_KEYBOARDS];
};

/* Hangul composition state: initial, medial and final jamo of the syllable */
struct ImeHangulJamoBuffer {
	uint16_t *data;
	uint16_t length;
	uint16_t capacity;
};

enum {
	IME_HANGUL_CHOSEONG,
	IME_HANGUL_JUNGSEONG,
	IME_HANGUL_JONGSEONG,
};

struct ImeHangulAutomaton {
	int phase;
	uint16_t jamo[3];
	ImeHangulJamoBuffer current;
	ImeHangulJamoBuffer saved;
	uint16_t currentData[6];
	uint16_t savedData[6];
};

/* Korean (layout 24): mode 1 = Hangul, 2 = Latin */
class ImeHidKoKeymap {
public:
	static ImeHidKoKeymap *GetInstance();

	void Init();
	void Attach(int keyboard);
	void Reset(int keyboard);
	uint8_t GetMode(int keyboard);
	int HandleModifier(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);
	const uint16_t *GetOutput(int keyboard);
	int Translate(int keyboard, ImeHidTranslateResult *result, int *keyFlags, bool shifted);
	void SetShiftState(int keyboard, int state);
	uint16_t GetOutputCount(int keyboard);
	bool IsActive(int keyboard);
	uint16_t ToCompatibilityJamo(const ImeHidTranslateResult *result);

private:
	struct Entry {
		int keyboard;
		uint8_t mode;
		ImeHangulAutomaton automaton;
		uint8_t toggleHold;
		uint16_t output[3];
		uint16_t outputCount;
		uint16_t lastChar;
	};

	void ResetAutomaton(int keyboard);
	int CheckToggle(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);
	uint16_t CombineJongseong(uint16_t first, uint16_t second);
	uint16_t CombineJungseong(uint16_t first, uint16_t second);
	void Recompose(ImeHangulAutomaton *automaton);
	void UpdatePhase(ImeHangulAutomaton *automaton);
	uint16_t JongseongToChoseong(uint16_t jamo);
	uint16_t ChoseongToJongseong(uint16_t jamo);
	int Feed(ImeHangulAutomaton *automaton, uint16_t jamo);
	int Backspace(ImeHangulAutomaton *automaton, uint16_t *output, uint16_t *outputCount);

	Entry m_entries[IME_HID_KEYMAP_KEYBOARDS];
};

/* Russian (layout 19): mode 1 = Cyrillic, 2 = Latin */
class ImeHidRuKeymap {
public:
	static ImeHidRuKeymap *GetInstance();

	void Init();
	void Attach(int keyboard);
	uint8_t GetMode(int keyboard);
	int HandleModifier(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);
	void SetShiftState(int keyboard, int state);

private:
	struct Entry {
		int keyboard;
		uint8_t mode;
		uint8_t toggleHold;
	};

	int CheckToggle(int keyboard, const ImeHidKeyModifierState *state, uint8_t action);

	Entry m_entries[IME_HID_KEYMAP_KEYBOARDS];
};

#endif
