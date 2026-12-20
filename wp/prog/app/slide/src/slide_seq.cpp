#include "slide_seq.h"

#include <new>
#include <vectormath/cpp/vectormath_aos.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "menu.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"

extern SndSys g_charaSndSysStorage;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_charaRenderContext[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaBgmState[];
extern unsigned char g_slideFlagA;
extern unsigned char g_slideFlagB;
extern int g_slideStateCounter;

extern "C" int sceScreenShotEnable(void);

extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern int wpCharaLoadSoundBank(void *sys, const char *name, int flag);
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern int wpCharaTopMenuBgmStart(void *state);
extern int wpCharaTopMenuBgmStop(void *state, float fade);
extern void wpCharaSoundBankStop(void *sys, int flag);
extern void wpCharaMenuLoadGroup(void *menu, int group);
extern void wpCharaInitModelDefs(WpModelDefineList *list);
extern void wpCharaInitSlideStage(void *stage);
extern void wpCharaDestroySlideStage(void *stage);
extern void wpCharaLoadSlideStage(void *stage, WpCamera *camera);
extern void wpCharaReleaseSlideStage(void *stage);
extern void *wpCharaDestroySlideDialog(void *dialog);
extern void *wpCharaDestroyQuadDraw(void *quad);
extern void wpCharaRenderQuadDraw(void *quad, GxmCmdBuffer *cmd);
extern void wpCharaApplyCameraToCmd(WpCamera *camera, GxmCmdBuffer *cmd, int mode);
extern void wpCharaManagerSetCamera(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaManagerDrawOverlay(unsigned char *manager, GxmCmdBuffer *cmd, int arg);
extern void wpCharaRenderSysFlushC(RenderSystem *sys, GxmCmdBuffer *cmd, unsigned char *ctx);
extern void wpCharaRenderOverlayMenu(void *menu, GxmCmdBuffer *cmd);
extern void wpCharaQueueObj(void *obj, int a, int b);
extern void wpCharaRegisterBoardPiece(void *board, CharaObject *piece);
extern int wpCharaGetSlidePieceType(unsigned int row, unsigned int col, int mode);

CSlideSeq::CSlideSeq()
	: m_subState(NULL)
	, m_state(0)
	, m_initA(1)
	, m_initB(1)
	, m_reserved(0)
	, m_dialog(NULL)
	, m_flagA(0)
	, m_flagB(0)
	, m_flagC(0)
	, m_flagD(0)
	, m_flagE(0)
	, m_flagF(0)
	, m_quadDraw(NULL)
{
	wpCharaInitSlideStage(m_stage);
}

__attribute__((noinline)) static void
wpSlideVectorResize48(std::vector<CSlideStateBase *> &history)
{
	history.resize(48, NULL);
}

void CSlideSeq::switchState(int mode)
{
	wpSlideVectorResize48(m_history);
	for (unsigned int row = 0; row < 6; row++) {
		for (unsigned int col = 0; col < 8; col++) {
			int kind = wpCharaGetSlidePieceType(row, col, mode);
			CharaObject *piece = NULL;
			if (kind >= 0) {
				piece = new CharaObject();
				if (piece != NULL) {
					piece->initMenuObject(&m_camera);
					CharaObject *src =
						reinterpret_cast<CharaObject *>(m_stage + 228952 +
										kind * 2888);
					piece->setHeapHandle(src->getHeapId());
					piece->m_position.x = static_cast<float>(col) * 60.0f - 210.0f;
					piece->m_position.y = 50.0f;
					piece->m_position.z = static_cast<float>(row) * 60.0f - 150.0f;
					piece->m_scaleX = 0.5f;
					piece->m_scaleY = 0.5f;
					piece->m_scaleZ = 0.5f;
					piece->m_initialized = 1;
				}
			}
			m_history[row * 8 + col] = reinterpret_cast<CSlideStateBase *>(piece);
		}
	}
	if (m_dialog != NULL) {
		for (size_t i = 0; i < m_history.size(); i++) {
			if (m_history[i] != NULL)
				wpCharaRegisterBoardPiece(
					m_dialog, reinterpret_cast<CharaObject *>(m_history[i]));
		}
	}
}

void CSlideSeq::onEnter()
{
	unsigned int bufW = 960;
	unsigned int bufH = 544;
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->getBuffers(&bufW, &bufH);
	m_camera.setup(16.0f, 9.0f, static_cast<float>(bufW), static_cast<float>(bufH), 0.1f, 1.0f);
	m_camera.setOrthographic(2.0f, 0.1f, 2048.0f);
	m_camera.lookAt(0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

	g_slideFlagA = 1;
	g_slideFlagB = 1;
	m_subState = NULL;
	m_flagB = 1;
	onExit();

	WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
	menu->startApp("sp_app2");
	g_slideStateCounter = 0;
	wpCharaTopMenuBgmStart(g_charaBgmState);
	switchState(0);
}

void CSlideSeq::onExit()
{
	wpCharaSetupResourceDir("photopazzle");
	wpCharaLoadSlideStage(m_stage, &m_camera);
	wpCharaInitModelDefs(&m_modelDefs);
	wpCharaMenuLoadGroup(g_hintAppState, 2);
	wpCharaSetBasePathStorages("sound/", "");
	wpCharaLoadSoundBank(&g_charaSndSysStorage, "WP_15P_SE.sxd", 1);
	wpCharaReloadSoundBank(reinterpret_cast<int *>(g_charaBgmState), "BGM_InGame1.sxd");
}

void CSlideSeq::onPause()
{
	if (m_subState != NULL) {
		m_subState->onPause();
		delete m_subState;
		m_subState = NULL;
	}
	if (m_dialog != NULL) {
		operator delete(wpCharaDestroySlideDialog(m_dialog));
		m_dialog = NULL;
	}
	if (m_quadDraw != NULL) {
		operator delete(wpCharaDestroyQuadDraw(m_quadDraw));
		m_quadDraw = NULL;
	}
	for (size_t i = 0; i < m_history.size(); i++) {
		if (m_history[i] != NULL) {
			m_history[i]->onPause();
			delete m_history[i];
		}
	}
	m_history.clear();
	wpCharaReleaseSlideStage(m_stage);
	wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
	wpCharaSoundBankStop(&g_charaSndSysStorage, 1);
	wpCharaTopMenuBgmStop(g_charaBgmState, 1.0f);
	wpCharaReleaseResourceDir("photopazzle");
	sceScreenShotEnable();
}

WpAppSceneBase *CSlideSeq::update()
{
	int next = -1;
	if (m_subState != NULL)
		next = m_subState->update();
	if (next == 7) {
		void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
		if (mem != NULL)
			return new (mem) CTopMenu2Seq();
	} else if (next >= 0) {
		switchState(next);
	}
	return NULL;
}

int CSlideSeq::render()
{
	using namespace sce::Vectormath::Simd::Aos;

	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);

	display->beginScene(NULL, NULL, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));

	if (m_quadDraw != NULL)
		wpCharaRenderQuadDraw(m_quadDraw, cmd);

	m_renderSys.uploadPosePalettes(cmd);
	cmd->emit(20, 0);
	cmd->emit(26, 0);
	cmd->emit(16, 0x00400000u);
	wpCharaApplyCameraToCmd(&m_camera, cmd, 0);

	Matrix4 viewMat = Matrix4::lookAt(Point3(0.0f, 400.0f, 0.0f), Point3(0.0f, 0.0f, 0.0f),
					  Vector3(0.0f, 0.0f, -1.0f));
	WpMat4 view;
	wpMat4Identity(&view);
	memcpy(&view, &viewMat, 0x40u);
	m_camera.setViewMatrix(&view);
	m_camera.pushMatrix();
	m_camera.setOrthographic(1.0f, 0.1f, 2048.0f);
	wpCharaManagerSetCamera(reinterpret_cast<unsigned char *>(&g_charaHeapManager), cmd, &m_camera);

	if (m_subState != NULL) {
		wpCharaQueueObj(m_stage + 217400, 0, 0);
		wpCharaQueueObj(m_stage + 223176, 0, 0);
		wpCharaQueueObj(m_stage + 220288, 0, 0);
		for (size_t i = 0; i < m_history.size(); i++) {
			if (m_history[i] != NULL)
				wpCharaQueueObj(m_history[i], 0, 0);
		}
	}

	m_camera.popMatrix();
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);
	wpCharaManagerDrawOverlay(manager, cmd, 0);
	wpCharaManagerSubmitData(manager);

	if (m_subState != NULL)
		m_subState->render();

	wpCharaManagerDrawOverlay(manager, cmd, 0);
	wpCharaManagerSubmitData(manager);
	wpCharaRenderSysFlushC(&m_renderSys, cmd, g_charaRenderContext);
	display->endScene(0);

	display->beginScene(NULL, NULL, 1);
	if (m_subState != NULL)
		m_subState->render();
	display->endScene(0);

	display->beginScene(NULL, NULL, 1);
	wpCharaRenderOverlayMenu(g_hintAppState, cmd);
	display->endScene(1);
	wpCharaManagerSubmitData(manager);
	return 0;
}

WpAppSceneBase *wpCreateSlideSeq(int arg)
{
	(void)arg;
	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CSlideSeq), false);
	if (mem != NULL)
		return new (mem) CSlideSeq();
	return NULL;
}
