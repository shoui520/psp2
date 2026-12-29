/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): screen orientation singleton.
 */
#include <stddef.h>
#include <stdint.h>
#include <std/list>
#include "panorama_screen_orientation.h"

extern "C" int sceAppMgrSetRecommendedScreenOrientationActivated(int activated);

class ScreenOrientationManager {
public:
	ScreenOrientationManager()
		: m_orientation(1), m_reserved(0)
	{
		sceAppMgrSetRecommendedScreenOrientationActivated(1);
	}

	virtual ~ScreenOrientationManager()
	{
	}

	paf::list<int> m_listeners;
	int m_orientation;
	int m_reserved;
};

static ScreenOrientationManager *s_screenOrientation = NULL;

void CreateScreenOrientation()
{
	s_screenOrientation = new ScreenOrientationManager();
}

void DestroyScreenOrientation()
{
	s_screenOrientation = NULL;
}

void StartScreenOrientation()
{
}

void StopScreenOrientation()
{
}

int GetScreenOrientation()
{
	if (s_screenOrientation != NULL)
		return s_screenOrientation->m_orientation;
	return 1;
}
