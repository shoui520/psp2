#ifndef IME_PLUGIN_FRAMEWORK_IME_HID_H
#define IME_PLUGIN_FRAMEWORK_IME_HID_H

#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/string>
#include <timer/timer.h>
#include <timer/timerlistener.h>
#include "ime_unit.h"

class ImeFramework;
class ImeConfigInterface;

struct ImeHidKeyEvent {
	ImeHidKeyEvent()
		: text()
	{
		deviceIdx = -1;
		keyAction = 2;
		modifiers = 0;
		leds = 0;
		rawKeyCode = -1;
		imeKeyCode = -1;
		charCode = -1;
		keyFlags = 0;
		text = "";
		timestampMs = 0;
	}

	int deviceIdx;
	int keyAction;
	uint32_t modifiers;
	uint32_t leds;
	int rawKeyCode;
	int imeKeyCode;
	int charCode;
	int keyFlags;
	paf::string text;
	uint64_t timestampMs;
};

struct ImeHidKeyModifierState {
	uint8_t reserved[20];
	int slot;
	uint32_t leds;
	uint32_t modifiers;
	uint16_t rawKeyCode;
	uint16_t pad;
};

struct ImeHidTranslateResult {
	uint32_t reserved[2];
	uint32_t imeKeyCode;
	int charCode;
	uint32_t pad[2];
};

class ImeHidKeymap;

class ImeHidKeyboard {
public:
	typedef void (*KeyStateCallback)(bool pressed, void *userData);
	typedef void (*EventCallback)(ImeHidKeyEvent *event, void *userData);

	class PollTimerListener : public paf::TimerListener {
	public:
		typedef void (*PollCallback)(ImeHidKeyboard *kb);

		PollTimerListener(paf::Timer *timer, ImeHidKeyboard *kb);
		virtual ~PollTimerListener();

		virtual void OnFinish(void *tick_context, void *user_context);

		PollCallback m_callback;
		ImeHidKeyboard *m_owner;
		bool m_active;
		int m_tick;
		int m_interval;
	};

	ImeHidKeyboard();
	~ImeHidKeyboard();

	void Start();
	void Stop();
	int Prepare(ImeConfigInterface *config, ImeFramework *framework);
	void LoadConfig(ImeConfigInterface *config);
	bool SetKeymapEnabled(bool enabled);
	bool IsKeymapEnabled() const;
	int GetKeymapShiftState();
	void ResetKeymap();
	void SetCallback(EventCallback cb, void *cbArg, ImeUnit *unit);
	bool HasKeyboard() const
	{
		return m_numKeyboards != 0;
	}

	void EnumerateDevices();
	void ProcessReports();
	void OnRepeatTimer();
	void MapLanguageSetting(const int *cfg, SceUInt64 *outLangMask, SceUInt32 *outMethod) const;
	uint32_t MapRawControlKey(uint32_t mappedKey, const ImeHidKeyEvent *ev) const;
	bool MapModifiedShortcutKey(const ImeHidKeyEvent *ev, ImeHidTranslateResult *res) const;
	void TranslateKeyEvent(ImeHidKeyEvent *ev, int action);
	void DispatchKeyEvent(ImeHidKeyEvent *ev);
	void DispatchLayoutToggle(bool explicitCode, int code);

	int m_enumCallbackId;
	int m_readCallbackId;
	SceUID m_handles[8];
	int m_numKeyboards;
	bool m_started;
	ImeHidKeymap *m_keymap;
	int m_deviceHandle;
	ImeHidKeyEvent m_pendingEvent;
	paf::list<ImeHidKeyEvent> m_pendingEvents;
	bool m_repeating;
	bool m_enumDirty;
	bool m_connectEventPending;
	bool m_keymapEnabled;
	bool m_altLayoutFlag;
	int m_sysLang;
	int m_sysSubMode;
	int m_sysMinorMode;
	int m_configSpeed;
	int m_configDelay;
	ImeUnit *m_unit;
	ImeFramework *m_framework;
	ImeLanguageDescriptor m_lastLang;
	int m_layoutId;
	int m_unusedRepeatMode;
	int m_repeatInitialDelay;
	int m_repeatInterval;
	EventCallback m_eventCallback;
	void *m_eventUserData;
	KeyStateCallback m_keyStateCallback;
	ImeFramework *m_keyStateUserData;
	PollTimerListener *m_pollTimer;
	uint64_t m_lastKeyTimestamp;
};

/* The framework's handle on the keyboard: a few entry points wrapped around an ImeHidKeyboard. */
class ImeHid {
public:
	typedef ImeHidKeyboard::EventCallback EventCallback;

	ImeHid();
	~ImeHid();

	int SetCallback(EventCallback cb, void *cbArg, ImeConfigInterface *config, ImeUnit *unit);
	int Stop();
	int ResetKeymap();
	bool SetKeymapEnabled(bool enabled);
	bool IsKeymapEnabled() const;
	bool IsRecentEvent() const;

	ImeHidKeyboard m_keyboard;
};

#endif
