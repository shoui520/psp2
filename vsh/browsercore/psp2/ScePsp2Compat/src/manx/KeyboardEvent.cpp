#include <manx/KeyboardEvent.h>

namespace Manx {

const char *keyIdentifierForKeyCode(int keyCode)
{
	switch (keyCode) {
	case 8:   return "U+0008";
	case 9:   return "U+0009";
	case 13:  return "Enter";
	case 19:  return "Pause";
	case 20:  return "CAPS_LOCK";
	case 25:  return "KANJI";
	case 27:  return "ESC";
	case 28:  return "HENKAN";
	case 29:  return "MUHENKAN";
	case 32:  return "U+0020";
	case 33:  return "PageUp";
	case 34:  return "PageDown";
	case 35:  return "End";
	case 36:  return "Home";
	case 37:  return "Left";
	case 38:  return "Up";
	case 39:  return "Right";
	case 40:  return "Down";
	case 42:
	case 44:  return "PrintScreen";
	case 45:  return "Insert";
	case 46:  return "U+007F";
	case 48:  return "0";
	case 49:  return "1";
	case 50:  return "2";
	case 51:  return "3";
	case 52:  return "4";
	case 53:  return "5";
	case 54:  return "6";
	case 55:  return "7";
	case 56:  return "8";
	case 57:  return "9";
	case 65:  return "A";
	case 66:  return "B";
	case 67:  return "C";
	case 68:  return "D";
	case 69:  return "E";
	case 70:  return "F";
	case 71:  return "G";
	case 72:  return "H";
	case 73:  return "I";
	case 74:  return "J";
	case 75:  return "K";
	case 76:  return "L";
	case 77:  return "M";
	case 78:  return "N";
	case 79:  return "O";
	case 80:  return "P";
	case 81:  return "Q";
	case 82:  return "R";
	case 83:  return "S";
	case 84:  return "T";
	case 85:  return "U";
	case 86:  return "V";
	case 87:  return "W";
	case 88:  return "X";
	case 89:  return "Y";
	case 90:  return "Z";
	case 96:  return "NUMPAD_0";
	case 97:  return "NUMPAD_1";
	case 98:  return "NUMPAD_2";
	case 99:  return "NUMPAD_3";
	case 100: return "NUMPAD_4";
	case 101: return "NUMPAD_5";
	case 102: return "NUMPAD_6";
	case 103: return "NUMPAD_7";
	case 104: return "NUMPAD_8";
	case 105: return "NUMPAD_9";
	case 106: return "NUMPAD_ASTERISK";
	case 107: return "NUMPAD_PLUS";
	case 109: return "NUMPAD_MINUS";
	case 111: return "NUMPAD_SLASH";
	case 112: return "F1";
	case 113: return "F2";
	case 114: return "F3";
	case 115: return "F4";
	case 116: return "F5";
	case 117: return "F6";
	case 118: return "F7";
	case 119: return "F8";
	case 120: return "F9";
	case 121: return "F10";
	case 122: return "F11";
	case 123: return "F12";
	case 144: return "NUMPAD_NUMLOCK";
	case 145: return "SCROLL_LOCK";
	default:  return "UNKNOWN_KEY";
	}
}

KeyboardEvent::KeyboardEvent(Type type, InputType inputType, const char *text, int caretIndex, int keyCode,
	bool isKeypad, bool shiftKey, bool controlKey, bool altKey, bool metaKey)
	: m_type(type)
	, m_text(text)
	, m_unmodifiedText(text)
	, m_keyIdentifier(keyIdentifierForKeyCode(keyCode))
	, m_caretIndex(caretIndex)
	, m_windowsVirtualKeyCode(keyCode)
	, m_nativeVirtualKeyCode(keyCode)
	, m_macCharCode(0)
	, m_shiftKey(shiftKey)
	, m_controlKey(controlKey)
	, m_altKey(altKey)
	, m_metaKey(metaKey)
	, m_isAutoRepeat(false)
	, m_isSystemKey(false)
	, m_isKeypad(isKeypad)
	, m_reserved(false)
{
	if (inputType == InputConvert)
		m_keyIdentifier = "Convert";
	else if (inputType == InputAccept)
		m_keyIdentifier = "Accept";
	else if (inputType == InputCancel)
		m_keyIdentifier = "Cancel";
}

KeyboardEvent::KeyboardEvent(Type type, const char *text, int keyCode,
	bool isKeypad, bool shiftKey, bool controlKey, bool altKey, bool metaKey)
	: m_type(type)
	, m_text(text)
	, m_unmodifiedText(text)
	, m_keyIdentifier(keyIdentifierForKeyCode(keyCode))
	, m_caretIndex(-1)
	, m_windowsVirtualKeyCode(keyCode)
	, m_nativeVirtualKeyCode(keyCode)
	, m_macCharCode(0)
	, m_shiftKey(shiftKey)
	, m_controlKey(controlKey)
	, m_altKey(altKey)
	, m_metaKey(metaKey)
	, m_isAutoRepeat(false)
	, m_isSystemKey(false)
	, m_isKeypad(isKeypad)
	, m_reserved(false)
{
}

KeyboardEvent::KeyboardEvent(Type type, int keyCode,
	bool isKeypad, bool shiftKey, bool controlKey, bool altKey, bool metaKey)
	: m_type(type)
	, m_text(0)
	, m_unmodifiedText(0)
	, m_keyIdentifier(keyIdentifierForKeyCode(keyCode))
	, m_caretIndex(-1)
	, m_windowsVirtualKeyCode(keyCode)
	, m_nativeVirtualKeyCode(keyCode)
	, m_macCharCode(0)
	, m_shiftKey(shiftKey)
	, m_controlKey(controlKey)
	, m_altKey(altKey)
	, m_metaKey(metaKey)
	, m_isAutoRepeat(false)
	, m_isSystemKey(false)
	, m_isKeypad(isKeypad)
	, m_reserved(false)
{
}

} // namespace Manx
