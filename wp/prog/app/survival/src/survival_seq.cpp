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

WpAppSceneBase *wpCreateBbSeq(int arg)
{
	(void)arg;
	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CSurvivalSeq), false);
	if (mem != NULL)
		return new (mem) CSurvivalSeq();
	return NULL;
}
