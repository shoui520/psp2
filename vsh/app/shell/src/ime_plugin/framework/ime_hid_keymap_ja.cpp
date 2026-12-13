#include "ime_hid_keymap.h"
#include <std/string.h>

namespace {

/* kana that take a voiced (dakuten) or semi-voiced (handakuten) mark; the mark keys
 * combine them with the kana typed before */
static const HidDeadKeyRule s_jaHiraDakuten[22] = {
	{ 0x304B, 0x304C },
	{ 0x304D, 0x304E },
	{ 0x304F, 0x3050 },
	{ 0x3051, 0x3052 },
	{ 0x3053, 0x3054 },
	{ 0x3055, 0x3056 },
	{ 0x3057, 0x3058 },
	{ 0x3059, 0x305A },
	{ 0x305B, 0x305C },
	{ 0x305D, 0x305E },
	{ 0x305F, 0x3060 },
	{ 0x3061, 0x3062 },
	{ 0x3064, 0x3065 },
	{ 0x3066, 0x3067 },
	{ 0x3068, 0x3069 },
	{ 0x306F, 0x3070 },
	{ 0x3072, 0x3073 },
	{ 0x3075, 0x3076 },
	{ 0x3078, 0x3079 },
	{ 0x307B, 0x307C },
	{ 0x3046, 0x30F4 },
	{ 0x0000, 0x0000 },
};

static const HidDeadKeyRule s_jaHiraHandakuten[6] = {
	{ 0x306F, 0x3071 },
	{ 0x3072, 0x3074 },
	{ 0x3075, 0x3077 },
	{ 0x3078, 0x307A },
	{ 0x307B, 0x307D },
	{ 0x0000, 0x0000 },
};

static const HidDeadKeyRule s_jaKataDakuten[22] = {
	{ 0x30AB, 0x30AC },
	{ 0x30AD, 0x30AE },
	{ 0x30AF, 0x30B0 },
	{ 0x30B1, 0x30B2 },
	{ 0x30B3, 0x30B4 },
	{ 0x30B5, 0x30B6 },
	{ 0x30B7, 0x30B8 },
	{ 0x30B9, 0x30BA },
	{ 0x30BB, 0x30BC },
	{ 0x30BD, 0x30BE },
	{ 0x30BF, 0x30C0 },
	{ 0x30C1, 0x30C2 },
	{ 0x30C4, 0x30C5 },
	{ 0x30C6, 0x30C7 },
	{ 0x30C8, 0x30C9 },
	{ 0x30CF, 0x30D0 },
	{ 0x30D2, 0x30D3 },
	{ 0x30D5, 0x30D6 },
	{ 0x30D8, 0x30D9 },
	{ 0x30DB, 0x30DC },
	{ 0x30A6, 0x30F4 },
	{ 0x0000, 0x0000 },
};

static const HidDeadKeyRule s_jaKataHandakuten[6] = {
	{ 0x30CF, 0x30D1 },
	{ 0x30D2, 0x30D4 },
	{ 0x30D5, 0x30D7 },
	{ 0x30D8, 0x30DA },
	{ 0x30DB, 0x30DD },
	{ 0x0000, 0x0000 },
};

ImeHidJaKeymap *s_jaKeymap = NULL;

/* the mode to return to when the romaji toggle is released */
uint8_t s_savedMode = 1;

} // namespace

ImeHidJaKeymap *ImeHidJaKeymap::GetInstance()
{
	if (s_jaKeymap == NULL)
		s_jaKeymap = static_cast<ImeHidJaKeymap *>(operator new(sizeof(ImeHidJaKeymap)));
	return s_jaKeymap;
}

void ImeHidJaKeymap::Init()
{
	sce_paf_memset(this, 0, sizeof(*this));
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		m_entries[i].mode = 8;
		m_entries[i].toggleHold = 0;
		m_entries[i].keyboard = -1;
	}
}

void ImeHidJaKeymap::Attach(int keyboard)
{
	int index = IME_HID_KEYMAP_KEYBOARDS;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == -1 && i < index)
			index = i;
		if (m_entries[i].keyboard == keyboard)
			return;
	}
	m_entries[index].keyboard = keyboard;
}

void ImeHidJaKeymap::Reset(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			m_entries[i].lastChar = 0;
			m_entries[i].toggleHold = 0;
			break;
		}
	}
}

uint8_t ImeHidJaKeymap::GetMode(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			return m_entries[i].mode;
	}
	return 1;
}

/* the Kana key (HID 0x35 with no modifiers), or Shift+Alt pressed and released alone,
 * toggles romaji input */
int ImeHidJaKeymap::CheckToggle(int keyboard, const ImeHidKeyModifierState *state, uint8_t action)
{
	uint16_t rawKeyCode = state->rawKeyCode;
	int toggled = 0;

	if (action == 2 && state->modifiers == 0 && rawKeyCode == 53) {
		toggled = 1;
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				m_entries[i].toggleHold = 0;
		}
	}

	if (rawKeyCode == 0) {
		uint32_t modifiers = state->modifiers;
		if (modifiers == 6 || modifiers == 36 || modifiers == 66 || modifiers == 96) {
			if (action == 2) {
				for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
					if (m_entries[i].keyboard == keyboard)
						m_entries[i].toggleHold = 2;
				}
			}
		} else if (modifiers == 0 || modifiers == 2 || modifiers == 32 || modifiers == 4 ||
			   modifiers == 64) {
			for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
				if (m_entries[i].keyboard == keyboard) {
					if (m_entries[i].toggleHold == 2) {
						toggled = 1;
						for (int j = 0; j < IME_HID_KEYMAP_KEYBOARDS; j++) {
							if (m_entries[j].keyboard == keyboard)
								m_entries[j].toggleHold = 0;
						}
					}
					break;
				}
			}
		}
	}

	if (rawKeyCode != 0 || (state->modifiers & ~0x66U) != 0) {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				m_entries[i].toggleHold = 0;
		}
	}
	return toggled;
}

int ImeHidJaKeymap::HandleModifier(int keyboard, const ImeHidKeyModifierState *state,
				   uint8_t action)
{
	uint8_t mode = 1;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			mode = m_entries[i].mode;
			break;
		}
	}

	if ((ImeHidKeymap::GetInstance()->GetShiftState(keyboard) & IME_HID_SHIFT_FORCED) != 0)
		return 0;

	if ((mode & 8) != 0) {
		if (CheckToggle(keyboard, state, action) == 0)
			return 0;
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].mode = s_savedMode;
				break;
			}
		}
		return 1;
	}

	uint8_t next;
	if (CheckToggle(keyboard, state, action) != 0) {
		s_savedMode = mode;
		next = 8;
	} else if ((mode & 2) != 0) {
		/* Katakana/Hiragana key: back to hiragana */
		if (state->modifiers != 0 || state->rawKeyCode != 136 || action != 2)
			return 0;
		next = 1;
	} else if ((mode & 1) != 0) {
		if (state->modifiers != 2 && state->modifiers != 32)
			return 0;
		if (state->rawKeyCode != 136 || action != 2)
			return 0;
		next = 2;
	} else {
		return 0;
	}

	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			m_entries[i].mode = next;
			break;
		}
	}
	return 1;
}

/* HID 0x2F and 0x30 are the dakuten and handakuten keys of the kana layout */
int ImeHidJaKeymap::CombineKana(int keyboard, uint16_t rawKeyCode, ImeHidTranslateResult *result,
				int *keyFlags)
{
	uint16_t lastChar = 0;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			lastChar = m_entries[i].lastChar;
			break;
		}
	}
	int shift = ImeHidKeymap::GetInstance()->GetShiftState(keyboard);
	uint8_t mode = 1;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			mode = m_entries[i].mode;
			break;
		}
	}

	if ((shift & IME_HID_SHIFT_FORCED) != 0) {
		if ((shift & IME_HID_SHIFT_NATIVE) == 0 || (shift & IME_HID_SHIFT_KANA_ALT) != 0)
			return 0;
	} else if ((mode & 4) != 0 || (mode & 8) != 0) {
		return 0;
	}

	if (rawKeyCode == 47) {
		const HidDeadKeyRule *rules;
		if ((shift & IME_HID_SHIFT_FORCED) != 0)
			rules = ((shift & IME_HID_SHIFT_KATAKANA) != 0) ? s_jaKataDakuten : s_jaHiraDakuten;
		else
			rules = ((mode & 2) != 0) ? s_jaKataDakuten : s_jaHiraDakuten;
		for (int i = 0; i < 22; i++) {
			if (rules[i].baseChar == lastChar && lastChar != 0) {
				result->imeKeyCode = rules[i].combinedChar;
				*keyFlags |= 0x40;
				break;
			}
		}
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				m_entries[i].lastChar = 0;
		}
	} else if (rawKeyCode == 48) {
		const HidDeadKeyRule *rules;
		if ((shift & IME_HID_SHIFT_FORCED) != 0)
			rules = ((shift & IME_HID_SHIFT_KATAKANA) != 0) ? s_jaKataHandakuten
								      : s_jaHiraHandakuten;
		else
			rules = ((mode & 2) != 0) ? s_jaKataHandakuten : s_jaHiraHandakuten;
		for (int i = 0; i < 6; i++) {
			if (rules[i].baseChar == lastChar && lastChar != 0) {
				result->imeKeyCode = rules[i].combinedChar;
				*keyFlags |= 0x40;
				break;
			}
		}
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				m_entries[i].lastChar = 0;
		}
	} else {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				m_entries[i].lastChar = static_cast<uint16_t>(result->imeKeyCode);
		}
	}
	return 0;
}

void ImeHidJaKeymap::SetShiftState(int keyboard, int state)
{
	if ((state & IME_HID_SHIFT_FORCED) != 0)
		return;

	if ((state & IME_HID_SHIFT_NATIVE) == 0)
		SetMode(keyboard, 8);
	else if ((state & IME_HID_SHIFT_KATAKANA) != 0)
		SetMode(keyboard, 2);
	else
		SetMode(keyboard, 1);
}
