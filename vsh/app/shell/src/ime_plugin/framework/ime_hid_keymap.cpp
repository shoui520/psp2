#include "ime_hid_keymap.h"
#include <std/string.h>

namespace {

ImeHidKeymap *s_keymap = NULL;

inline int FindKeyEntry(const HidKeyMapEntry *entries, uint32_t count, uint16_t rawKeyCode)
{
	if (entries == NULL)
		return -1;

	int low = 0;
	int high = static_cast<int>(count) - 1;
	while (low <= high) {
		int mid = (low + high) / 2;
		if (entries[mid].rawKeyCode == rawKeyCode)
			return mid;
		if (entries[mid].rawKeyCode < rawKeyCode)
			low = mid + 1;
		else
			high = mid - 1;
	}
	return -1;
}

} // namespace

ImeHidKeymap *ImeHidKeymap::GetInstance()
{
	if (s_keymap == NULL)
		s_keymap = static_cast<ImeHidKeymap *>(operator new(sizeof(ImeHidKeymap)));
	return s_keymap;
}

void ImeHidKeymap::Init()
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		m_entries[i].shiftState = 0;
		m_entries[i].pendingDeadKey = 0;
		m_entries[i].keyboard = -1;
	}

	ImeHidJaKeymap::GetInstance()->Init();
	ImeHidRuKeymap::GetInstance()->Init();
	ImeHidZhKeymap::GetInstance()->Init();
	ImeHidKoKeymap::GetInstance()->Init();
}

int ImeHidKeymap::ApplyDeadKey(int keyboard, ImeHidTranslateResult *result,
			       const HidDeadKeyGroup *deadKeys, int *keyFlags)
{
	for (; deadKeys->deadKeyChar != 0; deadKeys++) {
		uint16_t pending = 0;
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				pending = m_entries[i].pendingDeadKey;
		}
		if (deadKeys->deadKeyChar != pending)
			continue;

		for (const HidDeadKeyRule *rule = deadKeys->rules; rule->baseChar != 0; rule++) {
			if (rule->baseChar == static_cast<uint8_t>(result->imeKeyCode)) {
				result->imeKeyCode = rule->combinedChar;
				*keyFlags |= 0x40;
				for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
					if (m_entries[i].keyboard == keyboard)
						m_entries[i].pendingDeadKey = 0;
				}
				return 1;
			}
		}
	}
	return 1;
}

int ImeHidKeymap::GetShiftState(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			return m_entries[i].shiftState;
	}
	return 0;
}

const HidKeyLayout *ImeHidKeymap::SelectKeyLayout(int keyboard, int layoutId)
{
	uint8_t jaMode = ImeHidJaKeymap::GetInstance()->GetMode(keyboard);
	uint8_t ruMode = ImeHidRuKeymap::GetInstance()->GetMode(keyboard);
	uint8_t zhMode = ImeHidZhKeymap::GetInstance()->GetMode(keyboard);
	uint8_t koMode = ImeHidKoKeymap::GetInstance()->GetMode(keyboard);
	uint8_t shift = 0;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			shift = m_entries[i].shiftState;
			break;
		}
	}

	switch (layoutId) {
	case 1:  return &s_layoutDk;
	case 2:  return &s_layoutDe;
	case 3:  return &s_layoutDeCh;
	case 4:
	case 25:
	case 27:
	case 28: return &s_layoutEnUs;
	case 5:  return &s_layoutEnGb;
	case 6:  return &s_layoutEs;
	case 7:  return &s_layoutEsLa;
	case 8:  return &s_layoutFi;
	case 9:  return &s_layoutFr;
	case 10: return &s_layoutFrBe;
	case 11: return &s_layoutFrCa;
	case 12: return &s_layoutFrCh;
	case 13: return &s_layoutIt;
	case 14: return &s_layoutNl;
	case 15: return &s_layoutNb;
	case 16: return &s_layoutPl;
	case 17: return &s_layoutPtBr;
	case 18: return &s_layoutPtPt;
	case 19:
		if ((shift & IME_HID_SHIFT_FORCED) != 0)
			return ((shift & IME_HID_SHIFT_NATIVE) != 0) ? &s_layoutRu : &s_layoutEnUs;
		return ((ruMode & 1) != 0) ? &s_layoutRu : &s_layoutEnUs;
	case 20: return &s_layoutSv;
	case 21: return &s_layoutTr;
	case 22: return &s_layoutJaRomaji;
	case 23:
		if ((shift & IME_HID_SHIFT_FORCED) != 0) {
			if ((shift & IME_HID_SHIFT_NATIVE) != 0) {
				if ((shift & IME_HID_SHIFT_KANA_ALT) != 0)
					return &s_layoutJaKanaC;
				if ((shift & IME_HID_SHIFT_KATAKANA) != 0)
					return &s_layoutJaKanaB;
				return &s_layoutJaKanaA;
			}
			return &s_layoutJaRomaji;
		}
		if ((jaMode & 1) != 0)
			return &s_layoutJaKanaA;
		if ((jaMode & 2) != 0)
			return &s_layoutJaKanaB;
		return &s_layoutJaRomaji;
	case 24:
		if ((shift & IME_HID_SHIFT_FORCED) != 0)
			return ((shift & IME_HID_SHIFT_NATIVE) != 0) ? &s_layoutKo : &s_layoutEnUs;
		return ((koMode & 1) != 0) ? &s_layoutKo : &s_layoutEnUs;
	case 26:
		if ((shift & IME_HID_SHIFT_FORCED) != 0)
			return ((shift & IME_HID_SHIFT_NATIVE) != 0) ? &s_layoutZhZhuyin : &s_layoutEnUs;
		return ((zhMode & 1) != 0) ? &s_layoutZhZhuyin : &s_layoutEnUs;
	case 29:
		if ((shift & IME_HID_SHIFT_FORCED) != 0)
			return ((shift & IME_HID_SHIFT_NATIVE) != 0) ? &s_layoutZhCangjie : &s_layoutEnUs;
		return ((zhMode & 1) != 0) ? &s_layoutZhCangjie : &s_layoutEnUs;
	default:
		return NULL;
	}
}

int ImeHidKeymap::Translate(int keyboard, int reserved, int layoutId, uint32_t leds,
			    uint32_t modifiers, uint16_t rawKeyCode, ImeHidTranslateResult *result,
			    int *keyFlags, int action)
{
	(void)reserved;
	const HidKeyLayout *layout = SelectKeyLayout(keyboard, layoutId);
	if (layout == NULL)
		return 0;

	int deadKey = 0;

	bool shifted = (modifiers & 0x22) != 0;
	bool capsLock = (leds & 2) != 0;
	bool altGr = (modifiers & 0x40) != 0;

	/* Swiss German: with Caps Lock the umlaut keys give the capital letters */
	if (layout == &s_layoutDeCh && capsLock) {
		if (!shifted) {
			if (rawKeyCode == '/') {
				result->imeKeyCode = 220;
				return 1;
			} else if (rawKeyCode == '3') {
				result->imeKeyCode = 214;
				return 1;
			} else if (rawKeyCode == '4') {
				result->imeKeyCode = 196;
				return 1;
			}
		} else {
			if (rawKeyCode == '/') {
				result->imeKeyCode = 200;
				return 1;
			} else if (rawKeyCode == '3') {
				result->imeKeyCode = 201;
				return 1;
			} else if (rawKeyCode == '4') {
				result->imeKeyCode = 192;
				return 1;
			}
		}
	}

	const HidKeyMapEntry *table;
	uint32_t count;
	int index;
	bool altGrKey = false;

	if (altGr && (layout->altGrCount != 0 || layout->shiftAltGrCount != 0)) {
		if (shifted) {
			table = layout->shiftAltGr;
			count = layout->shiftAltGrCount;
		} else {
			table = layout->altGr;
			count = layout->altGrCount;
		}
		index = FindKeyEntry(table, count, rawKeyCode);
		if (index != -1) {
			result->imeKeyCode = table[index].outChar;
			if ((table[index].flags & 0x10) != 0 && capsLock) {
				if (shifted) {
					table = layout->altGr;
					count = layout->altGrCount;
				} else {
					table = layout->shiftAltGr;
					count = layout->shiftAltGrCount;
				}
				index = FindKeyEntry(table, count, rawKeyCode);
				if (index != -1)
					result->imeKeyCode = table[index].outChar;
			}
			if (index != -1 && (table[index].flags & 0x20) != 0)
				deadKey = table[index].outChar;
			altGrKey = true;
		}
	}

	if (!altGrKey) {
		if (shifted) {
			table = layout->shift;
			count = layout->shiftCount;
		} else {
			table = layout->normal;
			count = layout->normalCount;
		}
		index = FindKeyEntry(table, count, rawKeyCode);
		if (index != -1 && capsLock) {
			/* Caps Lock in Chinese mode takes the alternate table */
			bool useZhAlt = false;
			if (layoutId == 29 || layoutId == 26) {
				if ((GetShiftState(keyboard) & IME_HID_SHIFT_FORCED) != 0) {
					if ((GetShiftState(keyboard) & IME_HID_SHIFT_NATIVE) != 0)
						useZhAlt = true;
				} else if (ImeHidZhKeymap::GetInstance()->GetMode(keyboard) == 1) {
					useZhAlt = true;
				}
			}
			if (useZhAlt) {
				if (shifted) {
					table = layout->shiftAltGr;
					count = layout->shiftAltGrCount;
				} else {
					table = layout->normal;
					count = layout->normalCount;
				}
			} else if ((table[index].flags & 0x10) != 0) {
				if (shifted) {
					table = layout->normal;
					count = layout->normalCount;
				} else {
					table = layout->shift;
					count = layout->shiftCount;
				}
			}
			index = FindKeyEntry(table, count, rawKeyCode);
		}

		if (index == -1)
			result->imeKeyCode = 0;
		if (index != -1) {
			const HidKeyMapEntry *entry = &table[index];
			if ((entry->flags & 0x40) != 0) {
				if ((leds & 1) != 0) {
					table = layout->shift;
					count = layout->shiftCount;
				} else {
					table = layout->normal;
					count = layout->normalCount;
				}
				index = FindKeyEntry(table, count, rawKeyCode);
				if (index == -1)
					return 0;
				entry = &table[index];
				if ((leds & 1) == 0 &&
				    (rawKeyCode == 89 || rawKeyCode == 90 || rawKeyCode == 91 ||
				     rawKeyCode == 92 || rawKeyCode == 93 || rawKeyCode == 94 ||
				     rawKeyCode == 95 || rawKeyCode == 96 || rawKeyCode == 97 ||
				     rawKeyCode == 99 || rawKeyCode == 98))
					*keyFlags &= ~2;
			}
			result->imeKeyCode = entry->outChar;
			if ((entry->flags & 0x20) != 0)
				deadKey = entry->outChar;
		}
	}

	uint8_t shift = 0;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			shift = m_entries[i].shiftState;
			break;
		}
	}

	if ((shift & IME_HID_SHIFT_RAW) != 0) {
		if (layoutId == 24 && ImeHidKoKeymap::GetInstance()->IsActive(keyboard) == true)
			result->imeKeyCode = ImeHidKoKeymap::GetInstance()->ToCompatibilityJamo(result);
		return 1;
	}

	if (action == 2 && layoutId == 24 &&
	    ImeHidKoKeymap::GetInstance()->IsActive(keyboard) == true) {
		result->imeKeyCode = ImeHidKoKeymap::GetInstance()->ToCompatibilityJamo(result);
		return 1;
	}

	if (layoutId == 23)
		ImeHidJaKeymap::GetInstance()->CombineKana(keyboard, rawKeyCode, result, keyFlags);

	if (layoutId == 24 && ImeHidKoKeymap::GetInstance()->IsActive(keyboard) == true) {
		ImeHidKoKeymap::GetInstance()->Translate(keyboard, result, keyFlags, shifted);
		const uint16_t *output = ImeHidKoKeymap::GetInstance()->GetOutput(keyboard);
		if (output != NULL && result->imeKeyCode != 0) {
			uint16_t outputCount = ImeHidKoKeymap::GetInstance()->GetOutputCount(keyboard);
			result->imeKeyCode = output[0];
			if (outputCount == 2)
				result->charCode = output[1];
		}
	}

	uint16_t pending = 0;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			pending = m_entries[i].pendingDeadKey;
	}
	if (pending != 0 && layout->deadKeys != NULL)
		ApplyDeadKey(keyboard, result, layout->deadKeys, keyFlags);

	if (deadKey != 0) {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				m_entries[i].pendingDeadKey = deadKey;
		}
	} else if (!shifted || result->imeKeyCode != 0) {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard)
				m_entries[i].pendingDeadKey = 0;
		}
	}
	return 1;
}

void ImeHidKeymap::Attach(int keyboard)
{
	int index = IME_HID_KEYMAP_KEYBOARDS;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == -1 && i < index)
			index = i;
		if (m_entries[i].keyboard == keyboard) {
			index = i;
			break;
		}
	}
	if (index < IME_HID_KEYMAP_KEYBOARDS) {
		m_entries[index].keyboard = keyboard;
		ImeHidJaKeymap::GetInstance()->Attach(keyboard);
		ImeHidRuKeymap::GetInstance()->Attach(keyboard);
		ImeHidZhKeymap::GetInstance()->Attach(keyboard);
		ImeHidKoKeymap::GetInstance()->Attach(keyboard);
	}
}

void ImeHidKeymap::SetShiftState(int keyboard, int state)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			m_entries[i].shiftState = static_cast<uint8_t>(state);
			if ((state & IME_HID_SHIFT_FORCED) == 0) {
				ImeHidJaKeymap::GetInstance()->SetShiftState(keyboard, state);
				ImeHidRuKeymap::GetInstance()->SetShiftState(keyboard, state);
				ImeHidZhKeymap::GetInstance()->SetShiftState(keyboard, state);
				ImeHidKoKeymap::GetInstance()->SetShiftState(keyboard, state);
			}
		}
	}
}

int ImeHidKeymap::HandleModifier(int keyboard, int layoutId, const ImeHidKeyModifierState *state,
				 uint8_t action)
{
	if (layoutId == 19)
		return ImeHidRuKeymap::GetInstance()->HandleModifier(keyboard, state, action);
	if (layoutId == 23)
		return ImeHidJaKeymap::GetInstance()->HandleModifier(keyboard, state, action);
	if (layoutId == 24)
		return ImeHidKoKeymap::GetInstance()->HandleModifier(keyboard, state, action);
	if (layoutId == 29 || layoutId == 26)
		return ImeHidZhKeymap::GetInstance()->HandleModifier(keyboard, state, action);
	return 0;
}

void ImeHidKeymap::Reset(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			m_entries[i].pendingDeadKey = 0;
	}
	ImeHidJaKeymap::GetInstance()->Reset(keyboard);
	ImeHidKoKeymap::GetInstance()->Reset(keyboard);
}
