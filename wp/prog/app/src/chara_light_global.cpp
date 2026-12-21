#define WP_NO_STATIC_SINGLETONS
#include "render_light_system.h"

extern unsigned char g_charaGlobalState[];

static WpLightSource s_charaDefaultLight;
static WpLightDesc s_charaDefaultLightDesc;

/* 0x81001636 */
__attribute__((noinline)) void *wpCharaGetGlobalState()
{
	return g_charaGlobalState;
}
