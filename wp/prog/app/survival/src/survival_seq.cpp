#include "survival_seq.h"

#include <math.h>
#include <motion.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <string.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "menu.h"
#include "sh_heap.h"
#include "shd_patcher.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"

#include <map>
#include <string>

extern SndSys g_charaSndSysStorage;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_charaRenderContext[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaBgmState[];
extern unsigned char g_survivalActiveFlag;

static SceGxmVertexProgram *s_survivalVertProg = NULL;
static SceGxmFragmentProgram *s_survivalFragProg = NULL;
static const void *s_survivalMvpParam = NULL;

extern "C" {
int sceMotionReset(void);
int sceMotionSetDeadband(int enable);
int sceMotionSetTiltCorrection(int enable);
const void *sceGxmProgramFindParameterByName(const void *program, const char *name);
int sceGxmShaderPatcherReleaseVertexProgram(SceGxmShaderPatcher *patcher,
					    SceGxmVertexProgram *program);
int sceGxmShaderPatcherReleaseFragmentProgram(SceGxmShaderPatcher *patcher,
					      SceGxmFragmentProgram *program);
}

extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern int wpCharaTopMenuBgmStop(void *state, float fade);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern int wpCharaLoadSoundBank(void *sys, const char *name, int flag);
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern void wpCharaLoadModelMap(WpModelDefineList *list, const char *dir,
				const std::map<std::string, int> &modelMap);
extern void wpCharaMenuLoadGroup(void *menu, int group);
extern void *wpCharaCreateScoreDigits();
extern void *wpCharaCreateHintIcons();
extern WpModelPose *wpCreateNamedModelPose(WpModelDefineList *list, const char *name);
extern WpModelDefineRecord *wpFindModelDefine(WpModelDefineList *list, const char *name);
extern unsigned int *wpCharaFindSkeleton(WpModelDefineList *list, const char *name);
extern WpModelPose *wpCreateModelPose(WpModelDefineRecord *record);
extern void wpCharaRenderSysFlushA(RenderSystem *sys, GxmCmdBuffer *cmd, unsigned char *ctx);
extern void wpCharaRenderSysFlushB(RenderSystem *sys, GxmCmdBuffer *cmd, unsigned char *ctx);
extern void wpCharaRenderSysFlushC(RenderSystem *sys, GxmCmdBuffer *cmd, unsigned char *ctx);
extern void wpCharaUpdateLightUniforms(RenderLightSystem *light, GxmCmdBuffer *cmd,
				       const void *viewMat);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaRenderOverlayMenu(void *menu, GxmCmdBuffer *cmd);
extern void wpCharaSetRenderBlend(GxmCmdBuffer *cmd, int mode);
extern void wpCharaResetDualList(CSurvivalDualList *list);
extern void wpCharaUpdateDualList(CSurvivalDualList *list, GxmCmdBuffer *cmd);
extern void wpCharaRenderDualList(CSurvivalDualList *list, GxmCmdBuffer *cmd);
extern void wpCharaInitSurvivalLight(RenderLightSystem *light);
extern void wpCharaSetupSurvivalCamera(void *camA, void *camB, void *camC);
extern void *wpCharaCreateEffectParam(float val);
extern void *wpCharaCreateStageEffect();
extern void wpCharaRenderDigitBank(WpMenuDigitBank *bank, GxmCmdBuffer *cmd, int a, int b,
				   unsigned int score, int c, int d);
extern void wpCharaReleaseDigitBank(WpMenuDigitBank *bank);
extern void wpCharaStepSurvivalInput(CSurvivalSeq *seq);
extern void wpCharaStepSurvivalTimer(CSurvivalSeq *seq, float dt);
extern void wpCharaStepSurvivalLevel(CSurvivalSeq *seq);
extern void wpCharaStepSurvivalEntities(CSurvivalSeq *seq, float dt);
extern void wpCharaStepSurvivalCollisions(CSurvivalSeq *seq, float dt);
extern void wpCharaUpdatePictomanPose(void *pictoman, GxmCmdBuffer *cmd);
extern void wpCharaRenderStageShadow(void *stage);
extern void wpCharaGetPictomanTransform(const void *pictoman);
extern void wpCharaResetPictoman();
extern void wpCharaSoundBankStop(void *sys, int flag);
extern unsigned int wpGetProgramParameterRegIndex(const SceGxmProgram *prog, const char *name);
extern void wpCharaDrawSprite2D(WpSprite2D *sprite, GxmCmdBuffer *cmd);

extern unsigned int g_survivalVertShaderId;
extern unsigned int g_survivalFragShaderId;
extern unsigned char g_survivalVertShaderProg[];
extern unsigned char g_survivalFragShaderProg[];
extern float g_survivalStageWidth;
extern float g_survivalLevelDurations[];

/* 0x8104a468 */
CSurvivalDualList::CSurvivalDualList()
{
}

/* 0x8104a478 */
CSurvivalDualList::~CSurvivalDualList()
{
	for (std::vector<CSurvivalTask *>::iterator it = m_active.begin();
	     it != m_active.end(); ++it) {
		delete *it;
	}
	for (std::vector<CSurvivalTask *>::iterator it = m_pending.begin();
	     it != m_pending.end(); ++it) {
		delete *it;
	}
}

/* 0x8104a4f0 */
void CSurvivalDualList::flush()
{
	std::vector<CSurvivalTask *>::iterator it = m_active.begin();
	while (it != m_active.end()) {
		CSurvivalTask *task = *it;
		if ((task->m_flags & 4u) != 0) {
			++it;
		} else {
			it = m_active.erase(it);
			delete task;
		}
	}

	std::vector<CSurvivalTask *> added;
	added.swap(m_pending);
	for (std::vector<CSurvivalTask *>::iterator addIt = added.begin();
	     addIt != added.end(); ++addIt) {
		m_active.push_back(*addIt);
		(*addIt)->onAdded();
	}
}

/* 0x8104a5b4 */
void CSurvivalDualList::update(float dt)
{
	for (std::vector<CSurvivalTask *>::iterator it = m_active.begin();
	     it != m_active.end(); ++it) {
		if (((*it)->m_flags & 2u) != 0)
			(*it)->update(dt);
	}
}

/* 0x8104a5f0 */
void CSurvivalDualList::drawMain()
{
	for (std::vector<CSurvivalTask *>::iterator it = m_active.begin();
	     it != m_active.end(); ++it) {
		if (((*it)->m_flags & 1u) != 0)
			(*it)->drawMain();
	}
}

/* 0x8104a61c */
void CSurvivalDualList::drawPassA(int pass)
{
	for (std::vector<CSurvivalTask *>::iterator it = m_active.begin();
	     it != m_active.end(); ++it) {
		if (((*it)->m_flags & 1u) != 0)
			(*it)->drawPassA(pass);
	}
}

/* 0x8104a64c */
void CSurvivalDualList::drawPassB(int pass)
{
	for (std::vector<CSurvivalTask *>::iterator it = m_active.begin();
	     it != m_active.end(); ++it) {
		if (((*it)->m_flags & 1u) != 0)
			(*it)->drawPassB(pass);
	}
}

/* 0x8104a67c */
void CSurvivalDualList::add(CSurvivalTask *task)
{
	m_pending.push_back(task);
}

/* 0x8104a690 */
int CSurvivalDualList::isEmpty() const
{
	if (m_active.empty() && m_pending.empty())
		return 1;
	return 0;
}

/* 0x8104a6b8 */
void CSurvivalDualList::clear(int flag)
{
	(void)flag;
	for (std::vector<CSurvivalTask *>::iterator it = m_active.begin();
	     it != m_active.end(); ++it) {
		(*it)->m_flags &= ~6u;
	}
}

CSurvivalSeq::CSurvivalSeq()
	: m_stateFlag(0)
	, m_renderTarget(0)
	, m_viewHandle(0)
	, m_poseList(&m_lightMain, &m_renderSys)
	, m_poseCollection(&m_lightSub, &m_renderSys)
	, m_stageState(0)
	, m_stageActive(0)
	, m_pictoman(NULL)
	, m_paused(0)
	, m_mode(0)
	, m_phase(0)
	, m_phaseTimer(0.0f)
	, m_scoreState(0)
	, m_levelIndex(0)
	, m_textureObj(0)
	, m_pauseFlag(0)
	, m_scoreVal(0)
	, m_digitBank(NULL)
	, m_effectA(0)
	, m_effectB(0)
	, m_ownedA(0)
	, m_ownedB(0)
	, m_starHolder(NULL)
	, m_stageObj(NULL)
	, m_hintIcons(NULL)
{
	memset(m_stageVars, 0, sizeof(m_stageVars));
	memset(m_modeTail, 0, sizeof(m_modeTail));
	wpCharaInitSurvivalLight(&m_lightMain);
	wpCharaInitSurvivalLight(&m_lightSub);
}

int CSurvivalSeq::isFinished()
{
	return 0;
}

void CSurvivalSeq::loadResources(WpModelDefineList *models, std::vector<const char *> *names)
{
	(void)models;
	if (names->size() < 13)
		names->resize(13, NULL);
	else if (names->size() > 13)
		names->resize(13);
}

void CSurvivalSeq::initStage()
{
	m_stageActive = 0;
	static const char *const s_stageModels[1] = { "m030_stage" };
	static const char *const s_frameModels[1] = { "m031_stage_frame" };

	std::vector<const char *> stageNames;
	loadResources(&m_modelDefs, &stageNames);
	sceMotionReset();
	sceMotionStartSampling();

	for (int i = 0; i < 1; i++) {
		WpModelPose *pose = wpCreateNamedModelPose(&m_modelDefs, s_stageModels[i]);
		if (pose != NULL)
			m_poseCollection.addMain(pose);
		else
			printf("%s unfound\n", s_stageModels[i]);
	}

	for (int i = 0; i < 1; i++) {
		wpFindModelDefine(&m_modelDefs, s_frameModels[i]);
		WpModelPose *pose = wpCreateNamedModelPose(&m_modelDefs, s_frameModels[i]);
		if (pose != NULL)
			m_poseCollection.addFront(pose);
		else
			printf("%s unfound\n", s_frameModels[i]);
	}

	WpModelDefineRecord *baseDef = wpFindModelDefine(&m_modelDefs, "md001_base");
	CSurvivalPictoman *pictoman = NULL;
	if (baseDef != NULL) {
		unsigned int *skel = wpCharaFindSkeleton(&m_modelDefs, "md001_base");
		if (skel != NULL) {
			if (skel[0] != 0x45533036u) {
				printf("create_pictoman() md001_base skeleton version error\n");
			}
			WpModelDefineRecord *shadowDef = wpFindModelDefine(&m_modelDefs, "md002_pict_sh");
			if (shadowDef != NULL) {
				pictoman = static_cast<CSurvivalPictoman *>(operator new(464));
				if (pictoman != NULL) {
					WpModelPose *basePose = wpCreateModelPose(baseDef);
					WpModelPose *shadowA = wpCreateModelPose(shadowDef);
					WpModelPose *shadowB = wpCreateModelPose(shadowDef);
					pictoman->m_owner = this;
					pictoman->m_mainPose = basePose;
					pictoman->m_shadowPoseA = shadowA;
					pictoman->m_shadowPoseB = shadowB;
				}
			}
		}
	}
	m_pictoman = pictoman;
	wpCharaResetPictoman();
	g_survivalActiveFlag = 1;
	m_stateFlag = 0;
	m_paused = 0;
	m_mode = 1;
	m_pauseFlag = 0;
	m_phase = 0;
	m_phaseTimer = 0.0f;
	m_scoreState = 0;
	m_levelIndex = 0;
	m_listB.clear(0);
	m_listC.clear(0);
	wpCharaTopMenuBgmStop(g_charaBgmState, 0.0f);
}

void CSurvivalSeq::onEnter()
{
	SceGxmShaderPatcher *patcher = wpGetShaderPatcher(g_charaDisplayStorage);
	SceGxmVertexAttribute attrs[2];
	attrs[0].streamIndex = 0;
	attrs[0].offset = 0;
	attrs[0].format = 9;
	attrs[0].componentCount = 3;
	attrs[0].regIndex = wpGetProgramParameterRegIndex(
		reinterpret_cast<const SceGxmProgram *>(g_survivalVertShaderProg), "vert");
	attrs[1].streamIndex = 0;
	attrs[1].offset = 12;
	attrs[1].format = 4;
	attrs[1].componentCount = 4;
	attrs[1].regIndex = wpGetProgramParameterRegIndex(
		reinterpret_cast<const SceGxmProgram *>(g_survivalVertShaderProg), "col");

	SceGxmVertexStream stream;
	stream.stride = 16;
	stream.indexSource = 0;

	sceGxmShaderPatcherCreateVertexProgram(patcher, g_survivalVertShaderId, attrs, 2, &stream, 1,
					       &s_survivalVertProg);
	sceGxmShaderPatcherCreateFragmentProgram(
		patcher, g_survivalFragShaderId, 1, 0, NULL,
		reinterpret_cast<const SceGxmProgram *>(g_survivalFragShaderProg),
		&s_survivalFragProg);
	s_survivalMvpParam = sceGxmProgramFindParameterByName(g_survivalFragShaderProg, "mvp");
	wpCharaTopMenuBgmStop(g_charaBgmState, 1.0f);
	wpCharaSetupSurvivalCamera(NULL, NULL, NULL);
	sceMotionSetDeadband(1);
	sceMotionSetTiltCorrection(1);
	m_effectA = reinterpret_cast<uintptr_t>(wpCharaCreateEffectParam(0.5f));
	m_effectB = reinterpret_cast<uintptr_t>(wpCharaCreateStageEffect());
	onExit();
	initStage();
}

void CSurvivalSeq::onExit()
{
	wpCharaSetupResourceDir("survival");
	std::map<std::string, int> models;
	models["md001_base"] = 1;
	models["m030_stage"] = 1;
	models["m031_stage_frame"] = 1;
	models["m021_star_silver"] = 1;
	models["m020_star_gold"] = 1;
	models["m010_base"] = 4;
	models["m011_base"] = 4;
	models["m012_base"] = 4;
	models["m013_base"] = 4;
	models["m014_base"] = 4;
	models["m015_base"] = 4;
	models["m016_base"] = 4;
	models["m017_shadow"] = 128;
	models["md002_pict_sh"] = 128;
	models["m022_star_shadow"] = 128;
	models["m051_rainbow01"] = 1;
	models["m052_rainbow02"] = 1;
	models["m053_rainbow03"] = 1;
	models["m054_rainbow04"] = 1;
	models["m055_rainbow05"] = 1;
	wpCharaLoadModelMap(&m_modelDefs, "graphics/survival/", models);
	wpCharaSetBasePathStorages("sound/", "");
	wpCharaLoadSoundBank(&g_charaSndSysStorage, "WP_BB_SE.sxd", 1);
	wpCharaReloadSoundBank(reinterpret_cast<int *>(g_charaBgmState), "BGM_InGame2.sxd");
	wpCharaMenuLoadGroup(g_hintAppState, 4);
	m_digitBank = static_cast<WpMenuDigitBank *>(wpCharaCreateScoreDigits());
	m_hintIcons = static_cast<CSurvivalHintIcons *>(wpCharaCreateHintIcons());
}

void CSurvivalSeq::onPause()
{
	if (m_digitBank != NULL) {
		wpCharaReleaseDigitBank(m_digitBank);
		unsigned int *raw = reinterpret_cast<unsigned int *>(m_digitBank);
		for (int i = 1; i >= 0; i--)
			wpCharaDisplayAuxReleaseSlot(raw + 2 + i * 2 + 45);
		for (int i = 1; i >= 0; i--)
			wpCharaDisplayAuxReleaseSlot(raw + 2 + i * 2 + 41);
		for (int i = 19; i >= 0; i--)
			wpCharaDisplayAuxReleaseSlot(raw + 38 + i * 2 + 1);
		operator delete(m_digitBank);
		m_digitBank = NULL;
	}

	if (m_pictoman != NULL) {
		if (m_pictoman->m_mainPose != NULL) {
			m_renderSys.remove_instance(m_pictoman->m_mainPose);
			m_lightMain.remove_instance(m_pictoman->m_mainPose);
			WpModelPose::release(m_pictoman->m_mainPose);
			m_pictoman->m_mainPose = NULL;
		}
		if (m_pictoman->m_shadowPoseA != NULL) {
			m_renderSys.remove_instance(m_pictoman->m_shadowPoseA);
			WpModelPose::release(m_pictoman->m_shadowPoseA);
			m_pictoman->m_shadowPoseA = NULL;
		}
		if (m_pictoman->m_shadowPoseB != NULL) {
			m_renderSys.remove_instance(m_pictoman->m_shadowPoseB);
			WpModelPose::release(m_pictoman->m_shadowPoseB);
			m_pictoman->m_shadowPoseB = NULL;
		}
		operator delete(m_pictoman);
		m_pictoman = NULL;
	}

	wpCharaTopMenuBgmStop(g_charaBgmState, 1.0f);
	wpCharaSoundBankStop(&g_charaSndSysStorage, 1);
	sceMotionStopSampling();
	m_poseList.clear();
	m_poseCollection.clear();

	if (m_hintIcons != NULL) {
		operator delete(m_hintIcons);
		m_hintIcons = NULL;
	}

	SceGxmShaderPatcher *patcher = wpGetShaderPatcher(g_charaDisplayStorage);
	if (patcher != NULL) {
		sceGxmShaderPatcherReleaseVertexProgram(patcher, s_survivalVertProg);
		sceGxmShaderPatcherReleaseFragmentProgram(patcher, s_survivalFragProg);
		s_survivalVertProg = NULL;
		s_survivalFragProg = NULL;
	}
	wpCharaReleaseResourceDir("survival");
	g_survivalActiveFlag = 0;
}

void CSurvivalSeq::updateCameraFromPictoman()
{
	if (m_pictoman != NULL)
		wpCharaGetPictomanTransform(m_pictoman);
}

WpAppSceneBase *CSurvivalSeq::update()
{
	wpCharaStepSurvivalInput(this);
	wpCharaResetDualList(&m_listA);
	wpCharaResetDualList(&m_listB);
	wpCharaResetDualList(&m_listC);
	wpCharaResetDualList(&m_listD);

	if (m_paused == 0) {
		wpCharaStepSurvivalTimer(this, 1.0f / 60.0f);
		if (m_mode == 5) {
			m_phaseTimer -= 1.0f / 60.0f;
			if (m_phaseTimer < 0.0f) {
				wpCharaStepSurvivalLevel(this);
				g_charaSndSysStorage.playByName("BB_LEVEL_CHANGE", 1);
			}
		}
		wpCharaStepSurvivalEntities(this, 1.0f / 60.0f);
		wpCharaStepSurvivalCollisions(this, 1.0f / 60.0f);
		m_poseList.resetMatrices();
		m_poseCollection.resetMatrices();
	}

	if (m_mode == 8) {
		void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
		if (mem != NULL)
			return new (mem) CTopMenu2Seq();
	}
	return NULL;
}

int CSurvivalSeq::render()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);

	m_renderSys.uploadPosePalettes(cmd);
	if (m_pictoman != NULL)
		wpCharaUpdatePictomanPose(m_pictoman, cmd);

	wpCharaUpdateDualList(&m_listA, cmd);
	wpCharaUpdateDualList(&m_listB, cmd);
	if (m_stageObj != NULL)
		wpCharaRenderStageShadow(m_stageObj);
	wpCharaUpdateDualList(&m_listC, cmd);
	wpCharaUpdateDualList(&m_listD, cmd);

	wpCharaUpdateLightUniforms(&m_lightMain, cmd, &m_renderSys);
	wpCharaUpdateLightUniforms(&m_lightSub, cmd, &m_renderSys);
	wpCharaManagerBeginScene(reinterpret_cast<unsigned char *>(&g_charaHeapManager), cmd,
				 reinterpret_cast<WpCamera *>(m_renderTarget));

	display->beginScene(NULL, NULL, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));

	if (m_mode != 8) {
		wpCharaRenderSysFlushA(&m_renderSys, cmd, g_charaRenderContext);
		wpCharaSetRenderBlend(cmd, 0);
		wpCharaRenderSysFlushB(&m_renderSys, cmd, g_charaRenderContext);
		wpCharaRenderSysFlushC(&m_renderSys, cmd, g_charaRenderContext);
		cmd->emit(39, 0);

		wpCharaRenderDualList(&m_listA, cmd);
		wpCharaRenderDualList(&m_listB, cmd);
		wpCharaRenderDualList(&m_listC, cmd);
		wpCharaRenderDualList(&m_listD, cmd);

		if (m_digitBank != NULL)
			wpCharaRenderDigitBank(m_digitBank, cmd, 1, 4, m_scoreVal, 0, -1);

		wpCharaManagerFinalizeSubmit(g_charaRenderContext);

		if (m_hintIcons != NULL && m_hintIcons->m_visible != 0) {
			const SceGxmTexture *left = static_cast<const SceGxmTexture *>(
				m_hintIcons->m_blinkTimer < 1.0f ? m_hintIcons->m_texLeftA
								 : m_hintIcons->m_texLeftB);
			const SceGxmTexture *right = static_cast<const SceGxmTexture *>(
				m_hintIcons->m_blinkTimer < 1.0f ? m_hintIcons->m_texRightA
								 : m_hintIcons->m_texRightB);
			WpSprite2D leftSprite(left);
			wpCharaDrawSprite2D(&leftSprite, cmd);
			WpSprite2D rightSprite(right);
			wpCharaDrawSprite2D(&rightSprite, cmd);
		}
	}

	wpCharaRenderOverlayMenu(g_hintAppState, cmd);
	display->endScene(1);
	wpCharaManagerFinalizeSubmit(g_charaRenderContext);
	return 0;
}

extern "C" {
int sceSndxInstanceSetPan(int handle, float pan, float fadeTime);
}

extern void wpCharaDrawShadowPlane(GxmCmdBuffer *cmd, WpModelPose *pose,
				   WpShaderParams *shaderParams, const float32x4_t *pos,
				   float farDist, float radius, float scale, float alpha,
				   const float *lightPos, const float *plane, uint32_t color);
extern void wpCharaAddScorePopup(CSurvivalSeq *seq, int points, const char *seName, int kind,
				 const float32x4_t &pos);
extern void wpCharaDrawStarShadow(GxmCmdBuffer *cmd, WpShaderParams *shaderParams,
				  const float *plane, const float32x4_t *pos,
				  float nearDist, float farDist, float yaw,
				  const float *lightPos, const void *viewProj,
				  const float *colorOffset);
extern void wpMenuDigitBankDraw(WpMenuDigitBank *bank, GxmCmdBuffer *cmd, int mode, int flags,
				float x, float y, float scale, uint64_t value, int color);
extern int wpCharaPlayNarrationForce(int id);
extern int wpCharaPlayNarration(int id, unsigned char flag);
extern int wpCharaSndSysIsCurrentPlaying();

extern "C" {
void _ZN15WpQuadDrawState6updateEf(WpQuadDrawState *self, float dt);
void _ZN15WpQuadDrawState6renderEP12GxmCmdBuffer(WpQuadDrawState *self, GxmCmdBuffer *cmd);
void _ZN15WpQuadDrawStateD1Ev(WpQuadDrawState *self);
}

static inline void wpQuadDrawStateDelete(WpQuadDrawState *quad)
{
	_ZN15WpQuadDrawStateD1Ev(quad);
	operator delete(quad);
}

struct WpQuadDrawStateHeader {
	uint8_t m_opaque[0x58];
	uint8_t m_finished;
};

/* 0x81020054 */
CSurvivalScorePopup::CSurvivalScorePopup(WpMenuDigitBank *digitBank, int kind, int points,
					 float posX, float posY)
	: m_digitBank(digitBank)
	, m_posX(posX)
	, m_posY(posY)
	, m_kind(kind)
	, m_points(points)
	, m_timer(0.0f)
{
	char buf[16];
	sprintf(buf, "%d", points);
	m_label = buf;
}

/* 0x81020bea */
void CSurvivalScorePopup::update(float dt)
{
	float speed = (m_kind == 0) ? 0.6f : 0.2f;
	float life = (m_kind == 0) ? 0.5f : 1.0f;
	m_timer += dt;
	if (m_timer >= life)
		m_flags &= ~6u;
	m_posY += speed * dt;
}

/* 0x81020c50 */
void CSurvivalScorePopup::drawPassB(int pass)
{
	if (m_digitBank != NULL) {
		GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(pass);
		float px = static_cast<float>(wpNdcXToPixel(m_posX));
		float py = static_cast<float>(wpNdcYToPixel(m_posY));
		wpMenuDigitBankDraw(m_digitBank, cmd, m_kind, 5, px, py, 1.0f,
				    static_cast<uint64_t>(static_cast<int64_t>(m_points)), -1);
	}
}

/* 0x81020de2 */
void CSurvivalStar::onAdded()
{
	m_seq->m_lightMain.add_instance(m_mainPose);
	m_seq->m_renderSys.add_instance(m_mainPose);
	if (m_shadowPose != NULL) {
		m_seq->m_renderSys.add_instance(m_shadowPose);
		m_shadowPose->m_renderData = reinterpret_cast<WpLightDesc *>(&m_shaderParamsA);
	}
	if (m_wallShadowPose != NULL) {
		m_seq->m_renderSys.add_instance(m_wallShadowPose);
		m_wallShadowPose->m_renderData = reinterpret_cast<WpLightDesc *>(&m_shaderParamsB);
	}
	m_shaderParamsA.setFragmentVector(6, m_shaderSrc->m_color);
	m_shaderParamsB.setFragmentVector(6, m_shaderSrc->m_color);
}

/* 0x81020e50 */
void CSurvivalStar::update(float dt)
{
	m_timer += dt;
	const uint8_t *viewPtr = reinterpret_cast<const uint8_t *>(m_seq->m_renderTarget);
	float yaw = 0.0f;
	if (viewPtr != NULL)
		yaw = *reinterpret_cast<const float *>(viewPtr + 0xC8);
	float sinYaw = sinf(yaw);
	float cosYaw = cosf(yaw);
	float32x4_t starAxisX = { cosYaw, 0.0f, -sinYaw, 0.0f };
	float32x4_t starAxisY = { 0.0f, 1.0f, 0.0f, 0.0f };
	float32x4_t starAxisZ = { sinYaw, 0.0f, cosYaw, 0.0f };
	float32x4_t scaleVec = vdupq_n_f32(m_scale);
	m_basis[0] = vmulq_f32(starAxisX, scaleVec);
	m_basis[1] = vmulq_f32(starAxisY, scaleVec);
	m_basis[2] = vmulq_f32(starAxisZ, scaleVec);

	if (m_state == 2) {
		if (m_timer > 0.3f)
			m_flags &= ~6u;
		float ratio = m_timer / 0.3f;
		m_scale = (1.0f - ratio) + ratio * 3.0f;
	} else if (m_state == 1) {
		if (m_timer > 2.0f)
			m_flags &= ~6u;
		m_visible = (fmodf(m_timer, 0.125f) > 0.0625f) ? 1 : 0;
	} else {
		if (m_timer > 10.0f || m_target->m_state == 0) {
			m_state = 1;
			m_timer = 0.0f;
			m_visible = 1;
		}
	}

	if (m_state >= 2)
		return;

	if (m_target->m_state == 1) {
		float px = vgetq_lane_f32(m_pos, 0);
		float py = vgetq_lane_f32(m_pos, 1);
		float dx = fabsf(px - m_target->m_x);
		float dy = fabsf(py - m_target->m_y);
		float hw = m_target->m_w * 0.5f;
		float hh = m_target->m_h * 0.5f;
		bool hit;
		if (dx < hw) {
			hit = dy < hh + 10.0f;
		} else if (dy < hh) {
			hit = dx < hw + 10.0f;
		} else {
			float ex = dx - hw;
			float ey = dy - hh;
			hit = (ex * ex + ey * ey) < 100.0f;
		}
		if (hit) {
			m_state = 2;
			m_timer = 0.0f;
			m_visible = 1;
			int pts = (m_isGold != 0) ? 20 : 10;
			const char *se = (m_isGold != 0) ? "BB_GSTAR_GET" : "BB_SSTAR_GET";
			wpCharaAddScorePopup(m_seq, pts, se, 0, m_pos);
		}
	}
}

/* 0x8102120a */
void CSurvivalStar::drawMain()
{
	if (m_mainPose == NULL)
		return;
	const float32x4_t *src = reinterpret_cast<const float32x4_t *>(
		reinterpret_cast<const uint8_t *>(m_seq) + 0x368);
	float32x4_t colX = src[0];
	float32x4_t colY = src[1];
	float32x4_t colZ = src[2];
	float32x4_t outX = vmlaq_lane_f32(
		vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[0]), 0),
			       colY, vget_low_f32(m_basis[0]), 1),
		colZ, vget_high_f32(m_basis[0]), 0);
	float32x4_t outY = vmlaq_lane_f32(
		vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[1]), 0),
			       colY, vget_low_f32(m_basis[1]), 1),
		colZ, vget_high_f32(m_basis[1]), 0);
	float32x4_t outZ = vmlaq_lane_f32(
		vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[2]), 0),
			       colY, vget_low_f32(m_basis[2]), 1),
		colZ, vget_high_f32(m_basis[2]), 0);
	outX = vsetq_lane_f32(0.0f, outX, 3);
	outY = vsetq_lane_f32(0.0f, outY, 3);
	outZ = vsetq_lane_f32(0.0f, outZ, 3);
	float32x4_t posVec = vsetq_lane_f32(1.0f, m_pos, 3);
	float32x4_t *dst = reinterpret_cast<float32x4_t *>(m_mainPose->m_transform);
	dst[0] = outX;
	dst[1] = outY;
	dst[2] = outZ;
	dst[3] = posVec;
	*reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(m_mainPose) + 0x7C) =
		(m_visible != 0) ? 1u : 0u;
}

/* 0x810212c2 */
void CSurvivalStar::drawPassA(int pass)
{
	using namespace sce::Vectormath::Simd::Aos;

	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(pass);
	float colorOffset[4] = { 0.0f, 0.4f, 0.0f, 0.0f };
	const WpRenderView *view = reinterpret_cast<const WpRenderView *>(m_seq->m_renderTarget);
	Point3 targetPt(vgetq_lane_f32(m_pos, 0), vgetq_lane_f32(m_pos, 1),
			vgetq_lane_f32(m_pos, 2));
	Vector3 upVec(0.0f, 1.0f, 0.0f);
	Matrix4 vp = view->getLookAtViewProjection(targetPt, upVec);

	const float32x4_t *src = reinterpret_cast<const float32x4_t *>(
		reinterpret_cast<const uint8_t *>(m_seq) + 0x368);
	float32x4_t colX = src[0];
	float32x4_t colY = src[1];
	float32x4_t colZ = src[2];
	float32x4_t outX = vsetq_lane_f32(
		0.0f,
		vmlaq_lane_f32(
			vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[0]), 0),
				       colY, vget_low_f32(m_basis[0]), 1),
			colZ, vget_high_f32(m_basis[0]), 0),
		3);
	float32x4_t outY = vsetq_lane_f32(
		0.0f,
		vmlaq_lane_f32(
			vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[1]), 0),
				       colY, vget_low_f32(m_basis[1]), 1),
			colZ, vget_high_f32(m_basis[1]), 0),
		3);
	float32x4_t outZ = vsetq_lane_f32(
		0.0f,
		vmlaq_lane_f32(
			vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[2]), 0),
				       colY, vget_low_f32(m_basis[2]), 1),
			colZ, vget_high_f32(m_basis[2]), 0),
		3);
	float32x4_t posVec = vsetq_lane_f32(1.0f, m_pos, 3);
	float yaw = *reinterpret_cast<const float *>(
		reinterpret_cast<const uint8_t *>(view) + 0xC0);
	const float *lightPos = reinterpret_cast<const float *>(
		reinterpret_cast<const uint8_t *>(m_seq) + 0x428);

	if (m_shadowPose != NULL) {
		float plane[4] = { 0.0f, 0.0f, 1.0f, -20.0f };
		float lp[4] = { lightPos[0], lightPos[1], lightPos[2], lightPos[3] };
		wpCharaDrawStarShadow(cmd, &m_shaderParamsA, plane, &m_pos,
				      10.0f, 80.0f, yaw, lp, &vp, colorOffset);
		float32x4_t *dst = reinterpret_cast<float32x4_t *>(m_shadowPose->m_transform);
		dst[0] = outX;
		dst[1] = outY;
		dst[2] = outZ;
		dst[3] = posVec;
		*reinterpret_cast<uint32_t *>(
			reinterpret_cast<uint8_t *>(m_shadowPose) + 0x7C) =
			(m_visible != 0) ? 1u : 0u;
	}
	if (m_wallShadowPose != NULL) {
		float plane[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
		float lp[4] = { lightPos[0], lightPos[1], lightPos[2], lightPos[3] };
		wpCharaDrawStarShadow(cmd, &m_shaderParamsB, plane, &m_pos,
				      10.0f, 80.0f, yaw, lp, &vp, colorOffset);
		float32x4_t *dst = reinterpret_cast<float32x4_t *>(m_wallShadowPose->m_transform);
		dst[0] = outX;
		dst[1] = outY;
		dst[2] = outZ;
		dst[3] = posVec;
		*reinterpret_cast<uint32_t *>(
			reinterpret_cast<uint8_t *>(m_wallShadowPose) + 0x7C) =
			(m_visible != 0) ? 1u : 0u;
	}
}

/* 0x81021554 / 0x81021586 */
CSurvivalNarrationTask::~CSurvivalNarrationTask()
{
	if (m_quad != NULL) {
		wpQuadDrawStateDelete(m_quad);
		m_quad = NULL;
	}
}

/* 0x81021686 */
void CSurvivalNarrationTask::drawPassB(int pass)
{
	if (m_quad != NULL)
		_ZN15WpQuadDrawState6renderEP12GxmCmdBuffer(
			m_quad, reinterpret_cast<GxmCmdBuffer *>(pass));
}

/* 0x810215c2 */
void CSurvivalNarrationTask::update(float dt)
{
	if (m_timer < m_delay) {
		m_timer += dt;
		if (m_timer >= m_delay) {
			if (m_kind == 8) {
				g_charaSndSysStorage.playByName("COM_START", 0);
				wpCharaPlayNarrationForce(23);
			} else if (m_narrationId < 36u) {
				if (m_force != 0)
					wpCharaPlayNarrationForce(static_cast<int>(m_narrationId));
				else
					wpCharaPlayNarration(static_cast<int>(m_narrationId), 0);
			}
		}
	}
	if (m_quad != NULL) {
		WpQuadDrawStateHeader *hdr = reinterpret_cast<WpQuadDrawStateHeader *>(m_quad);
		if (hdr->m_finished != 0) {
			wpQuadDrawStateDelete(m_quad);
			m_quad = NULL;
		} else {
			_ZN15WpQuadDrawState6updateEf(m_quad, dt);
		}
	}
	if (m_quad == NULL && wpCharaSndSysIsCurrentPlaying() == 0)
		m_flags &= ~6u;
}

const float g_survivalBoundWidth = 213.3333f;
float32x4_t g_survivalGravity = { 0.0f, -240.0f, 0.0f, 0.0f };

const CSurvivalPictomanAnimInfo g_survivalPictomanAnims[13] = {
	{ 0, NULL, 0.0f, 0, 1, 0, 0 },
	{ 1, "mm001_run_i", 0.0f, 0, 1, 0, 0 },
	{ 2, "mm001_run_null_l", 0.3f, 1, 0, 1, 0 },
	{ 3, "mm001_run_fore2_l", 0.3f, 1, 0, 1, 0 },
	{ 4, "mm001_run_back_l", 0.3f, 1, 0, 1, 0 },
	{ 5, "mm001_run_fore_l", 0.3f, 1, 0, 1, 0 },
	{ 6, "mm001_dam_i", 0.0f, 0, 1, 1, 0 },
	{ 7, "mm001_dam_l", 0.0f, 1, 1, 0, 0 },
	{ 8, "mm001_dam_o", 0.0f, 0, 1, 0, 0 },
	{ 9, "mm001_jump_i", 0.0f, 0, 0, 1, 0 },
	{ 10, "mm001_jump_l", 0.0f, 0, 0, 1, 0 },
	{ 11, "mm001_jump_o", 0.0f, 0, 0, 1, 0 },
	{ 12, "mm001_run_null_l", 0.3f, 1, 1, 0, 0 },
};

/* 0x8104a452 */
__attribute__((noinline)) CSurvivalTask::CSurvivalTask()
{
	m_flags |= 7u;
}

/* 0x8101eac0 */
CSurvivalBall::CSurvivalBall(CSurvivalSeq *seq, WpModelPose *mainPose, WpModelPose *shadowPose,
			     WpModelPose *wallShadowPose, float32x4_t pos, float32x4_t vel,
			     float radius, uint32_t color)
	: m_seq(seq)
	, m_target(reinterpret_cast<CSurvivalTargetRect *>(&seq->m_stageState))
	, m_mainPose(mainPose)
	, m_shadowPose(shadowPose)
	, m_wallShadowPose(wallShadowPose)
	, m_color(color)
{
	float32x4_t row0 = { 1.0f, 0.0f, 0.0f, 0.0f };
	float32x4_t row1 = { 0.0f, 1.0f, 0.0f, 0.0f };
	float32x4_t row2 = { 0.0f, 0.0f, 1.0f, 0.0f };
	m_basis[0] = row0;
	m_basis[1] = row1;
	m_basis[2] = row2;
	m_pos = pos;
	m_vel = vel;
	m_radius = radius;
	m_timeToBound = 0.0f;
	m_prevAngle = wpDegToFixedAngle(90.0f);
	m_spinAngle = 0.0f;
	m_spinTarget = 0.0f;
	m_scored = 0;
	m_boundSeName = NULL;

	float gy = vgetq_lane_f32(g_survivalGravity, 1);
	float vy = vgetq_lane_f32(m_vel, 1);
	float py = vgetq_lane_f32(m_pos, 1);
	float disc = vy * vy - (gy * 2.0f) * (py - m_radius);
	m_timeToBound = (-vy - sqrtf(disc)) / gy;

	if (radius < 12.0f) {
		m_boundSeName = "BB_BALL_BOUND_HIGH";
	} else if (radius < 18.0f) {
		m_boundSeName = "BB_BALL_BOUND_MID";
	} else {
		m_boundSeName = "BB_BALL_BOUND";
	}
}

/* 0x81020906 */
void CSurvivalBall::onAdded()
{
	if (m_mainPose != NULL) {
		m_seq->m_lightMain.add_instance(m_mainPose);
		m_seq->m_renderSys.add_instance(m_mainPose);
	}
	const uint8_t *paramA = reinterpret_cast<const uint8_t *>(m_seq->m_effectA) + 8;
	const uint8_t *paramB = reinterpret_cast<const uint8_t *>(m_seq->m_effectB) + 8;
	m_shaderParamsA.setVertexVector(0, paramA);
	m_shaderParamsA.setFragmentVector(5, paramA);
	m_shaderParamsA.setFragmentVector(6, paramB);
	m_shaderParamsB.setVertexVector(0, paramA);
	m_shaderParamsB.setFragmentVector(5, paramA);
	m_shaderParamsB.setFragmentVector(6, paramB);
	if (m_shadowPose != NULL) {
		m_seq->m_renderSys.add_instance(m_shadowPose);
		m_shadowPose->m_renderData = reinterpret_cast<WpLightDesc *>(&m_shaderParamsA);
	}
	if (m_wallShadowPose != NULL) {
		m_seq->m_renderSys.add_instance(m_wallShadowPose);
		m_wallShadowPose->m_renderData = reinterpret_cast<WpLightDesc *>(&m_shaderParamsB);
	}
}

/* 0x810209be */
void CSurvivalBall::drawMain()
{
	if (m_mainPose == NULL)
		return;
	const float32x4_t *src = reinterpret_cast<const float32x4_t *>(
		reinterpret_cast<const uint8_t *>(m_seq) + 0x368);
	float32x4_t colX = src[0];
	float32x4_t colY = src[1];
	float32x4_t colZ = src[2];
	float32x4_t outX = vmlaq_lane_f32(
		vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[0]), 0),
			       colY, vget_low_f32(m_basis[0]), 1),
		colZ, vget_high_f32(m_basis[0]), 0);
	float32x4_t outY = vmlaq_lane_f32(
		vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[1]), 0),
			       colY, vget_low_f32(m_basis[1]), 1),
		colZ, vget_high_f32(m_basis[1]), 0);
	float32x4_t outZ = vmlaq_lane_f32(
		vmlaq_lane_f32(vmulq_lane_f32(colX, vget_low_f32(m_basis[2]), 0),
			       colY, vget_low_f32(m_basis[2]), 1),
		colZ, vget_high_f32(m_basis[2]), 0);
	outX = vsetq_lane_f32(0.0f, outX, 3);
	outY = vsetq_lane_f32(0.0f, outY, 3);
	outZ = vsetq_lane_f32(0.0f, outZ, 3);
	float32x4_t posVec = vsetq_lane_f32(1.0f, m_pos, 3);
	float32x4_t *dst = reinterpret_cast<float32x4_t *>(m_mainPose->m_transform);
	dst[0] = outX;
	dst[1] = outY;
	dst[2] = outZ;
	dst[3] = posVec;
}

/* 0x81020a66 */
void CSurvivalBall::drawPassA(int pass)
{
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(pass);
	float scale = m_radius / 10.0f;
	const float *lightPos = reinterpret_cast<const float *>(
		reinterpret_cast<const uint8_t *>(m_seq) + 0x428);
	if (m_shadowPose != NULL) {
		float plane[4] = { 0.0f, 0.0f, 1.0f, -19.8f };
		float lp[4] = { lightPos[0], lightPos[1], lightPos[2], lightPos[3] };
		wpCharaDrawShadowPlane(cmd, m_shadowPose, &m_shaderParamsA, &m_pos,
				       80.0f, m_radius, scale, 0.5f, lp, plane, m_color);
	}
	if (m_wallShadowPose != NULL) {
		float plane[4] = { 0.0f, 1.0f, 0.0f, 0.2f };
		float lp[4] = { lightPos[0], lightPos[1], lightPos[2], lightPos[3] };
		wpCharaDrawShadowPlane(cmd, m_wallShadowPose, &m_shaderParamsB, &m_pos,
				       80.0f, m_radius, scale, 0.5f, lp, plane, m_color);
	}
}

static inline void survivalAddScore(CSurvivalSeq *seq, int delta)
{
	CSurvivalPictoman *pm = seq->m_pictoman;
	if (pm != NULL && g_survivalPictomanAnims[pm->m_animId].m_blockScore == 0 &&
	    pm->m_damaged == 0) {
		uint32_t score = seq->m_scoreVal + static_cast<uint32_t>(delta);
		if (score > 99990u)
			score = 99990u;
		seq->m_scoreVal = score;
		if (score > static_cast<uint32_t>(reinterpret_cast<uintptr_t>(seq->m_digitBank)))
			seq->m_digitBank = reinterpret_cast<WpMenuDigitBank *>(
				static_cast<uintptr_t>(score));
	}
}

/* 0x810203b8 */
void CSurvivalBall::update(float dt)
{
	float32x4_t grav = g_survivalGravity;
	float32x4_t half = vdupq_n_f32(0.5f);
	if (m_timeToBound <= dt) {
		float dtBefore = m_timeToBound;
		float32x4_t velMid = vmlaq_n_f32(m_vel, grav, dtBefore);
		float32x4_t posMid = vmlaq_n_f32(
			vmlaq_n_f32(m_pos, m_vel, dtBefore),
			vmulq_n_f32(vmulq_f32(grav, half), dtBefore), dtBefore);
		velMid = vsetq_lane_f32(-vgetq_lane_f32(velMid, 1), velMid, 1);
		float dtAfter = dt - dtBefore;
		float32x4_t velNext = vmlaq_n_f32(velMid, grav, dtAfter);
		float32x4_t posNext = vmlaq_n_f32(
			vmlaq_n_f32(posMid, velMid, dtAfter),
			vmulq_n_f32(vmulq_f32(grav, half), dtAfter), dtAfter);
		m_vel = velNext;
		m_pos = posNext;

		float gy = vgetq_lane_f32(grav, 1);
		float vy = vgetq_lane_f32(velNext, 1);
		float py = vgetq_lane_f32(posNext, 1);
		float disc = vy * vy - (gy * 2.0f) * (py - m_radius);
		m_timeToBound = (-vy - sqrtf(disc)) / gy;

		int handle = g_charaSndSysStorage.playByName(m_boundSeName, 1);
		float pan = fminf(vgetq_lane_f32(m_pos, 0) / 600.0f, 0.25f);
		sceSndxInstanceSetPan(handle, pan, 1.0f);
	} else {
		m_vel = vmlaq_n_f32(m_vel, grav, dt);
		m_pos = vmlaq_n_f32(
			vmlaq_n_f32(m_pos, m_vel, dt),
			vmulq_n_f32(vmulq_f32(grav, half), dt), dt);
		m_timeToBound -= dt;
	}

	float scale = m_radius / 10.0f;
	float32x4_t basisX = { scale, 0.0f, 0.0f, 0.0f };
	float32x4_t basisY = { 0.0f, scale, 0.0f, 0.0f };
	float32x4_t basisZ = { 0.0f, 0.0f, scale, 0.0f };
	m_basis[0] = basisX;
	m_basis[1] = basisY;
	m_basis[2] = basisZ;

	float px = vgetq_lane_f32(m_pos, 0);
	float py = vgetq_lane_f32(m_pos, 1);
	if (px + m_radius < g_survivalBoundWidth * -0.7f)
		m_flags &= ~6u;

	float hitRadius = m_radius * 0.75f;
	if (m_target->m_state == 1) {
		float dx = fabsf(px - m_target->m_x);
		float dy = fabsf(py - m_target->m_y);
		float hw = m_target->m_w * 0.5f;
		float hh = m_target->m_h * 0.5f;
		bool hit;
		if (dx < hw) {
			hit = dy < hh + hitRadius;
		} else if (dy < hh) {
			hit = dx < hw + hitRadius;
		} else {
			float ex = dx - hw;
			float ey = dy - hh;
			hit = (ex * ex + ey * ey) < (hitRadius * hitRadius);
		}
		if (hit)
			m_target->m_state = 2;
	}

	if (m_seq->m_pictoman != NULL) {
		short ang = wpAtan2FixedAngle(m_target->m_x - px, m_target->m_y - py);
		short diff = wpFixedAngleDiff(m_prevAngle, ang);
		float deg = wpFixedAngleToDeg(diff);
		m_prevAngle = ang;
		m_spinAngle += deg;

		if (m_spinAngle > m_spinTarget + 405.0f) {
			m_spinTarget += 360.0f;
			float base = ((m_radius * m_radius - 100.0f) * 16.0f) / 300.0f + 5.0f;
			int pts = static_cast<int>(fminf(fmaxf(base, 5.0f), 20.0f) * 3.0f) * 10;
			if (pts > 0) {
				float32x4_t targetPos = { m_target->m_x, m_target->m_y, 0.0f, 0.0f };
				float32x4_t popupPos = vmlaq_n_f32(m_pos, vsubq_f32(targetPos, m_pos), 0.33f);
				wpCharaAddScorePopup(m_seq, pts, "BB_POINT_GET", 1, popupPos);
			}
		} else if (m_spinAngle < m_spinTarget - 45.0f) {
			m_spinTarget -= 360.0f;
			float base = ((m_radius * m_radius - 100.0f) * 16.0f) / 300.0f + 5.0f;
			int pts = static_cast<int>(fminf(fmaxf(base, 5.0f), 20.0f)) * 10;
			if (pts > 0) {
				float32x4_t targetPos = { m_target->m_x, m_target->m_y, 0.0f, 0.0f };
				float32x4_t popupPos = vmlaq_n_f32(m_pos, vsubq_f32(targetPos, m_pos), 0.33f);
				wpCharaAddScorePopup(m_seq, pts, "BB_POINT_GET", 1, popupPos);
			}
		}

		if (m_scored == 0 && (m_spinAngle > 185.0f || m_spinAngle < -185.0f)) {
			m_scored = 1;
			survivalAddScore(m_seq, 10);
		}
	}
}

WpAppSceneBase *wpCreateBbSeq(int arg)
{
	(void)arg;
	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CSurvivalSeq), false);
	if (mem != NULL)
		return new (mem) CSurvivalSeq();
	return NULL;
}
