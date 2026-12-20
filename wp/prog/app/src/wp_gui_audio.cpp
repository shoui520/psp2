#include "wp_gui_audio.h"
#include "wp_bpm_loader.h"

#include <rtc.h>

extern "C" int sceSndxSetRandomSeed(unsigned int seed);

WpGuiSoundFileLoaderBase *g_guiSoundFileLoader;
WpGuiSoundEngine *g_guiAudioEngine;
int g_guiBgmHandle;
uint8_t g_sndBgmInGame2[0x1C0];
uint8_t g_sndTapIcon[0x40];
uint8_t g_sndTickle[0x10];

WpGuiAudioAllocFn g_guiAudioAllocFn;
WpGuiAudioFreeFn g_guiAudioFreeFn;
WpGuiSoundEngine *g_guiAudioEngineSingleton;

WpGuiSoundFileLoader::~WpGuiSoundFileLoader()
{
}

void *WpGuiSoundFileLoader::loadFile(const char *path, int *outSize)
{
	return wpBpmFindResource(path, outSize);
}

void WpGuiSoundFileLoader::releaseFile(void *ptr)
{
	wpBpmReleaseResource(ptr);
}

void *wpGuiAudioAlloc(size_t size)
{
	return g_guiAllocator->allocate(size);
}

void wpGuiAudioFree(void *ptr)
{
	g_guiAllocator->deallocate(ptr);
}

__attribute__((noinline)) void wpGuiAudioSetAllocators(WpGuiAudioAllocFn allocFn, WpGuiAudioFreeFn freeFn)
{
	g_guiAudioAllocFn = allocFn;
	g_guiAudioFreeFn = freeFn;
}

__attribute__((noinline)) WpGuiSoundEngine *wpGuiAudioGetEngine()
{
	return g_guiAudioEngineSingleton;
}

int wpGuiAudioInit()
{
	wpGuiAudioSetAllocators(wpGuiAudioAlloc, wpGuiAudioFree);

	void *mem = wpGuiAlloc(sizeof(WpGuiSoundFileLoader), g_guiAllocator);
	WpGuiSoundFileLoader *loader = NULL;
	if (mem != NULL)
		loader = new (mem) WpGuiSoundFileLoader();
	g_guiSoundFileLoader = loader;

	wpGuiAudioCreateEngine(loader);
	g_guiAudioEngine = wpGuiAudioGetEngine();

	g_guiAudioEngine->loadBank("Sound/HalloFace_VoiceData.sxd");
	g_guiAudioEngine->loadBank("Sound/WP_HELLOFACE_SE.sxd");
	g_guiAudioEngine->loadBank("Sound/BGM_InGame2.sxd");

	SceRtcTick tick;
	sceRtcGetCurrentTick(&tick);
	sceSndxSetRandomSeed(static_cast<unsigned int>(tick.tick));

	g_guiBgmHandle = g_guiAudioEngine->play("BGM_InGame2", g_sndBgmInGame2, 1.0f);
	return g_guiBgmHandle;
}

/* 0x8113c424 */
int wpGuiAudioDestroyEngine(int unused)
{
	(void)unused;
	if (g_guiAudioEngineSingleton != NULL) {
		g_guiAudioEngineSingleton->terminate();
		delete g_guiAudioEngineSingleton;
		g_guiAudioEngineSingleton = NULL;
	}
	return 1;
}
