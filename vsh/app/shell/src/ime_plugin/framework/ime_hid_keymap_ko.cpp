#include "ime_hid_keymap.h"
#include <std/string.h>

namespace {

ImeHidKoKeymap *s_koKeymap = NULL;

inline void ResetJamoBuffer(ImeHangulJamoBuffer *buffer, uint16_t *storage)
{
	buffer->capacity = 6;
	buffer->length = 0;
	buffer->data = storage;
	sce_paf_memset(storage, 0, 6 * sizeof(uint16_t));
}

inline void ResetHangul(ImeHangulAutomaton *automaton)
{
	ResetJamoBuffer(&automaton->current, automaton->currentData);
	ResetJamoBuffer(&automaton->saved, automaton->savedData);
	automaton->jamo[IME_HANGUL_CHOSEONG] = 0x115FU;
	automaton->jamo[IME_HANGUL_JUNGSEONG] = 0x1160U;
	automaton->jamo[IME_HANGUL_JONGSEONG] = 0x11A7U;
	automaton->phase = 1;
}


inline uint16_t LastJamo(const ImeHangulJamoBuffer *buffer)
{
	if (buffer == NULL || buffer->length <= 0)
		return 0;
	return buffer->data[buffer->length - 1];
}

inline uint16_t PopJamo(ImeHangulJamoBuffer *buffer)
{
	uint16_t jamo = 0;
	if (buffer->data != NULL && buffer->length > 0) {
		buffer->length--;
		jamo = buffer->data[buffer->length];
		buffer->data[buffer->length] = 0;
	}
	return jamo;
}

inline void PushJamo(ImeHangulJamoBuffer *buffer, uint16_t jamo)
{
	if (buffer->data != NULL && buffer->length < buffer->capacity)
		buffer->data[buffer->length++] = jamo;
}

inline void ClearJamo(ImeHangulJamoBuffer *buffer)
{
	for (int i = 0; i < buffer->capacity; i++)
		buffer->data[i] = 0;
	buffer->length = 0;
}

/* drop the jamo typed so far but keep the saved copy */
inline void ClearHangul(ImeHangulAutomaton *automaton)
{
	ClearJamo(&automaton->current);
	automaton->jamo[IME_HANGUL_CHOSEONG] = 0x115FU;
	automaton->jamo[IME_HANGUL_JUNGSEONG] = 0x1160U;
	automaton->jamo[IME_HANGUL_JONGSEONG] = 0x11A7U;
	automaton->phase = 1;
}

inline uint16_t JamoAt(const ImeHangulJamoBuffer *buffer, uint32_t index)
{
	if (index >= buffer->capacity)
		return 0;
	return buffer->data[index];
}

/* 1 = initial consonant, 2 = vowel, 3 = final consonant */
inline int JamoKind(uint16_t jamo)
{
	if (jamo >= 0x1100U && jamo <= 0x115FU)
		return 1;
	if (jamo >= 0x1160U && jamo <= 0x11A7U)
		return 2;
	if (jamo >= 0x11A8U && jamo <= 0x11FFU)
		return 3;
	return 0;
}

inline bool IsHangul(uint16_t ch)
{
	return (ch >= 0xAC00U && ch <= 0xD7AFU) || (ch >= 0x1100U && ch <= 0x11FFU) ||
	       (ch >= 0x3130U && ch <= 0x318FU);
}

/* conjoining jamo to Hangul Compatibility Jamo (U+3131..) */
inline uint16_t JamoToCompatibility(uint16_t jamo)
{
	if (jamo >= 0x1100U && jamo <= 0x1112U) {
		const uint32_t choseong[19] = {
			0x3131, 0x3132, 0x3134, 0x3137, 0x3138, 0x3139, 0x3141, 0x3142, 0x3143, 0x3145,
			0x3146, 0x3147, 0x3148, 0x3149, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E
		};
		return static_cast<uint16_t>(choseong[static_cast<int>(jamo) - 0x1100]);
	}
	if (jamo >= 0x1161U && jamo <= 0x1175U)
		return static_cast<uint16_t>(jamo + (0x314F - 0x1161U));
	if (jamo >= 0x11A8U && jamo <= 0x11C2U) {
		const uint32_t jongseong[27] = {
			0x3131, 0x3132, 0x3133, 0x3134, 0x3135, 0x3136, 0x3137, 0x3139, 0x313A, 0x313B,
			0x313C, 0x313D, 0x313E, 0x313F, 0x3140, 0x3141, 0x3142, 0x3144, 0x3145, 0x3146,
			0x3147, 0x3148, 0x314A, 0x314B, 0x314C, 0x314D, 0x314E
		};
		return static_cast<uint16_t>(jongseong[static_cast<int>(jamo) - 0x11A8]);
	}
	return 0;
}

/* the syllable being composed, or the lone jamo while it has no vowel */
inline uint16_t ComposeSyllable(const ImeHangulAutomaton *automaton)
{
	uint16_t jongseong = automaton->jamo[IME_HANGUL_JONGSEONG];
	if (jongseong < 0x11A7U || automaton->jamo[IME_HANGUL_JONGSEONG] > 0x11C2U)
		jongseong = 0x11A7U;

	uint16_t syllable = 0;
	if (automaton->jamo[IME_HANGUL_CHOSEONG] <= 0x1112U) {
		if (automaton->jamo[IME_HANGUL_JUNGSEONG] == 0x1160U)
			syllable = automaton->jamo[IME_HANGUL_CHOSEONG];
		else if (automaton->jamo[IME_HANGUL_JUNGSEONG] >= 0x1161U && automaton->jamo[IME_HANGUL_JUNGSEONG] <= 0x1175U)
			syllable = static_cast<uint16_t>(
				0xAC00U + ((automaton->jamo[IME_HANGUL_CHOSEONG] - 0x1100U) * 21 +
					  (automaton->jamo[IME_HANGUL_JUNGSEONG] - 0x1161U)) * 28 +
				(jongseong - 0x11A7U));
	} else if (automaton->jamo[IME_HANGUL_JUNGSEONG] == 0x1160U) {
		if (jongseong >= 0x11A7U && jongseong <= 0x11C2U)
			syllable = jongseong;
	} else if (automaton->jamo[IME_HANGUL_JUNGSEONG] >= 0x1161U && automaton->jamo[IME_HANGUL_JUNGSEONG] <= 0x1175U) {
		syllable = automaton->jamo[IME_HANGUL_JUNGSEONG];
	}
	return syllable;
}

inline uint16_t CompatibilityChar(uint16_t ch)
{
	if (ch >= 0x1100U && ch <= 0x11F9U)
		ch = JamoToCompatibility(ch);
	return ch;
}

inline uint16_t DisplayChar(const ImeHangulAutomaton *automaton)
{
	return CompatibilityChar(ComposeSyllable(automaton));
}

/* a character that is also on the Korean key layout is still being composed; the tables are
 * checked against the conjoining form, before the display conversion */
inline void MarkComposed(int *keyFlags, uint16_t ch)
{
	*keyFlags |= 0x40;
	for (uint32_t i = 0; i < 74; i++) {
		if (s_layoutKo_norm[i].outChar == ch)
			*keyFlags &= ~0x40;
	}
	for (uint32_t i = 0; i < 74; i++) {
		if (s_layoutKo_shift[i].outChar == ch)
			*keyFlags &= ~0x40;
	}
}

} // namespace

ImeHidKoKeymap *ImeHidKoKeymap::GetInstance()
{
	if (s_koKeymap == NULL)
		s_koKeymap = static_cast<ImeHidKoKeymap *>(operator new(sizeof(ImeHidKoKeymap)));
	return s_koKeymap;
}

void ImeHidKoKeymap::Init()
{
	sce_paf_memset(this, 0, sizeof(*this));
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		m_entries[i].mode = 2;
		m_entries[i].toggleHold = 0;
		m_entries[i].keyboard = -1;
		ResetHangul(&m_entries[i].automaton);
	}
}

void ImeHidKoKeymap::Attach(int keyboard)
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

void ImeHidKoKeymap::Reset(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			m_entries[i].toggleHold = 0;
			ResetHangul(&m_entries[i].automaton);
			break;
		}
	}
}

uint8_t ImeHidKoKeymap::GetMode(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			return m_entries[i].mode;
	}
	return 1;
}

void ImeHidKoKeymap::ResetAutomaton(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			ResetHangul(&m_entries[i].automaton);
	}
}

/* Right Alt (Hangul key) or the Hangul/English key (HID 0x90), or Shift+Alt pressed and
 * released alone, toggles the mode */
int ImeHidKoKeymap::CheckToggle(int keyboard, const ImeHidKeyModifierState *state, uint8_t action)
{
	uint16_t rawKeyCode = state->rawKeyCode;
	int toggled = 0;

	if (action == 2) {
		if ((rawKeyCode == 0 && state->modifiers == 64) ||
		    (rawKeyCode == 144 && state->modifiers == 0)) {
			toggled = 1;
			for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
				if (m_entries[i].keyboard == keyboard)
					m_entries[i].toggleHold = 0;
			}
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

int ImeHidKoKeymap::HandleModifier(int keyboard, const ImeHidKeyModifierState *state,
				   uint8_t action)
{
	uint8_t mode = 1;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			mode = m_entries[i].mode;
			break;
		}
	}

	if ((ImeHidKeymap::GetInstance()->GetShiftState(keyboard) & IME_HID_SHIFT_FORCED) == 0 &&
	    CheckToggle(keyboard, state, action) == 1) {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].mode = ((mode & 2) != 0) ? 1 : 2;
				break;
			}
		}
		ResetAutomaton(keyboard);
		return 1;
	}
	return 0;
}

/* two final consonants that make a double final (ㄳ, ㄵ, ...) */
uint16_t ImeHidKoKeymap::CombineJongseong(uint16_t first, uint16_t second)
{
	switch (first) {
	case 0x1100U:
	case 0x11A8U:
		switch (second) {
		case 0x11BAU:
		case 0x1109U:
			return 0x11AAU;
		case 0x11A8U:
		case 0x1101U:
			return 0x11A9U;
		}
		break;
	case 0x1102U:
	case 0x11ABU:
		switch (second) {
		case 0x11C2U:
		case 0x1112U:
			return 0x11ADU;
		case 0x11BDU:
		case 0x110CU:
			return 0x11ACU;
		}
		break;
	case 0x1105U:
	case 0x11AFU:
		switch (second) {
		case 0x1100U:
		case 0x11A8U:
			return 0x11B0U;
		case 0x1106U:
		case 0x11B7U:
			return 0x11B1U;
		case 0x1107U:
		case 0x11B8U:
			return 0x11B2U;
		case 0x1109U:
		case 0x11BAU:
			return 0x11B3U;
		case 0x1110U:
		case 0x11C0U:
			return 0x11B4U;
		case 0x1111U:
		case 0x11C1U:
			return 0x11B5U;
		case 0x1112U:
		case 0x11C2U:
			return 0x11B6U;
		}
		break;
	case 0x1107U:
	case 0x11B8U:
		switch (second) {
		case 0x1109U:
		case 0x11BAU:
			return 0x11B9U;
		}
		break;
	}
	return 0;
}

/* two vowels that make a diphthong (ㅐ, ㅘ, ...) */
uint16_t ImeHidKoKeymap::CombineJungseong(uint16_t first, uint16_t second)
{
	switch (first) {
	case 0x1161U:
		switch (second) {
		case 0x1175U:
			return 0x1162U;
		}
		break;
	case 0x1163U:
		switch (second) {
		case 0x1175U:
			return 0x1164U;
		}
		break;
	case 0x1165U:
		switch (second) {
		case 0x1175U:
			return 0x1166U;
		}
		break;
	case 0x1167U:
		switch (second) {
		case 0x1175U:
			return 0x1168U;
		}
		break;
	case 0x1169U:
		switch (second) {
		case 0x1161U:
			return 0x116AU;
		case 0x1162U:
			return 0x116BU;
		case 0x1175U:
			return 0x116CU;
		}
		break;
	case 0x116AU:
		switch (second) {
		case 0x1175U:
			return 0x116BU;
		}
		break;
	case 0x116EU:
		switch (second) {
		case 0x1165U:
			return 0x116FU;
		case 0x1166U:
			return 0x1170U;
		case 0x1175U:
			return 0x1171U;
		}
		break;
	case 0x116FU:
		switch (second) {
		case 0x1175U:
			return 0x1170U;
		}
		break;
	case 0x1173U:
		switch (second) {
		case 0x1175U:
			return 0x1174U;
		}
		break;
	}
	return 0;
}

/* rebuild the syllable from the jamo typed so far */
void ImeHidKoKeymap::Recompose(ImeHangulAutomaton *automaton)
{
	uint16_t length = automaton->current.length;
	automaton->jamo[IME_HANGUL_CHOSEONG] = 0x115FU;
	automaton->jamo[IME_HANGUL_JUNGSEONG] = 0x1160U;
	automaton->jamo[IME_HANGUL_JONGSEONG] = 0x11A7U;

	int vowels = 0;
	int vowel = 0;
	for (int i = 0; i < length; i++) {
		uint16_t jamo = automaton->current.data[i];
		int kind = JamoKind(jamo);
		switch (kind) {
		case 2:
			if (vowels++ == 0) {
				vowel = jamo;
			} else {
				jamo = CombineJungseong(vowel, jamo);
				vowel = jamo;
			}
			/* fall through */
		case 1:
			automaton->jamo[static_cast<uint32_t>(kind - 1)] = jamo;
			break;
		case 3:
			if (automaton->jamo[IME_HANGUL_JONGSEONG] != 0x11A7U)
				jamo = CombineJongseong(automaton->jamo[IME_HANGUL_JONGSEONG], jamo);
			automaton->jamo[IME_HANGUL_JONGSEONG] = jamo;
			break;
		}
	}
}

void ImeHidKoKeymap::UpdatePhase(ImeHangulAutomaton *automaton)
{
	int phase = 1;
	for (int i = 0; i < automaton->current.length; i++) {
		switch (JamoKind(JamoAt(&automaton->current, i))) {
		case 1:
			phase = (i == 0) ? 2 : 1;
			break;
		case 2:
			switch (i) {
			case 0:
				phase = 3;
				break;
			case 1:
				phase = (phase == 2) ? 3 : 4;
				break;
			case 2:
				phase = (phase == 3) ? 4 : 9;
				break;
			case 3:
				phase = 9;
				break;
			default:
				phase = 1;
				break;
			}
			break;
		case 3:
			switch (i) {
			case 0:
				break;
			case 1:
				if (phase == 2)
					phase = 6;
				break;
			case 2:
				phase = 5;
				break;
			case 3:
				if (phase == 3 || phase == 4) {
					phase = 5;
					break;
				}
				/* fall through */
			case 4:
				if (phase == 3 || phase == 4 || phase == 9) {
					phase = 5;
					break;
				}
				/* fall through */
			case 5:
				phase = 6;
				break;
			default:
				phase = 1;
				break;
			}
			break;
		}
	}
	automaton->phase = phase;
}

uint16_t ImeHidKoKeymap::JongseongToChoseong(uint16_t jamo)
{
	switch (jamo) {
	case 0x11A8U: return 0x1100U;
	case 0x11A9U: return 0x1101U;
	case 0x11ABU: return 0x1102U;
	case 0x11AEU: return 0x1103U;
	case 0x11AFU: return 0x1105U;
	case 0x11B7U: return 0x1106U;
	case 0x11B8U: return 0x1107U;
	case 0x11BAU: return 0x1109U;
	case 0x11BBU: return 0x110AU;
	case 0x11BCU: return 0x110BU;
	case 0x11BDU: return 0x110CU;
	case 0x11BEU: return 0x110EU;
	case 0x11BFU: return 0x110FU;
	case 0x11C0U: return 0x1110U;
	case 0x11C1U: return 0x1111U;
	case 0x11C2U: return 0x1112U;
	default: return 0;
	}
}

uint16_t ImeHidKoKeymap::ChoseongToJongseong(uint16_t jamo)
{
	switch (jamo) {
	case 0x1100U: return 0x11A8U;
	case 0x1101U: return 0x11A9U;
	case 0x1102U: return 0x11ABU;
	case 0x1103U: return 0x11AEU;
	case 0x1105U: return 0x11AFU;
	case 0x1106U: return 0x11B7U;
	case 0x1107U: return 0x11B8U;
	case 0x1109U: return 0x11BAU;
	case 0x110AU: return 0x11BBU;
	case 0x110BU: return 0x11BCU;
	case 0x110CU: return 0x11BDU;
	case 0x110EU: return 0x11BEU;
	case 0x110FU: return 0x11BFU;
	case 0x1110U: return 0x11C0U;
	case 0x1111U: return 0x11C1U;
	case 0x1112U: return 0x11C2U;
	default: return 0;
	}
}


/* add a jamo; returns 1 when it starts a new syllable */
int ImeHidKoKeymap::Feed(ImeHangulAutomaton *automaton, uint16_t jamo)
{
	int phase = automaton->phase;
	uint16_t last = LastJamo(&automaton->current);

	for (int i = 0; i < automaton->current.capacity; i++)
		automaton->saved.data[i] = automaton->current.data[i];
	automaton->saved.length = automaton->current.length;
	automaton->saved.capacity = automaton->current.capacity;

	int kind = JamoKind(jamo);
	bool consonant = false;
	bool single = false;
	if (kind != 2) {
		consonant = true;
		single = jamo != 0x1104U && jamo != 0x1108U && jamo != 0x110DU;
	}

	uint16_t combined = 0;
	switch (static_cast<uint16_t>(phase)) {
	case 1:
		automaton->jamo[IME_HANGUL_CHOSEONG] = 0x115FU;
		automaton->jamo[IME_HANGUL_JUNGSEONG] = 0x1160U;
		automaton->jamo[IME_HANGUL_JONGSEONG] = 0x11A7U;
		break;
	case 2:
		combined = CombineJongseong(last, jamo);
		if (consonant) {
			if (combined != 0) {
				automaton->jamo[IME_HANGUL_CHOSEONG] = 0x115FU;
				jamo = ChoseongToJongseong(jamo);
				kind = JamoKind(combined);
			} else {
				automaton->phase = 8;
			}
		}
		break;
	case 3:
		combined = CombineJungseong(last, jamo);
		if (consonant && single) {
			if (automaton->jamo[IME_HANGUL_CHOSEONG] == 0x115FU) {
				automaton->phase = 8;
			} else {
				jamo = ChoseongToJongseong(jamo);
				kind = JamoKind(jamo);
			}
		} else if (combined == 0) {
			automaton->phase = 8;
		}
		break;
	case 4: {
		uint16_t first = JamoAt(&automaton->current, automaton->current.length - 2);
		combined = CombineJungseong(CombineJungseong(first, last), jamo);
		if (consonant && single) {
			if (automaton->jamo[IME_HANGUL_CHOSEONG] == 0x115FU) {
				automaton->phase = 8;
			} else {
				jamo = ChoseongToJongseong(jamo);
				kind = JamoKind(jamo);
			}
		} else if (combined == 0) {
			automaton->phase = 8;
		}
		break;
	}
	case 5:
		if (consonant) {
			combined = CombineJongseong(last, jamo);
			if (combined != 0) {
				jamo = ChoseongToJongseong(jamo);
				kind = JamoKind(combined);
			} else {
				automaton->phase = 8;
			}
		} else {
			automaton->phase = 7;
		}
		break;
	case 6:
		if (consonant)
			automaton->phase = 8;
		else
			automaton->phase = 7;
		break;
	case 9:
		if (consonant && automaton->jamo[IME_HANGUL_CHOSEONG] == 0x115FU) {
			automaton->phase = 8;
		} else if (single) {
			jamo = ChoseongToJongseong(jamo);
			kind = JamoKind(jamo);
			combined = 0;
		} else {
			automaton->phase = 8;
		}
		break;
	}

	if (automaton->phase == 7) {
		/* a vowel after a final consonant: the consonant starts the next syllable */
		uint16_t choseong = JongseongToChoseong(PopJamo(&automaton->current));
		Recompose(automaton);
		ClearJamo(&automaton->current);
		PushJamo(&automaton->current, choseong);
		PushJamo(&automaton->current, jamo);
		UpdatePhase(automaton);
		return 1;
	}

	if (automaton->phase == 8) {
		ClearJamo(&automaton->current);
		PushJamo(&automaton->current, jamo);
		UpdatePhase(automaton);
		return 1;
	}

	PushJamo(&automaton->current, jamo);
	UpdatePhase(automaton);
	if (combined != 0)
		jamo = combined;
	automaton->jamo[static_cast<uint32_t>(kind - 1)] = jamo;
	return 0;
}

int ImeHidKoKeymap::Backspace(ImeHangulAutomaton *automaton, uint16_t *output,
			      uint16_t *outputCount)
{
	if (automaton == NULL)
		return 0;

	if (automaton->phase == 1) {
		output[(*outputCount)++] = 8;
		output[*outputCount] = 0;
		return 0;
	}

	PopJamo(&automaton->current);
	Recompose(automaton);
	UpdatePhase(automaton);

	int composing = 1;
	uint16_t ch = ComposeSyllable(automaton);
	*outputCount = 0;
	if (ch == 0x11A7U) {
		/* nothing left: pass the backspace on */
		*outputCount = 1;
		composing = 0;
		output[0] = 8;
	} else {
		if (ch >= 0x1100U && ch <= 0x11F9U)
			ch = JamoToCompatibility(ch);
		output[(*outputCount)++] = ch;
	}
	output[*outputCount] = 0;
	return composing;
}

const uint16_t *ImeHidKoKeymap::GetOutput(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			return m_entries[i].output;
	}
	return NULL;
}

int ImeHidKoKeymap::Translate(int keyboard, ImeHidTranslateResult *result, int *keyFlags,
			      bool shifted)
{
	ImeHangulAutomaton *automaton = NULL;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			automaton = &m_entries[i].automaton;
			break;
		}
	}
	int shift = ImeHidKeymap::GetInstance()->GetShiftState(keyboard);
	uint16_t *output = NULL;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			output = m_entries[i].output;
			break;
		}
	}
	uint16_t outputCount = 0;

	if (automaton == NULL)
		return 0;
	uint8_t mode = 1;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			mode = m_entries[i].mode;
			break;
		}
	}
	if ((shift & IME_HID_SHIFT_FORCED) == 0 && (mode & 2) != 0)
		return 0;
	if ((shift & IME_HID_SHIFT_FORCED) != 0 && (shift & IME_HID_SHIFT_NATIVE) == 0)
		return 0;

	uint32_t key = result->imeKeyCode;
	if (key == 0 && shifted) {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].lastChar = static_cast<uint16_t>(result->imeKeyCode);
				break;
			}
		}
		output[0] = 0;
		output[1] = outputCount;
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].outputCount = 1;
				break;
			}
		}
		return 0;
	}

	uint16_t previous = 0;
	for (int i = 0; i < automaton->current.capacity; i++) {
		if (automaton->current.data[i] == 0)
			break;
		previous = automaton->current.data[i];
	}

	uint16_t jamo = static_cast<uint16_t>(key);
	if (!IsHangul(jamo)) {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].lastChar = jamo;
				break;
			}
		}

		int composing = 0;
		if (key == 8) {
			composing = Backspace(automaton, output, &outputCount);
			if (output[0] != 8)
				*keyFlags |= 0x40;
		} else {
			ClearHangul(automaton);
			output[outputCount] = static_cast<uint16_t>(result->imeKeyCode);
			output[++outputCount] = 0;
		}
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].outputCount = outputCount;
				break;
			}
		}
		return composing;
	}

	uint16_t composed;
	uint16_t ch;
	if (key == 0x1175U && (previous == 0x1161U || previous == 0x1163U || previous == 0x1165U ||
			      previous == 0x1167U)) {
		/* ㅣ after ㅏ ㅑ ㅓ ㅕ: commit the syllable and start a new one */
		Recompose(automaton);
		output[outputCount++] = DisplayChar(automaton);
		output[outputCount] = 0;
		ClearHangul(automaton);
		Feed(automaton, jamo);
		composed = ComposeSyllable(automaton);
		ch = CompatibilityChar(composed);
		output[outputCount++] = ch;
		output[outputCount] = 0;
		MarkComposed(keyFlags, composed);
	} else {
		int split = Feed(automaton, jamo);
		composed = ComposeSyllable(automaton);
		ch = CompatibilityChar(composed);
		output[outputCount++] = ch;
		output[outputCount] = 0;
		if (split != 0) {
			Recompose(automaton);
			composed = ComposeSyllable(automaton);
			ch = CompatibilityChar(composed);
			output[outputCount++] = ch;
			output[outputCount] = 0;
		}
		MarkComposed(keyFlags, composed);
	}

	uint16_t typed = static_cast<uint16_t>(result->imeKeyCode);
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			m_entries[i].outputCount = outputCount;
			break;
		}
	}
	uint16_t lastChar = JamoToCompatibility(typed);
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			m_entries[i].lastChar = lastChar;
			break;
		}
	}
	if (ch != 0)
		result->imeKeyCode = ch;
	return 1;
}

void ImeHidKoKeymap::SetShiftState(int keyboard, int state)
{
	if ((state & IME_HID_SHIFT_FORCED) != 0)
		return;

	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			m_entries[i].mode = ((state & IME_HID_SHIFT_NATIVE) != 0) ? 1 : 2;
			break;
		}
	}
}

uint16_t ImeHidKoKeymap::GetOutputCount(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			return m_entries[i].outputCount;
	}
	return 0;
}

bool ImeHidKoKeymap::IsActive(int keyboard)
{
	uint8_t mode = 1;
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard) {
			mode = m_entries[i].mode;
			break;
		}
	}
	int shift = ImeHidKeymap::GetInstance()->GetShiftState(keyboard);
	if ((shift & IME_HID_SHIFT_FORCED) == 0 && (mode & 2) != 0)
		return false;
	if ((shift & IME_HID_SHIFT_FORCED) != 0 && (shift & IME_HID_SHIFT_NATIVE) == 0)
		return false;
	return true;
}

uint16_t ImeHidKoKeymap::ToCompatibilityJamo(const ImeHidTranslateResult *result)
{
	uint16_t ch = static_cast<uint16_t>(result->imeKeyCode);
	if (!IsHangul(ch))
		return ch;
	return JamoToCompatibility(ch);
}
