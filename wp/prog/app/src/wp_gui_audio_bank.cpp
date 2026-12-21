#include "wp_gui_audio.h"

#include <stdlib.h>
#include <string.h>
#include "wp_neon_const.h"

extern "C" int sceSndxResourceUnregister(int handle, void **outData, int flags);

static int g_guiSoundNextBankId;
static int g_guiSoundNextVoiceId;
static int g_guiSoundNextStreamId;
static float g_guiSoundStreamDefaultPos[4];

static inline void wpGuiSoundFreeMem(void *ptr)
{
	if (g_guiAudioFreeFn != NULL)
		g_guiAudioFreeFn(ptr);
	else
		free(ptr);
}

/* 0x8113c480 */
void wpGuiSoundBankInit(WpGuiSoundBankEntry *entry, const char *path, int resHandle,
                        int unusedA, uint32_t hashLow, uint32_t hashHigh, int toneCount, uint8_t ownsMem)
{
	(void)unusedA;
	strcpy(entry->m_path, path);
	entry->m_resourceHandle = resHandle;
	entry->m_hashLow = hashLow;
	entry->m_hashHigh = hashHigh;
	entry->m_toneCount = toneCount;
	entry->m_ownsMemory = ownsMem;
	g_guiSoundNextBankId = static_cast<uint16_t>(g_guiSoundNextBankId + 1);
	entry->m_bankId = g_guiSoundNextBankId;
	entry->m_refCount = 1;
}

/* 0x8113c4d6 */
void wpGuiSoundBankRelease(WpGuiSoundBankEntry *entry)
{
	void *data = NULL;
	sceSndxResourceUnregister(entry->m_resourceHandle, &data, 0);
	if (data != NULL) {
		if (entry->m_ownsMemory != 0) {
			wpGuiSoundFreeMem(data);
		} else {
			WpGuiSoundFileLoaderBase *loader = *reinterpret_cast<WpGuiSoundFileLoaderBase **>(
				reinterpret_cast<uintptr_t>(entry->m_engine) + 8);
			loader->releaseFile(data);
		}
	}
}

/* 0x8113c528 */
int wpGuiSoundSlotInitVoice(WpGuiSoundSlot *slot, int instanceHandle,
                            uint64_t hashPair, uint64_t nameKey, const float *pos, float volume)
{
	slot->m_volume = volume;
	slot->m_state = 0;
	slot->m_instanceHandle = instanceHandle;
	slot->m_pos[0] = pos[0];
	slot->m_pos[1] = pos[1];
	slot->m_pos[2] = pos[2];
	slot->m_pos[3] = pos[3];
	slot->m_bankHashLow = static_cast<uint32_t>(hashPair);
	slot->m_bankHashHigh = static_cast<uint32_t>(hashPair >> 32);
	slot->m_nameKey = nameKey;
	slot->m_kind = 0;
	g_guiSoundNextVoiceId = static_cast<uint16_t>(g_guiSoundNextVoiceId + 1);
	slot->m_voiceId = g_guiSoundNextVoiceId;
	slot->m_active = 1;
	return g_guiSoundNextVoiceId;
}

/* 0x8113c580 */
int wpGuiSoundSlotInitStream(WpGuiSoundSlot *slot, int instanceHandle, uint64_t hashPair,
                             int streamArg, int extraA, int extraB, int extraC)
{
	slot->m_state = 0;
	slot->m_volume = 1.0f;
	slot->m_instanceHandle = instanceHandle;
	slot->m_bankHashLow = static_cast<uint32_t>(hashPair);
	slot->m_bankHashHigh = static_cast<uint32_t>(hashPair >> 32);
	slot->m_pos[0] = g_guiSoundStreamDefaultPos[0];
	slot->m_pos[1] = g_guiSoundStreamDefaultPos[1];
	slot->m_pos[2] = g_guiSoundStreamDefaultPos[2];
	slot->m_pos[3] = g_guiSoundStreamDefaultPos[3];
	slot->m_nameKey = 0;
	slot->m_streamArg = streamArg;
	slot->m_extraA = extraA;
	slot->m_extraB = extraB;
	slot->m_extraC = extraC;
	g_guiSoundNextStreamId = static_cast<uint16_t>(g_guiSoundNextStreamId + 1);
	slot->m_voiceId = g_guiSoundNextStreamId;
	slot->m_active = 1;
	slot->m_kind = 1;
	return g_guiSoundNextStreamId;
}

/* 0x8113c5fc */
void wpGuiSoundListPushBack(WpGuiSoundSlotList *list, WpGuiSoundSlot *slot)
{
	slot->m_next = NULL;
	slot->m_prev = list->m_tail;
	if (list->m_tail != NULL)
		list->m_tail->m_next = slot;
	if (list->m_head == NULL)
		list->m_head = slot;
	list->m_tail = slot;
	++list->m_count;
}

/* 0x8113c624 */
void wpGuiSoundListRemove(WpGuiSoundSlotList *list, WpGuiSoundSlot *slot)
{
	if (slot->m_prev != NULL)
		slot->m_prev->m_next = slot->m_next;
	if (slot->m_next != NULL)
		slot->m_next->m_prev = slot->m_prev;
	if (slot == list->m_head)
		list->m_head = slot->m_next;
	if (slot == list->m_tail)
		list->m_tail = slot->m_prev;
	slot->m_prev = NULL;
	slot->m_next = NULL;
	--list->m_count;
}
