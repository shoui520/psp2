#ifndef MANX_KEYBOARD_EVENT_H
#define MANX_KEYBOARD_EVENT_H

namespace Manx {

const char *keyIdentifierForKeyCode(int keyCode);

class KeyboardEvent {
public:
	enum Type {
		KeyDown    = 0,
		KeyUp      = 1,
		RawKeyDown = 2,
		Char       = 3,
	};

	enum InputType {
		InputDefault = 0,
		InputConvert = 1,
		InputAccept  = 2,
		InputCancel  = 3,
	};

	KeyboardEvent(Type type, InputType inputType, const char *text, int caretIndex, int keyCode,
		bool isKeypad, bool shiftKey, bool controlKey, bool altKey, bool metaKey);
	KeyboardEvent(Type type, const char *text, int keyCode,
		bool isKeypad, bool shiftKey, bool controlKey, bool altKey, bool metaKey);
	KeyboardEvent(Type type, int keyCode,
		bool isKeypad, bool shiftKey, bool controlKey, bool altKey, bool metaKey);

	Type m_type;
	const char *m_text;
	const char *m_unmodifiedText;
	const char *m_keyIdentifier;
	int m_caretIndex;
	int m_windowsVirtualKeyCode;
	int m_nativeVirtualKeyCode;
	int m_macCharCode;
	bool m_shiftKey : 1;
	bool m_controlKey : 1;
	bool m_altKey : 1;
	bool m_metaKey : 1;
	bool m_isAutoRepeat : 1;
	bool m_isSystemKey : 1;
	bool m_isKeypad : 1;
	bool m_reserved : 1;
};

} // namespace Manx

#endif /* MANX_KEYBOARD_EVENT_H */
