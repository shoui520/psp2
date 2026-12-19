#include <stdint.h>

struct WpSndxMtState {
	unsigned int m_index;
	unsigned int m_state[624];
};

WpSndxMtState g_charaRandomState;

unsigned int wpSndxMtGenerate(WpSndxMtState *state);

int wpSndxMtSeed(WpSndxMtState *state, unsigned int seed)
{
	if (!state)
		return 0x80490100;
	state->m_state[0] = seed;
	state->m_state[1] = 1812433253u * (seed ^ (seed >> 30)) + 1;
	for (int i = 2; i != 624; i += 2) {
		unsigned int even = (unsigned int)i +
			1812433253u * (state->m_state[i - 1] ^ (state->m_state[i - 1] >> 30));
		state->m_state[i] = even;
		state->m_state[i + 1] = (unsigned int)(i + 1) +
			1812433253u * (even ^ (even >> 30));
	}
	state->m_index = 0;
	for (int i = 0; i != 624; i += 2) {
		wpSndxMtGenerate(state);
		wpSndxMtGenerate(state);
	}
	return 0;
}

unsigned int wpSndxMtGenerate(WpSndxMtState *state)
{
	if (!state)
		return 0x80490100u;
	unsigned int index = state->m_index;
	unsigned int *entry = &state->m_state[index];
	unsigned int current = *entry;
	unsigned int next = index < 623 ? entry[1] : state->m_state[0];
	state->m_index = index < 623 ? index + 1 : 0;
	unsigned int value = current ^ (current >> 11);
	unsigned int twisted = ((current & 0x80000000u) | (next & 0x7fffffffu)) >> 1;
	if (next & 1)
		twisted ^= 0x9908b0dfu;
	unsigned int *other = index < 227 ? entry + 397 : entry - 227;
	*entry = twisted ^ *other;
	value ^= (value << 7) & 0x9d2c5680u;
	value ^= (value << 15) & 0xefc60000u;
	value ^= value >> 18;
	return value;
}

int wpCharaSeedRandom()
{
	return wpSndxMtSeed(&g_charaRandomState, 0);
}

unsigned int wpCharaNextRandom()
{
	return wpSndxMtGenerate(&g_charaRandomState);
}
