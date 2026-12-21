#include "snd_sys.h"
#include "chara.h"
#include "sh_heap.h"

#include <stdio.h>
#include <string.h>

SndSys g_charaSndSysStorage;
int g_charaCurrentSoundId = -1;
unsigned int g_charaSoundEvent = 0xffffffffu;
unsigned char g_charaSoundRestoreFlag = 1;

int wpCharaTopMenuBgmStart(void *out)
{
	int result = g_charaSndSysStorage.play(0, 4, 4);
	*static_cast<int *>(out) = result;
	return result;
}

int wpCharaTopMenuBgmStop(void *voicePtr, float unused)
{
	(void)unused;
	return g_charaSndSysStorage.stopSound(*static_cast<int *>(voicePtr)) >= 0;
}

int wpCharaTopMenuBgmTest(void *voicePtr)
{
	return g_charaSndSysStorage.isSoundPlaying(*static_cast<int *>(voicePtr));
}

int wpCharaSndSysIsCurrentPlaying()
{
	if (g_charaCurrentSoundId < 0)
		return 0;
	return g_charaSndSysStorage.isSoundPlaying(g_charaCurrentSoundId);
}

int wpCharaSetupNarrationSound()
{
	char voicePath[32];
	char busPath[36];

	memcpy(voicePath, "/sound/narration/ja/WP_VO.sxd1", 0x1Fu);
	wpCharaInputApplyLocaleSuffix(&g_charaInputStateStorage, voicePath);
	g_charaSndSysStorage.loadResourceFromDir(voicePath, 2);
	memcpy(busPath, "/sound/narration/WP_bus_rev.sxd", 0x20u);
	g_charaSndSysStorage.loadResource(busPath, 5);
	return g_charaSndSysStorage.setupBussFx("SetUp0");
}

void wpCharaStopNarrationSound()
{
	if (g_charaCurrentSoundId < 0)
		return;
	if (g_charaSndSysStorage.isSoundPlaying(g_charaCurrentSoundId) != 0)
		return;
	if (g_charaSoundRestoreFlag != 0) {
		if (g_charaSoundEvent == 23)
			printf("\n");
		g_charaInputStateStorage.m_stateBytes[1 + g_charaSoundEvent] = 1;
	}
	g_charaSoundRestoreFlag = 1;
	g_charaCurrentSoundId = -1;
	g_charaSoundEvent = 0xffffffffu;
}

int wpCharaStopNarration(float fade)
{
	(void)fade;
	if (g_charaCurrentSoundId < 0 ||
	    g_charaSndSysStorage.isSoundPlaying(g_charaCurrentSoundId) == 0)
		return 0;
	g_charaSndSysStorage.stopSound(g_charaCurrentSoundId);
	g_charaSoundEvent = 0xffffffffu;
	g_charaCurrentSoundId = -1;
	g_charaSoundRestoreFlag = 1;
	return 1;
}

int wpCharaPlayNarrationForce(int id)
{
	if (g_charaCurrentSoundId >= 0 &&
	    g_charaSndSysStorage.isSoundPlaying(g_charaCurrentSoundId) != 0)
		wpCharaStopNarration(0.0f);
	g_charaSoundEvent = static_cast<unsigned int>(id);
	int handle = g_charaSndSysStorage.play(id, 2);
	g_charaCurrentSoundId = handle;
	g_charaSoundRestoreFlag = 0;
	return handle;
}

int wpCharaPlayNarration(int id, unsigned char loop)
{
	if (g_charaInputStateStorage.m_stateBytes[id + 1] != 0)
		return 0;
	if (g_charaCurrentSoundId >= 0 &&
	    g_charaSndSysStorage.isSoundPlaying(g_charaCurrentSoundId) != 0)
		wpCharaStopNarration(0.0f);
	g_charaSoundEvent = static_cast<unsigned int>(id);
	int handle = g_charaSndSysStorage.play(id, 2);
	g_charaCurrentSoundId = handle;
	g_charaSoundRestoreFlag = (loop == 0) ? 1 : 0;
	return handle;
}
