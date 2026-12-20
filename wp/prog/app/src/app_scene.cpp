#include "app_scene.h"

#include <new>
#include <kernel.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "sh_heap.h"
#include "touch_sys.h"

extern TouchSys g_touchSys;
extern unsigned char g_hintAppState[];

extern void wpHintAppInit(void *state, int mode);
extern int wpHintAppStart(void *state, const char *name);
extern void wpHintAppUpdate(void *state, int *outInput);
extern void wpHintAppRender(void *state, void *displayCtx);

WpAppSceneBase::~WpAppSceneBase()
{
}

void WpAppSceneBase::onExit()
{
}

int WpAppSceneBase::isFinished()
{
	return 0;
}

WpAppBootScene::~WpAppBootScene()
{
}

void WpAppBootScene::onEnter()
{
	wpCharaSetupCommonDialog();
	m_done = 0;
	m_showingHint = 0;
	if (g_charaInputStateStorage.m_stateBytes[0] == 0) {
		g_touchSys.setPanelEnabled(0, true);
		wpHintAppInit(g_hintAppState, 6);
		wpHintAppStart(g_hintAppState, "hint_app");
		m_showingHint = 1;
	}
}

void WpAppBootScene::onPause()
{
}

WpAppSceneBase *WpAppBootScene::update()
{
	sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
	if (g_charaInputStateStorage.m_stateBytes[0] != 0) {
		void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(WpAppMainMenuScene), false);
		if (mem != NULL)
			return new (mem) WpAppMainMenuScene();
		return NULL;
	}

	g_touchSys.update();
	wpHintAppUpdate(g_hintAppState, &m_inputButton);
	if (m_showingHint != 0 && m_inputEvent != -1 && m_inputButton == 6 && m_inputEvent == 13)
		m_showingHint = 0;
	else if (m_showingHint != 0)
		return NULL;

	if (m_done == 0) {
		void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(WpAppMainMenuScene), false);
		if (mem != NULL)
			return new (mem) WpAppMainMenuScene();
		return NULL;
	}
	return NULL;
}

int WpAppBootScene::render()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->beginScene(0, 0, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	if (m_showingHint != 0)
		wpHintAppRender(g_hintAppState, g_charaDisplayStorage + 0x2c);
	display->endScene(1);
	return 0;
}
