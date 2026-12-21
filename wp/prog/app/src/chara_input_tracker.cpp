#include "chara.h"
#include "sh_heap.h"

#include <stdint.h>
#include <string.h>

extern "C" int sceAppUtilSystemParamGetInt(unsigned int param, int *value);

const char *const g_charaInputDirTable[18] = {
	"ja", "en", "fr", "sp", "ge", "it", "du", "pr", "ru",
	"ko", "ct", "cs", "fi", "sw", "da", "no", "pl", "pb",
};

struct SceCtrlData {
	unsigned long long timeStamp;
	unsigned int buttons;
	unsigned char lx;
	unsigned char ly;
	unsigned char rx;
	unsigned char ry;
	unsigned char reserved[16];
};

extern "C" int sceCtrlReadBufferPositive(int port, SceCtrlData *data, int nBufs);

struct CharaCtrlSample {
	int status;
	int reserved;
	SceCtrlData current;
	SceCtrlData previous;
	unsigned int pendingButtons;

	unsigned int isHeld(unsigned int mask) const;
	unsigned int isTriggered(unsigned int mask) const;
};

unsigned int CharaCtrlSample::isHeld(unsigned int mask) const
{
	return current.buttons & mask;
}

unsigned int CharaCtrlSample::isTriggered(unsigned int mask) const
{
	return ((previous.buttons ^ current.buttons) & current.buttons) & mask;
}

int wpCharaInputReadSystemParam(CharaInputState *state)
{
	return sceAppUtilSystemParamGetInt(
		1, reinterpret_cast<int *>(&state->m_direction));
}

CharaInputState *wpCharaInputAdvanceTapCounter(CharaInputState *state)
{
	unsigned int value = state->m_stateWord + 1;
	if (value < 10)
		state->m_stateWord = value;
	return state;
}

char *wpCharaInputApplyLocaleSuffix(CharaInputState *state, char *text)
{
	char *found = strstr(text, "/ja/");
	if (found == NULL)
		return NULL;
	const char *locale = g_charaInputDirTable[state->m_direction];
	found[1] = locale[0];
	found[2] = locale[1];
	return text;
}

static int wpCharaInputStoreMinTime(unsigned long long *field, unsigned long long value)
{
	unsigned long long current = *field;
	if (value >= current && current != 0)
		return 0;
	*field = value;
	return 1;
}

int wpCharaInputSetMinTimeA(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeA, value);
}

int wpCharaInputSetMinTimeB(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeB, value);
}

int wpCharaInputSetMinTimeC(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeC, value);
}

int wpCharaInputSetMinTimeD(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeD, value);
}

int wpCharaInputSetMinTimeE(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeE, value);
}

int wpCharaInputSetMinTimeF(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeF, value);
}

int wpCharaInputSetMinTimeG(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeG, value);
}

int wpCharaInputSetMinTimeH(CharaInputState *state, unsigned long long value)
{
	return wpCharaInputStoreMinTime(&state->m_timers.m_minTimeH, value);
}

int wpCharaInputSetMaxTimeI(CharaInputState *state, unsigned long long value)
{
	if (value <= state->m_timers.m_maxTimeI)
		return 0;
	state->m_timers.m_maxTimeI = value;
	return 1;
}

unsigned long long wpCharaInputIncrementCycleCounter(CharaInputState *state)
{
	unsigned long long value = state->m_cycleCounter;
	if (value < 0xF423FULL) {
		++value;
		state->m_cycleCounter = value;
	}
	return value;
}

void wpCharaInputIncrementSlotCounter(CharaInputState *state, int index)
{
	unsigned int value = state->m_slotCounters[index] + 1;
	state->m_slotCounters[index] = value;
	if (value > 99999)
		state->m_slotCounters[index] = 99999;
}

int wpCharaReadControllerState(CharaCtrlSample *sample)
{
	sample->previous = sample->current;
	sample->previous.buttons |= sample->pendingButtons;
	sample->pendingButtons = 0;
	sample->status = sceCtrlReadBufferPositive(0, &sample->current, 1);
	return sample->status;
}

const int g_charaSavedataResetOffsets[8] = {
	9, 10, 11, 12, 13, 23, 24, -1
};

const int *wpCharaInitSavedataState(CharaInputState *state, unsigned char direct)
{
	state->m_stateBytes[0] = 0;
	for (int row = 0; row < 3; row++) {
		for (int col = 0; col < 12; col++)
			state->m_stateBytes[1 + row * 12 + col] = 0;
	}
	state->m_tags[4] = 0;
	state->m_tags[3] = 0;
	state->m_tags[2] = 0;
	state->m_tags[1] = 0;
	state->m_tags[0] = 0;
	state->m_counter = 0;
	state->m_cycleCounter = 0;
	state->m_timers.m_minTimeH = 0;
	state->m_timers.m_minTimeG = 0;
	state->m_timers.m_minTimeF = 0;
	state->m_timers.m_minTimeE = 0;
	state->m_timers.m_maxTimeI = 0;
	state->m_timers.m_minTimeD = 0;
	state->m_timers.m_minTimeC = 0;
	state->m_timers.m_minTimeB = 0;
	state->m_timers.m_minTimeA = 0;
	state->m_transitionWord = 0;
	state->m_initializedFlag = 0;
	state->m_enabledFlag = 0;
	state->m_stateWord = 0;
	state->m_flags[0] = 0;
	state->m_flags[1] = 0;
	state->m_flags[2] = 0;
	state->m_flags[3] = 0;
	state->m_flags[4] = 0;
	if (direct != 1)
		wpCharaSavedataRequest(&g_charaSavedataState, 0);
	const int *offsets = g_charaSavedataResetOffsets;
	int value = offsets[0];
	if (value != -1) {
		const int *pointer = offsets;
		do {
			int next = pointer[1];
			pointer++;
			state->m_stateBytes[value + 1] = 0;
			value = next;
		} while (value != -1);
		return pointer;
	}
	return offsets;
}

int wpCharaInputCheckAllCleared(const CharaInputState *state)
{
	int result = 1;
	if (state->m_timers.m_minTimeD == 0)
		result = 0;
	if (state->m_timers.m_minTimeG == 0 && state->m_timers.m_minTimeE == 0 &&
	    state->m_timers.m_minTimeH == 0 && state->m_timers.m_minTimeF == 0)
		result = 0;
	if (state->m_timers.m_maxTimeI == 0)
		result = 0;
	if (state->m_cycleCounter == 0)
		result = 0;
	if (state->m_counter == 0)
		return 0;
	return result;
}
