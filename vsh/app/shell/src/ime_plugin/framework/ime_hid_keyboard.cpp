#include "ime_hid.h"
#include "ime_hid_keymap.h"
#include "ime_candidate_widget.h"
#include "ime_framework.h"
#include "ime_unit.h"
#include "ime_unit_pool.h"
#include <kernel.h>
#include <kernel/threadmgr.h>
extern "C" {
#include <driver/hid.h>
}
#include <framework.h>
#include <timer/timerlistenerlist.h>

extern "C" {
void *sce_paf_memset(void *dst, int c, size_t n);
size_t sce_paf_strlen(const char *s);
}

namespace {

struct ImeHidModMapEntry {
	uint32_t rawModKey;
	uint8_t shiftMask;
	uint8_t ctrlMask;
	uint8_t altMask;
	uint8_t reserved;
	uint32_t imeKeyCode;
};

struct ImeHidLangEntry {
	uint32_t langId;
	int hidLayoutId;
	const char *langName;
	const char *kbdName;
};

static ImeHidModMapEntry s_hidModKeyTable[41] = {
	{ 0x28, 0, 0, 0, 0, 0x10006 },
	{ 0x28, 0, 1, 0, 0, 0x10006 },
	{ 0x10, 0, 1, 0, 0, 0x10006 },
	{ 0x29, 0, 0, 0, 0, 0x10032 },
	{ 0x29, 1, 0, 0, 0, 0x10032 },
	{ 0x1D, 0, 1, 0, 0, 0x10032 },
	{ 0x3F, 0, 0, 0, 0, 0x10041 },
	{ 0x18, 0, 1, 0, 0, 0x10041 },
	{ 0x40, 0, 0, 0, 0, 0x10042 },
	{ 0x0C, 0, 1, 0, 0, 0x10042 },
	{ 0x41, 0, 0, 0, 0, 0x10043 },
	{ 0x12, 0, 1, 0, 0, 0x10043 },
	{ 0x42, 0, 0, 0, 0, 0x10044 },
	{ 0x13, 0, 1, 0, 0, 0x10044 },
	{ 0x43, 0, 0, 0, 0, 0x10045 },
	{ 0x17, 0, 1, 0, 0, 0x10045 },
	{ 0x2A, 0, 0, 0, 0, 0x10001 },
	{ 0x0B, 0, 1, 0, 0, 0x10001 },
	{ 0x2A, 1, 0, 0, 0, 0x10001 },
	{ 0x4C, 0, 0, 0, 0, 0x1003A },
	{ 0x0A, 0, 1, 0, 0, 0x1003A },
	{ 0x4A, 0, 0, 0, 0, 0x10038 },
	{ 0x50, 0, 1, 0, 0, 0x10038 },
	{ 0x52, 0, 1, 0, 0, 0x10038 },
	{ 0x4D, 0, 0, 0, 0, 0x10039 },
	{ 0x4F, 0, 1, 0, 0, 0x10039 },
	{ 0x51, 0, 1, 0, 0, 0x10039 },
	{ 0x50, 0, 0, 0, 0, 0x10035 },
	{ 0x50, 1, 0, 0, 0, 0x10035 },
	{ 0x16, 0, 1, 0, 0, 0x10035 },
	{ 0x0E, 0, 1, 0, 0, 0x10035 },
	{ 0x4F, 0, 0, 0, 0, 0x10034 },
	{ 0x4F, 1, 0, 0, 0, 0x10034 },
	{ 0x07, 0, 1, 0, 0, 0x10034 },
	{ 0x0F, 0, 1, 0, 0, 0x10034 },
	{ 0x51, 0, 0, 0, 0, 0x10037 },
	{ 0x51, 1, 0, 0, 0, 0x10037 },
	{ 0x52, 0, 0, 0, 0, 0x10036 },
	{ 0x52, 1, 0, 0, 0, 0x10036 },
	{ 0x2C, 1, 0, 0, 0, 0x10048 },
	{ 0x35, 0, 0, 1, 0, 0x1004B },
};

static ImeHidLangEntry s_hidLangTable[25] = {
	{  0,  1, "DANISH",         "KBD_DANISH" },
	{  1,  2, "GERMAN",         "KBD_GERMAN" },
	{  2,  3, "GERMAN_S",       "KBD_GERMAN_S" },
	{  3,  4, "ENGLISH_US",     "KBD_ENGLISH_US" },
	{  4,  5, "ENGLISH_GB",     "KBD_ENGLISH_GB" },
	{  5,  6, "SPANISH",        "KBD_SPANISH" },
	{  6,  8, "FINNISH",        "KBD_FINNISH" },
	{  7,  9, "FRENCH",         "KBD_FRENCH" },
	{  8, 10, "FRENCH_B",       "KBD_FRENCH_B" },
	{  9, 11, "FRENCH_C",       "KBD_FRENCH_C" },
	{ 10, 12, "FRENCH_S",       "KBD_FRENCH_S" },
	{ 11, 13, "ITALIAN",        "KBD_ITALIAN" },
	{ 12, 14, "DUTCH",          "KBD_DUTCH" },
	{ 13, 15, "NORWEGIAN",      "KBD_NORWEGIAN" },
	{ 14, 16, "POLISH",         "KBD_POLISH" },
	{ 15, 17, "PORTUGUESE_B",   "KBD_PORTUGUESE_B" },
	{ 16, 18, "PORTUGUESE_PT",  "KBD_PORTUGUESE_PT" },
	{ 17, 19, "RUSSIAN",        "KBD_RUSSIAN" },
	{ 18, 20, "SWEDISH",        "KBD_SWEDISH" },
	{ 19, 21, "TURKISH",        "KBD_TURKISH" },
	{ 20, 22, "JAPANESE",       "KBD_JAPANESE" },
	{ 20, 23, "JAPANESE(KANA)", "KBD_JAPANESE(KANA)" },
	{ 21, 24, "KOREAN",         "KBD_KOREAN" },
	{ 22, 25, "CHINESE_S",      "KBD_CHINESE_S" },
	{ 23, 26, "CHINESE_T",      "KBD_CHINESE_T" },
};

static uint64_t s_lastReportTimestamp[8];
static uint8_t s_lastModifiers;

SceInt32 HidEnumCallback(SceUID notifyId, SceInt32 notifyCount, SceInt32 notifyArg, void *common);
SceInt32 HidReadCallback(SceUID notifyId, SceInt32 notifyCount, SceInt32 notifyArg, void *common);
void HidPollTick(ImeHidKeyboard *kb);

static void ResetHidEvent(ImeHidKeyEvent &ev)
{
	ev.deviceIdx = -1;
	ev.keyAction = 2;
	ev.modifiers = 0;
	ev.leds = 0;
	ev.rawKeyCode = -1;
	ev.imeKeyCode = -1;
	ev.charCode = -1;
	ev.keyFlags = 0;
	ev.text = "";
	ev.timestampMs = 0;
}

} // namespace

ImeHidKeyboard::PollTimerListener::PollTimerListener(paf::Timer *timer, ImeHidKeyboard *kb)
	: paf::TimerListener(timer, NULL), m_callback(HidPollTick), m_owner(kb),
	  m_active(false), m_tick(0), m_interval(0)
{
}

ImeHidKeyboard::PollTimerListener::~PollTimerListener()
{
}
void ImeHidKeyboard::PollTimerListener::OnFinish(void *tick_context, void *user_context)
{
	(void)tick_context;
	(void)user_context;
	++m_tick;
	if (m_tick >= m_interval) {
		m_callback(m_owner);
		m_tick = 0;
	}
}

ImeHidKeyboard::ImeHidKeyboard()
	: m_enumCallbackId(-1), m_readCallbackId(-1), m_numKeyboards(0), m_started(false),
	  m_pendingEvent(), m_pendingEvents(),
	  m_repeating(false), m_enumDirty(false),
	  m_connectEventPending(false), m_keymapEnabled(true), m_altLayoutFlag(false),
	  m_framework(NULL), m_lastLang(0),
	  m_eventCallback(NULL), m_eventUserData(NULL),
	  m_keyStateCallback(NULL), m_keyStateUserData(NULL),
	  m_pollTimer(NULL), m_lastKeyTimestamp(0)
{
	m_keymap = ImeHidKeymap::GetInstance();
	m_keymap->Init();
	m_keymap->Attach(1);

	m_layoutId = 4;
	m_repeatInitialDelay = 45;
	m_repeatInterval = 5;

	m_pollTimer = new (ImeGetHeap()) PollTimerListener(
		new (ImeGetHeap()) paf::Timer(1000.0f / 60.0f, 0, 0, -1, NULL), this);
}

void ImeHidKeyboard::Stop()
{
	m_repeating = false;
	m_started = false;
	m_pollTimer->m_active = false;
	paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);
	m_unit = NULL;
}

ImeHidKeyboard::~ImeHidKeyboard()
{
	if (m_pollTimer != NULL) {
		m_pollTimer->m_active = false;
		paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);
		delete m_pollTimer;
	}
	m_started = false;
	m_repeating = false;
	m_pollTimer->m_active = false;
	paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);
	m_unit = NULL;

	if (m_readCallbackId != -1)
		sceHidKeyboardUnregisterReadHintCallback(m_readCallbackId);
	if (m_enumCallbackId != -1)
		sceHidKeyboardUnregisterEnumHintCallback(m_enumCallbackId);
	if (m_readCallbackId != -1)
		sceKernelDeleteCallback(m_readCallbackId);
	if (m_enumCallbackId != -1)
		sceKernelDeleteCallback(m_enumCallbackId);

	m_enumCallbackId = -1;
	m_readCallbackId = -1;
}

void ImeHidKeyboard::MapLanguageSetting(const int *cfg, SceUInt64 *outLangMask, SceUInt32 *outMethod) const
{
	if (cfg[0] == 23) {
		switch (cfg[2]) {
		case 1:
			*outLangMask = 0x10000000000ULL;
			*outMethod = 1;
			break;
		case 2:
			*outLangMask = 0x20000000000ULL;
			*outMethod = 1;
			break;
		case 3:
			*outLangMask = 0x10000000000ULL;
			*outMethod = 4;
			break;
		default:
			*outLangMask = 0x10000000000ULL;
			*outMethod = 2;
			break;
		}
		return;
	}

	*outMethod = 1;
	int lang = cfg[0];
	if (lang == 22) {
		*outLangMask = 0x8000ULL;
		return;
	}
	if (lang == 20) {
		*outLangMask = 0x2000ULL;
		if (cfg[1] == 1)
			*outMethod = 2;
		return;
	}
	switch (lang) {
	case 0:  *outLangMask = 1ULL; break;
	case 1:
	case 2:  *outLangMask = 2ULL; break;
	case 3:
		if (paf::Framework::Instance()->GetLocale() == 0 || m_framework->HasJapaneseUnit())
			*outLangMask = 0x2000ULL;
		else
			*outLangMask = 4ULL;
		break;
	case 4:  *outLangMask = 0x40000ULL; break;
	case 5:  *outLangMask = 8ULL; break;
	case 6:  *outLangMask = 32ULL; break;
	case 7:
	case 8:
	case 9:
	case 10: *outLangMask = 16ULL; break;
	case 11: *outLangMask = 32ULL; break;
	case 12: *outLangMask = 64ULL; break;
	case 13: *outLangMask = 128ULL; break;
	case 14: *outLangMask = 256ULL; break;
	case 15: *outLangMask = 0x20000ULL; break;
	case 16: *outLangMask = 512ULL; break;
	case 17: *outLangMask = 1024ULL; break;
	case 18: *outLangMask = 4096ULL; break;
	case 19: *outLangMask = 0x80000ULL; break;
	case 21: *outLangMask = 0x4000ULL; break;
	default: *outLangMask = 4ULL; break;
	}
}

static inline bool HasHidLangEntry(uint32_t langId)
{
	for (int i = 0; i < 25; ++i) {
		if (s_hidLangTable[i].langId == langId)
			return true;
	}
	return false;
}

void ImeHidKeyboard::LoadConfig(ImeConfigInterface *config)
{
	int shiftInit = 0;
	if (config != NULL) {
		config->GetValue(0, 5, &m_sysLang);
		config->GetValue(0, 7, &m_sysSubMode);
		config->GetValue(0, 6, &m_sysMinorMode);
		config->GetValue(0, 8, &m_configSpeed);
		config->GetValue(0, 9, &m_configDelay);
	}

	int layoutId = 0;
	if (!HasHidLangEntry(static_cast<uint32_t>(m_sysLang))) {
		layoutId = 4;
	} else {
		for (int i = 0; i < 25; ++i) {
			if (s_hidLangTable[i].langId == static_cast<uint32_t>(m_sysLang)) {
				layoutId = s_hidLangTable[i].hidLayoutId;
				break;
			}
		}
	}
	m_layoutId = layoutId;

	switch (m_configSpeed) {
	case 0:
		m_repeatInitialDelay = 20;
		break;
	case 2:
		m_repeatInitialDelay = 45;
		break;
	default:
		m_repeatInitialDelay = 30;
		break;
	}

	switch (m_configDelay) {
	case 2:
		m_repeatInterval = 5;
		break;
	case 0:
		m_repeatInterval = 2;
		break;
	default:
		m_repeatInterval = 3;
		break;
	}

	SceUInt32 inputType = m_framework->GetInputType();
	SceUInt64 langMask;
	SceUInt32 subMode;
	MapLanguageSetting(&m_sysLang, &langMask, &subMode);
	m_lastLang = ImeLanguageDescriptor().Build(langMask, inputType, subMode);

	if (inputType == 0 || inputType == 4) {
		if (m_sysLang == 20) {
			if (m_sysSubMode == 1) {
				m_layoutId = 23;
				shiftInit = 2;
			} else {
				m_layoutId = 22;
			}
		} else if (m_sysLang == 21) {
			m_layoutId = 24;
			shiftInit = 2;
		} else if (m_sysLang == 23) {
			switch (m_sysMinorMode) {
			case 0:
				m_layoutId = 26;
				break;
			case 1:
			default:
				m_layoutId = 28;
				break;
			case 2:
				m_layoutId = 27;
				break;
			case 3:
				m_layoutId = 29;
				shiftInit = 2;
				break;
			}
		}
	}
	m_keymap->SetShiftState(1, shiftInit);
}

int ImeHidKeyboard::Prepare(ImeConfigInterface *config, ImeFramework *framework)
{
	m_framework = framework;
	LoadConfig(config);
	return 0;
}

bool ImeHidKeyboard::SetKeymapEnabled(bool enabled)
{
	bool prev = m_keymapEnabled;
	m_keymapEnabled = enabled;
	return prev;
}

bool ImeHidKeyboard::IsKeymapEnabled() const
{
	return m_keymapEnabled;
}

void ImeHidKeyboard::SetCallback(EventCallback cb, void *cbArg, ImeUnit *unit)
{
	if (m_started)
		return;

	m_unit = unit;
	m_eventCallback = cb;
	m_eventUserData = cbArg;
	ResetHidEvent(m_pendingEvent);
	m_repeating = false;
	m_started = true;
	for (int i = 0; i < m_numKeyboards; ++i)
		sceHidKeyboardClear(m_handles[i]);
	m_connectEventPending = true;
	m_pendingEvents.clear();
}

void ImeHidKeyboard::ResetKeymap()
{
	ImeHidKeymap::GetInstance()->Reset(1);
}

int ImeHidKeyboard::GetKeymapShiftState()
{
	return m_keymap->GetShiftState(1);
}

void ImeHidKeyboard::DispatchKeyEvent(ImeHidKeyEvent *ev)
{
	if (m_eventCallback == NULL || ev == NULL)
		return;
	int code = ev->imeKeyCode;
	if (code == -1 || code == 9 || (!m_altLayoutFlag && code == 10))
		return;

	if (code == 65611) {
		if (m_keymapEnabled == true)
			return;
		ImeLanguageDescriptor desc = m_unit->m_ui->m_lang;
		if (desc.GetLanguageId() != 11 && desc.GetLanguageId() != 14 &&
		    desc.GetLanguageId() != 15 && desc.GetLanguageId() != 16 &&
		    desc.GetLanguageId() != 17 && desc.GetLanguageId() != 20 &&
		    desc.GetLanguageId() != 41 && desc.GetLanguageId() != 42)
			return;
	}

	paf::list<ImeHidKeyEvent>::iterator it = m_pendingEvents.begin();
	bool suppressDoubleTap = false;
	if (!m_repeating) {
		for (; it != m_pendingEvents.end(); ++it) {
			if (it->keyAction == ev->keyAction && it->imeKeyCode == ev->imeKeyCode &&
			    it->timestampMs + 150ULL > ev->timestampMs) {
				suppressDoubleTap = true;
				break;
			}
		}
		m_pendingEvents.push_back(*ev);
	}
	if (!suppressDoubleTap)
		m_eventCallback(ev, m_eventUserData);
}

__attribute__((noinline)) void ImeHidKeyboard::DispatchLayoutToggle(bool explicitCode, int code)
{
	if (!explicitCode) {
		code = 65610;
		if (m_keymap->GetShiftState(1) == 0)
			code = 65609;
	}

	ImeHidKeyEvent ev;
	ev.imeKeyCode = code;
	ev.keyAction = 0;
	DispatchKeyEvent(&ev);
	ev.keyAction = 1;
	DispatchKeyEvent(&ev);
}

bool ImeHidKeyboard::MapModifiedShortcutKey(const ImeHidKeyEvent *ev,
					    ImeHidTranslateResult *res) const
{
	uint32_t mods = ev->modifiers;
	uint32_t altBits = mods & 0x44u;
	uint32_t shiftBits = mods & 0x22u;
	uint32_t ctrlBits = mods & 0x11u;
	for (int i = 0; i < 41; ++i) {
		const ImeHidModMapEntry &e = s_hidModKeyTable[i];
		if (e.rawModKey != static_cast<uint32_t>(ev->rawKeyCode))
			continue;
		if (e.shiftMask == 0 && e.ctrlMask == 0 && e.altMask == 0 && mods != 0)
			continue;
		bool hasAlt = (altBits != 0);
		bool hasShift = (shiftBits != 0);
		bool hasCtrl = (ctrlBits != 0);
		if (e.shiftMask != 0 && (!hasShift || hasAlt || hasCtrl))
			continue;
		if (e.altMask != 0 && (!hasAlt || hasShift || hasCtrl))
			continue;
		if (e.ctrlMask != 0 && (!hasCtrl || hasShift || hasAlt))
			continue;
		res->imeKeyCode = s_hidModKeyTable[i].imeKeyCode;
		return true;
	}
	return false;
}

__attribute__((noinline)) uint32_t ImeHidKeyboard::MapRawControlKey(uint32_t mappedKey, const ImeHidKeyEvent *ev) const
{
	if (mappedKey > 8) {
		if (mappedKey == 10) {
			if (m_layoutId == 24 && (ev->modifiers & 0x40) != 0)
				return 0;
			if (!m_altLayoutFlag || (ev->modifiers & 0x44) == 0)
				return 65542;
		}
		return mappedKey;
	}
	if (mappedKey > 7)
		return 65537;
	return mappedKey;
}

void ImeHidKeyboard::TranslateKeyEvent(ImeHidKeyEvent *ev, int action)
{
	ImeHidTranslateResult tr;
	sce_paf_memset(&tr, 0, sizeof(tr));

	ev->imeKeyCode = -1;

	ImeHidKeyModifierState modState;
	modState.slot = 1;
	modState.leds = ev->leds;
	modState.modifiers = ev->modifiers;
	modState.rawKeyCode = static_cast<uint16_t>(ev->rawKeyCode);

	int modHandled = 0;
	if (!m_keymapEnabled) {
		if (ev->keyAction == 0 && action == 1) {
			modHandled = m_keymap->HandleModifier(1, m_layoutId,
								 &modState, 2);
			if (m_lastLang.GetLanguageId() == 14 && ev->rawKeyCode == 53) {
				int cur = m_keymap->GetShiftState(1);
				m_keymap->SetShiftState(1, ((cur & 2) == 0) ? 2 : 0);
				DispatchLayoutToggle(false, 0);
				return;
			}
		} else if (ev->keyAction == 1 && action == 2) {
			modHandled = m_keymap->HandleModifier(1, m_layoutId,
								 &modState, 1);
		}
		if (modHandled != 0) {
			DispatchLayoutToggle(false, 0);
			return;
		}
	}

	sce_paf_memset(&tr, 0, sizeof(tr));
	m_keymap->Translate(1, 0, m_layoutId, ev->leds, ev->modifiers,
			    static_cast<uint16_t>(ev->rawKeyCode), &tr, &ev->keyFlags, action);

	if (tr.imeKeyCode == 0)
		MapModifiedShortcutKey(ev, &tr);
	uint32_t mapped = MapRawControlKey(tr.imeKeyCode, ev);
	ev->imeKeyCode = static_cast<int>(mapped);
	ev->charCode = tr.charCode;
	if (mapped == 0)
		ev->imeKeyCode = -1;
}

void ImeHidKeyboard::OnRepeatTimer()
{
	if (m_pendingEvent.rawKeyCode == -1 || m_eventCallback == NULL) {
		m_pollTimer->m_active = false;
		paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);
	} else {
		ImeHidKeyEvent ev = m_pendingEvent;
		ev.imeKeyCode = 0;
		ev.keyFlags = 0;

		if ((ev.rawKeyCode == -1 || ev.rawKeyCode == 0) && ev.modifiers != 0)
			return;

		if (!m_repeating) {
			m_pollTimer->m_tick = 0;
			m_pollTimer->m_interval = m_repeatInterval;
			ev.keyAction = 1;
			TranslateKeyEvent(&ev, 2);
			DispatchKeyEvent(&ev);
		} else {
			ev.keyAction = 0;
			TranslateKeyEvent(&ev, 1);
			DispatchKeyEvent(&ev);
			ev.keyAction = 1;
			TranslateKeyEvent(&ev, 2);
			DispatchKeyEvent(&ev);
		}
		m_repeating = true;
	}

	if (m_enumDirty) {
		m_pollTimer->m_active = false;
		paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);
	}
}

namespace {

void HidPollTick(ImeHidKeyboard *kb)
{
	kb->OnRepeatTimer();
}

} // namespace

void ImeHidKeyboard::Start()
{
	m_enumCallbackId =
		sceKernelCreateCallback("SceHidEnumKeyboard", 0, HidEnumCallback, this);
	if (m_enumCallbackId < 0) {
		m_enumCallbackId = -1;
		return;
	}
	m_readCallbackId =
		sceKernelCreateCallback("SceHidReadKeyboard", 0, HidReadCallback, this);
	if (m_readCallbackId < 0) {
		m_readCallbackId = -1;
		return;
	}
	sceHidKeyboardRegisterEnumHintCallback(m_enumCallbackId);
	sceHidKeyboardRegisterReadHintCallback(m_readCallbackId);
}

__attribute__((noinline)) void ImeHidKeyboard::EnumerateDevices()
{
	m_numKeyboards = sceHidKeyboardEnumerate(m_handles, 8);
	if (m_numKeyboards < 0 || m_numKeyboards > 8) {
		m_numKeyboards = (m_numKeyboards < 0) ? 0 : 7;
	}
	for (int i = 0; i < m_numKeyboards; ++i)
		sceHidKeyboardClear(m_handles[i]);

	if (m_keyStateCallback != NULL)
		m_keyStateCallback(m_numKeyboards != 0, m_keyStateUserData);
	m_enumDirty = true;
}

namespace {

SceInt32 HidEnumCallback(SceUID notifyId, SceInt32 notifyCount, SceInt32 notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	static_cast<ImeHidKeyboard *>(common)->EnumerateDevices();
	return 0;
}

} // namespace

void ImeHidKeyboard::ProcessReports()
{
	m_lastKeyTimestamp = sceKernelGetProcessTimeWide();
	if (!m_started)
		return;

	if (m_framework == NULL || m_unit == NULL || !m_framework->IsHidInputAllowed()) {
		for (int i = 0; i < m_numKeyboards; ++i)
			sceHidKeyboardClear(m_handles[i]);
		m_enumDirty = true;
		return;
	}

	if (m_framework->RequestUnitChange(m_lastLang) != 2)
		return;

	int targetShift = 0;
	if (!m_keymapEnabled && m_unit->m_ui->GetInputMethodMode() == 1)
		targetShift = 2;
	if (m_keymap->GetShiftState(1) != targetShift)
		m_keymap->SetShiftState(1, targetShift);

	if (m_connectEventPending && m_unit != NULL) {
		m_altLayoutFlag = m_framework->QueryState(0);
		ImeHidKeyEvent connEv;
		connEv.keyAction = 0;
		connEv.imeKeyCode = 65612;
		DispatchKeyEvent(&connEv);
		m_connectEventPending = false;
	}

	paf::list<ImeHidKeyEvent> reportEvents;
	reportEvents.clear();
	for (int dev = 0; dev < m_numKeyboards; ++dev) {
		bool sawReport = false;
		SceHidKeyboardReport reports[16];
		sce_paf_memset(reports, 0, sizeof(reports));
		int n = sceHidKeyboardPeek(m_handles[dev], reports, 16);
		for (int r = 0; r < n; ++r) {
			const SceHidKeyboardReport &rep = reports[r];
			bool newer = sawReport ? (rep.timestamp >= s_lastReportTimestamp[dev])
					       : (rep.timestamp > s_lastReportTimestamp[dev]);
			ImeHidKeyEvent baseEv;
			if (rep.error != 0 || !newer)
				continue;

			bool modsIncreased = (s_lastModifiers < rep.modifiers[0]);
			s_lastReportTimestamp[dev] = rep.timestamp;

			baseEv.deviceIdx = dev;
			bool isRelease = (rep.error == 0 && rep.keycodes[0] == 0 && !modsIncreased);
			baseEv.keyAction = isRelease ? 1 : 0;
			s_lastModifiers = rep.modifiers[0];

			if (baseEv.keyAction == 1) {
				m_enumDirty = true;
				baseEv.modifiers = rep.modifiers[0];
				baseEv.leds = rep.modifiers[1];
				baseEv.rawKeyCode = rep.keycodes[0];
				baseEv.timestampMs = rep.timestamp / 1000ULL;
				reportEvents.push_back(baseEv);
			} else {
				for (int k = 0; k < 13; ++k) {
					if (rep.keycodes[k] != 0 || (k == 0 && modsIncreased)) {
						baseEv.modifiers = rep.modifiers[0];
						baseEv.leds = rep.modifiers[1];
						baseEv.rawKeyCode = rep.keycodes[k];
						baseEv.timestampMs = rep.timestamp / 1000ULL;
						reportEvents.push_back(baseEv);
					}
				}
			}
			sawReport = true;
		}
	}

	for (paf::list<ImeHidKeyEvent>::iterator it = reportEvents.begin();
	     it != reportEvents.end(); ++it) {
		ImeHidKeyEvent &ev = *it;
		if (ev.keyAction == 1 && m_pendingEvent.rawKeyCode != -1) {
			{
				ImeHidKeyEvent synth = m_pendingEvent;
				ev = synth;
			}
			ev.keyAction = 1;
			ResetHidEvent(m_pendingEvent);
			m_pendingEvent.timestampMs = 0;
		}

		int translateMode = (ev.keyAction == 0) ? 1 : 2;
		TranslateKeyEvent(&ev, translateMode);

		if (m_eventCallback != NULL) {
			ImeHidKeyEvent dispatchEv = ev;
			m_pollTimer->m_active = false;
			paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);

			if (ev.keyAction != 1 || !m_repeating) {
				bool skipDispatch = false;
				if (dispatchEv.keyAction == 0) {
					if (m_pendingEvent.keyAction == 0 &&
					    dispatchEv.rawKeyCode == m_pendingEvent.rawKeyCode) {
						skipDispatch = true;
					} else if (m_pendingEvent.keyAction == 0 &&
						   dispatchEv.rawKeyCode != m_pendingEvent.rawKeyCode) {
						ImeHidKeyEvent releasePrev = m_pendingEvent;
						releasePrev.keyAction = 1;
						DispatchKeyEvent(&releasePrev);
					}
				}
				if (!skipDispatch)
					DispatchKeyEvent(&dispatchEv);
			}
		}

		if (ev.keyAction == 0) {
			ImeHidKeyEvent pendingCopy = ev;
			m_pendingEvent = pendingCopy;
			m_enumDirty = false;
			m_pollTimer->m_interval = m_repeatInitialDelay;
			if (m_pollTimer->m_active) {
				m_pollTimer->m_active = false;
				m_pollTimer->m_tick = 0;
				paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);
			}
			m_pollTimer->m_tick = 0;
			m_pollTimer->m_active = true;
			m_pollTimer->m_timer->m_repeat = paf::Timer::REPEAT_NONE;
			m_pollTimer->m_timer->m_repeat_count = -1;
			paf::TimerListenerList::ListenerParam param(m_pollTimer, true, NULL, NULL);
			paf::TimerListenerList::s_default_list->Register(param);
		} else {
			m_pendingEvents.clear();
			ResetHidEvent(m_pendingEvent);
			m_repeating = false;
			m_pollTimer->m_active = false;
			paf::TimerListenerList::s_default_list->Unregister(m_pollTimer);
		}
	}
}

namespace {

SceInt32 HidReadCallback(SceUID notifyId, SceInt32 notifyCount, SceInt32 notifyArg, void *common)
{
	(void)notifyId;
	(void)notifyCount;
	(void)notifyArg;
	static_cast<ImeHidKeyboard *>(common)->ProcessReports();
	return 0;
}

} // namespace
