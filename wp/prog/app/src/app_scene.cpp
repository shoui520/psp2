#include "app_scene.h"

#include <new>
#include <gxm.h>
#include <kernel.h>
#include <np_trophy_setup_dialog.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "render_system.h"
#include "sh_heap.h"
#include "touch_sys.h"

extern TouchSys g_touchSys;
extern unsigned char g_hintAppState[];
extern unsigned char g_trophyDialogState[];
extern SceNpTrophyContext g_trophyContext;

class WpAppMenu {
public:
	void loadGroup(int groupId);
	int startApp(const char *name);
	int update(struct WpMenuUpdateResult *out);
	void render(struct GxmCmdBuffer *cmd);
};
extern void *wpTrophyDialogStateInit(void *state);
extern "C" int wpCharaTrophyRequest(void *state, int trophyId);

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
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->loadGroup(6);
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->startApp("hint_app");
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
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->update(
		reinterpret_cast<WpMenuUpdateResult *>(&m_inputButton));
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
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->render(
			reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c));
	display->endScene(1);
	return 0;
}

int wpRequestTrophy12()
{
	return wpCharaTrophyRequest(wpTrophyDialogStateInit(g_trophyDialogState), 12);
}

WpAppMainMenuScene::~WpAppMainMenuScene()
{
	wpCharaDisplayAuxReleaseSlot(&m_bgTexture);
}

void WpAppMainMenuScene::onEnter()
{
	wpCharaSetBasePathStorages("graphics/ui/ja/common/", "");
	wpCharaDisplayAuxInitSlot(&m_bgTexture, reinterpret_cast<int>("bootBG_0"));
	m_subA = NULL;
	m_subB = NULL;
	wpTrophyDialogStateInit(g_trophyDialogState);
	SceNpTrophySetupDialogParam param;
	sceNpTrophySetupDialogParamInit(&param);
	param.context = g_trophyContext;
	sceNpTrophySetupDialogInit(&param);
	m_done = 0;
}

void WpAppMainMenuScene::onPause()
{
	wpCharaDisplayAuxReleaseSlot(&m_bgTexture);
	m_fade.reset();
}

int WpAppMainMenuScene::render()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->beginScene(0, 0, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);
	GxmCmdBufferPart *cmdPart = &cmd->m_first;
	if (static_cast<unsigned int>(cmdPart->m_cur - cmdPart->m_base) + 8u > cmdPart->m_size &&
	    cmdPart->m_grow(cmdPart, 8) != 0) {
	} else {
		uint32_t *words = reinterpret_cast<uint32_t *>(cmdPart->m_cur);
		words[0] = 20;
		words[1] = 0x100000;
		cmdPart->m_cur += 8;
	}
	wpDrawTexturedQuad2D(
		reinterpret_cast<SceGxmTexture *const *>(&m_bgTexture),
		cmd, 0xFFFFFFFFu, 0.0f, 0.0f, 960.0f, 544.0f);
	m_fade.draw(cmd);
	display->endScene(1);
	return 0;
}
