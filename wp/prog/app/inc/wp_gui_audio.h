#pragma once

#include "wp_gui_material.h"
#include <stddef.h>
#include <stdint.h>

typedef void *(*WpGuiAudioAllocFn)(size_t size);
typedef void (*WpGuiAudioFreeFn)(void *ptr);

struct WpGuiSoundFileLoaderBase {
	virtual ~WpGuiSoundFileLoaderBase();
	virtual void *loadFile(const char *path, int *outSize) = 0;
	virtual void releaseFile(void *ptr) = 0;
};

struct WpGuiSoundFileLoader : public WpGuiTexLoader {
	virtual ~WpGuiSoundFileLoader();
	virtual const void *load(const char *path, int flags);
	virtual void release(const void *ptr);
};

struct WpGuiSoundBankInfo {
	char m_name[128];
	uint32_t m_flags;
	uint32_t m_dataSize;
	int m_resourceHandle;
};

struct WpGuiSoundToneInfo {
	char m_name[128];
	uint8_t m_isLoop;
	uint8_t m_isStream;
	uint16_t m_reserved;
	uint32_t m_attrA;
	uint32_t m_attrB;
};

struct WpGuiSoundEngine {
	virtual ~WpGuiSoundEngine() {}
	virtual int init(WpGuiSoundFileLoaderBase *loader) = 0;
	virtual int terminate() = 0;
	virtual int update() = 0;
	virtual int loadBank(const char *path) = 0;
	virtual int unloadBankByName(const char *path) = 0;
	virtual int unloadBankById(int id) = 0;
	virtual int unloadAllBanks() = 0;
	virtual int loadBankFromStream(const char *name, void *stream) { return 0; }
	virtual int setMasterVolume(float volume) = 0;
	virtual int play(const char *name, void *handle, float volume) = 0;
	virtual int playInBank(const char *bankName, const char *toneName, void *pos, float volume) = 0;
	virtual int playInBankByIndex(const char *bankName, int toneIndex, void *pos, float volume) = 0;
	virtual int playByBankId(int bankId, int toneIndex, void *pos, float volume) = 0;
	virtual int playWithPan(const char *name, void *pos, float pan, float volume) = 0;
	virtual int playEx(const char *name, void *pos, float volume, float pan, float pitch, float speed) = 0;
	virtual int playInBankEx(const char *bankName, const char *toneName, void *pos, float volume, float pan, float pitch, float speed) = 0;
	virtual int playInBankByIndexEx(const char *bankName, int toneIndex, void *pos, float volume, float pan, float pitch, float speed) = 0;
	virtual int playByBankIdEx(int bankId, int toneIndex, void *pos, float volume, float pan, float pitch, float speed) = 0;
	virtual int playStreamByName(const char *bankName, const char *toneName, int streamArg, void *extra) = 0;
	virtual int playStreamById(int bankId, int toneIndex, int streamArg, void *extra) = 0;
	virtual int stopByName(const char *name) = 0;
	virtual int stopById(int id) = 0;
	virtual int stopBankByName(const char *bankName) = 0;
	virtual int stopBankById(int bankId) = 0;
	virtual int stopAll() = 0;
	virtual void setAttenuationScale(float scale) = 0;
	virtual void setSpatialMode(int mode) = 0;
	virtual void setListener(const float *pos, const float *dir) = 0;
	virtual int setSoundPosition(const char *name, const float *pos) = 0;
	virtual int fadeOutByName(const char *name, float duration) = 0;
	virtual int fadeOutById(int id, float duration) = 0;
	virtual int fadeOutAll(float duration) = 0;
	virtual int isPausedByName(const char *name) = 0;
	virtual int isPausedById(int id) = 0;
	virtual int isPlayingByName(const char *name) = 0;
	virtual int isPlayingById(int id) = 0;
	virtual int setVolumeByName(const char *name, float volume) = 0;
	virtual int setVolumeById(int id, float volume) = 0;
	virtual int setPitchByName(const char *name, float pitch) = 0;
	virtual int setPitchById(int id, float pitch) = 0;
	virtual int setSpeedByName(const char *name, float speed) = 0;
	virtual int setSpeedById(int id, float speed) = 0;
	virtual int setParamA(int id, int a, int b) = 0;
	virtual int setParamB(int id, int a, int b) = 0;
	virtual int setParamC(int id, int a, int b) = 0;
	virtual int getBankInfo(int bankId, WpGuiSoundBankInfo *out) = 0;
	virtual int getToneInfos(int bankId, WpGuiSoundToneInfo *out, int maxCount) = 0;
};

struct WpGuiSoundBankEntry {
	WpGuiSoundEngine *m_engine;
	char m_path[256];
	uint32_t m_padPath;
	int m_resourceHandle;
	int m_bankId;
	int m_refCount;
	int m_toneCount;
	uint32_t m_hashLow;
	uint32_t m_hashHigh;
	uint8_t m_ownsMemory;
	uint8_t m_tailAlign[3];
};

struct WpGuiSoundSlot {
	WpGuiSoundEngine *m_engine;
	int m_instanceHandle;
	int m_voiceId;
	int m_kind;
	uint32_t m_bankHashLow;
	uint32_t m_bankHashHigh;
	uint64_t m_nameKey;
	uint32_t m_state;
	uint8_t m_active;
	uint8_t m_stateAlign[3];
	float m_volume;
	uint32_t m_posAlign;
	float m_pos[4];
	int m_streamArg;
	int m_extraA;
	int m_extraB;
	int m_extraC;
	WpGuiSoundSlot *m_prev;
	WpGuiSoundSlot *m_next;
};

struct WpGuiSoundSlotList {
	WpGuiSoundSlot *m_head;
	WpGuiSoundSlot *m_tail;
	int m_count;
};

extern WpGuiAudioAllocFn g_guiAudioAllocFn;
extern WpGuiAudioFreeFn g_guiAudioFreeFn;
extern WpGuiSoundFileLoaderBase *g_guiSoundFileLoader;
extern WpGuiSoundEngine *g_guiAudioEngine;
extern int g_guiBgmHandle;
extern uint8_t g_sndBgmInGame2[];
extern uint8_t g_sndTapIcon[];
extern uint8_t g_sndTickle[];

uint32_t wpGuiSoundAdler32(uint32_t adler, const unsigned char *buf, int len);
void wpGuiSoundBankInit(WpGuiSoundBankEntry *entry, const char *path, int resHandle,
                        int unusedA, uint32_t hashLow, uint32_t hashHigh, int toneCount, uint8_t ownsMem);
void wpGuiSoundBankRelease(WpGuiSoundBankEntry *entry);
int wpGuiSoundSlotInitVoice(WpGuiSoundSlot *slot, int instanceHandle,
                            uint64_t hashPair, uint64_t nameKey, const float *pos, float volume);
int wpGuiSoundSlotInitStream(WpGuiSoundSlot *slot, int instanceHandle, uint64_t hashPair,
                             int streamArg, int extraA, int extraB, int extraC);
void wpGuiSoundListPushBack(WpGuiSoundSlotList *list, WpGuiSoundSlot *slot);
void wpGuiSoundListRemove(WpGuiSoundSlotList *list, WpGuiSoundSlot *slot);

void *wpGuiAudioAlloc(size_t size);
void wpGuiAudioFree(void *ptr);
void wpGuiAudioSetAllocators(WpGuiAudioAllocFn allocFn, WpGuiAudioFreeFn freeFn);
WpGuiSoundEngine *wpGuiAudioCreateEngine(WpGuiSoundFileLoaderBase *loader);
WpGuiSoundEngine *wpGuiAudioGetEngine();
void wpGuiAudioSeedRandom(uint64_t seed);
int wpGuiAudioInit();
