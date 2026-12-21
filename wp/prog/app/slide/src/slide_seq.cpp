#include <camera.h>
#include "slide_seq.h"

#include <math.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <vectormath/cpp/vectormath_aos.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "menu.h"
#include "render_queue.h"
#include "sh_heap.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"
#include "touch_sys.h"

extern TouchSys g_touchSys;
extern SndSys g_charaSndSysStorage;
extern unsigned char g_charaDisplayStorage[];
unsigned char g_charaRenderContext[0x100];
unsigned char g_hintAppState[0x2000];
unsigned char g_charaBgmState[0x100];
unsigned char g_trophyDialogState[0x400];
struct CSlideGlobalFlags {
	unsigned char m_flagA;
	unsigned char m_pad[0x2A3];
	unsigned char m_flagB;
};
CSlideGlobalFlags g_slideFlags;
#define g_slideFlagA g_slideFlags.m_flagA
#define g_slideFlagB g_slideFlags.m_flagB
unsigned char g_slidePlayActive;
int g_slideStateCounter;

extern "C" int sceScreenShotEnable(void);
extern "C" int sceScreenShotDisable(void);
extern "C" int sceShutterSoundPlay(unsigned int type);

struct CharaCtrlSample {
	unsigned int isHeld(unsigned int mask) const;
	unsigned int isTriggered(unsigned int mask) const;
};

int wpCharaSlideCameraThread(unsigned int arglen, void *argp);
int g_slideCameraThreadId = -1;
int g_slideCameraThreadQuit = 0;
int g_slideCameraMode = 0;
int g_slideFrameTick = 0;
int g_slideSavedTick = 0;
extern CharaCtrlSample g_charaCtrlSample;

extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern int wpCharaTopMenuBgmStart(void *state);
extern int wpCharaTopMenuBgmStop(void *state, float fade);
extern void wpCharaInitModelDefs(WpModelDefineList *list);
extern void wpCharaDestroySlideStage(void *stage);
extern "C" void *_ZN15WpQuadDrawStateD1Ev(void *quad);
extern "C" void _ZN15WpQuadDrawState6renderEP12GxmCmdBuffer(void *quad, GxmCmdBuffer *cmd);
extern void wpCharaApplyCameraLighting(WpCamera *camera, GxmCmdBuffer *cmd, int mode);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaManagerFlushQueue(unsigned char *manager, GxmCmdBuffer *cmd, unsigned char flag);
extern int wpCharaStopNarration(float fade = 0.0f);
extern int wpCharaPlayNarrationForce(int id);
extern int wpCharaSndSysIsCurrentPlaying(void);
struct CharaRenderSlot;
extern void wpCharaRenderIfReady(CharaRenderSlot *slot);
__attribute__((noinline)) void wpCharaSlidePopulateClearBoard(
	CSlideSeq *seq, std::vector<CSlideFlipTarget *> *targets);
extern void wpCharaInitAppObjectCSubB(void *sub);
extern unsigned int *wpCharaInitAppObjectSubFields(unsigned int *mem, unsigned int seq);
extern void wpTouchPanelToWorldXZ(float *out, const SceTouchPanelInfo *panel,
				  const WpCamera *camera, short x, short y);
extern void *wpTrophyDialogStateInit(void *state);
extern "C" int wpCharaTrophyRequest(CharaTrophyRequestState *state, int trophyId);
class RenderSystem;
struct WpQuadDrawState;
extern WpQuadDrawState *wpCharaCreateQuadDrawState(RenderSystem *renderSys, void *target, int kind);

static inline void wpCharaQueueObj(void *obj, int a, int b)
{
	reinterpret_cast<CharaObject *>(obj)->queueWithLight(reinterpret_cast<void *>(a), b);
}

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

/* 0x81011e12 */
__attribute__((noinline)) void wpCharaSlidePopulateClearBoard(
	CSlideSeq *seq, std::vector<CSlideFlipTarget *> *targets)
{
	targets->reserve(16);
	CSlidePuzzleBoard *board = &seq->m_stage;
	for (int row = 0; row < 4; ++row) {
		for (int col = 0; col < 4; ++col) {
			CharaObject *src = &board->m_bigPieces[row * 4 + col].m_objs[0];
			CharaObject *obj = new CharaObject();
			obj->initMenuObject(&seq->m_camera);
			obj->setHeapHandle(src->getHeapId());
			obj->m_position.x = static_cast<float>(col) * 60.0f - 90.0f;
			obj->m_position.y = 0.0f;
			obj->m_position.z = static_cast<float>(row) * 60.0f - 90.0f;
			obj->m_scaleX = 0.5f;
			obj->m_scaleY = 0.5f;
			obj->m_scaleZ = 0.5f;
			obj->m_initialized = 1;
			targets->push_back(reinterpret_cast<CSlideFlipTarget *>(obj));
		}
	}
}

/* 0x8101606c */
__attribute__((noinline)) CSlideEffect::CSlideEffect()
	: m_camera(NULL)
	, m_camPad(0)
	, m_loaded(0)
	, m_enabled(0)
	, m_rectX(0.0f)
	, m_rectY(0.0f)
	, m_rectW(0.0f)
	, m_rectH(0.0f)
	, m_activeFlag(0)
{
}

/* 0x810161d2 */
CSlideEffect::~CSlideEffect()
{
	m_model.cleanup();
	m_map.clear();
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
	, m_flipAnim(NULL)
	, m_flagA(0)
	, m_flagB(0)
	, m_flagC(0)
	, m_flagD(0)
	, m_flagE(0)
	, m_flagF(0)
	, m_quadDraw(NULL)
{
}

CSlideSeq::~CSlideSeq()
{
	if (m_subState != NULL) {
		m_subState->onPause();
		delete m_subState;
		m_subState = NULL;
	}
	if (m_flipAnim != NULL)
		delete m_flipAnim;
	m_flipAnim = NULL;
	if (m_quadDraw != NULL)
		operator delete(_ZN15WpQuadDrawStateD1Ev(m_quadDraw));
	m_quadDraw = NULL;
}

__attribute__((noinline)) CSlidePuzzleBoard::CSlidePuzzleBoard()
{
}

static inline void
wpSlideVectorResize48(std::vector<CSlideStateBase *> &history)
{
	history.resize(48, NULL);
}

void CSlideSeq::switchState(int mode)
{
	wpSlideVectorResize48(m_history);
	for (unsigned int row = 0; row < 6; row++) {
		for (unsigned int col = 0; col < 8; col++) {
			int kind = wpSlideGetTileKind(row, col, mode);
			CharaObject *piece = NULL;
			if (kind >= 0) {
				piece = new CharaObject();
				if (piece != NULL) {
					piece->initMenuObject(&m_camera);
					CharaObject *src = &m_stage.m_extraFrames[kind];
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
				m_flipAnim->addGroupB(reinterpret_cast<CharaObject *>(m_history[i]));
		}
	}
}

void CSlideSeq::onEnter()
{
	unsigned int bufH;
	unsigned int bufW;
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->getBuffers(&bufW, &bufH);
	m_camera.setup(16.0f, 9.0f, static_cast<float>(bufW), static_cast<float>(bufH), 0.1f, 1.0f);
	m_camera.setOrthographic(2.0f, 0.1f, 2048.0f);
	m_camera.lookAt(0.0f, 400.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

	g_slideFlagA = 1;
	g_slideFlagB = 1;
	m_subState = NULL;
	m_flagA = 1;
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
	m_stage.load(&m_camera);
	wpCharaInitModelDefs(&m_modelDefs);
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->loadGroup(2);
	wpCharaSetBasePathStorages("sound/", "");
	g_charaSndSysStorage.loadResource("WP_15P_SE.sxd", 1);
	wpCharaReloadSoundBank(reinterpret_cast<int *>(g_charaBgmState), "BGM_InGame1.sxd");
}

void CSlideSeq::onPause()
{
	if (m_subState != NULL) {
		m_subState->onPause();
		delete m_subState;
		m_subState = NULL;
	}
	if (m_flipAnim != NULL)
		delete m_flipAnim;
	m_flipAnim = NULL;
	if (m_quadDraw != NULL)
		operator delete(_ZN15WpQuadDrawStateD1Ev(m_quadDraw));
	m_quadDraw = NULL;
	for (std::vector<CSlideStateBase *>::iterator it = m_history.begin();
	     it != m_history.end(); ++it) {
		if (*it != NULL) {
			(*it)->onPause();
			delete *it;
		}
	}
	m_history.clear();
	m_stage.release();
	wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
	g_charaSndSysStorage.releaseResource(1);
	wpCharaTopMenuBgmStop(g_charaBgmState, 3.0f);
	wpCharaReleaseResourceDir("photopazzle");
	sceScreenShotEnable();
}

WpAppSceneBase *CSlideSeq::update()
{
	if (m_subState != NULL)
		m_subState->update();
	if (m_flagA == 7) {
		void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
		if (mem != NULL)
			return new (mem) CTopMenu2Seq();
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
		_ZN15WpQuadDrawState6renderEP12GxmCmdBuffer(m_quadDraw, cmd);

	m_renderSys.uploadPosePalettes(cmd);
	cmd->emit(20, 0);
	cmd->emit(26, 0);
	cmd->emit(16, 0x00400000u);
	wpCharaApplyCameraLighting(&m_camera, cmd, 0);

	Matrix4 viewMat = Matrix4::lookAt(Point3(0.0f, 400.0f, 0.0f), Point3(0.0f, 0.0f, 0.0f),
					  Vector3(0.0f, 0.0f, -1.0f));
	WpMat4 view;
	wpMat4Identity(&view);
	memcpy(&view, &viewMat, 0x40u);
	m_camera.setViewMatrix(&view);
	m_camera.pushMatrix();
	m_camera.setOrthographic(1.0f, 0.1f, 2048.0f);
	wpCharaManagerBeginScene(reinterpret_cast<unsigned char *>(&g_charaHeapManager), cmd, &m_camera);

	if (m_subState != NULL) {
		wpCharaQueueObj(&m_stage.m_centerFrames[0], 0, 0);
		wpCharaQueueObj(&m_stage.m_centerFrames[2], 0, 0);
		wpCharaQueueObj(&m_stage.m_centerFrames[1], 0, 0);
		for (size_t i = 0; i < m_history.size(); i++) {
			if (m_history[i] != NULL)
				wpCharaQueueObj(m_history[i], 0, 0);
		}
	}

	m_camera.popMatrix();
	unsigned char *manager = reinterpret_cast<unsigned char *>(&g_charaHeapManager);
	wpCharaManagerFlushQueue(manager, cmd, 0);
	wpCharaManagerSubmitData(manager);

	if (m_subState != NULL)
		m_subState->render();

	wpCharaManagerFlushQueue(manager, cmd, 0);
	wpCharaManagerSubmitData(manager);
	m_renderSys.renderGauges(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
	display->endScene(0);

	display->beginScene(NULL, NULL, 1);
	if (m_subState != NULL)
		m_subState->drawTimer(cmd);
	display->endScene(0);

	display->beginScene(NULL, NULL, 1);
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->render(cmd);
	display->endScene(1);
	wpCharaManagerSubmitData(manager);
	return 0;
}

WpAppSceneBase *wpCreateSlideSeq(int arg)
{
	(void)arg;
	return new CSlideSeq();
}

extern "C" void *sceGxmTextureGetData(const SceGxmTexture *texture);
extern "C" int sceGxmTextureSetData(SceGxmTexture *texture, const void *data);

extern SceGxmTexture *wpCharaCreateRenderTexture(WpModelTextureManager *mgr, const char *name,
						 unsigned int format, unsigned int width,
						 unsigned int height);
extern void wpMenuDigitBankLoad(WpMenuDigitBank *bank);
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
	m_rectX = x - (m_rectW * 0.5f);
	m_rectY = z - (m_rectH * 0.5f);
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

/* 0x810162f4 */
void CSlideEffect::update()
{
	m_activeFlag = 0;
	if (!m_enabled) {
		m_map.clear();
		return;
	}
	TouchPanel *panel = g_touchSys.getPanel(0);
	TouchSlot *slots;
	unsigned int count;
	int hasTouch = panel->getCurrentTouches(&slots, &count);
	std::map<int, bool> nextMap;
	if (hasTouch != 0) {
		for (unsigned int i = 0; i < count; ++i) {
			int id = slots[i].m_id;
			if (id == -1)
				continue;
			std::map<int, bool>::iterator prev = m_map.find(id);
			bool hit = false;
			if (prev == m_map.end() || prev->second) {
				WpVec4 worldPos;
				wpVec4Init(&worldPos);
				wpTouchPanelToWorldXZ(&worldPos.x, &panel->getPanelInfo(),
						      m_camera, slots[i].m_x, slots[i].m_y);
				if (worldPos.x >= m_rectX && worldPos.x <= m_rectX + m_rectW &&
				    worldPos.z >= m_rectY && worldPos.z <= m_rectY + m_rectH)
					hit = true;
			}
			nextMap[id] = hit;
		}
	}
	for (std::map<int, bool>::iterator it = m_map.begin(); it != m_map.end(); ++it) {
		if (it->second && nextMap.find(it->first) == nextMap.end())
			m_activeFlag = 1;
	}
	m_model.update(0.0f);
	m_map.swap(nextMap);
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
	wpMenuDigitBankLoad(m_digitBank);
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
	switch (anim->m_axis) {
	case 0:
		obj->m_eulerX = angle;
		obj->m_useQuaternion = 0;
		obj->m_eulerY = 0.0f;
		obj->m_eulerZ = 0.0f;
		break;
	case 1:
		obj->m_eulerZ = angle;
		obj->m_useQuaternion = 0;
		obj->m_eulerX = 0.0f;
		obj->m_eulerY = 0.0f;
		break;
	default:
		break;
	}
}

static inline float slideFlipComputeAngle(const CSlideFlipAnim *anim, const CharaObject *obj)
{
	float phase = ((obj->m_position.x - -210.0f) / 60.0f) +
		      ((obj->m_position.z - -150.0f) / 60.0f);
	return ((anim->m_elapsed - (anim->m_delayStep * phase)) / anim->m_duration) * 180.0f;
}

/* 0x8100f660 */
__attribute__((noinline))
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
	for (std::vector<CSlideFlipTarget *>::iterator it = m_ownedTargets.begin();
	     it != m_ownedTargets.end(); ++it) {
		(*it)->onFinish();
		delete *it;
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

	for (std::vector<CSlideFlipTarget *>::iterator it = m_ownedTargets.begin();
	     it != m_ownedTargets.end(); ++it) {
		CharaObject *obj = reinterpret_cast<CharaObject *>(*it);
		float angle = fminf(fmaxf(slideFlipComputeAngle(this, obj), 0.0f), 90.0f);
		slideFlipApplyEuler(this, obj, angle);
	}
	for (std::vector<CSlideFlipTarget *>::iterator it = m_ownedTargets.begin();
	     it != m_ownedTargets.end(); ++it) {
		(*it)->step(0.0f);
	}

	for (std::vector<CSlideFlipTarget *>::iterator it = m_groupA.begin();
	     it != m_groupA.end(); ++it) {
		CharaObject *obj = reinterpret_cast<CharaObject *>(*it);
		float angle = fminf(fmaxf(slideFlipComputeAngle(this, obj), 0.0f), 90.0f);
		slideFlipApplyEuler(this, obj, angle);
	}
	for (std::vector<CSlideFlipTarget *>::iterator it = m_groupA.begin();
	     it != m_groupA.end(); ++it) {
		(*it)->step(0.0f);
	}

	for (std::vector<CSlideFlipTarget *>::iterator it = m_groupB.begin();
	     it != m_groupB.end(); ++it) {
		applyFlipB(reinterpret_cast<CharaObject *>(*it));
	}

	for (std::vector<CSlideFlipTarget *>::iterator it = m_groupC.begin();
	     it != m_groupC.end(); ++it) {
		CharaObject *obj = reinterpret_cast<CharaObject *>(*it);
		float angle = fminf(fmaxf(slideFlipComputeAngle(this, obj), 0.0f), 90.0f);
		slideFlipApplyEuler(this, obj, angle);
	}

	for (std::vector<CSlideFlipTarget *>::iterator it = m_groupD.begin();
	     it != m_groupD.end(); ++it) {
		applyFlipD(reinterpret_cast<CharaObject *>(*it));
	}
	return 0;
}

/* 0x8100fc04 */
__attribute__((noinline)) void CSlideFlipAnim::addOwned(CSlideFlipTarget *target)
{
	m_ownedTargets.push_back(target);
}

/* 0x8100fc4e */
__attribute__((noinline)) void CSlideFlipAnim::addGroupA(CharaObject *obj)
{
	if (obj->m_initialized != 0)
		m_groupA.push_back(reinterpret_cast<CSlideFlipTarget *>(obj));
}

/* 0x8100fca0 */
__attribute__((noinline)) void CSlideFlipAnim::addGroupB(CharaObject *obj)
{
	if (obj->m_initialized != 0) {
		m_groupB.push_back(reinterpret_cast<CSlideFlipTarget *>(obj));
		slideFlipApplyEuler(this, obj, 270.0f);
		reinterpret_cast<CSlideFlipTarget *>(obj)->step(0.0f);
	}
}

/* 0x8100fd46 */
__attribute__((noinline)) void CSlideFlipAnim::addGroupC(CharaObject *obj)
{
	if (obj->m_initialized != 0) {
		m_groupC.push_back(reinterpret_cast<CSlideFlipTarget *>(obj));
		slideFlipApplyEuler(this, obj, 0.0f);
		reinterpret_cast<CSlideFlipTarget *>(obj)->step(0.0f);
	}
}

/* 0x8100fde0 */
__attribute__((noinline)) void CSlideFlipAnim::addGroupD(CharaObject *obj)
{
	if (obj->m_initialized != 0) {
		m_groupD.push_back(reinterpret_cast<CSlideFlipTarget *>(obj));
		slideFlipApplyEuler(this, obj, 0.0f);
		reinterpret_cast<CSlideFlipTarget *>(obj)->step(0.0f);
	}
}

/* 0x810107de */
CSlideStateClear::CSlideStateClear(CSlideSeq *seq)
	: m_seq(seq)
	, m_stage(reinterpret_cast<uint8_t *>(&seq->m_stage))
	, m_narrationState(0)
{
}

/* 0x810128d8 */
void CSlideStateClear::onEnter()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	board->m_centerFrames[0].m_initialized = 0;
	board->m_centerFrames[1].m_initialized = 0;
	board->m_centerFrames[2].m_initialized = 0;
	board->m_centerFrames[3].m_initialized = 1;

	CSlideSeq *seq = m_seq;
	for (std::vector<CSlideStateBase *>::iterator it = seq->m_history.begin();
	     it != seq->m_history.end(); ++it) {
		if (*it != NULL) {
			if (seq->m_flipAnim != NULL) {
				seq->m_flipAnim->addOwned(
					reinterpret_cast<CSlideFlipTarget *>(*it));
			} else {
				(*it)->onPause();
				delete *it;
			}
		}
	}
	seq->m_history.clear();

	m_seq->switchState(1);
	m_targets.clear();
	wpCharaSlidePopulateClearBoard(m_seq, &m_targets);

	if (m_seq->m_flipAnim != NULL) {
		m_seq->m_flipAnim->addGroupB(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[3].m_model);
		m_seq->m_flipAnim->addGroupB(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[4].m_model);
		m_seq->m_flipAnim->addGroupB(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[5].m_model);
		m_seq->m_flipAnim->addGroupB(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[6].m_model);
		m_seq->m_flipAnim->addGroupB(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[7].m_model);
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			m_seq->m_flipAnim->addGroupB(reinterpret_cast<CharaObject *>(*it));
		}
	}
}

/* 0x81012a40 */
void CSlideStateClear::onPause()
{
	wpCharaStopNarration(0.0f);
	if (m_seq->m_flipAnim != NULL) {
		m_seq->m_flipAnim->addGroupA(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[3].m_model);
		m_seq->m_flipAnim->addGroupA(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[4].m_model);
		m_seq->m_flipAnim->addGroupA(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[5].m_model);
		m_seq->m_flipAnim->addGroupA(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[6].m_model);
		m_seq->m_flipAnim->addGroupA(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[7].m_model);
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
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(
		&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[3]));
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(
		&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[4]));
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(
		&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[5]));
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(
		&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[6]));
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(
		&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[7]));
	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		wpCharaQueueObj(*it, 0, 0);
	}
}

/* 0x81012b90 */
void CSlideStateClear::update()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	board->m_effects[3].update();
	board->m_effects[4].update();
	board->m_effects[5].update();
	board->m_effects[6].update();
	board->m_effects[7].update();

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
		(*it)->step(0.0f);
	}
}

/* 0x81012d92 */
void CSlideStateClear::updateTimer()
{
	int flag = static_cast<int>(m_seq->m_flagC);
	int blocked = (flag != 4) ? 1 : 0;
	if (m_narrationState == 0) {
		if (blocked == 0) {
			wpCharaPlayNarrationForce(18);
			m_narrationState = 1;
		}
	} else if (m_narrationState == 1) {
		if (blocked == 0) {
			if (wpCharaSndSysIsCurrentPlaying() == 0)
				m_narrationState = 2;
		} else {
			wpCharaStopNarration(0.5f);
			m_narrationState = 0;
		}
	}
}

/* 0x810107fe */
CSlideStateTitle::CSlideStateTitle(CSlideSeq *seq, bool isAlt)
	: m_seq(seq)
	, m_stage(reinterpret_cast<uint8_t *>(&seq->m_stage))
	, m_camModePtr(reinterpret_cast<int *>(&seq->m_state))
	, m_savedDifficulty(static_cast<int>(*reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(&seq->m_stage) + 0x461DC)))
	, m_stateFlag(0)
	, m_effectPhoto(&seq->m_stage.m_effects[0])
	, m_effectOutCam(&seq->m_stage.m_effects[1])
	, m_effectInCam(&seq->m_stage.m_effects[2])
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
	board->m_centerFrames[0].m_initialized = 0;
	board->m_centerFrames[1].m_initialized = 0;
	board->m_centerFrames[2].m_initialized = 0;
	board->m_centerFrames[3].m_initialized = 1;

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
					 reinterpret_cast<SceKernelThreadEntry>(
						 wpCharaSlideCameraThread),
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
		int stat;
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
		m_targets.clear();
	} else {
		for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
		     it != m_targets.end(); ++it) {
			(*it)->onFinish();
			delete *it;
		}
		m_targets.clear();
	}
}

/* 0x81012406 */
void CSlideStateTitle::render()
{
	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		wpCharaQueueObj(*it, 0, 0);
	}
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(m_effectPhoto));
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(m_effectInCam));
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(m_effectOutCam));
}

/* 0x81012444 */
void CSlideStateTitle::setCameraMode(int mode)
{
	if (*m_camModePtr == mode)
		return;
	*m_camModePtr = mode;
	g_slideCameraMode = mode;
	g_charaSndSysStorage.playByName("15P_ICON_TAP2", 1);

	m_seq->resetFlipAnim(1, 0.5f, 0.0f);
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
void CSlideStateTitle::update()
{
	m_effectPhoto->update();
	m_effectInCam->update();
	m_effectOutCam->update();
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
			m_seq->resetFlipAnim(1, 0.5f, 0.0f);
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
	case 3:
		if (!g_charaCtrlSample.isHeld(0x10000u) &&
		    (m_effectPhoto->m_activeFlag != 0 || g_charaCtrlSample.isTriggered(0x200u)) &&
		    m_seq->m_flipAnim == NULL) {
			wpCharaStopNarration();
			sceShutterSoundPlay(0);
			m_stepTimer = 0.0f;
			g_slideSavedTick = g_slideFrameTick;
			m_effectPhoto->m_model.m_initialized = 0;
			m_effectInCam->m_model.m_initialized = 0;
			m_effectOutCam->m_model.m_initialized = 0;
			m_step = 4;
		} else if (*m_camModePtr == 0) {
			if (m_effectInCam->m_activeFlag != 0 && m_seq->m_flipAnim == NULL)
				setCameraMode(1);
		} else if (m_effectOutCam->m_activeFlag != 0 && m_seq->m_flipAnim == NULL) {
			setCameraMode(0);
		}
		break;
	case 4:
		if (m_stepTimer > 2.0f)
			m_seq->m_flagA = 2;
		break;
	default:
		break;
	}

	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		(*it)->step(0.0f);
	}
}

/* 0x81012854 */
void CSlideStateTitle::updateTimer()
{
	int step = m_step;
	int flag = static_cast<int>(m_seq->m_flagC);
	if (step != 4)
		g_slideSavedTick = g_slideFrameTick;

	int blocked = (flag < 0 && flag != 4) ? 1 : 0;
	if (m_narrationState == 0) {
		if (blocked == 0 && step == 3) {
			wpCharaPlayNarrationForce(17);
			m_narrationState = 1;
		}
	} else if (m_narrationState == 1) {
		if (blocked == 0) {
			if (wpCharaSndSysIsCurrentPlaying() == 0)
				m_narrationState = 2;
		} else {
			wpCharaStopNarration(0.0f);
			m_narrationState = 0;
		}
	}
}

static const unsigned int s_slidePieceCounts[4] = { 8u, 15u, 7u, 14u };
static const int s_slideGridSizes[4] = { 3, 4, 3, 4 };
static const int s_slideResultIds[4] = { 5, 6, 7, 8 };

/* 0x81010148 */
int wpSlideGetTileKind(unsigned int row, unsigned int col, int mode)
{
	if (row != 0u && row <= 4u && col >= 2u && col <= 5u)
		return -1;
	switch (mode) {
	case 0:
		return static_cast<int>(row % 6u);
	case 1:
		return static_cast<int>(col & 3u);
	case 2:
		if (row == 0u && col >= 2u && col <= 5u)
			return -1;
		if (row == 5u && col >= 2u && col <= 5u)
			return -1;
		if (col == 1u && row != 0u && row <= 4u)
			return -1;
		if (col == 6u && row != 0u && row <= 4u)
			return -1;
		return static_cast<int>(row % 6u);
	default:
		return -1;
	}
}

extern const uint64_t g_firstTouchTimerLimit;
extern const float g_backTouchOverlayScale;

/* 0x81010708 */
CSlideStatePlay::CSlideStatePlay(CSlideSeq *seq, int difficulty, int subMode)
	: m_seq(seq)
	, m_stage(reinterpret_cast<uint8_t *>(&seq->m_stage))
	, m_timer(g_firstTouchTimerLimit)
	, m_elapsedTime(0ULL)
	, m_pieces(NULL)
	, m_effectHint(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[8])
	, m_effectBack(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[9])
	, m_playState(0)
	, m_difficulty(difficulty)
	, m_subMode(subMode)
	, m_pieceCount(0)
	, m_dragTouchId(-1)
	, m_dragCell(-1)
	, m_dragDir(4)
	, m_introPhase(0)
	, m_introTimer(0.0f)
	, m_startFrames(0)
	, m_clearFrames(0)
	, m_flipA(0)
	, m_flipB(1)
	, m_idleFrames(0)
	, m_holder(NULL)
	, m_tailFlag(0)
{
	wpVec4Init(&m_dragStart);
	wpVec4Init(&m_dragCurr);
}

/* 0x810131ce */
int CSlideStatePlay::stepGridIndex(int index, int dir, int count, bool wrapRow, bool wrapCol)
{
	if (index < 0)
		return index;
	int col = index % m_gridSize;
	int row = index / m_gridSize;
	switch (dir) {
	case 0:
		col += count;
		break;
	case 1:
		col -= count;
		break;
	case 2:
		row += count;
		break;
	case 3:
		row -= count;
		break;
	default:
		break;
	}
	if (wrapRow) {
		if (row < 0)
			row = row % m_gridSize + m_gridSize;
		row %= m_gridSize;
	} else if (row < 0 || row >= m_gridSize) {
		return -1;
	}
	if (wrapCol) {
		if (col < 0)
			col = col % m_gridSize + m_gridSize;
		col %= m_gridSize;
	} else if (col < 0 || col >= m_gridSize) {
		return -1;
	}
	return col + row * m_gridSize;
}

/* 0x81013cf8 */
void CSlideStatePlay::onEnter()
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	m_timer.create("photo_pazzle_timer");
	wpMenuDigitBankReset(board->m_digitBank);
	m_gridSize = s_slideGridSizes[m_difficulty];
	m_elapsedTime = 0ULL;
	m_pieceCount = static_cast<int>(s_slidePieceCounts[m_difficulty]);
	m_totalCells = m_gridSize * m_gridSize;
	m_pieces = (m_gridSize == 3) ? board->m_smallPieces : board->m_bigPieces;

	float cellSize = 240.0f / static_cast<float>(m_gridSize);
	float origin = (cellSize * 0.5f) - 120.0f;
	m_cellSize = cellSize;
	m_originX = origin;
	m_originZ = origin;

	board->m_centerFrames[0].m_initialized = 1;
	board->m_centerFrames[1].m_initialized = (m_gridSize == 4) ? 1 : 0;
	board->m_centerFrames[2].m_initialized = (m_gridSize == 3) ? 1 : 0;
	board->m_centerFrames[3].m_initialized = 1;
	m_effectHint->m_model.m_initialized = 1;
	m_effectBack->m_model.m_initialized = 1;

	initGrid();

	if (m_subMode == 1) {
		m_flipB = 1;
		m_flipA = 1;
	} else if (m_subMode == 2) {
		m_flipA = 0;
		m_flipB = 1;
	} else {
		m_flipB = 0;
		m_flipA = 0;
	}
	m_idleFrames = 0;
	m_effectHint->m_enabled = 1;
	m_effectBack->m_enabled = 1;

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

	m_seq->switchState(2);
	void *mem = operator new(sizeof(CSlideBoardHolder));
	m_holder = (mem != NULL)
		? reinterpret_cast<CSlideBoardHolder *>(
			wpCharaInitAppObjectSubFields(static_cast<unsigned int *>(mem),
						      reinterpret_cast<unsigned int>(m_seq)))
		: NULL;
	m_holder->build(m_flipA != 0, m_flipB != 0);

	for (int i = 0; i < m_totalCells; ++i)
		m_pieces[i].m_objs[1].m_initialized = 0;
	m_effectHint->m_model.m_initialized = 0;
	m_introPhase = 1;
	m_introTimer = 0.1f;

	if (m_seq->m_flipAnim != NULL) {
		m_seq->m_flipAnim->addGroupB(&m_effectBack->m_model);
		for (int i = 0; i < m_totalCells; ++i) {
			m_seq->m_flipAnim->addGroupB(&m_pieces[i].m_objs[0]);
			m_seq->m_flipAnim->addGroupB(&m_pieces[i].m_objs[1]);
		}
		for (std::vector<CSlideFlipTarget *>::iterator it = m_holder->m_targets.begin();
		     it != m_holder->m_targets.end(); ++it) {
			m_seq->m_flipAnim->addGroupB(reinterpret_cast<CharaObject *>(*it));
		}
	}

	m_tailFlag = 0;
	m_hintQueue.clear();
	int lastIdx = 0;
	for (int k = 0; k < 4; ++k) {
		lastIdx = rand() % m_pieceCount;
		CSlideHintEvent ev;
		ev.m_kind = 1;
		ev.m_index = lastIdx;
		ev.m_dir = 1;
		ev.m_flagA = 0;
		ev.m_flagB = 0;
		m_hintQueue.push_back(ev);
	}
	{
		CSlideHintEvent ev;
		ev.m_kind = 2;
		ev.m_index = lastIdx;
		ev.m_dir = lastIdx;
		ev.m_flagA = 1;
		ev.m_flagB = 0;
		m_hintQueue.push_back(ev);
	}
	for (int k = 0; k < 4; ++k) {
		int idx = rand() % m_pieceCount;
		CSlideHintEvent ev;
		ev.m_kind = 1;
		ev.m_index = idx;
		ev.m_dir = 3;
		ev.m_flagA = 0;
		ev.m_flagB = 0;
		m_hintQueue.push_back(ev);
	}
	{
		CSlideHintEvent ev;
		ev.m_kind = 2;
		ev.m_index = lastIdx;
		ev.m_dir = lastIdx;
		ev.m_flagA = 0;
		ev.m_flagB = 1;
		m_hintQueue.push_back(ev);
	}
}

inline CSlideBoardHolder::~CSlideBoardHolder()
{
	if (m_flipAnim != NULL)
		delete m_flipAnim;
	m_flipAnim = NULL;
	for (std::vector<CSlideFlipTarget *>::iterator it = m_targets.begin();
	     it != m_targets.end(); ++it) {
		(*it)->onFinish();
		delete *it;
	}
}

/* 0x81014290 */
void CSlideStatePlay::onPause()
{
	m_timer.destroy();
	if (m_seq->m_flipAnim == NULL)
		return;
	m_seq->m_flipAnim->addGroupA(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[8].m_model);
	m_seq->m_flipAnim->addGroupA(&reinterpret_cast<CSlidePuzzleBoard *>(m_stage)->m_effects[9].m_model);
	for (unsigned int i = 0; i < m_totalCells; ++i) {
		CSlidePiece *p = &m_pieces[i];
		m_seq->m_flipAnim->addGroupA(&p->m_objs[0]);
		m_seq->m_flipAnim->addGroupA(&p->m_objs[1]);
		m_seq->m_flipAnim->addGroupA(&p->m_objs[2]);
	}
	CSlideBoardHolder *holder = m_holder;
	CSlideFlipAnim *anim = m_seq->m_flipAnim;
	if (holder->m_flipAnim != NULL)
		delete holder->m_flipAnim;
	holder->m_flipAnim = NULL;
	for (std::vector<CSlideFlipTarget *>::iterator it = holder->m_targets.begin();
	     it != holder->m_targets.end(); ++it) {
		anim->addOwned(*it);
	}
	holder->m_targets.clear();
	if (m_holder != NULL)
		delete m_holder;
	m_holder = NULL;
}

/* 0x810143dc */
void CSlideStatePlay::render()
{
	for (unsigned int i = 0; i < m_totalCells; ++i) {
		CSlidePiece *p = &m_pieces[i];
		wpCharaQueueObj(&p->m_objs[0], 0, 0);
		wpCharaQueueObj(&p->m_objs[1], 0, 0);
		wpCharaQueueObj(&p->m_objs[2], 0, 0);
	}
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(m_effectHint));
	wpCharaRenderIfReady(reinterpret_cast<CharaRenderSlot *>(m_effectBack));
	CSlideBoardHolder *holder = m_holder;
	if (holder != NULL) {
		CSlideFlipAnim *anim = holder->m_flipAnim;
		if (anim != NULL) {
			for (std::vector<CSlideFlipTarget *>::iterator it =
				     anim->m_ownedTargets.begin();
			     it != anim->m_ownedTargets.end(); ++it) {
				wpCharaQueueObj(*it, 0, 0);
			}
			for (std::vector<CSlideFlipTarget *>::iterator it =
				     anim->m_groupA.begin();
			     it != anim->m_groupA.end(); ++it) {
				wpCharaQueueObj(*it, 0, 0);
			}
		}
		for (std::vector<CSlideFlipTarget *>::iterator it = holder->m_targets.begin();
		     it != holder->m_targets.end(); ++it) {
			wpCharaQueueObj(*it, 0, 0);
		}
	}
}

/* 0x81014b46 */
int CSlideStatePlay::tryGrabPiece(const WpVec4 &worldPos)
{
	float half = m_cellSize * 0.5f;
	float gx = (worldPos.x - (m_originX - half)) / m_cellSize;
	float gz = (worldPos.z - (m_originZ - half)) / m_cellSize;
	if (gx < 0.0f || gz < 0.0f)
		return 0;
	int row = static_cast<int>(gz);
	int col = static_cast<int>(gx);
	if (row < 0 || row >= m_gridSize || col < 0 || col >= m_gridSize)
		return 0;
	int cell = col + row * m_gridSize;
	if (cell < 0)
		return 0;
	int piece = m_boardIndices[cell];
	if (piece < 0 || static_cast<unsigned int>(piece) >= static_cast<unsigned int>(m_pieceCount))
		return 0;
	m_dragStart = worldPos;
	m_dragCurr = worldPos;
	m_dragCell = cell;
	m_dragDir = 4;
	m_dragLockDir = 4;
	m_dragMoved = 0.0f;
	m_dragSteps = 0.0f;
	return 1;
}

/* 0x81014c44 */
void CSlideStatePlay::updateTouch()
{
	TouchSlot *slots = NULL;
	unsigned int count = 0;
	TouchPanel *panel = g_touchSys.getPanel(0);
	panel->getCurrentTouches(&slots, &count);

	if (m_dragTouchId >= 0) {
		TouchSlot *found = NULL;
		for (unsigned int i = 0; i < count; ++i) {
			if (slots[i].m_id == m_dragTouchId) {
				found = &slots[i];
				break;
			}
		}
		if (found != NULL) {
			wpTouchPanelToWorldXZ(&m_dragCurr.x, &panel->getPanelInfo(), &m_seq->m_camera,
					      found->m_x, found->m_y);
			dragUpdate(m_dragCurr, false);
		} else {
			dragUpdate(m_dragCurr, true);
			m_dragTouchId = -1;
		}
	} else {
		for (unsigned int i = 0; i < count; ++i) {
			if (slots[i].m_id >= 0) {
				WpVec4 worldPos;
				wpVec4Set(&worldPos, 0.0f, 0.0f, 0.0f, 0.0f);
				wpTouchPanelToWorldXZ(&worldPos.x, &panel->getPanelInfo(),
						      &m_seq->m_camera, slots[i].m_x,
						      slots[i].m_y);
				if (tryGrabPiece(worldPos) != 0)
					m_dragTouchId = slots[i].m_id;
				break;
			}
		}
	}
}

/* 0x81014fda */
void CSlideStatePlay::updateIdleFlip()
{
	if (m_subMode != 2)
		return;
	++m_idleFrames;
	if (m_idleFrames < 300u || m_dragTouchId >= 0)
		return;
	bool flipA = (m_flipA == 0);
	m_flipA = flipA ? 1 : 0;
	bool flipB = !flipA;
	m_flipB = flipB ? 1 : 0;
	m_idleFrames = 0;
	CSlideBoardHolder *holder = m_holder;
	if (holder != NULL) {
		if (holder->m_flipAnim != NULL)
			delete holder->m_flipAnim;
		holder->m_flipAnim = new CSlideFlipAnim(0, 0.5f, 0.0f);
		for (std::vector<CSlideFlipTarget *>::iterator it = holder->m_targets.begin();
		     it != holder->m_targets.end(); ++it) {
			holder->m_flipAnim->addOwned(*it);
		}
		holder->m_targets.clear();
		holder->build(flipA, flipB);
	}
	g_charaSndSysStorage.playByName("15P_SLIDE3", 1);
}

static inline WpVec4 slideDirOffset(int dir, float mag)
{
	WpVec4 v;
	switch (dir) {
	case 0:
		wpVec4Set(&v, mag, 0.0f, 0.0f, 0.0f);
		break;
	case 1:
		wpVec4Set(&v, -mag, 0.0f, 0.0f, 0.0f);
		break;
	case 2:
		wpVec4Set(&v, 0.0f, 0.0f, mag, 0.0f);
		break;
	case 3:
		wpVec4Set(&v, 0.0f, 0.0f, -mag, 0.0f);
		break;
	default:
		wpVec4Set(&v, 0.0f, 0.0f, 0.0f, 0.0f);
		break;
	}
	return v;
}

/* 0x81012df6 */
__attribute__((noinline)) CharaObject *
wpCharaSlideCreateWrapObj(CSlideBoardHolder *holder, unsigned int row, unsigned int col,
			  int kind, bool active, CharaObject *src)
{
	(void)kind;
	CharaObject *obj = new CharaObject();
	obj->initMenuObject(&holder->m_seq->m_camera);
	int heapId;
	if (active) {
		heapId = src->getHeapId();
	} else {
		CSlidePuzzleBoard *board = &holder->m_seq->m_stage;
		int tileKind = wpSlideGetTileKind(row, col, 0);
		heapId = board->m_extraFrames[tileKind].getHeapId();
	}
	obj->setHeapHandle(heapId);
	obj->m_position.x = static_cast<float>(col) * 60.0f - 210.0f;
	obj->m_position.y = 50.0f;
	obj->m_position.z = static_cast<float>(row) * 60.0f - 150.0f;
	obj->m_scaleX = 0.5f;
	obj->m_scaleY = 0.5f;
	obj->m_scaleZ = 0.5f;
	obj->m_initialized = 1;
	return obj;
}

/* 0x81012fba */
__attribute__((noinline))
void CSlideBoardHolder::build(bool flipA, bool flipB)
{
	CSlidePuzzleBoard *board = &m_seq->m_stage;
	for (int i = 0; i < 4; ++i) {
		float speed = static_cast<float>(i) * 0.25f;
		CharaObject *left = wpCharaSlideCreateWrapObj(
			this, 0, i + 2, i, flipA, &board->m_extraFrames[2]);
		left->setUvOffset(0.0f, 0.0f, -speed, -0.5f);
		m_targets.push_back(reinterpret_cast<CSlideFlipTarget *>(left));

		CharaObject *right = wpCharaSlideCreateWrapObj(
			this, 5, i + 2, i, flipA, &board->m_extraFrames[3]);
		right->setUvOffset(0.0f, 0.0f, -speed, 0.5f);
		m_targets.push_back(reinterpret_cast<CSlideFlipTarget *>(right));

		CharaObject *top = wpCharaSlideCreateWrapObj(
			this, i + 1, 1, i, flipB, &board->m_extraFrames[0]);
		top->setUvOffset(0.0f, 0.0f, speed, -0.5f);
		m_targets.push_back(reinterpret_cast<CSlideFlipTarget *>(top));

		CharaObject *bottom = wpCharaSlideCreateWrapObj(
			this, i + 1, 6, i, flipB, &board->m_extraFrames[1]);
		bottom->setUvOffset(0.0f, 0.0f, speed, 0.5f);
		m_targets.push_back(reinterpret_cast<CSlideFlipTarget *>(bottom));
	}
}

/* 0x8101329a */
void CSlideStatePlay::swapLine(int startCell, int dir, int steps, int runLen)
{
	std::vector<int> saved(runLen, 0);
	for (int i = 0; i < runLen; ++i) {
		int src = stepGridIndex(startCell, dir, i, true, true);
		int piece = m_boardIndices[src];
		if (piece >= m_pieceCount)
			piece = -1;
		saved[i] = piece;
		if (src >= 0 && src < m_gridSize * m_gridSize)
			m_boardIndices[src] = -1;
	}
	for (int i = 0; i < runLen; ++i) {
		int dst = stepGridIndex(startCell, dir, steps + i, true, true);
		int piece = saved[i];
		if (dst >= 0 && dst < m_gridSize * m_gridSize)
			m_boardIndices[dst] = piece;
		CSlidePiece &p = m_pieces[piece];
		float x = m_originX + m_cellSize * static_cast<float>(dst % m_gridSize);
		float z = m_originZ + m_cellSize * static_cast<float>(dst / m_gridSize);
		p.m_wrapX = x;
		p.m_padX = 0;
		p.m_wrapY = z;
		p.m_edgeX = x;
		p.m_padEdgeX = 0;
		p.m_edgeY = z;
	}
}

/* 0x8101380c */
void CSlideStatePlay::initGrid()
{
	m_boardIndices.resize(m_totalCells, 0);
	for (unsigned int i = 0; i < m_totalCells; ++i)
		m_boardIndices[i] = (static_cast<int>(i) < m_pieceCount) ? static_cast<int>(i) : -1;

	for (unsigned int i = 0; i < m_totalCells; ++i) {
		CSlidePiece &p = m_pieces[i];
		float x = m_originX + m_cellSize * static_cast<float>(i % static_cast<unsigned int>(m_gridSize));
		float z = m_originZ + m_cellSize * static_cast<float>(i / static_cast<unsigned int>(m_gridSize));
		p.m_wrapX = x;
		p.m_padX = 0;
		p.m_wrapY = z;
		p.m_edgeX = x;
		p.m_padEdgeX = 0;
		p.m_edgeY = z;
		p.m_objs[0].m_initialized = (i < m_pieceCount) ? 1 : 0;
		p.m_objs[0].m_useQuaternion = 0;
		p.m_objs[0].m_eulerX = 0.0f;
		p.m_objs[0].m_eulerY = 0.0f;
		p.m_objs[0].m_eulerZ = 0.0f;
		p.m_objs[2].m_initialized = 0;
		p.m_objs[2].m_useQuaternion = 0;
		p.m_objs[2].m_eulerX = 0.0f;
		p.m_objs[2].m_eulerY = 0.0f;
		p.m_objs[2].m_eulerZ = 0.0f;
		p.m_objs[1].m_initialized = 0;
		p.m_objs[1].m_useQuaternion = 0;
		p.m_objs[1].m_eulerX = 0.0f;
		p.m_objs[1].m_eulerY = 0.0f;
		p.m_objs[1].m_eulerZ = 0.0f;
	}

	srand(static_cast<unsigned int>(time(NULL)));
	shuffle();
}

/* 0x81013616 */
void CSlideStatePlay::shuffle()
{
	if (m_totalCells == m_pieceCount) {
		for (int i = 200; i != 0; --i) {
			int cell = rand() % m_totalCells;
			int dir = rand() % 4;
			int count = (rand() % (m_gridSize - 1)) + 1;
			swapLine(cell, dir, count, m_gridSize);
		}
	} else {
		int blank = m_totalCells - 1;
		int prevBlank = -1;
		for (int i = 0; i < 200; ++i) {
			int dir = rand() % 4;
			int next = stepGridIndex(blank, dir, 1, false, false);
			if (next >= 0 && next != prevBlank) {
				int tmp = m_boardIndices[next];
				prevBlank = blank;
				m_boardIndices[next] = m_boardIndices[blank];
				m_boardIndices[blank] = tmp;
				blank = next;
			}
		}
	}

	for (size_t i = 0; i < m_boardIndices.size(); ++i) {
		int pieceIdx = m_boardIndices[i];
		if (pieceIdx >= 0) {
			CSlidePiece &p = m_pieces[pieceIdx];
			if (p.m_objs[0].m_initialized != 0) {
				float x = m_originX +
					  m_cellSize *
						  static_cast<float>(static_cast<int>(i) %
								     m_gridSize);
				float z = m_originZ +
					  m_cellSize *
						  static_cast<float>(static_cast<int>(i) /
								     m_gridSize);
				p.m_wrapX = x;
				p.m_padX = 0;
				p.m_wrapY = z;
				p.m_edgeX = x;
				p.m_padEdgeX = 0;
				p.m_edgeY = z;
			}
		}
	}
}

/* 0x8101449a */
void CSlideStatePlay::updateMoves()
{
	int total = m_gridSize * m_gridSize;
	for (int i = 0; i < total; ++i) {
		int pieceIdx = m_boardIndices[i];
		if (pieceIdx >= 0 && pieceIdx < m_pieceCount) {
			CSlidePiece &p = m_pieces[pieceIdx];
			float x = m_originX + m_cellSize * static_cast<float>(i % m_gridSize);
			float z = m_originZ + m_cellSize * static_cast<float>(i / m_gridSize);
			p.m_wrapX = x;
			p.m_padX = 0;
			p.m_wrapY = z;
			p.m_edgeX = x;
			p.m_padEdgeX = 0;
			p.m_edgeY = z;
		}
	}

	float diff = m_dragSteps - m_dragMoved;
	float step = fmaxf(fminf(diff, 0.2f), -0.2f);
	float prog = m_dragMoved + step;
	m_dragMoved = prog;
	if (m_dragLockDir == 4 || prog <= 0.0f)
		return;

	int runLen = 0;
	for (int k = 0; k <= m_gridSize; ++k) {
		int cell = stepGridIndex(m_dragCell, m_dragLockDir, k, m_flipA != 0, m_flipB != 0);
		if (cell < 0) {
			runLen = 0;
			break;
		}
		int piece = m_boardIndices[cell];
		if (piece >= m_pieceCount)
			piece = -1;
		if (piece < 0) {
			runLen = k;
			break;
		}
		runLen = m_gridSize;
	}

	WpVec4 delta = slideDirOffset(m_dragLockDir, prog * m_cellSize);
	for (int k = 0; k < runLen; ++k) {
		int cell = stepGridIndex(m_dragCell, m_dragLockDir, k, m_flipA != 0, m_flipB != 0);
		if (cell >= 0) {
			CSlidePiece &p = m_pieces[m_boardIndices[cell]];
			float x = m_originX + m_cellSize * static_cast<float>(cell % m_gridSize);
			float z = m_originZ + m_cellSize * static_cast<float>(cell / m_gridSize);
			p.updateBounce(x + delta.x, z + delta.z, m_cellSize);
		}
	}

	if (prog >= 1.0f) {
		swapLine(m_dragCell, m_dragLockDir, 1, runLen);
		m_dragCell = stepGridIndex(m_dragCell, m_dragLockDir, 1, m_flipA != 0, m_flipB != 0);
		WpVec4 cellStep = slideDirOffset(m_dragLockDir, m_cellSize);
		wpVec4AddTo(&m_dragStart, &cellStep);
		m_dragDir = m_dragLockDir;
		m_dragMoved = 0.0f;
		m_dragLockDir = 4;
		m_dragSteps = 0.0f;
	}
}

/* 0x81014874 */
void CSlideStatePlay::dragUpdate(const WpVec4 &pos, bool released)
{
	if (m_dragSteps >= 1.0f)
		return;

	WpVec4 delta;
	wpVec4Sub(&delta, &pos, &m_dragStart);
	float ax = fabsf(delta.x);
	float az = fabsf(delta.z);
	int dir;
	float ratio;
	if (ax > az) {
		dir = (delta.x > 0.0f) ? 0 : 1;
		ratio = fminf(ax / m_cellSize, 1.0f);
	} else {
		dir = (delta.z > 0.0f) ? 2 : 3;
		ratio = fminf(az / m_cellSize, 1.0f);
	}

	if (ratio <= 0.1f) {
		ratio = 0.0f;
		dir = 4;
	}
	if (m_dragDir != 4 && m_dragDir != dir) {
		ratio = 0.0f;
		dir = 4;
	}

	int runLen = 0;
	bool blocked = false;
	if (dir != 4) {
		for (int k = 0; k <= m_gridSize; ++k) {
			int cell = stepGridIndex(m_dragCell, dir, k, m_flipA != 0, m_flipB != 0);
			if (cell < 0)
				break;
			int piece = m_boardIndices[cell];
			if (piece >= m_pieceCount)
				piece = -1;
			if (piece < 0) {
				runLen = k;
				break;
			}
			runLen = m_gridSize;
		}
		if (runLen == 0) {
			ratio = 0.0f;
			dir = 4;
			blocked = true;
		}
	}

	bool wraps = false;
	if (runLen > 0) {
		wraps = true;
		for (int k = 0; k < runLen; ++k) {
			int cell = stepGridIndex(m_dragCell, dir, k, true, true);
			if (stepGridIndex(cell, dir, 1, false, false) < 0) {
				wraps = false;
				break;
			}
		}
	}

	bool commit;
	if (!released) {
		if (wraps && ratio < 0.5f)
			ratio = 0.0f;
		m_dragLockDir = dir;
		m_dragSteps = ratio;
		commit = (ratio > 0.9f);
	} else {
		float thresh = wraps ? 0.5f : 0.15f;
		commit = (ratio >= thresh);
		if (!commit) {
			if (wraps && m_dragDir == 4 &&
			    ((dir == 3 && pos.z < -100.0f) || (dir == 2 && pos.z > 100.0f))) {
				commit = true;
			} else {
				if (blocked)
					g_charaSndSysStorage.playByName("15P_STOP3", 1);
				m_dragSteps = 0.0f;
			}
		}
	}

	if (commit) {
		m_dragSteps = 1.0f;
		g_charaSndSysStorage.playByName(wraps ? "15P_WARP" : "15P_STOP", 1);
	}
}

/* 0x81014d6e */
void CSlideStatePlay::stepPieceAnim(float dt)
{
	m_effectHint->update();
	if (m_introPhase == 0) {
		m_introTimer -= dt;
		if (m_introTimer <= 0.0f) {
			for (unsigned int i = 0; i < m_totalCells; ++i)
				m_pieces[i].m_objs[1].m_initialized = 0;
			m_introPhase = 1;
			m_introTimer = 3.0f;
		}
	} else if (m_introPhase == 1) {
		m_introTimer -= dt;
		if (m_introTimer <= 0.0f && m_seq->m_flipAnim == NULL) {
			m_introTimer = 0.0f;
			m_introPhase = 2;
			m_seq->resetFlipAnim(1, 0.5f, 0.0f);
			if (m_seq->m_flipAnim != NULL) {
				m_effectHint->m_model.m_initialized = 1;
				m_seq->m_flipAnim->addGroupB(&m_effectHint->m_model);
				if (m_seq->m_history.size() > 31 && m_seq->m_history[31] != NULL) {
					m_seq->m_flipAnim->addGroupD(
						reinterpret_cast<CharaObject *>(
							m_seq->m_history[31]));
				}
			}
			g_charaSndSysStorage.playByName("15P_ICON_TAP3", 1);
		}
	} else if (m_introPhase == 2) {
		if (m_effectHint->m_activeFlag != 0 && m_seq->m_flipAnim == NULL) {
			m_introTimer = 3.0f;
			m_introPhase = 0;
			for (unsigned int i = 0; i < m_totalCells; ++i)
				m_pieces[i].m_objs[1].m_initialized =
					(m_pieces[i].m_objs[0].m_initialized != 0) ? 1 : 0;
			m_seq->resetFlipAnim(1, 0.5f, 0.0f);
			if (m_seq->m_flipAnim != NULL) {
				m_seq->m_flipAnim->addGroupC(&m_effectHint->m_model);
				if (m_seq->m_history.size() > 31 && m_seq->m_history[31] != NULL) {
					m_seq->m_flipAnim->addGroupD(
						reinterpret_cast<CharaObject *>(
							m_seq->m_history[31]));
				}
			}
			g_charaSndSysStorage.playByName("15P_ICON_TAP3", 1);
		}
	}
}

/* 0x810150ae */
int CSlideStatePlay::introStep()
{
	if (m_hintQueue.empty())
		return 1;
	const CSlideHintEvent &ev = m_hintQueue.front();
	if (ev.m_kind == 2) {
		if (m_holder == NULL) {
			m_hintQueue.pop_front();
		} else if (m_flipA == ev.m_flagA && m_flipB == ev.m_flagB) {
			if (m_holder->m_flipAnim == NULL)
				m_hintQueue.pop_front();
		} else {
			m_flipA = ev.m_flagA;
			m_flipB = ev.m_flagB;
			if (m_holder->m_flipAnim != NULL)
				delete m_holder->m_flipAnim;
			m_holder->m_flipAnim = new CSlideFlipAnim(0, 0.5f, 0.0f);
			for (std::vector<CSlideFlipTarget *>::iterator it =
				     m_holder->m_targets.begin();
			     it != m_holder->m_targets.end(); ++it) {
				m_holder->m_flipAnim->addOwned(*it);
			}
			m_holder->m_targets.clear();
			m_holder->build(m_flipA != 0, m_flipB != 0);
			g_charaSndSysStorage.playByName("15P_SLIDE3", 1);
		}
		return m_hintQueue.empty() ? 1 : 0;
	}
	if (ev.m_kind != 1) {
		m_hintQueue.pop_front();
		return m_hintQueue.empty() ? 1 : 0;
	}

	int cell = -1;
	for (size_t i = 0; i < m_boardIndices.size(); ++i) {
		if (m_boardIndices[i] == ev.m_index) {
			cell = static_cast<int>(i);
			break;
		}
	}

	if (m_tailFlag != 0) {
		float x = m_originX + m_cellSize * static_cast<float>(cell % m_gridSize);
		float z = m_originZ + m_cellSize * static_cast<float>(cell / m_gridSize);
		WpVec4 base;
		wpVec4Set(&base, x, 0.0f, z, 0.0f);
		WpVec4 off = slideDirOffset(ev.m_dir,
					    m_cellSize * (static_cast<float>(m_tailFlag) / 19.0f));
		WpVec4 target;
		wpVec4Add(&target, &base, &off);
		bool done = (m_tailFlag >= 19u);
		dragUpdate(target, done);
		if (done) {
			m_hintQueue.pop_front();
			m_tailFlag = 0;
		} else {
			++m_tailFlag;
		}
	} else {
		WpVec4 pos;
		wpVec4Init(&pos);
		if (cell >= 0) {
			float x = m_originX + m_cellSize * static_cast<float>(cell % m_gridSize);
			float z = m_originZ + m_cellSize * static_cast<float>(cell / m_gridSize);
			wpVec4Set(&pos, x, 0.0f, z, 0.0f);
		}
		if (cell >= 0 &&
		    stepGridIndex(cell, ev.m_dir, 1, m_flipA != 0, m_flipB != 0) >= 0 &&
		    tryGrabPiece(pos) != 0) {
			m_tailFlag = 1;
		} else {
			m_hintQueue.pop_front();
		}
	}
	return m_hintQueue.empty() ? 1 : 0;
}

/* 0x810154f2 */
void CSlideStatePlay::update()
{
	switch (m_playState) {
	case 0:
		m_effectHint->update();
		m_effectBack->update();
		if (m_seq->m_flipAnim == NULL) {
			if (introStep() != 0) {
				m_playState = 1;
				m_startFrames = 0;
			}
			updateMoves();
		}
		break;
	case 1:
		m_effectHint->update();
		m_effectBack->update();
		if (m_startFrames == 0) {
			wpCharaPlayNarrationForce(23);
			g_charaSndSysStorage.playByName("COM_START", 0);
			if (m_seq->m_quadDraw != NULL)
				delete reinterpret_cast<CSlideFlipAnim *>(m_seq->m_quadDraw);
			m_seq->m_quadDraw = wpCharaCreateQuadDrawState(
				static_cast<RenderSystem *>(NULL), m_seq, 6);
			g_slidePlayActive = 1;
		}
		++m_startFrames;
		if (m_startFrames > 120) {
			m_playState = 2;
			m_timer.start();
		}
		break;
	case 2: {
		updateIdleFlip();
		stepPieceAnim(1.0f / 60.0f);
		m_effectBack->update();
		if (m_effectBack->m_activeFlag != 0 && m_seq->m_flipAnim == NULL) {
			g_charaSndSysStorage.playByName("15P_ICON_TAP1", 1);
			m_seq->m_flagA = 2;
		}
		updateTouch();
		updateMoves();
		bool solved = true;
		for (int i = 0; i < m_pieceCount; ++i) {
			if (m_boardIndices[i] != i) {
				solved = false;
				break;
			}
		}
		if (solved) {
			m_clearFrames = 0;
			m_playState = 3;
			m_timer.stop();
		}
		break;
	}
	case 3:
		if (m_clearFrames == 0) {
			wpCharaPlayNarrationForce(24);
			g_charaSndSysStorage.playByName("COM_CLEAR", 0);
			for (int i = 0; i < m_totalCells; ++i) {
				m_pieces[i].m_objs[2].m_initialized = 0;
				m_pieces[i].m_objs[1].m_initialized = 1;
			}
			m_effectHint->m_model.m_initialized = 0;
			m_effectBack->m_model.m_initialized = 0;
			if (m_seq->m_quadDraw != NULL)
				delete reinterpret_cast<CSlideFlipAnim *>(m_seq->m_quadDraw);
			m_seq->m_quadDraw = wpCharaCreateQuadDrawState(
				static_cast<RenderSystem *>(NULL), m_seq, 7);
			g_slidePlayActive = 1;

			uint32_t limit = 0;
			int trophyId = 13;
			switch (m_difficulty) {
			case 0:
				limit = 30001000u;
				trophyId = 8;
				break;
			case 1:
				limit = 50001000u;
				trophyId = 6;
				break;
			case 2:
				limit = 20001000u;
				trophyId = 9;
				break;
			case 3:
				limit = 40001000u;
				trophyId = 7;
				break;
			default:
				break;
			}
			if (m_elapsedTime < limit && trophyId < 13)
				wpCharaTrophyRequest(reinterpret_cast<CharaTrophyRequestState *>(wpTrophyDialogStateInit(g_trophyDialogState)),
						    trophyId);
		}
		++m_clearFrames;
		if (m_clearFrames > 180) {
			m_playState = 4;
			WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
			menu->startApp("sp_result");
			if (m_seq->m_state < 4u)
				wpMenuSetResultTime(menu, s_slideResultIds[m_seq->m_state],
						    m_elapsedTime);
		}
		break;
	default:
		break;
	}

	for (int i = 0; i < m_totalCells; ++i) {
		CSlidePiece &p = m_pieces[i];
		p.m_objs[1].m_position.x = p.m_wrapX;
		p.m_objs[1].m_position.y = 0.0f;
		p.m_objs[1].m_position.z = p.m_wrapY;
		p.m_objs[0].m_position.x = p.m_wrapX;
		p.m_objs[0].m_position.y = 0.0f;
		p.m_objs[0].m_position.z = p.m_wrapY;
		p.m_objs[2].m_position.x = p.m_edgeX;
		p.m_objs[2].m_position.y = 0.0f;
		p.m_objs[2].m_position.z = p.m_edgeY;
		p.m_objs[1].update(0.0f);
		p.m_objs[0].update(0.0f);
		p.m_objs[2].update(0.0f);
	}

	if (m_holder != NULL) {
		if (m_holder->m_flipAnim != NULL) {
			if (m_holder->m_flipAnim->m_done != 0) {
				delete m_holder->m_flipAnim;
				m_holder->m_flipAnim = NULL;
			} else {
				m_holder->m_flipAnim->update(1.0f / 60.0f);
			}
		}
		for (std::vector<CSlideFlipTarget *>::iterator it = m_holder->m_targets.begin();
		     it != m_holder->m_targets.end(); ++it) {
			CharaObject *obj = reinterpret_cast<CharaObject *>(*it);
			if (m_holder->m_flipAnim != NULL)
				m_holder->m_flipAnim->applyFlipB(obj);
			if (obj->m_pUvOffset != NULL)
				obj->m_pUvOffset->update(1.0f / 60.0f);
			(*it)->step(0.0f);
		}
	}
}

/* 0x81015970 */
void CSlideStatePlay::updateTimer()
{
	if (m_playState == 2) {
		m_elapsedTime = m_timer.getTime();
		if (m_elapsedTime > 0x165A0B818ULL)
			m_elapsedTime = 0x165A0B818ULL;
	}
}

/* 0x810159aa */
void CSlideStatePlay::drawTimer(GxmCmdBuffer *cmd)
{
	CSlidePuzzleBoard *board = reinterpret_cast<CSlidePuzzleBoard *>(m_stage);
	board->m_digitBank->draw(cmd, 1, 2, 8.0f, 20.0f, g_backTouchOverlayScale, m_elapsedTime, -1);
}

/* 0x81015a08 */
int wpCharaSlideCameraThread(unsigned int arglen, void *argp)
{
	(void)arglen;
	void **bufs = static_cast<void **>(argp);
	SceCameraInfo info;
	SceCameraRead readParam;

	memset(&info, 0, sizeof(info));
	info.sizeThis = sizeof(info);
	info.wPriority = SCE_CAMERA_PRIORITY_SHARE;
	info.wFormat = SCE_CAMERA_FORMAT_YUV422_TO_ARGB;
	info.wResolution = SCE_CAMERA_RESOLUTION_VGA;
	info.wFramerate = 60;
	info.sizeIBase = 0x12C000u;
	info.wBuffer = SCE_CAMERA_BUFFER_SETBYREAD;

	memset(&readParam, 0, sizeof(readParam));
	readParam.sizeThis = sizeof(readParam);
	readParam.sizeIBase = 0x12C000u;

	g_slideFrameTick = 0;
	g_slideSavedTick = 0;
	sceCameraOpen(SCE_CAMERA_DEVICE_FRONT, &info);
	sceCameraOpen(SCE_CAMERA_DEVICE_BACK, &info);

	int curDev = -1;
	bool firstFrame = true;
	for (;;) {
		int wantDev = (g_slideCameraThreadQuit > 0) ? -1 : g_slideCameraMode;
		if (curDev != wantDev) {
			if (curDev >= 0) {
				sceCameraStop(curDev);
				curDev = -1;
			}
			if (wantDev >= 0 && sceCameraStart(wantDev) == 0) {
				firstFrame = true;
				curDev = wantDev;
			}
		}

		bool needSleep = true;
		bool needReopen = false;
		if (curDev >= 0 && g_slideFrameTick == g_slideSavedTick) {
			int active = sceCameraIsActive(curDev);
			if (active > 0) {
				readParam.pvIBase = firstFrame ? bufs[1] : bufs[0];
				if (sceCameraRead(curDev, &readParam) != 0) {
					needSleep = false;
					needReopen = true;
				} else if (readParam.dwStatus == 0) {
					firstFrame = false;
					++g_slideFrameTick;
					needSleep = false;
				} else if (readParam.dwStatus != SCE_CAMERA_STATUS_IS_NOT_STABLE) {
					needSleep = false;
					needReopen = true;
				}
			} else if (active < 0) {
				needSleep = false;
				needReopen = true;
			}
		}

		if ((curDev & wantDev) < 0)
			break;
		if (needSleep)
			sceKernelDelayThread(10000);
		if (needReopen) {
			memset(bufs[0], 0, 0x12C000u);
			int err = sceCameraClose(curDev);
			if (err != 0) {
				printf("sceCameraClose(%d) -> %x\n", curDev, err);
			} else {
				err = sceCameraOpen(curDev, &info);
				if (err != 0)
					printf("sceCameraOpen(%d) -> %x\n", curDev, err);
				else
					sceCameraStart(curDev);
			}
			firstFrame = true;
		}
	}

	sceCameraClose(SCE_CAMERA_DEVICE_FRONT);
	sceCameraClose(SCE_CAMERA_DEVICE_BACK);
	return 0;
}
