#include "wp_gui_audio.h"

#include "wp_neon_const.h"

extern void *wpBpmFindResource(const char *path, int *outSize);
extern void wpBpmReleaseResource(void *ptr);

struct WpGuiBpmLoader : public WpGuiSoundFileLoaderBase {
	virtual ~WpGuiBpmLoader() {}
	virtual void *loadFile(const char *path, int *outSize);
	virtual void releaseFile(void *ptr);
};

void *WpGuiBpmLoader::loadFile(const char *path, int *outSize)
{
	return wpBpmFindResource(path, outSize);
}

void WpGuiBpmLoader::releaseFile(void *ptr)
{
	wpBpmReleaseResource(ptr);
}

static WpGuiBpmLoader g_guiBpmLoader;
