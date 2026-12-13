#include "ime_framework.h"
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

ImeKeyListener::ImeKeyListener() : m_listener(NULL)
{
}

ImeKeyListener::~ImeKeyListener()
{
}

void ImeKeyListener::SendEvent(int id, const uint16_t *str, uint32_t caret)
{
	ImeServiceEvent ev;

	ev.id = id;
	if (id == SCE_IME_EVENT_UPDATE_TEXT) {
		size_t byteLen =
			sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(str), 31) *
			sizeof(uint16_t);
		sce_paf_memcpy(ev.param, str, byteLen);
		uint32_t *caretPtr = reinterpret_cast<uint32_t *>(ev.param + 64);
		*caretPtr = caret;
		uint16_t *termPtr = reinterpret_cast<uint16_t *>(ev.param + byteLen);
		*termPtr = 0;
	} else {
		size_t byteLen =
			sce_paf_wcsnlen(reinterpret_cast<const wchar_t *>(str), 90) *
			sizeof(uint16_t);
		sce_paf_memcpy(ev.param, str, byteLen);
		uint16_t *termPtr = reinterpret_cast<uint16_t *>(ev.param + byteLen);
		*termPtr = 0;
	}
	if (m_listener != NULL)
		m_listener->PushEvent(&ev);
}

void ImeKeyListener::SendStructEvent(int id, const uint32_t *rect)
{
	ImeServiceEvent ev;

	sce_paf_memset(&ev, 0, sizeof(ev));
	ev.id = id;
	uint32_t *dst = reinterpret_cast<uint32_t *>(ev.param);
	dst[0] = rect[0];
	dst[1] = rect[1];
	dst[2] = rect[2];
	dst[3] = rect[3];
	if (m_listener != NULL)
		m_listener->PushEvent(&ev);
}

void ImeKeyListener::SendSimpleEvent(int id)
{
	ImeServiceEvent ev;

	sce_paf_memset(&ev, 0, sizeof(ev));
	ev.id = id;
	if (m_listener != NULL)
		m_listener->PushEvent(&ev);
}

void ImeKeyListener::SendKeycodeEvent(int id, uint8_t keycode)
{
	ImeServiceEvent ev;

	sce_paf_memset(&ev, 0, sizeof(ev));
	ev.id = id;
	ev.param[0] = keycode;
	if (m_listener != NULL)
		m_listener->PushEvent(&ev);
}

void ImeKeyListener::ClearEvents()
{
	if (m_listener != NULL)
		m_listener->ClearEvents();
}

void ImeShiftState::CycleShift()
{
	switch (state) {
	case 0:
		state = 1;
		break;
	case 3:
		state = 5;
		break;
	case 4:
	case 5:
		state = 0;
		break;
	default:
		break;
	}
}

void ImeShiftState::UpdateOnLock()
{
	if (state == 1)
		state = 3;
	else if (state == 2)
		state = 0;
}

void ImeShiftState::UpdateAutoCaps(bool atSentenceBoundary)
{
	if (state > 2) {
		if (state == 5)
			return;
	} else if (state > 0) {
		return;
	}
	if (autoCapsEnabled) {
		if (atSentenceBoundary)
			state = 4;
		else if (state != 2)
			state = 0;
	}
}

void ImeShiftState::ConsumeAfterChar(uint16_t ch)
{
	if (state == 3) {
		state = 0;
	} else if (state == 1) {
		state = 2;
	} else if (state == 4 && ch != 0xBF && ch != '?' && ch != '.' &&
		   ch != '!' && ch != '\r' && ch != '\n' && ch != ' ') {
		state = 0;
	}
}
