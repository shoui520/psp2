#include "firsttouch_seq.h"
#include "btouch_phase.h"
#include "flick_phase.h"
#include "tap_phase.h"

#include <new>
#include <stdio.h>

#include "display_buffers_psp2.h"
#include "firsttouch_stage.h"
#include "menu.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"
#include "touch_sys.h"
#include "wp_timer.h"

extern TouchSys g_touchSys;
extern SndSys g_charaSndSysStorage;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_charaRenderContext[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaBgmState[];
extern unsigned char g_trophyDialogState[];
unsigned char g_firstTouchFlag;
float g_firstTouchDeltaTime = 1.0f / 60.0f;
extern const uint64_t g_firstTouchTimerLimit = 0x0000000165a0bbffULL;

extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern int wpCharaTopMenuBgmStart(void *state);
extern int wpCharaTopMenuBgmStop(void *state, float fade);
extern int wpCharaTopMenuBgmSetVolume(void *state, float volume);
extern int wpCharaStopNarration(float fade = 0.0f);
extern void wpCharaInitModelDefs(WpModelDefineList *list);
extern void wpDrawTexturedQuad2D(SceGxmTexture *const *tex, GxmCmdBuffer *cmd,
				 unsigned int color, float x, float y, float w, float h);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
extern "C" void _ZN15WpQuadDrawState6renderEP12GxmCmdBuffer(void *quad, GxmCmdBuffer *cmd);
extern "C" void _ZN15WpQuadDrawState6updateEf(void *quad, float dt);
extern "C" void *_ZN15WpQuadDrawStateD1Ev(void *quad);
extern void *wpTrophyDialogStateInit(void *storage);
extern "C" void wpCharaTrophyRequest(void *state, int trophyId);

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
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->loadGroup(1);
	wpCharaStopNarration();
	wpCharaInitModelDefs(&m_modelDefs);
	m_hand.init(&m_camera);
	wpCharaSetBasePathStorages("sound/", "");
	g_charaSndSysStorage.loadResource("WP_1st_SE.sxd", 1);
	wpCharaReloadSoundBank(reinterpret_cast<int *>(g_charaBgmState), "BGM_InGame1.sxd");
	wpCharaTopMenuBgmStart(g_charaBgmState);
	g_firstTouchDeltaTime = 1.0f / 60.0f;

	CFirstTouchStateBase *state = NULL;
	void *mem = g_wpHeaps[4].mHeap.allocate(0xF0u, false);
	if (mem != NULL) {
		state = reinterpret_cast<CFirstTouchStateBase *>(new (mem) CFirstTouchTapState(this));
	}
	m_subState = state;
	m_state = 2;
	wpFirstTouchStageLoad(&m_stage, &m_camera);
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
		operator delete(_ZN15WpQuadDrawStateD1Ev(m_quadDraw));
		m_quadDraw = NULL;
	}
	m_hand.cleanup();
	wpFirstTouchStageRelease(&m_stage);
	g_charaSndSysStorage.releaseResource(1);
	wpCharaTopMenuBgmStop(g_charaBgmState, 3.0f);
	wpCharaReleaseResourceDir("firsttouch");
}

WpAppSceneBase *CFirstTouchSeq::update()
{
	g_touchSys.update();
	if (m_subState != NULL && m_subState->m_menuInputEnabled != 0)
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->update(
			reinterpret_cast<WpMenuUpdateResult *>(&m_subState->m_menuKind));
	m_fade.update(1.0f / 60.0f);

	int nextState = -1;
	if (m_subState != NULL)
		nextState = m_subState->update();

	if (m_quadDraw != NULL) {
		unsigned char *raw = static_cast<unsigned char *>(m_quadDraw);
		if (raw[88] != 0) {
			operator delete(_ZN15WpQuadDrawStateD1Ev(m_quadDraw));
			m_quadDraw = NULL;
		} else {
			_ZN15WpQuadDrawState6updateEf(m_quadDraw, g_firstTouchDeltaTime);
		}
	}

	if (nextState != -1) {
		if (m_subState != NULL) {
			m_subState->onPause();
			delete m_subState;
			m_subState = NULL;
		}
		switch (nextState) {
		case 0: {
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchLoadState), false);
			m_subState = (mem != NULL) ? new (mem) CFirstTouchLoadState(this) : NULL;
			m_state = 0;
			if (m_subState != NULL)
				m_subState->onEnter();
			break;
		}
		case 1: {
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchDebugState), false);
			m_subState = (mem != NULL) ? new (mem) CFirstTouchDebugState(this) : NULL;
			m_state = 1;
			if (m_subState != NULL)
				m_subState->onEnter();
			break;
		}
		case 2: {
			if (m_stage.m_active == 0)
				wpFirstTouchStageLoad(&m_stage, &m_camera);
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchTapState), false);
			m_subState = (mem != NULL) ? new (mem) CFirstTouchTapState(this) : NULL;
			m_state = 2;
			if (m_subState != NULL)
				m_subState->onEnter();
			break;
		}
		case 3: {
			if (m_stage.m_active == 0)
				wpFirstTouchStageLoad(&m_stage, &m_camera);
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchFlickState), false);
			m_subState = (mem != NULL) ? new (mem) CFirstTouchFlickState(this) : NULL;
			m_state = 3;
			if (m_subState != NULL)
				m_subState->onEnter();
			break;
		}
		case 4: {
			if (m_stage.m_active == 0)
				wpFirstTouchStageLoad(&m_stage, &m_camera);
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchBackState), false);
			m_subState = (mem != NULL) ? new (mem) CFirstTouchBackState(this) : NULL;
			m_state = 4;
			if (m_subState != NULL)
				m_subState->onEnter();
			break;
		}
		case 5: {
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CFirstTouchResultState), false);
			m_subState = (mem != NULL) ? new (mem) CFirstTouchResultState(this) : NULL;
			m_state = 5;
			if (m_subState != NULL)
				m_subState->onEnter();
			break;
		}
		case 7: {
			void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
			if (mem != NULL)
				return new (mem) CTopMenu2Seq();
			return NULL;
		}
		default:
			m_state = nextState;
			if (m_subState != NULL)
				m_subState->onEnter();
			break;
		}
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
		wpCharaManagerFlushQueue(manager, cmd, 0);
		wpCharaManagerSubmitData(manager);
		display->endScene(1);
		return 0;
	}

	if (m_quadDraw != NULL)
		_ZN15WpQuadDrawState6renderEP12GxmCmdBuffer(m_quadDraw, cmd);

	m_renderSys.uploadPosePalettes(cmd);

	if (m_state == 2 || m_state == 5) {
		cmd->emit(20, 0x00100000u);
		wpDrawTexturedQuad2D(
			reinterpret_cast<SceGxmTexture *const *>(&m_bgObj),
			cmd, ~0u, 0.0f, 0.0f, 960.0f, 544.0f);
	}

	if (m_state != 5) {
		m_subState->render();
		wpCharaManagerFlushQueue(manager, cmd, 0);
		wpCharaManagerSubmitData(manager);
		m_renderSys.renderGauges(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
		wpCharaManagerSubmitData(manager);
		m_subState->renderOverlay(cmd);
		m_fade.draw(cmd);
	}

	if (m_subState->m_menuInputEnabled != 0)
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->render(cmd);

	display->endScene(1);
	return 0;
}

/* 0x8102e0d0 */
void CFirstTouchResultState::onEnter()
{
	m_menuInputEnabled = 1;
	WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
	menu->startApp("final_result");
	wpMenuSetResultTime(menu, 3, 0);
	g_charaSndSysStorage.playByName("COM_CLEAR", 0);

	uint8_t *ownerBytes = reinterpret_cast<uint8_t *>(m_owner);
	WpFadeState *fade = reinterpret_cast<WpFadeState *>(ownerBytes + 0x72E08);
	fade->reset();

	uint64_t *times = reinterpret_cast<uint64_t *>(ownerBytes + 0x78880);
	uint64_t total = times[1] + times[2] + times[3];
	times[0] = total;
	if (total <= 60000ULL) {
		void *trophyState = wpTrophyDialogStateInit(g_trophyDialogState);
		wpCharaTrophyRequest(trophyState, 2);
	}
}

/* 0x8102e188 */
int CFirstTouchResultState::update()
{
	int nextPhase = -1;
	uint8_t *stateBytes = reinterpret_cast<uint8_t *>(this);
	WpTimer *timer = reinterpret_cast<WpTimer *>(stateBytes + 0x10);
	uint8_t *paused = stateBytes + 0x48;
	int menuKind = *reinterpret_cast<int *>(stateBytes + 0x4C);
	int menuAction = *reinterpret_cast<int *>(stateBytes + 0x50);
	int menuButton = *reinterpret_cast<int *>(stateBytes + 0x54);

	if (m_menuInputEnabled != 0 && menuButton != -1 && menuKind == 1) {
		if (menuAction == 3 && menuButton == 5)
			return 7;
		if (menuButton == 1 || menuButton == 7) {
			*paused = 1;
			timer->stop();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
		}
		if ((menuAction == 1 && menuButton == 8) ||
		    menuButton == 9 ||
		    (menuAction == 3 && menuButton == 6) ||
		    (menuAction == 3 && menuButton == 2)) {
			*paused = 0;
			timer->start();
			wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		}
	}

	if (*paused == 0 && menuButton != -1 && menuKind == 1) {
		if (menuButton == 2)
			return 2;
		if (menuButton == 5)
			return 7;
	}
	return nextPhase;
}

/* 0x8102e246 */
void CFirstTouchResultState::render()
{
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);
	cmd->m_first.push(20, 0);
	cmd->m_first.push(26, 0);
	cmd->m_first.push(16, 0x00400000u);

	m_camera->setOrthographic(1.0f, 0.1f, 2048.0f);
	m_camera->lookAt(0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	wpCharaManagerBeginScene(reinterpret_cast<unsigned char *>(&g_charaHeapManager),
				 cmd, m_camera);
}
