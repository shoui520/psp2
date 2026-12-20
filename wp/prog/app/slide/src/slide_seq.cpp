#include "slide_seq.h"

#include <math.h>
#include <new>
#include <stdio.h>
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
extern "C" int sceScreenShotDisable(void);
extern "C" int sceShutterSoundPlay(unsigned int type);
extern "C" int sceKernelCreateThread(const char *name, void *entry, int initPriority,
				     unsigned int stackSize, unsigned int attr,
				     int cpuAffinityMask, const void *option);
extern "C" int sceKernelStartThread(int thid, unsigned int arglen, void *argp);
extern "C" int sceKernelWaitThreadEnd(int thid, int *stat, unsigned int *timeout);
extern "C" int sceKernelDeleteThread(int thid);

struct CharaCtrlSample {
	unsigned int isHeld(unsigned int mask) const;
	unsigned int isTriggered(unsigned int mask) const;
};

extern int wpCharaSlideCameraThread(unsigned int arglen, void *argp);
extern int g_slideCameraThreadId;
extern int g_slideCameraThreadQuit;
extern int g_slideCameraMode;
extern int g_slideFrameTick;
extern int g_slideSavedTick;
extern unsigned char g_charaCtrlSampleStorage[];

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
extern void *wpCharaDestroySlideDialog(void *dialog);
extern void *wpCharaDestroyQuadDraw(void *quad);
extern void wpCharaRenderQuadDraw(void *quad, GxmCmdBuffer *cmd);
extern void wpCharaApplyCameraToCmd(WpCamera *camera, GxmCmdBuffer *cmd, int mode);
extern void wpCharaManagerSetCamera(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaManagerDrawOverlay(unsigned char *manager, GxmCmdBuffer *cmd, int arg);
extern void wpCharaRenderSysFlushC(RenderSystem *sys, GxmCmdBuffer *cmd, unsigned char *ctx);
extern void wpCharaRenderOverlayMenu(void *menu, GxmCmdBuffer *cmd);
extern void wpCharaStopNarration(void);
extern int wpCharaPlayNarrationForce(int id);
extern int wpCharaSndSysIsCurrentPlaying(void);
extern void wpCharaRenderIfReady(void *slot);
extern void wpCharaSlideUpdateEffect(CSlideEffect *effect);
extern void wpCharaSlidePopulateClearBoard(CSlideSeq *seq,
					   std::vector<CSlideFlipTarget *> *targets);
extern void wpCharaQueueObj(void *obj, int a, int b);
extern void wpCharaRegisterBoardPiece(void *board, CharaObject *piece);
extern int wpCharaGetSlidePieceType(unsigned int row, unsigned int col, int mode);

/* 0x8100d05c */
void CSlidePiece::updateBounce(float x, float y, float size)
{
	float half = size * 0.5f;
	m_padX = 0;
	m_padEdgeX = 0;
	m_wrapX = x;
	m_edgeX = x;
	float right = x + half;
	float bottom = y + half;
	m_objs[2].m_initialized = 0;

	if (right < -120.0f) {
		m_wrapX = x + 240.0f;
	} else {
		float left = x - half;
		if (left < -120.0f) {
			float t = (-120.0f - left) / size;
			m_edgeX = (x + 240.0f) + size * (1.0f - (t * t) * t);
			m_objs[2].m_initialized = 1;
		} else if (left > 120.0f) {
			m_wrapX = x - 240.0f;
		} else if (right > 120.0f) {
			float t = (right - 120.0f) / size;
			m_edgeX = (x - 240.0f) - size * (1.0f - (t * t) * t);
			m_objs[2].m_initialized = 1;
		}
	}

	m_wrapY = y;
	m_edgeY = y;
	if (bottom < -120.0f) {
		m_wrapY = y + 240.0f;
	} else {
		float top = y - half;
		if (top < -120.0f) {
			float t = (-120.0f - top) / size;
			m_edgeY = (y + 240.0f) + size * (1.0f - (t * t) * t);
			m_objs[2].m_initialized = 1;
		} else if (top > 120.0f) {
			m_wrapY = y - 240.0f;
		} else if (bottom > 120.0f) {
			float t = (bottom - 120.0f) / size;
			m_edgeY = (y - 240.0f) - size * (1.0f - (t * t) * t);
			m_objs[2].m_initialized = 1;
		}
	}
}

/* 0x810161d2 */
CSlideEffect::~CSlideEffect()
{
	m_model.cleanup();
}

/* 0x8100e7d0 */
CSlidePuzzleBoard::~CSlidePuzzleBoard()
{
}

/* 0x8100ea74 */
void CSlidePuzzleBoard::initBorderPieces(WpCamera *camera)
{
	unsigned int opts[10] = {
		0, 0xFFFFFFDFu, 64, 0xFFFFFBFFu, 0, 0, 0, 2, 0, 0
	};

	m_borderL.initMenuObject(camera);
	m_borderL.allocateHeapHandle("m3d080_15pzl_pieceWL.irm", opts, 1);
	m_borderL.m_scaleX = 0.5f;
	m_borderL.m_scaleY = 0.5f;
	m_borderL.m_scaleZ = 0.5f;

	m_borderR.initMenuObject(camera);
	m_borderR.allocateHeapHandle("m3d081_15pzl_pieceWR.irm", opts, 1);
	m_borderR.m_scaleX = 0.5f;
	m_borderR.m_scaleY = 0.5f;
	m_borderR.m_scaleZ = 0.5f;

	m_borderTop.initMenuObject(camera);
	m_borderTop.allocateHeapHandle("m3d082_15pzl_pieceWTop.irm", opts, 1);
	m_borderTop.m_scaleX = 0.5f;
	m_borderTop.m_scaleY = 0.5f;
	m_borderTop.m_scaleZ = 0.5f;

	m_borderBottom.initMenuObject(camera);
	m_borderBottom.allocateHeapHandle("m3d083_15pzl_pieceWBotom.irm", opts, 1);
	m_borderBottom.m_scaleX = 0.5f;
	m_borderBottom.m_scaleY = 0.5f;
	m_borderBottom.m_scaleZ = 0.5f;
}

CSlideSeq::CSlideSeq()
	: m_subState(NULL)
	, m_state(0)
	, m_initA(1)
	, m_initB(1)
	, m_reserved(0)
	, m_flipAnim(NULL)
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
	if (m_flipAnim != NULL) {
		for (size_t i = 0; i < m_history.size(); i++) {
			if (m_history[i] != NULL)
				wpCharaRegisterBoardPiece(
					m_flipAnim, reinterpret_cast<CharaObject *>(m_history[i]));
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
	reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->load(&m_camera);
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
	if (m_flipAnim != NULL) {
		operator delete(wpCharaDestroySlideDialog(m_flipAnim));
		m_flipAnim = NULL;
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
	reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->release();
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
		m_subState->drawTimer(cmd);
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

extern "C" void *sceGxmTextureGetData(const SceGxmTexture *texture);
extern "C" int sceGxmTextureSetData(SceGxmTexture *texture, const void *data);

extern SceGxmTexture *wpCharaCreateRenderTexture(WpModelTextureManager *mgr, const char *name,
						 unsigned int format, unsigned int width,
						 unsigned int height);
extern void wpMenuDigitBankLoad(WpMenuDigitBank *bank, unsigned int id);
extern void wpMenuDigitBankReset(WpMenuDigitBank *bank);

static const char *const s_slidePieceTexNames[2] = {
	"tx001_piece_top",
	"dummy",
};

/* 0x81016254 */
void CSlideEffect::load(const char *name, WpCamera *camera, unsigned int *flags,
			int mode, float scale)
{
	m_enabled = 1;
	m_loaded = 0;
	if (name != NULL) {
		m_camera = camera;
		m_model.initMenuObject(camera);
		m_model.allocateHeapHandle(name, flags, mode);
		m_model.m_scaleX = scale;
		m_model.m_scaleY = scale;
		m_model.m_scaleZ = scale;
		m_model.setPendingModeReset();
		m_loaded = 1;
	}
	m_map.clear();
	m_activeFlag = 0;
}

/* 0x810168e8 */
void CSlideEffect::setPosition(float x, float y, float z)
{
	m_rectW = 60.0f;
	m_rectH = 60.0f;
	m_rectX = x - (60.0f * 0.5f);
	m_rectY = z - (60.0f * 0.5f);
	m_model.m_position.x = x;
	m_model.m_position.y = y;
	m_model.m_position.z = z;
}

/* 0x810161a0 */
void CSlideEffect::release()
{
	m_model.cleanup();
	m_map.clear();
}

/* 0x8100ebb2 */
void CSlidePuzzleBoard::load(WpCamera *camera)
{
	unsigned int loadFlags[10];
	char numName[64];
	char pieceName[64];
	char frameName[64];

	loadFlags[0] = 0;
	loadFlags[1] = 0xFFFFFFDFu;
	loadFlags[2] = 0;
	loadFlags[3] = 0xFFFFFBFFu;
	loadFlags[4] = 0;
	loadFlags[5] = 0;
	loadFlags[6] = 0;
	loadFlags[7] = 2u;
	loadFlags[8] = 0;
	loadFlags[9] = 0;

	for (int i = 0; i < 2; ++i) {
		SceGxmTexture *tex = wpCharaCreateRenderTexture(
			g_charaTextureManager, s_slidePieceTexNames[i], 0x0C001000u, 640u, 480u);
		m_pieceTex[i] = tex;
		void *data = sceGxmTextureGetData(tex);
		m_pieceTexData[i] = data;
		memset(data, 0, 0x12C000u);
	}

	wpCharaSetBasePathStorages("graphics/photopazzle/", "");

	m_centerFrames[0].initMenuObject(camera);
	m_centerFrames[0].allocateHeapHandle("md099_mask.irm", loadFlags, 1);
	m_centerFrames[0].m_scaleX = 0.5f;
	m_centerFrames[0].m_scaleY = 0.5f;
	m_centerFrames[0].m_scaleZ = 0.5f;

	m_centerFrames[1].initMenuObject(camera);
	m_centerFrames[1].allocateHeapHandle("m3d090_15pzl_bg.irm", loadFlags, 1);
	m_centerFrames[1].m_scaleX = 0.5f;
	m_centerFrames[1].m_scaleY = 0.5f;
	m_centerFrames[1].m_scaleZ = 0.5f;
	m_centerFrames[1].m_position.x = 0.0f;
	m_centerFrames[1].m_position.y = -100.0f;
	m_centerFrames[1].m_position.z = 0.0f;

	m_centerFrames[2].initMenuObject(camera);
	m_centerFrames[2].allocateHeapHandle("m3d091_8pzl_bg.irm", loadFlags, 1);
	m_centerFrames[2].m_scaleX = 0.5f;
	m_centerFrames[2].m_scaleY = 0.5f;
	m_centerFrames[2].m_scaleZ = 0.5f;
	m_centerFrames[2].m_position.x = 0.0f;
	m_centerFrames[2].m_position.y = -100.0f;
	m_centerFrames[2].m_position.z = 0.0f;

	m_centerFrames[3].initMenuObject(camera);
	m_centerFrames[3].allocateHeapHandle("md103_stage_frame.irm", loadFlags, 1);
	m_centerFrames[3].m_scaleX = 0.5f;
	m_centerFrames[3].m_scaleY = 0.5f;
	m_centerFrames[3].m_scaleZ = 0.5f;
	m_centerFrames[3].m_position.x = 0.0f;
	m_centerFrames[3].m_position.y = 300.0f;
	m_centerFrames[3].m_position.z = 0.0f;

	for (int i = 0; i < 9; ++i) {
		sprintf(numName, "md%03d_08pzl_num%02d.irm", i + 61, i + 1);
		sprintf(pieceName, "md%03d_08pzl_piece%02d.irm", i + 51, i + 1);

		m_smallPieces[i].m_objs[0].initMenuObject(camera);
		m_smallPieces[i].m_objs[0].allocateHeapHandle(pieceName, loadFlags, 1);
		m_smallPieces[i].m_objs[0].m_scaleX = 0.5f;
		m_smallPieces[i].m_objs[0].m_scaleY = 0.5f;
		m_smallPieces[i].m_objs[0].m_scaleZ = 0.5f;

		m_smallPieces[i].m_objs[1].initMenuObject(camera);
		m_smallPieces[i].m_objs[1].allocateHeapHandle(numName, loadFlags, 1);
		m_smallPieces[i].m_objs[1].m_scaleX = 0.5f;
		m_smallPieces[i].m_objs[1].m_scaleY = 0.5f;
		m_smallPieces[i].m_objs[1].m_scaleZ = 0.5f;

		m_smallPieces[i].m_objs[2].initMenuObject(camera);
		m_smallPieces[i].m_objs[2].setHeapHandle(m_smallPieces[i].m_objs[0].getHeapId());
		m_smallPieces[i].m_objs[2].m_scaleX = 0.5f;
		m_smallPieces[i].m_objs[2].m_scaleY = 0.5f;
		m_smallPieces[i].m_objs[2].m_scaleZ = 0.5f;

		m_smallPieces[i].m_wrapX = 0.0f;
		m_smallPieces[i].m_padX = 0;
		m_smallPieces[i].m_wrapY = 0.0f;
		m_smallPieces[i].m_edgeX = 0.0f;
		m_smallPieces[i].m_padEdgeX = 0;
		m_smallPieces[i].m_edgeY = 0.0f;
	}

	for (int i = 0; i < 16; ++i) {
		sprintf(numName, "md%03d_15pzl_num%02d.irm", i + 21, i + 1);
		sprintf(pieceName, "md%03d_15pzl_piece%02d.irm", i + 1, i + 1);

		m_bigPieces[i].m_objs[0].initMenuObject(camera);
		m_bigPieces[i].m_objs[0].allocateHeapHandle(pieceName, loadFlags, 1);
		m_bigPieces[i].m_objs[0].m_scaleX = 0.5f;
		m_bigPieces[i].m_objs[0].m_scaleY = 0.5f;
		m_bigPieces[i].m_objs[0].m_scaleZ = 0.5f;

		m_bigPieces[i].m_objs[1].initMenuObject(camera);
		m_bigPieces[i].m_objs[1].allocateHeapHandle(numName, loadFlags, 1);
		m_bigPieces[i].m_objs[1].m_scaleX = 0.5f;
		m_bigPieces[i].m_objs[1].m_scaleY = 0.5f;
		m_bigPieces[i].m_objs[1].m_scaleZ = 0.5f;

		m_bigPieces[i].m_objs[2].initMenuObject(camera);
		m_bigPieces[i].m_objs[2].setHeapHandle(m_bigPieces[i].m_objs[0].getHeapId());
		m_bigPieces[i].m_objs[2].m_scaleX = 0.5f;
		m_bigPieces[i].m_objs[2].m_scaleY = 0.5f;
		m_bigPieces[i].m_objs[2].m_scaleZ = 0.5f;

		m_bigPieces[i].m_wrapX = 0.0f;
		m_bigPieces[i].m_padX = 0;
		m_bigPieces[i].m_wrapY = 0.0f;
		m_bigPieces[i].m_edgeX = 0.0f;
		m_bigPieces[i].m_padEdgeX = 0;
		m_bigPieces[i].m_edgeY = 0.0f;
	}

	for (int i = 0; i < 6; ++i) {
		sprintf(frameName, "m3d07%d_15pzl_piece%c.irm", i, i + 'A');
		m_extraFrames[i].initMenuObject(camera);
		m_extraFrames[i].allocateHeapHandle(frameName, loadFlags, 1);
		m_extraFrames[i].m_initialized = 1;
	}

	initBorderPieces(camera);

	m_effects[0].load("m3d400_icon_camera.irm", camera, loadFlags, 1, 0.5f);
	m_effects[0].setPosition(150.0f, 300.0f, 30.0f);
	m_effects[2].load("m3d401_icon_incam.irm", camera, loadFlags, 1, 0.5f);
	m_effects[2].setPosition(-150.0f, 300.0f, 30.0f);
	m_effects[1].load("m3d402_icon_outcam.irm", camera, loadFlags, 1, 0.5f);
	m_effects[1].setPosition(-150.0f, 300.0f, 30.0f);
	m_effects[3].load("m3d404_icon_8pzl.irm", camera, loadFlags, 1, 0.5f);
	m_effects[3].setPosition(150.0f, 300.0f, -90.0f);
	m_effects[4].load("m3d403_icon_15pzl.irm", camera, loadFlags, 1, 0.5f);
	m_effects[4].setPosition(150.0f, 300.0f, -30.0f);
	m_effects[5].load("m3d406_icon_7pzl.irm", camera, loadFlags, 1, 0.5f);
	m_effects[5].setPosition(-150.0f, 300.0f, -90.0f);
	m_effects[6].load("m3d405_icon_14pzl.irm", camera, loadFlags, 1, 0.5f);
	m_effects[6].setPosition(-150.0f, 300.0f, -30.0f);
	m_effects[7].load("m3d407_icon_up_arrow.irm", camera, loadFlags, 1, 0.5f);
	m_effects[7].setPosition(-150.0f, 300.0f, 30.0f);
	m_effects[8].load("m3d408_icon_exp.irm", camera, loadFlags, 1, 0.5f);
	m_effects[8].setPosition(210.0f, 300.0f, 30.0f);
	m_effects[9].load("m3d409_icon_back.irm", camera, loadFlags, 1, 0.5f);
	m_effects[9].setPosition(-210.0f, 300.0f, 30.0f);

	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(WpMenuDigitBank), false);
	m_digitBank = (mem != NULL) ? new (mem) WpMenuDigitBank() : NULL;
	wpMenuDigitBankLoad(m_digitBank, 0x61D8u);
	wpMenuDigitBankReset(m_digitBank);
}

/* 0x8100f442 */
void CSlidePuzzleBoard::release()
{
	for (int i = 0; i < 2; ++i) {
		sceGxmTextureSetData(m_pieceTex[i], m_pieceTexData[i]);
		g_charaTextureManager->release(reinterpret_cast<WpModelTexture *>(m_pieceTex[i]));
	}

	for (int i = 0; i < 9; ++i) {
		m_smallPieces[i].m_objs[0].cleanup();
		m_smallPieces[i].m_objs[1].cleanup();
		m_smallPieces[i].m_objs[2].cleanup();
	}
	for (int i = 0; i < 16; ++i) {
		m_bigPieces[i].m_objs[0].cleanup();
		m_bigPieces[i].m_objs[1].cleanup();
		m_bigPieces[i].m_objs[2].cleanup();
	}

	m_centerFrames[0].cleanup();
	m_centerFrames[2].cleanup();
	m_centerFrames[1].cleanup();
	m_centerFrames[3].cleanup();

	for (int i = 0; i < 6; ++i)
		m_extraFrames[i].cleanup();

	m_borderL.cleanup();
	m_borderR.cleanup();
	m_borderTop.cleanup();
	m_borderBottom.cleanup();

	m_effects[8].release();
	m_effects[0].release();
	m_effects[1].release();
	m_effects[2].release();
	m_effects[3].release();
	m_effects[4].release();
	m_effects[5].release();
	m_effects[6].release();
	m_effects[7].release();
	m_effects[9].release();

	m_digitBank->release();
	delete m_digitBank;
	m_digitBank = NULL;
}

static inline void slideFlipApplyEuler(CSlideFlipAnim *anim, CharaObject *obj, float angle)
{
	if (anim->m_axis == 0) {
		obj->m_useQuaternion = 0;
		obj->m_eulerX = angle;
		obj->m_eulerY = 0.0f;
		obj->m_eulerZ = 0.0f;
	} else if (anim->m_axis == 1) {
		obj->m_useQuaternion = 0;
		obj->m_eulerX = 0.0f;
		obj->m_eulerY = 0.0f;
		obj->m_eulerZ = angle;
	}
}

static inline float slideFlipComputeAngle(const CSlideFlipAnim *anim, const CharaObject *obj)
{
	float phase = ((obj->m_position.x - -210.0f) / 60.0f) +
		      ((obj->m_position.z - -150.0f) / 60.0f);
	return ((anim->m_elapsed - (anim->m_delayStep * phase)) / anim->m_duration) * 180.0f;
}

/* 0x8100f660 */
CSlideFlipAnim::CSlideFlipAnim(int axis, float duration, float delayStep)
	: m_axis(axis)
	, m_duration(duration)
	, m_delayStep(delayStep)
	, m_elapsed(0.0f)
	, m_done(0)
{
}

/* 0x8100f690 */
CSlideFlipAnim::~CSlideFlipAnim()
{
	for (std::vector<CharaObject *>::iterator it = m_ownedTargets.begin();
	     it != m_ownedTargets.end(); ++it) {
		CSlideFlipTarget *target = reinterpret_cast<CSlideFlipTarget *>(*it);
		target->onFinish();
		delete target;
	}
	m_ownedTargets.clear();
	m_groupA.clear();
	m_groupB.clear();
	m_groupC.clear();
	m_groupD.clear();
}

/* 0x8100f78e */
void CSlideFlipAnim::applyFlipD(CharaObject *obj)
{
	float angle = slideFlipComputeAngle(this, obj);
	if (angle < 0.0f || angle >= 180.0f)
		angle = 0.0f;
	else if (angle >= 90.0f && angle < 180.0f)
		angle = 180.0f - angle;
	slideFlipApplyEuler(this, obj, angle);
}

/* 0x8100f864 */
void CSlideFlipAnim::applyFlipB(CharaObject *obj)
{
	float angle = slideFlipComputeAngle(this, obj);
	float outAngle;
	if (angle > 90.0f) {
		outAngle = 0.0f;
		if (angle <= 180.0f)
			outAngle = angle + 180.0f;
	} else {
		outAngle = 270.0f;
	}
	slideFlipApplyEuler(this, obj, outAngle);
}

/* 0x8100f93c */
int CSlideFlipAnim::update(float dt)
{
	float endTime = m_duration + (m_delayStep * 12.0f);
	if (m_elapsed >= endTime) {
		m_elapsed = endTime;
		m_done = 1;
		return 1;
	}

	m_elapsed += dt;

	for (std::vector<CharaObject *>::iterator it = m_ownedTargets.begin();
	     it != m_ownedTargets.end(); ++it) {
		float angle = fminf(fmaxf(slideFlipComputeAngle(this, *it), 0.0f), 90.0f);
		slideFlipApplyEuler(this, *it, angle);
	}
	for (std::vector<CharaObject *>::iterator it = m_ownedTargets.begin();
	     it != m_ownedTargets.end(); ++it) {
		reinterpret_cast<CSlideFlipTarget *>(*it)->step(0.0f, 0);
	}

	for (std::vector<CharaObject *>::iterator it = m_groupA.begin();
	     it != m_groupA.end(); ++it) {
		float angle = fminf(fmaxf(slideFlipComputeAngle(this, *it), 0.0f), 90.0f);
		slideFlipApplyEuler(this, *it, angle);
	}
	for (std::vector<CharaObject *>::iterator it = m_groupA.begin();
	     it != m_groupA.end(); ++it) {
		reinterpret_cast<CSlideFlipTarget *>(*it)->step(0.0f, 0);
	}

	for (std::vector<CharaObject *>::iterator it = m_groupB.begin();
	     it != m_groupB.end(); ++it) {
		applyFlipB(*it);
	}

	for (std::vector<CharaObject *>::iterator it = m_groupC.begin();
	     it != m_groupC.end(); ++it) {
		float angle = fminf(fmaxf(slideFlipComputeAngle(this, *it), 0.0f), 90.0f);
		slideFlipApplyEuler(this, *it, angle);
	}

	for (std::vector<CharaObject *>::iterator it = m_groupD.begin();
	     it != m_groupD.end(); ++it) {
		applyFlipD(*it);
	}
	return 0;
}

/* 0x8100fc04 */
__attribute__((noinline)) void CSlideFlipAnim::addOwned(CSlideFlipTarget *target)
{
	m_ownedTargets.push_back(reinterpret_cast<CharaObject *>(target));
}

/* 0x8100fc4e */
__attribute__((noinline)) void CSlideFlipAnim::addGroupA(CharaObject *obj)
{
	if (obj->m_initialized != 0)
		m_groupA.push_back(obj);
}

/* 0x8100fca0 */
__attribute__((noinline)) void CSlideFlipAnim::addGroupB(CharaObject *obj)
{
	if (obj->m_initialized != 0) {
		m_groupB.push_back(obj);
		slideFlipApplyEuler(this, obj, 270.0f);
		reinterpret_cast<CSlideFlipTarget *>(obj)->step(0.0f, 0);
	}
}

/* 0x8100fd46 */
__attribute__((noinline)) void CSlideFlipAnim::addGroupC(CharaObject *obj)
{
	if (obj->m_initialized != 0) {
		m_groupC.push_back(obj);
		slideFlipApplyEuler(this, obj, 0.0f);
		reinterpret_cast<CSlideFlipTarget *>(obj)->step(0.0f, 0);
	}
}

/* 0x8100fde0 */
__attribute__((noinline)) void CSlideFlipAnim::addGroupD(CharaObject *obj)
{
	if (obj->m_initialized != 0) {
		m_groupD.push_back(obj);
		slideFlipApplyEuler(this, obj, 0.0f);
		reinterpret_cast<CSlideFlipTarget *>(obj)->step(0.0f, 0);
	}
}

/* 0x810107de */
CSlideStateClear::CSlideStateClear(CSlideSeq *seq)
	: m_seq(seq)
	, m_stage(seq->m_stage)
	, m_narrationState(0)
{
}

/* 0x810128d8 */
void CSlideStateClear::onEnter()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	board->m_effects[0].m_model.m_initialized = 0;
	board->m_effects[1].m_model.m_initialized = 0;
	board->m_effects[2].m_model.m_initialized = 0;
	board->m_effects[3].m_model.m_initialized = 1;

	for (std::vector<CSlideStateBase *>::iterator it = m_seq->m_history.begin();
	     it != m_seq->m_history.end(); ++it) {
		if (*it != NULL) {
			if (m_seq->m_flipAnim != NULL) {
				m_seq->m_flipAnim->addOwned(
					reinterpret_cast<CSlideFlipTarget *>(*it));
			} else {
				(*it)->onPause();
				delete *it;
			}
		}
	}
	m_seq->m_history.clear();

	m_seq->switchState(1);
	m_targets.clear();
	wpCharaSlidePopulateClearBoard(m_seq, &m_targets);

	if (m_seq->m_flipAnim != NULL) {
		m_seq->m_flipAnim->addGroupB(&board->m_effects[3].m_model);
		m_seq->m_flipAnim->addGroupB(&board->m_effects[4].m_model);
		m_seq->m_flipAnim->addGroupB(&board->m_effects[5].m_model);
		m_seq->m_flipAnim->addGroupB(&board->m_effects[6].m_model);
		m_seq->m_flipAnim->addGroupB(&board->m_effects[7].m_model);
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			m_seq->m_flipAnim->addGroupB(reinterpret_cast<CharaObject *>(*it));
		}
	}
}

/* 0x81012a40 */
void CSlideStateClear::onPause()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	wpCharaStopNarration();
	if (m_seq->m_flipAnim != NULL) {
		m_seq->m_flipAnim->addGroupA(&board->m_effects[3].m_model);
		m_seq->m_flipAnim->addGroupA(&board->m_effects[4].m_model);
		m_seq->m_flipAnim->addGroupA(&board->m_effects[5].m_model);
		m_seq->m_flipAnim->addGroupA(&board->m_effects[6].m_model);
		m_seq->m_flipAnim->addGroupA(&board->m_effects[7].m_model);
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			m_seq->m_flipAnim->addOwned(*it);
		}
	} else {
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			(*it)->onFinish();
			delete *it;
		}
	}
	m_targets.clear();
}

/* 0x81012b28 */
void CSlideStateClear::render()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	wpCharaRenderIfReady(&board->m_effects[3]);
	wpCharaRenderIfReady(&board->m_effects[4]);
	wpCharaRenderIfReady(&board->m_effects[5]);
	wpCharaRenderIfReady(&board->m_effects[6]);
	wpCharaRenderIfReady(&board->m_effects[7]);
	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		wpCharaQueueObj(*it, 0, 0);
	}
}

/* 0x81012b90 */
int CSlideStateClear::update()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	wpCharaSlideUpdateEffect(&board->m_effects[3]);
	wpCharaSlideUpdateEffect(&board->m_effects[4]);
	wpCharaSlideUpdateEffect(&board->m_effects[5]);
	wpCharaSlideUpdateEffect(&board->m_effects[6]);
	wpCharaSlideUpdateEffect(&board->m_effects[7]);

	if (m_seq->m_flipAnim == NULL && wpCharaSndSysIsCurrentPlaying() == 0) {
		if (board->m_effects[3].m_activeFlag != 0) {
			m_seq->m_flagA = 3;
			m_seq->m_state = 0;
			m_seq->m_initA = 2;
			g_charaSndSysStorage.playByName("15P_ICON_TAP2", 1);
		} else if (board->m_effects[4].m_activeFlag != 0) {
			m_seq->m_flagA = 3;
			m_seq->m_state = 1;
			m_seq->m_initA = 2;
			g_charaSndSysStorage.playByName("15P_ICON_TAP2", 1);
		} else if (board->m_effects[5].m_activeFlag != 0) {
			m_seq->m_flagA = 3;
			m_seq->m_state = 2;
			m_seq->m_initA = 2;
			g_charaSndSysStorage.playByName("15P_ICON_TAP2", 1);
		} else if (board->m_effects[6].m_activeFlag != 0) {
			m_seq->m_flagA = 3;
			m_seq->m_state = 3;
			m_seq->m_initA = 2;
			g_charaSndSysStorage.playByName("15P_ICON_TAP2", 1);
		} else if (board->m_effects[7].m_activeFlag != 0) {
			m_seq->m_flagA = 1;
			g_charaSndSysStorage.playByName("15P_ICON_TAP1", 1);
		}
	}

	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		(*it)->step(0.0f, 0);
	}
	return 0;
}

/* 0x81012d92 */
void CSlideStateClear::updateTimer()
{
	if (m_narrationState == 0) {
		if (m_seq->m_flagC == 4) {
			wpCharaPlayNarrationForce(18);
			m_narrationState = 1;
		}
	} else if (m_narrationState == 1) {
		if (m_seq->m_flagC == 4) {
			if (wpCharaSndSysIsCurrentPlaying() == 0)
				m_narrationState = 2;
		} else {
			wpCharaStopNarration();
			m_narrationState = 0;
		}
	}
}

/* 0x810107fe */
CSlideStateTitle::CSlideStateTitle(CSlideSeq *seq, bool isAlt)
	: m_seq(seq)
	, m_stage(seq->m_stage)
	, m_camModePtr(reinterpret_cast<int *>(&seq->m_state) - 1)
	, m_savedDifficulty(static_cast<int>(seq->m_state))
	, m_stateFlag(0)
	, m_effectPhoto(&reinterpret_cast<CSlidePuzzleBoard *>(seq->m_stage)->m_effects[0])
	, m_effectOutCam(&reinterpret_cast<CSlidePuzzleBoard *>(seq->m_stage)->m_effects[1])
	, m_effectInCam(&reinterpret_cast<CSlidePuzzleBoard *>(seq->m_stage)->m_effects[2])
	, m_step(isAlt ? 0 : 3)
	, m_stepTimer(0.0f)
	, m_narrationState(0)
	, m_isAlt(isAlt)
{
}

/* 0x810120a8 */
void CSlideStateTitle::onEnter()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	board->m_effects[0].m_model.m_initialized = 0;
	board->m_effects[1].m_model.m_initialized = 0;
	board->m_effects[2].m_model.m_initialized = 0;
	board->m_effects[3].m_model.m_initialized = 1;

	m_targets.clear();
	wpCharaSlidePopulateClearBoard(m_seq, &m_targets);

	for (std::vector<CSlideStateBase *>::iterator it = m_seq->m_history.begin();
	     it != m_seq->m_history.end(); ++it) {
		if (*it != NULL) {
			if (m_seq->m_flipAnim != NULL) {
				m_seq->m_flipAnim->addOwned(
					reinterpret_cast<CSlideFlipTarget *>(*it));
			} else {
				(*it)->onPause();
				delete *it;
			}
		}
	}
	m_seq->m_history.clear();

	m_seq->switchState(0);
	m_effectPhoto->m_model.m_initialized = (m_step == 3) ? 1 : 0;
	m_effectInCam->m_model.m_initialized = (*m_camModePtr == 0) ? 1 : 0;
	m_effectOutCam->m_model.m_initialized = (*m_camModePtr == 1) ? 1 : 0;
	m_narrationState = 0;

	if (m_seq->m_flipAnim != NULL) {
		m_seq->m_flipAnim->addGroupB(&m_effectInCam->m_model);
		m_seq->m_flipAnim->addGroupB(&m_effectOutCam->m_model);
		m_seq->m_flipAnim->addGroupB(&m_effectPhoto->m_model);
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			m_seq->m_flipAnim->addGroupB(reinterpret_cast<CharaObject *>(*it));
		}
	}

	int threadArgs[2];
	threadArgs[0] = static_cast<int>(reinterpret_cast<uintptr_t>(board->m_pieceTexData[0]));
	threadArgs[1] = static_cast<int>(reinterpret_cast<uintptr_t>(board->m_pieceTexData[1]));
	sceScreenShotDisable();
	g_slideCameraThreadQuit = 0;
	int thid = sceKernelCreateThread("photopazzle_camera_thread",
					 reinterpret_cast<void *>(wpCharaSlideCameraThread),
					 0x10000100, 0x40000u, 0, 0, NULL);
	g_slideCameraThreadId = thid;
	if (thid < 0) {
		printf("start_camera_thread(): sceKernelCreateThread() failed: %08x\n", thid);
		return;
	}
	int err = sceKernelStartThread(thid, sizeof(threadArgs), threadArgs);
	if (err < 0) {
		printf("start_camera_thread(): sceKernelStartThread() failed: %08x\n", err);
		sceKernelDeleteThread(g_slideCameraThreadId);
		g_slideCameraThreadId = -1;
	}
}

/* 0x810122ea */
void CSlideStateTitle::onPause()
{
	if (g_slideCameraThreadId >= 0) {
		int stat = 0;
		unsigned int timeout = 1000000u;
		g_slideCameraThreadQuit = 1;
		sceKernelWaitThreadEnd(g_slideCameraThreadId, &stat, &timeout);
		sceKernelDeleteThread(g_slideCameraThreadId);
		g_slideCameraThreadId = -1;
		sceScreenShotEnable();
	}
	wpCharaStopNarration();
	if (m_seq->m_flipAnim != NULL) {
		m_seq->m_flipAnim->addGroupA(&m_effectInCam->m_model);
		m_seq->m_flipAnim->addGroupA(&m_effectOutCam->m_model);
		m_seq->m_flipAnim->addGroupA(&m_effectPhoto->m_model);
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			m_seq->m_flipAnim->addOwned(*it);
		}
	} else {
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			(*it)->onFinish();
			delete *it;
		}
	}
	m_targets.clear();
}

/* 0x81012406 */
void CSlideStateTitle::render()
{
	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		wpCharaQueueObj(*it, 0, 0);
	}
	wpCharaRenderIfReady(m_effectPhoto);
	wpCharaRenderIfReady(m_effectInCam);
	wpCharaRenderIfReady(m_effectOutCam);
}

/* 0x81012444 */
void CSlideStateTitle::setCameraMode(int mode)
{
	if (*m_camModePtr == mode)
		return;
	*m_camModePtr = mode;
	g_slideCameraMode = mode;
	g_charaSndSysStorage.playByName("15P_ICON_TAP2", 1);

	if (m_seq->m_flipAnim != NULL)
		delete m_seq->m_flipAnim;
	m_seq->m_flipAnim = new CSlideFlipAnim(1, 0.5f, 0.0f);
	if (m_seq->m_flipAnim == NULL)
		return;

	m_effectInCam->m_model.m_initialized = 1;
	m_effectOutCam->m_model.m_initialized = 1;
	if (mode == 0) {
		m_seq->m_flipAnim->addGroupB(&m_effectInCam->m_model);
		m_seq->m_flipAnim->addGroupC(&m_effectOutCam->m_model);
	} else if (mode == 1) {
		m_seq->m_flipAnim->addGroupB(&m_effectOutCam->m_model);
		m_seq->m_flipAnim->addGroupC(&m_effectInCam->m_model);
	}
	if (m_seq->m_history.size() > 25 && m_seq->m_history[25] != NULL) {
		m_seq->m_flipAnim->addGroupD(
			reinterpret_cast<CharaObject *>(m_seq->m_history[25]));
	}
}

/* 0x81012572 */
int CSlideStateTitle::update()
{
	wpCharaSlideUpdateEffect(m_effectPhoto);
	wpCharaSlideUpdateEffect(m_effectInCam);
	wpCharaSlideUpdateEffect(m_effectOutCam);
	m_stepTimer += 1.0f / 60.0f;

	switch (m_step) {
	case 0:
		if (m_seq->m_flipAnim == NULL && m_stepTimer > 2.0f) {
			m_step = 1;
			m_stepTimer = 0.0f;
			setCameraMode((*m_camModePtr == 0) ? 1 : 0);
		}
		break;
	case 1:
		if (m_seq->m_flipAnim == NULL && m_stepTimer > 2.0f) {
			m_step = 2;
			m_stepTimer = 0.0f;
			setCameraMode((*m_camModePtr == 0) ? 1 : 0);
		}
		break;
	case 2:
		if (m_seq->m_flipAnim == NULL && m_stepTimer > 2.0f) {
			m_seq->m_flipAnim = new CSlideFlipAnim(1, 0.5f, 0.0f);
			if (m_seq->m_flipAnim != NULL) {
				m_effectPhoto->m_model.m_initialized = 1;
				m_seq->m_flipAnim->addGroupB(&m_effectPhoto->m_model);
				if (m_seq->m_history.size() > 30 && m_seq->m_history[30] != NULL) {
					m_seq->m_flipAnim->addGroupD(
						reinterpret_cast<CharaObject *>(
							m_seq->m_history[30]));
				}
			}
			g_charaSndSysStorage.playByName("15P_ICON_TAP2", 1);
			m_stepTimer = 0.0f;
			m_step = 3;
		}
		break;
	case 3: {
		const CharaCtrlSample *ctrl =
			reinterpret_cast<const CharaCtrlSample *>(g_charaCtrlSampleStorage);
		if (!ctrl->isHeld(0x10000u) &&
		    (m_effectPhoto->m_activeFlag != 0 || ctrl->isTriggered(0x200u)) &&
		    m_seq->m_flipAnim == NULL) {
			wpCharaStopNarration();
			sceShutterSoundPlay(0);
			m_stepTimer = 0.0f;
			m_step = 4;
			g_slideSavedTick = g_slideFrameTick;
			m_effectPhoto->m_model.m_initialized = 0;
			m_effectInCam->m_model.m_initialized = 0;
			m_effectOutCam->m_model.m_initialized = 0;
		} else if (*m_camModePtr != 0) {
			if (m_effectOutCam->m_activeFlag != 0 && m_seq->m_flipAnim == NULL)
				setCameraMode(0);
		} else if (m_effectInCam->m_activeFlag != 0 && m_seq->m_flipAnim == NULL) {
			setCameraMode(1);
		}
		break;
	}
	case 4:
		if (m_stepTimer > 2.0f)
			m_seq->m_flagA = 2;
		break;
	default:
		break;
	}

	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		(*it)->step(0.0f, 0);
	}
	return 0;
}

/* 0x81012854 */
void CSlideStateTitle::updateTimer()
{
	if (m_step != 4)
		g_slideSavedTick = g_slideFrameTick;

	if (m_narrationState == 0) {
		if (static_cast<int>(m_seq->m_flagC) >= 0 && m_step == 3) {
			wpCharaPlayNarrationForce(17);
			m_narrationState = 1;
		}
	} else if (m_narrationState == 1) {
		if (static_cast<int>(m_seq->m_flagC) >= 0) {
			if (wpCharaSndSysIsCurrentPlaying() == 0)
				m_narrationState = 2;
		} else {
			wpCharaStopNarration();
			m_narrationState = 0;
		}
	}
}
