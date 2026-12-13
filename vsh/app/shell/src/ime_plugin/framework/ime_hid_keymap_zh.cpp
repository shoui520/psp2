#include "ime_hid_keymap.h"
#include <std/string.h>

namespace {

ImeHidZhKeymap *s_zhKeymap = NULL;

} // namespace

ImeHidZhKeymap *ImeHidZhKeymap::GetInstance()
{
	if (s_zhKeymap == NULL)
		s_zhKeymap = static_cast<ImeHidZhKeymap *>(operator new(sizeof(ImeHidZhKeymap)));
	return s_zhKeymap;
}

void ImeHidZhKeymap::Init()
{
	sce_paf_memset(this, 0, sizeof(*this));
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		m_entries[i].mode = 2;
		m_entries[i].toggleHold = 0;
		m_entries[i].keyboard = -1;
	}
}

void ImeHidZhKeymap::Attach(int keyboard)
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

uint8_t ImeHidZhKeymap::GetMode(int keyboard)
{
	for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
		if (m_entries[i].keyboard == keyboard)
			return m_entries[i].mode;
	}
	return 1;
}

/* Shift+Alt pressed and released alone, or Shift pressed and released alone, toggles the
 * mode */
int ImeHidZhKeymap::CheckToggle(int keyboard, const ImeHidKeyModifierState *state, uint8_t action)
{
	uint16_t rawKeyCode = state->rawKeyCode;
	int toggled = 0;

	if (rawKeyCode == 0) {
		uint32_t modifiers = state->modifiers;
		if (modifiers == 6 || modifiers == 36 || modifiers == 66 || modifiers == 96) {
			if (action == 2) {
				for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
					if (m_entries[i].keyboard == keyboard)
						m_entries[i].toggleHold = action;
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

	if (rawKeyCode == 0) {
		uint32_t modifiers = state->modifiers;
		if (modifiers == 2 || modifiers == 32) {
			if (action == 2) {
				for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
					if (m_entries[i].keyboard == keyboard)
						m_entries[i].toggleHold = action;
				}
			}
		} else if (modifiers == 0) {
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

int ImeHidZhKeymap::HandleModifier(int keyboard, const ImeHidKeyModifierState *state,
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
	    CheckToggle(keyboard, state, action) != 0) {
		for (int i = 0; i < IME_HID_KEYMAP_KEYBOARDS; i++) {
			if (m_entries[i].keyboard == keyboard) {
				m_entries[i].mode = ((mode & 2) != 0) ? 1 : 2;
				break;
			}
		}
		return 1;
	}
	return 0;
}

void ImeHidZhKeymap::SetShiftState(int keyboard, int state)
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
