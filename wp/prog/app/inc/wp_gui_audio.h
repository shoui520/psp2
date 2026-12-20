#pragma once

#include <stddef.h>
#include <stdint.h>

typedef void *(*WpGuiAudioAllocFn)(size_t size);
typedef void (*WpGuiAudioFreeFn)(void *ptr);

struct WpGuiSoundFileLoaderBase {
	virtual ~WpGuiSoundFileLoaderBase() {}
	virtual void *loadFile(const char *path, int *outSize) = 0;
	virtual void releaseFile(void *ptr) = 0;
};

struct WpGuiSoundFileLoader : public WpGuiSoundFileLoaderBase {
	virtual ~WpGuiSoundFileLoader();
	virtual void *loadFile(const char *path, int *outSize);
	virtual void releaseFile(void *ptr);
};

struct WpGuiSoundEngine {
	virtual ~WpGuiSoundEngine() = 0;
	virtual int init(WpGuiSoundFileLoaderBase *loader) = 0;
	virtual int terminate() = 0;
	virtual int update() = 0;
	virtual int loadBank(const char *path) = 0;
	virtual int unloadBankByName(const char *path) = 0;
	virtual int unloadBankById(int id) = 0;
	virtual int unloadAllBanks() = 0;
	virtual int loadBankFromStream(const char *name, void *stream) = 0;
	virtual int getSndStatus() = 0;
	virtual int play(const char *name, void *handle, float volume) = 0;
};

extern WpGuiSoundFileLoaderBase *g_guiSoundFileLoader;
extern WpGuiSoundEngine *g_guiAudioEngine;
extern int g_guiBgmHandle;
extern uint8_t g_sndBgmInGame2[];
extern uint8_t g_sndTapIcon[];
extern uint8_t g_sndTickle[];

void *wpGuiAudioAlloc(size_t size);
void wpGuiAudioFree(void *ptr);
void wpGuiAudioSetAllocators(WpGuiAudioAllocFn allocFn, WpGuiAudioFreeFn freeFn);
WpGuiSoundEngine *wpGuiAudioCreateEngine(WpGuiSoundFileLoaderBase *loader);
WpGuiSoundEngine *wpGuiAudioGetEngine();
void wpGuiAudioSeedRandom(uint64_t seed);
int wpGuiAudioInit();
