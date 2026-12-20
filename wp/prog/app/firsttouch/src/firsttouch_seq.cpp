#include "firsttouch_seq.h"

#include <new>
#include <stdio.h>

#include "display_buffers_psp2.h"
#include "menu.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"
#include "touch_sys.h"

extern TouchSys g_touchSys;
extern SndSys g_charaSndSysStorage;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_charaRenderContext[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaBgmState[];
extern unsigned char g_firstTouchFlag;
extern float g_firstTouchDeltaTime;

extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern int wpCharaLoadSoundBank(void *sys, const char *name, int flag);
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern int wpCharaTopMenuBgmStart(void *state);
extern int wpCharaTopMenuBgmStop(void *state, float fade);
extern void wpCharaSoundBankStop(void *sys, int flag);
extern void wpCharaMenuLoadGroup(void *menu, int group);
extern int wpCharaStopNarration(float fade);
extern void wpCharaInitModelDefs(WpModelDefineList *list);
extern void wpCharaInitFirstTouchStage(void *stage, WpCamera *camera);
extern void wpCharaReleaseFirstTouchStage(void *stage);
extern void wpCharaInitFirstTouchUi(void *ui, WpCamera *camera);
extern void wpCharaReleaseFirstTouchUi(void *ui);
extern void wpCharaRenderFirstTouchUi(void *ui, GxmCmdBuffer *cmd, int arg);
extern void wpCharaInitFirstTouchSubState(void *state, CFirstTouchSeq *owner);
extern void wpCharaUpdateFirstTouchHint(void *menu, void *arg);
extern void wpCharaRenderOverlayMenu(void *menu, GxmCmdBuffer *cmd);
extern void wpCharaManagerDrawOverlay(unsigned char *manager, GxmCmdBuffer *cmd, int arg);
extern void wpCharaRenderSysFlushC(RenderSystem *sys, GxmCmdBuffer *cmd, unsigned char *ctx);
extern void wpCharaRenderQuadDraw(void *quad, GxmCmdBuffer *cmd);
extern void wpCharaUpdateQuadDraw(void *quad, float dt);
extern void *wpCharaDestroyQuadDraw(void *quad);

float CFirstTouchSeq::getFrameTime()
{
	return g_firstTouchDeltaTime;
}

void CFirstTouchSeq::onEnter()
{
	unsigned int used = g_wpHeaps[4].mHeap.getUsedSize();
	printf("FT init pre aloc block = %d\n", used);

	unsigned int bufW = 960;
	unsigned int bufH = 544;
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->getBuffers(&bufW, &bufH);
	m_camera.setup(16.0f, 9.0f, static_cast<float>(bufW), static_cast<float>(bufH), 0.1f, 1.0f);
	m_camera.setOrthographic(1.0f, 0.1f, 2048.0f);
	m_camera.setFov(37.55f, 0.1f, 1000.0f);
	m_camera.lookAt(0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

	wpCharaSetupResourceDir("firsttouch");
	g_firstTouchFlag = 0;
	wpCharaMenuLoadGroup(g_hintAppState, 1);
	wpCharaStopNarration(0.0f);
	wpCharaInitModelDefs(&m_modelDefs);
	wpCharaInitFirstTouchStage(&m_tailObjs[0], &m_camera);
	wpCharaSetBasePathStorages("sound/", "");
	wpCharaLoadSoundBank(&g_charaSndSysStorage, "WP_1st_SE.sxd", 1);
	wpCharaReloadSoundBank(reinterpret_cast<int *>(g_charaBgmState), "BGM_InGame1.sxd");
	wpCharaTopMenuBgmStart(g_charaBgmState);
	g_firstTouchDeltaTime = 1.0f / 60.0f;

	CFirstTouchStateBase *state = NULL;
	void *mem = g_wpHeaps[4].mHeap.allocate(0xF0u, false);
	if (mem != NULL) {
		wpCharaInitFirstTouchSubState(mem, this);
		state = static_cast<CFirstTouchStateBase *>(mem);
	}
	m_subState = state;
	m_state = 2;
	wpCharaInitFirstTouchUi(&m_bgObj, &m_camera);
	if (m_subState != NULL)
		m_subState->onEnter();
}

void CFirstTouchSeq::onPause()
{
	if (m_subState != NULL) {
		m_subState->onPause();
		delete m_subState;
		m_subState = NULL;
	}
	if (m_quadDraw != NULL) {
		operator delete(wpCharaDestroyQuadDraw(m_quadDraw));
		m_quadDraw = NULL;
	}
	wpCharaReleaseFirstTouchStage(&m_tailObjs[0]);
	wpCharaReleaseFirstTouchUi(&m_bgObj);
	wpCharaSoundBankStop(&g_charaSndSysStorage, 1);
	wpCharaTopMenuBgmStop(g_charaBgmState, 3.0f);
	wpCharaReleaseResourceDir("firsttouch");
}

WpAppSceneBase *CFirstTouchSeq::update()
{
	g_touchSys.update();
	if (m_subState != NULL && m_subState->m_showMenu != 0)
		wpCharaUpdateFirstTouchHint(g_hintAppState, &m_subState->m_pad[60]);
	m_fade.update(1.0f / 60.0f);

	int nextState = -1;
	if (m_subState != NULL)
		nextState = m_subState->update();

	if (m_quadDraw != NULL) {
		unsigned char *raw = static_cast<unsigned char *>(m_quadDraw);
		if (raw[88] != 0) {
			operator delete(wpCharaDestroyQuadDraw(m_quadDraw));
			m_quadDraw = NULL;
		} else {
			wpCharaUpdateQuadDraw(m_quadDraw, g_firstTouchDeltaTime);
		}
	}

	if (nextState != -1) {
		if (m_subState != NULL) {
			m_subState->onPause();
			delete m_subState;
			m_subState = NULL;
		}
		if (nextState == 7) {
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
			if (mem != NULL)
				return new (mem) CTopMenu2Seq();
			return NULL;
		}
		if (nextState == 2) {
			if (m_stageActive == 0)
				wpCharaInitFirstTouchUi(&m_bgObj, &m_camera);
			void *mem = g_wpHeaps[4].mHeap.allocate(0xF0u, false);
			if (mem != NULL) {
				wpCharaInitFirstTouchSubState(mem, this);
				m_subState = static_cast<CFirstTouchStateBase *>(mem);
			}
		}
		m_state = nextState;
		if (m_subState != NULL)
			m_subState->onEnter();
	}
	return NULL;
}

int CFirstTouchSeq::render()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);

	display->beginScene(NULL, NULL, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));

	if (m_subState == NULL) {
		wpCharaManagerDrawOverlay(manager, cmd, 0);
		wpCharaManagerSubmitData(manager);
		display->endScene(1);
		return 0;
	}

	if (m_quadDraw != NULL)
		wpCharaRenderQuadDraw(m_quadDraw, cmd);

	m_renderSys.uploadPosePalettes(cmd);

	if (m_state == 2 || m_state == 5) {
		cmd->emit(20, 0x00100000u);
		wpCharaRenderFirstTouchUi(&m_bgObj, cmd, -1);
	}

	if (m_state != 5) {
		m_subState->render();
		wpCharaManagerDrawOverlay(manager, cmd, 0);
		wpCharaManagerSubmitData(manager);
		wpCharaRenderSysFlushC(&m_renderSys, cmd, g_charaRenderContext);
		wpCharaManagerSubmitData(manager);
		m_subState->renderOverlay(cmd);
		m_fade.draw(cmd);
	}

	if (m_subState->m_showMenu != 0)
		wpCharaRenderOverlayMenu(g_hintAppState, cmd);

	display->endScene(1);
	return 0;
}
