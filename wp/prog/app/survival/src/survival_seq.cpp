#include "survival_seq.h"
#include "render_queue.h"

#include <kernel.h>
#include <math.h>
#include <motion.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include <string.h>
#include <vectormath.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "menu.h"
#include "sh_heap.h"
#include "shd_patcher.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"
#include "touch_sys.h"

#include <map>
#include <string>

extern SndSys g_charaSndSysStorage;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_charaRenderContext[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaBgmState[];
unsigned char g_survivalActiveFlag;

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
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern void wpCharaLoadModelMap(WpModelDefineList *list, const char *dir,
				const std::map<std::string, int> &modelMap);
extern void wpMenuDigitBankReset(WpMenuDigitBank *bank);
extern void wpMenuDigitBankLoad(WpMenuDigitBank *bank);
extern WpModelPose *wpCreateNamedModelPose(WpModelDefineList *list, const char *name);
extern WpModelDefineRecord *wpFindModelDefine(WpModelDefineList *list, const char *name);
extern unsigned int *wpCharaFindSkeleton(WpModelDefineList *list, const char *name);
extern WpModelPose *wpCreateModelPose(WpModelDefineRecord *record);
extern void wpCharaUpdateLightUniforms(RenderLightSystem *light, GxmCmdBuffer *cmd,
				       const void *viewMat);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaSetRenderBlend(GxmCmdBuffer *cmd, int mode);
extern void wpCharaUpdateDualList(CSurvivalDualList *list, GxmCmdBuffer *cmd);
extern void wpCharaRenderDualList(CSurvivalDualList *list, GxmCmdBuffer *cmd);
extern void wpCharaInitSurvivalLight(RenderLightSystem *light);
void wpCharaSetupSurvivalCamera(void *camA, void *camB, void *camC);
static float g_survivalCamHalfWidth = 213.33333f;

/* 0x8101ec82 */
__attribute__((noinline))
void wpCharaSetupSurvivalCamera(void *camA, void *camB, void *camC)
{
	using namespace sce::Vectormath::Simd::Aos;
	const float fov = wpDegToRad(20.0f);
	const float pitch = wpDegToRad(30.0f);
	const float halfFov = fov * 0.5f;
	const float dist = (185.0f / (sinf(fov) * 2.0f)) * 2.0f;
	const float alpha = (1.5707964f - halfFov) - pitch;
	const float zDist = dist * sinf(alpha);
	const float yDist = dist * sinf((3.1415927f - fov) - alpha);
	const float eyeY = (yDist * sinf(halfFov)) / sinf((3.1415927f - halfFov) - alpha);
	const float targetY = yDist * sinf(halfFov + alpha);
	(void)targetY;
	const float targetZ = 40.0f - yDist * cosf(alpha);
	const float eyeZ = yDist * sinf(alpha);

	Vector3 eye(0.0f, eyeY - 40.0f, 0.0f);
	Vector3 target(0.0f, eyeZ, targetZ);
	Vector3 up(0.0f, 1.0f, 0.0f);
	Vector3 vz = normalize(eye - target);
	Vector3 vx = normalize(cross(up, vz));
	Vector3 vy = cross(vz, vx);
	Matrix4 view = orthoInverse(Matrix4(
		Vector4(vx, 0.0f),
		Vector4(vy, 0.0f),
		Vector4(vz, 0.0f),
		Vector4(eye, 1.0f)));
	*static_cast<Matrix4 *>(camB) = view;
	*static_cast<Matrix4 *>(camA) = orthoInverse(view);
	*static_cast<Matrix4 *>(camC) = Matrix4::perspective(fov, 16.0f / 9.0f, 0.1f, 32768.0f);
	g_survivalCamHalfWidth = (zDist * 2.0f) * tanf((halfFov * 16.0f) / 9.0f);
}
extern void *wpCharaCreateStageEffect();
extern void wpCharaUpdatePictomanPose(void *pictoman, GxmCmdBuffer *cmd);
extern void wpCharaRenderStageShadow(void *stage);
extern unsigned int wpGetProgramParameterRegIndex(const SceGxmProgram *prog, const char *name);
extern void wpCharaDrawSprite2D(WpSprite2D *sprite, GxmCmdBuffer *cmd);

unsigned int g_survivalVertShaderId;
unsigned int g_survivalFragShaderId;
unsigned char g_survivalVertShaderProg[0x100];
unsigned char g_survivalFragShaderProg[0x100];
float g_survivalStageWidth;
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

extern void *wpCharaFindAnimation(WpModelDefineList *list, const char *name);
extern const CSurvivalPictomanAnimInfo g_survivalPictomanAnims[13];

void CSurvivalSeq::loadResources(WpModelDefineList *models, std::vector<const char *> *names)
{
	names->resize(13);
	for (unsigned int i = 0; i < 13; ++i) {
		(*names)[i] = NULL;
		if (g_survivalPictomanAnims[i].m_name != NULL) {
			(*names)[i] = reinterpret_cast<const char *>(
				wpCharaFindAnimation(models, g_survivalPictomanAnims[i].m_name));
			if ((*names)[i] == NULL)
				printf("[warning] psinfo_setup() %s unfound\n",
				       g_survivalPictomanAnims[i].m_name);
		}
	}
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
					new (pictoman) CSurvivalPictoman(this, basePose, skel, shadowA, shadowB);
				}
			}
		}
	}
	m_pictoman = pictoman;
	sceSndxInstanceSetMasterVolume(1.0f);
	g_survivalActiveFlag = 1;
	m_stateFlag = 0;
	m_paused = 0;
	m_mode = 1;
	m_pauseFlag = 0;
	if (m_pictoman != NULL) {
		uint8_t *pm = reinterpret_cast<uint8_t *>(m_pictoman);
		int prevState = *reinterpret_cast<const int *>(pm + 0x1B8);
		if (prevState != 1) {
			float prevTimer = *reinterpret_cast<const float *>(pm + 0x1C4);
			*reinterpret_cast<int *>(pm + 0x1B8) = 1;
			*reinterpret_cast<int *>(pm + 0x1C0) = 0;
			*reinterpret_cast<float *>(pm + 0x1C8) = prevTimer;
			*reinterpret_cast<float *>(pm + 0x1C4) = 0.0f;
			*reinterpret_cast<int *>(pm + 0x1B0) = 0;
			*reinterpret_cast<int *>(pm + 0x1AC) = 0;
			*reinterpret_cast<float *>(pm + 0x1A8) = 40.0f + g_survivalStageWidth * 0.5f;
			pm[0x1B4] = 1u;
			pm[0x1B5] = 0u;
			*reinterpret_cast<int *>(pm + 0x1BC) = 0;
		}
	}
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
	m_effectA = reinterpret_cast<uintptr_t>(wpCreateShadowLutTexture(0.5f));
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
	g_charaSndSysStorage.loadResource("WP_BB_SE.sxd", 1);
	wpCharaReloadSoundBank(reinterpret_cast<int *>(g_charaBgmState), "BGM_InGame2.sxd");
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->loadGroup(4);
	m_digitBank = new WpMenuDigitBank();
	if (m_digitBank != NULL) {
		wpMenuDigitBankReset(m_digitBank);
		wpMenuDigitBankLoad(m_digitBank);
	}
}

void CSurvivalSeq::onPause()
{
	if (m_digitBank != NULL) {
		m_digitBank->release();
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
	g_charaSndSysStorage.releaseResource(1);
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

WpAppSceneBase *CSurvivalSeq::update()
{
	updateInput();
	m_listA.flush();
	m_listB.flush();
	m_listC.flush();
	m_listD.flush();

	const float dt = 1.0f / 60.0f;
	if (m_paused == 0) {
		bool isIntro = (m_mode == 2);
		updatePhase();
		if (m_mode == 5) {
			m_phaseTimer -= dt;
			if (m_phaseTimer < 0.0f) {
				spawnBall(0.0f, 0.0f);
				g_charaSndSysStorage.playByName("BB_LEVEL_CHANGE", 1);
			}
		}
		spawnStar(dt);
		m_poseList.resetMatrices();
		m_poseCollection.resetMatrices();
		if (m_pictoman != NULL) {
			if (isIntro)
				reinterpret_cast<CSurvivalInputState *>(m_pictoman->m_input)->update();
			else
				m_pictoman->update(dt);
			float32x4_t pmMat[3];
			reinterpret_cast<const CSurvivalInputState *>(m_pictoman->m_input)->toMatrix(pmMat);
			updateLightPos(pmMat);
		}
		m_listA.update(dt);
		m_listB.update(dt);
		m_listC.update(dt);
		m_listD.update(dt);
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
		reinterpret_cast<CSurvivalPictoman *>(m_pictoman)->render(cmd);

	m_listA.drawMain();
	m_listA.drawPassA(reinterpret_cast<int>(cmd));
	m_listB.drawMain();
	m_listB.drawPassA(reinterpret_cast<int>(cmd));
	if (m_stageObj != NULL)
		reinterpret_cast<CSurvivalStarLight *>(m_stageObj)->update();
	m_listC.drawMain();
	m_listC.drawPassA(reinterpret_cast<int>(cmd));
	m_listD.drawMain();
	m_listD.drawPassA(reinterpret_cast<int>(cmd));

	m_lightMain.update(cmd, reinterpret_cast<const WpMat4 *>(&m_renderSys));
	m_lightSub.update(cmd, reinterpret_cast<const WpMat4 *>(&m_renderSys));
	m_renderSys.renderViews(display, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext),
				reinterpret_cast<WpRenderTarget *>(m_renderTarget));

	display->beginScene(NULL, NULL, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));

	if (m_mode != 8) {
		m_renderSys.renderObjects(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
		wpRenderFadeQuad(cmd, 0.75f, 0);
		m_renderSys.renderObjectsAlt(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
		m_renderSys.renderGauges(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
		cmd->emit(39, 0);

		m_listA.drawPassB(reinterpret_cast<int>(cmd));
		m_listB.drawPassB(reinterpret_cast<int>(cmd));
		m_listC.drawPassB(reinterpret_cast<int>(cmd));
		m_listD.drawPassB(reinterpret_cast<int>(cmd));

		if (m_digitBank != NULL)
			m_digitBank->draw(cmd, 1, 4, 20.0f, 20.0f, 1.0f,
					  static_cast<uint64_t>(m_scoreVal), 0xFFFFFFFFu);

		wpCharaManagerFinalizeSubmit(g_charaRenderContext);

		if (m_hintIcons != NULL && m_hintIcons->m_visible != 0) {
			const SceGxmTexture *left = static_cast<const SceGxmTexture *>(
				m_hintIcons->m_blinkTimer < 1.0f ? m_hintIcons->m_texLeftA
								 : m_hintIcons->m_texLeftB);
			const SceGxmTexture *right = static_cast<const SceGxmTexture *>(
				m_hintIcons->m_blinkTimer < 1.0f ? m_hintIcons->m_texRightA
								 : m_hintIcons->m_texRightB);
			WpSprite2D leftSprite(left);
			leftSprite.draw(cmd, -0.5f, 0.25f);
			WpSprite2D rightSprite(right);
			rightSprite.draw(cmd, 0.5f, 0.25f);
		}
	}

	reinterpret_cast<WpAppMenu *>(g_hintAppState)->render(cmd);
	display->endScene(1);
	wpCharaManagerFinalizeSubmit(g_charaRenderContext);
	return 0;
}

extern "C" {
int sceSndxInstanceSetPan(int handle, float pan, float fadeTime);
}

extern int wpCharaSetupCausticShadow(GxmCmdBuffer *cmd,
				     sce::Vectormath::Simd::Aos::Matrix4 *outWorld,
				     WpShaderParams *params,
				     const sce::Vectormath::Simd::Aos::Vector4 *targetPos,
				     const sce::Vectormath::Simd::Aos::Vector4 *lightPos,
				     const sce::Vectormath::Simd::Aos::Vector4 *lightColor,
				     float height, float radius, float scale, float planeY,
				     unsigned int tintRgb);
void wpCharaAddScorePopup(CSurvivalSeq *seq, int points, const char *seName, int kind,
			  const float32x4_t &pos);
extern void wpCharaSetupStarCaustic(GxmCmdBuffer *cmd, WpShaderParams *params,
				    const sce::Vectormath::Simd::Aos::Vector4 *planeColor,
				    const sce::Vectormath::Simd::Aos::Vector4 *targetPos,
				    const sce::Vectormath::Simd::Aos::Vector4 *lightPos,
				    float height, float radius, float falloff,
				    const sce::Vectormath::Simd::Aos::Matrix4 *projMat,
				    const sce::Vectormath::Simd::Aos::Vector4 *tintVec);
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
		m_digitBank->draw(cmd, m_kind, 5, px, py, 1.0f,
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
		sce::Vectormath::Simd::Aos::Vector4 plane(0.0f, 0.0f, 1.0f, -20.0f);
		sce::Vectormath::Simd::Aos::Vector4 lp(lightPos[0], lightPos[1], lightPos[2], lightPos[3]);
		sce::Vectormath::Simd::Aos::Vector4 target(m_pos);
		sce::Vectormath::Simd::Aos::Vector4 tint(colorOffset[0], colorOffset[1], colorOffset[2], colorOffset[3]);
		wpCharaSetupStarCaustic(cmd, &m_shaderParamsA, &plane, &target, &lp,
					10.0f, 80.0f, yaw,
					reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(&vp),
					&tint);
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
		sce::Vectormath::Simd::Aos::Vector4 plane(0.0f, 1.0f, 0.0f, 0.0f);
		sce::Vectormath::Simd::Aos::Vector4 lp(lightPos[0], lightPos[1], lightPos[2], lightPos[3]);
		sce::Vectormath::Simd::Aos::Vector4 target(m_pos);
		sce::Vectormath::Simd::Aos::Vector4 tint(colorOffset[0], colorOffset[1], colorOffset[2], colorOffset[3]);
		wpCharaSetupStarCaustic(cmd, &m_shaderParamsB, &plane, &target, &lp,
					10.0f, 80.0f, yaw,
					reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(&vp),
					&tint);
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

extern const CSurvivalPictomanAnimInfo g_survivalPictomanAnims[13] = {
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

extern const char *const g_survivalBallModels[7] = {
	"m010_base",
	"m011_base",
	"m012_base",
	"m013_base",
	"m014_base",
	"m015_base",
	"m016_base",
};

extern const uint32_t g_survivalBallColors[7] = {
	0x00aad0ca, 0x00a0aed8, 0x00a2ca9a, 0x00b888a0,
	0x00a8aca5, 0x00c0a4a5, 0x00e4a68c,
};

extern int wpCharaTopMenuBgmStart(void *state);
extern int wpCharaTopMenuBgmSetVolume(void *state, float volume);
extern WpQuadDrawState *wpCharaCreateQuadDrawState(RenderSystem *renderSys,
						   void *defs, int kind);
extern void wpMenuSetResultTime(WpAppMenu *menu, int appId, uint64_t time);
unsigned char g_charaBgmStartedFlag;
extern float wpDegToRad(float deg);
extern TouchSys g_touchSys;
extern unsigned char g_trophyDialogState[];
extern void *wpTrophyDialogStateInit(void *storage);
extern "C" int wpCharaTrophyRequest(CharaTrophyRequestState *state, int trophyId);
extern void wpModelPoseApplyWorldMatrices(WpModelPose *pose, const sce::Vectormath::Simd::Aos::Matrix4 *worldMatrices);

struct CSurvivalAnimEntry {
	uint32_t m_reserved;
	float m_duration;
};

struct CSurvivalMenuEvent {
	uint32_t m_kind;
	uint32_t m_action;
	uint32_t m_button;
	uint32_t m_extra[2];
};

static inline void pictomanSetAnim(CSurvivalPictoman *pm, int animId)
{
	if (pm->m_animId != animId) {
		pm->m_prevAnimId = pm->m_animId;
		pm->m_animId = animId;
		pm->m_stateTimer = 0.0f;
		pm->m_prevAnimTime = pm->m_animTime;
		pm->m_animTime = 0.0f;
	}
}

static inline void pictomanTriggerMiss(CSurvivalPictoman *pm)
{
	if (pm->m_animId == 6)
		return;
	pictomanSetAnim(pm, 6);
	g_charaSndSysStorage.playByName("BB_MISS", 1);
	pm->m_onGround = 0;
	pm->m_velY = 160.0f;
	CSurvivalSeq *seq = pm->m_owner;
	wpCharaTopMenuBgmStop(g_charaBgmState, 1.0f);
	seq->m_phase = 6;
	if (seq->m_scoreVal >= 500u)
		wpCharaTrophyRequest(reinterpret_cast<CharaTrophyRequestState *>(wpTrophyDialogStateInit(g_trophyDialogState)), 10);
	WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
	menu->startApp("bb_result");
	wpMenuSetResultTime(menu, 4, seq->m_scoreVal);
}

static inline void pictomanChooseRunAnim(CSurvivalPictoman *pm, uint16_t buttons)
{
	if (pm->m_damaged != 0)
		pictomanSetAnim(pm, 12);
	else if ((buttons & 2u) != 0)
		pictomanSetAnim(pm, 5);
	else if ((buttons & 4u) != 0)
		pictomanSetAnim(pm, 3);
	else if ((buttons & 8u) != 0)
		pictomanSetAnim(pm, 4);
	else
		pictomanSetAnim(pm, 2);
}

/* 0x8102169e */
void wpCharaInitSurvivalLight(RenderLightSystem *light)
{
	WpLightSource *src = reinterpret_cast<WpLightSource *>(light);
	float32x4_t dirRaw = { 0.0f, -1.0f, -1.0f, -1.0f };
	float32x4_t dirSq = vmulq_f32(dirRaw, dirRaw);
	float32x2_t lenSq = vadd_f32(
		vpadd_f32(vget_low_f32(dirSq), vget_low_f32(dirSq)),
		vdup_lane_f32(vget_high_f32(dirSq), 0));
	float32x4_t lenSqVec = vdupq_lane_f32(lenSq, 0);
	float32x4_t est = vrsqrteq_f32(lenSqVec);
	est = vmulq_f32(est, vrsqrtsq_f32(vmulq_f32(est, est), lenSqVec));
	est = vmulq_f32(est, vrsqrtsq_f32(vmulq_f32(est, est), lenSqVec));
	float32x4_t lightDir = vmulq_f32(
		(float32x4_t){ 0.0f, -1.0f, -1.0f, 0.0f }, est);
	float32x4_t primaryColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	src->setPrimary(lightDir, primaryColor);

	float32x4_t secDir = { 0.0f, 1.0f, 0.0f, 0.0f };
	float32x4_t secColorA = { 0.0f, 0.0f, 0.0f, 0.0f };
	float32x4_t secColorB = { 0.05f, 0.05f, 0.05f, 0.05f };
	src->setSecondary(secDir, secColorA, secColorB);

	float32x4_t posVec = { -5777.0f, 5777.0f, 5777.0f, 0.0f };
	float32x4_t posColor = { 0.5f, 0.5f, 0.5f, 0.5f };
	src->setPosition(posVec, posColor, 0.0f, 0.0f);
}

extern int wpCharaSubBegin(void *subObject, int count);
extern int wpCharaSubEnd(void *subObject, int count);
extern int wpCharaSubGetState(void *subObject, CharaSubTrackBounds *bounds, int back);
extern void wpCharaAnimEval(void *channelPtr, void *posePtr, void *poseOut, float time);
extern void wpCharaPoseBlend(void *ctrl, int dstIndex, int firstIndex,
			     int secondIndex, float rate, int flag);
extern void wpCharaEvalSkinMatrices(void *blendBuf, unsigned int poseFirst, float *outMatrices,
				    unsigned short *parentIndices, int count);

struct CSurvivalSkelHeader {
	uint8_t m_opaque[0x3C];
	int m_jointCount;
	unsigned short m_parentIndices[1];
};

/* 0x81024c1e */
void CSurvivalPictoman::update(float dt)
{
	if (m_player != NULL) {
		CSurvivalReplayBuf *buf = m_player->m_buf;
		uint32_t cursor = m_player->m_cursor;
		if (cursor < buf->m_count) {
			for (int i = 0; i < 6; i++)
				m_input[i] = buf->m_frames[cursor][i];
			m_player->m_cursor = cursor + 1;
		}
	} else {
		reinterpret_cast<CSurvivalInputState *>(m_input)->update();
		if (m_recorder != NULL) {
			CSurvivalReplayBuf *buf = m_recorder->m_buf;
			uint32_t count = buf->m_count;
			if (count < 3600u) {
				for (int i = 0; i < 6; i++)
					buf->m_frames[count][i] = m_input[i];
				buf->m_count = count + 1;
			}
		}
	}

	updateState(dt);

	int curAnim = m_animId;
	if (g_survivalPictomanAnims[curAnim].m_allowChain != 0) {
		m_posX += static_cast<float>(static_cast<int16_t>(m_input[1])) * dt;
	} else if (curAnim == 6 || curAnim == 7) {
		m_posX += dt * -70.0f;
	}
	if (curAnim != 1) {
		float clamped = fmaxf(m_posX, g_survivalBoundWidth * -0.5f);
		m_posX = fminf(clamped, g_survivalBoundWidth * 0.5f);
		curAnim = m_animId;
	}

	CSurvivalSeq *seq = m_owner;
	CSurvivalAnimEntry *const *animTable =
		*reinterpret_cast<CSurvivalAnimEntry *const *const *>(
			reinterpret_cast<const uint8_t *>(seq) + 0x43C);
	CSurvivalAnimEntry *curEntry = animTable[curAnim];
	CSurvivalAnimEntry *prevEntry = animTable[m_prevAnimId];

	if (curEntry != NULL) {
		wpCharaSubBegin(m_motionCtrl, 1);
		CharaSubTrackBounds curBounds;
		wpCharaSubGetState(m_motionCtrl, &curBounds, 0);
		float curTime;
		if (g_survivalPictomanAnims[m_animId].m_looping != 0)
			curTime = fmodf(m_animTime, curEntry->m_duration);
		else
			curTime = fminf(m_animTime, curEntry->m_duration);
		wpCharaAnimEval(curEntry, m_skel, &curBounds, curTime);

		if (prevEntry != NULL && m_animTime < g_survivalPictomanAnims[m_animId].m_blendTime) {
			wpCharaSubBegin(m_motionCtrl, 1);
			CharaSubTrackBounds prevBounds;
			wpCharaSubGetState(m_motionCtrl, &prevBounds, 0);
			float prevTime;
			if (g_survivalPictomanAnims[m_prevAnimId].m_looping != 0)
				prevTime = fmodf(m_prevAnimTime, prevEntry->m_duration);
			else
				prevTime = fminf(m_prevAnimTime, prevEntry->m_duration);
			wpCharaAnimEval(prevEntry, m_skel, &prevBounds, prevTime);
			float blendRate = fminf(
				m_animTime / g_survivalPictomanAnims[m_animId].m_blendTime, 1.0f);
			wpCharaPoseBlend(m_motionCtrl, 1, 0, 1, blendRate, 0);
			wpCharaSubEnd(m_motionCtrl, 1);
		}

		CSurvivalSkelHeader *skelHdr = reinterpret_cast<CSurvivalSkelHeader *>(m_skel);
		wpCharaEvalSkinMatrices(m_jointMats, curBounds.m_baseOffset,
					reinterpret_cast<float *>(m_skinBuf),
					skelHdr->m_parentIndices, skelHdr->m_jointCount);
		wpCharaSubEnd(m_motionCtrl, 1);

		curAnim = m_animId;
		if (g_survivalPictomanAnims[curAnim].m_allowChain != 0 && m_onGround != 0) {
			float step = static_cast<float>(static_cast<int16_t>(m_input[0])) * 0.1f * dt;
			m_animTime += step;
			m_prevAnimTime += step;
		} else {
			m_animTime += dt;
			m_prevAnimTime += dt;
		}
	}

	if (g_survivalPictomanAnims[curAnim].m_blockScore == 0) {
		const float32x4_t *hipPos = &m_jointMats[m_hipJointIdx * 4 + 3];
		m_target->m_w = 5.0f;
		m_target->m_h = 20.0f;
		m_target->m_x = m_posX + vgetq_lane_f32(*hipPos, 0);
		m_target->m_y = m_posY + vgetq_lane_f32(*hipPos, 1);
		m_target->m_state = 1;
	} else {
		m_target->m_state = 0;
	}
}

/* 0x810244a6 */
void CSurvivalPictoman::updateState(float dt)
{
	int curAnim = m_animId;
	uint16_t buttons = m_input[2];
	uint8_t isDamaged = m_damaged;
	float curPosX = m_posX;
	m_stateTimer += dt;
	uint32_t targetState = m_target->m_state;

	if (m_onGround != 0) {
		m_posY = 0.0f;
		m_velY = 0.0f;
	} else {
		float nextVelY = m_velY - dt * 320.0f;
		float nextPosY = m_posY + ((nextVelY + m_velY) * 0.5f) * dt;
		if (nextPosY < 0.0f) {
			m_onGround = 1;
			m_posY = 0.0f;
			m_velY = 0.0f;
		} else {
			m_velY = nextVelY;
			m_posY = nextPosY;
		}
	}

	CSurvivalSeq *seq = m_owner;
	CSurvivalAnimEntry *const *animTable =
		*reinterpret_cast<CSurvivalAnimEntry *const *const *>(
			reinterpret_cast<const uint8_t *>(seq) + 0x43C);
	CSurvivalAnimEntry *animEntry = animTable[curAnim];
	bool animDone = (animEntry != NULL) && (m_animTime > animEntry->m_duration);
	bool hitActive = (targetState == 2u) && (isDamaged == 0);

	switch (curAnim) {
	case 1:
		if (animEntry != NULL && animEntry->m_duration > m_animTime)
			m_posX = curPosX + (-curPosX / (animEntry->m_duration - m_animTime)) * dt;
		if (animDone) {
			pictomanSetAnim(this, 2);
			seq->m_scoreVal = 0;
			seq->m_phase = 2;
			CSurvivalNarrationTask *task = new CSurvivalNarrationTask();
			if (task != NULL) {
				task->m_reserved = static_cast<uint32_t>(
					reinterpret_cast<uintptr_t>(seq));
				task->m_timer = 0.0f;
				task->m_kind = 8;
				task->m_force = 0;
				task->m_delay = 1.1f;
				task->m_narrationId = 36;
				task->m_quad = wpCharaCreateQuadDrawState(&seq->m_renderSys,
									  &seq->m_modelDefs, 8);
			}
			seq->m_listC.add(task);
		}
		break;
	case 2:
	case 3:
	case 4:
	case 5:
		if (hitActive) {
			pictomanTriggerMiss(this);
		} else if (isDamaged != 0) {
			pictomanSetAnim(this, 12);
		} else if ((buttons & 1u) != 0) {
			m_posY = 0.0f;
			m_velY = 160.0f;
			m_onGround = 0;
			pictomanSetAnim(this, 9);
			int handle = g_charaSndSysStorage.playByName("BB_SKATE_JUMP", 1);
			sceSndxInstanceSetPan(handle, fminf(m_posX / 600.0f, 0.25f), 1.0f);
		} else if (m_animTime > g_survivalPictomanAnims[curAnim].m_blendTime) {
			pictomanChooseRunAnim(this, buttons);
		}
		break;
	case 6:
		if (animDone)
			pictomanSetAnim(this, 7);
		break;
	case 7:
		if (animDone && m_onGround != 0) {
			pictomanSetAnim(this, 8);
			g_charaSndSysStorage.playByName("COM_GAMEOVER", 0);
		}
		break;
	case 9:
		if (hitActive)
			pictomanTriggerMiss(this);
		else if (animDone)
			pictomanSetAnim(this, 10);
		break;
	case 10:
		if (hitActive) {
			pictomanTriggerMiss(this);
		} else if (m_onGround != 0) {
			pictomanSetAnim(this, 11);
			int handle = g_charaSndSysStorage.playByName("BB_CHAKUCHI", 1);
			sceSndxInstanceSetPan(handle, fminf(m_posX / 600.0f, 0.25f), 1.0f);
		}
		break;
	case 11:
		if (hitActive)
			pictomanTriggerMiss(this);
		else if (animDone)
			pictomanChooseRunAnim(this, buttons);
		break;
	default:
		break;
	}
}

/* 0x810269d0 */
void CSurvivalPictoman::render(GxmCmdBuffer *cmd)
{
	using namespace sce::Vectormath::Simd::Aos;

	float32x4_t *mainXf = reinterpret_cast<float32x4_t *>(m_mainPose->m_transform);
	float32x4_t axisX = { 1.0f, 0.0f, 0.0f, 0.0f };
	float32x4_t axisY = { 0.0f, 1.0f, 0.0f, 0.0f };
	float32x4_t axisZ = { 0.0f, 0.0f, 1.0f, 0.0f };
	float32x4_t basePos = { m_posX, m_posY, 0.0f, 1.0f };
	mainXf[0] = axisX;
	mainXf[1] = axisY;
	mainXf[2] = axisZ;
	mainXf[3] = basePos;
	wpModelPoseApplyWorldMatrices(m_mainPose, reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(m_jointMats));

	const float32x4_t *hipPos = &m_jointMats[m_hipJointIdx * 4 + 3];
	float32x4_t focusPos = { m_posX + vgetq_lane_f32(*hipPos, 0),
				 m_posY + vgetq_lane_f32(*hipPos, 1), 0.0f, 0.0f };
	const float *lightPos = reinterpret_cast<const float *>(
		reinterpret_cast<const uint8_t *>(m_owner) + 0x428);
	Point3 eye(lightPos[0], lightPos[1], lightPos[2]);
	Point3 target(vgetq_lane_f32(focusPos, 0), vgetq_lane_f32(focusPos, 1), 0.0f);
	m_view.setLookAt(eye, target);
	Matrix4 vp = m_view.getViewProjection();

	float colorOffset[4] = { 0.4f, 0.0f, 0.0f, 0.0f };
	float32x4_t shadowPos = vsetq_lane_f32(1.0f, focusPos, 3);
	if (m_shadowPoseA != NULL) {
		sce::Vectormath::Simd::Aos::Vector4 plane(0.0f, 0.0f, 1.0f, -20.0f);
		sce::Vectormath::Simd::Aos::Vector4 lp(lightPos[0], lightPos[1], lightPos[2], lightPos[3]);
		sce::Vectormath::Simd::Aos::Vector4 target(focusPos);
		sce::Vectormath::Simd::Aos::Vector4 tint(colorOffset[0], colorOffset[1], colorOffset[2], colorOffset[3]);
		wpCharaSetupStarCaustic(cmd, &m_shaderParamsA, &plane, &target, &lp,
					20.0f, 80.0f, 0.0f,
					reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(&vp),
					&tint);
		float32x4_t *dst = reinterpret_cast<float32x4_t *>(m_shadowPoseA->m_transform);
		dst[0] = axisX;
		dst[1] = axisY;
		dst[2] = axisZ;
		dst[3] = shadowPos;
	}
	if (m_shadowPoseB != NULL) {
		sce::Vectormath::Simd::Aos::Vector4 plane(0.0f, 1.0f, 0.0f, 0.0f);
		sce::Vectormath::Simd::Aos::Vector4 lp(lightPos[0], lightPos[1], lightPos[2], lightPos[3]);
		sce::Vectormath::Simd::Aos::Vector4 target(focusPos);
		sce::Vectormath::Simd::Aos::Vector4 tint(colorOffset[0], colorOffset[1], colorOffset[2], colorOffset[3]);
		wpCharaSetupStarCaustic(cmd, &m_shaderParamsB, &plane, &target, &lp,
					20.0f, 80.0f, 0.0f,
					reinterpret_cast<const sce::Vectormath::Simd::Aos::Matrix4 *>(&vp),
					&tint);
		float32x4_t *dst = reinterpret_cast<float32x4_t *>(m_shadowPoseB->m_transform);
		dst[0] = axisX;
		dst[1] = axisY;
		dst[2] = axisZ;
		dst[3] = shadowPos;
	}
}

static inline void resetPictomanForRetry(CSurvivalPictoman *pm)
{
	if (pm == NULL || pm->m_animId == 1)
		return;
	pm->m_prevAnimId = pm->m_animId;
	pm->m_animId = 1;
	pm->m_stateTimer = 0.0f;
	pm->m_prevAnimTime = pm->m_animTime;
	pm->m_animTime = 0.0f;
	pm->m_posY = 0.0f;
	pm->m_velY = 0.0f;
	pm->m_posX = g_survivalBoundWidth * -0.5f - 40.0f;
	pm->m_onGround = 1;
	pm->m_damaged = 0;
	pm->m_prevAnimId = 0;
}

/* 0x8102575e */
void CSurvivalSeq::updateInput()
{
	g_touchSys.update();
	TouchPanel *panel = g_touchSys.getPanel(0);
	uint32_t touchCount = *reinterpret_cast<const uint32_t *>(
		reinterpret_cast<const uint8_t *>(panel) + 0x1AC);
	if (m_phase <= 2 || m_phase == 8 || m_phase == 3 || m_phase == 4)
		return;

	CSurvivalMenuEvent ev;
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->update(reinterpret_cast<WpMenuUpdateResult *>(&ev));
	CSurvivalPictoman *pm = m_pictoman;

	if (m_paused == 0) {
		if (m_phase == 5 || m_phase == 3 || m_phase == 4) {
			if (ev.m_action == 1 || ev.m_action == 3) {
				m_paused = 1;
				wpCharaTopMenuBgmSetVolume(g_charaBgmState, 0.25f);
			}
		} else if ((m_phase == 6 || m_phase == 7) && ev.m_action == 2) {
			if (ev.m_button == 5) {
				m_phase = 8;
			} else if (ev.m_button == 2) {
				m_stateFlag = (m_stageObj != NULL && touchCount == 2) ? 1u : 0u;
				m_paused = 0;
				m_phase = 1;
				m_scoreVal = 0;
				resetPictomanForRetry(pm);
				m_mode = 0;
				m_scoreState = 0;
				m_levelIndex = 0;
				m_phaseTimer = 0.0f;
				m_listA.clear(0);
				m_listB.clear(0);
				wpCharaTopMenuBgmStop(g_charaBgmState, 0.0f);
			}
		}
	} else if (ev.m_action == 3 && ev.m_button == 5) {
		m_phase = 8;
	} else if (ev.m_action == 3 && ev.m_button == 2) {
		m_stateFlag = (m_stageObj != NULL && touchCount == 2) ? 1u : 0u;
		m_listC.clear(0);
		m_paused = 0;
		m_phase = 1;
		m_scoreVal = 0;
		resetPictomanForRetry(pm);
		m_mode = 0;
		m_scoreState = 0;
		m_levelIndex = 0;
		m_phaseTimer = 0.0f;
		m_listA.clear(0);
		m_listB.clear(0);
		wpCharaTopMenuBgmStop(g_charaBgmState, 0.0f);
	} else if (ev.m_action == 4) {
		m_paused = 0;
		wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
	}

	CSurvivalReplayStream *rec = reinterpret_cast<CSurvivalReplayStream *>(m_stageObj);
	if (rec != NULL && ev.m_action == 4 && touchCount == 3) {
		SceUID fd = sceIoOpen("host0:replay.dat", 0x602, 0x180);
		if (fd >= 0) {
			const uint8_t *src = reinterpret_cast<const uint8_t *>(rec->m_buf);
			int remaining = 43212;
			while (remaining > 0) {
				int written = sceIoWrite(fd, src, static_cast<SceSize>(remaining));
				if (written < 0) {
					printf("sceIoWrite(%s) error %s\n",
					       "host0:replay.dat",
					       reinterpret_cast<const char *>(
						       static_cast<uintptr_t>(written)));
					break;
				}
				remaining -= written;
				src += written;
			}
			sceIoClose(fd);
		} else {
			printf("sceIoOpen(%s) error %x\n", "host0:replay.dat", fd);
		}
	}
	if (ev.m_action == 4)
		sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
}

/* 0x810243ca */
void CSurvivalSeq::updateLightPos(const float32x4_t *mat)
{
	float32x4_t localPos = vmlaq_n_f32(
		vmlaq_n_f32(vmulq_n_f32(mat[0], -200.0f), mat[1], 550.0f),
		mat[2], -50.0f);
	const float32x4_t *camBasis = reinterpret_cast<const float32x4_t *>(
		reinterpret_cast<const uint8_t *>(this) + 0x368);
	float32x4_t worldPos = vaddq_f32(
		vmlaq_lane_f32(
			vmulq_lane_f32(camBasis[0], vget_low_f32(localPos), 0),
			camBasis[2], vget_high_f32(localPos), 0),
		vmlaq_lane_f32(camBasis[3], camBasis[1], vget_low_f32(localPos), 1));
	float lx = fmaxf(vgetq_lane_f32(worldPos, 0), 250.0f);
	float ly = vgetq_lane_f32(worldPos, 1);
	float lz = fmaxf(vgetq_lane_f32(worldPos, 2), 270.0f);
	float *dst = reinterpret_cast<float *>(reinterpret_cast<uint8_t *>(this) + 0x428);
	dst[0] = lx;
	dst[1] = ly;
	dst[2] = lz;
	dst[3] = 0.4f;
}

/* 0x81024f9a */
void CSurvivalSeq::spawnStar(float dt)
{
	if (m_phase != 5)
		return;
	if (!m_listB.isEmpty())
		return;
	if (m_mode == 0)
		return;
	m_phaseTimer += dt;
	if (m_phaseTimer <= 1.0f)
		return;
	m_phaseTimer = 0.0f;

	int isGold = 0;
	float baseY = 25.0f;
	if (rand() > 0x3FFFFFFF) {
		baseY = 70.0f;
		isGold = 1;
	}
	float randFrac = static_cast<float>(rand()) * 4.656613e-10f;
	float minX = g_survivalBoundWidth * -0.45f;
	float maxX = g_survivalBoundWidth * 0.45f - 60.0f;
	float baseX = maxX * (1.0f - randFrac) + minX * randFrac;

	static const char *const starModelNames[2] = {
		"m021_star_silver",
		"m020_star_gold",
	};
	const char *modelName = starModelNames[isGold];
	CSurvivalTargetRect *target = reinterpret_cast<CSurvivalTargetRect *>(&m_stageState);

	for (int idx = 0; idx < 3; idx++) {
		uint32_t effectHandle = m_textureObj;
		WpModelPose *mainPose = wpCreateNamedModelPose(&m_modelDefs, modelName);
		if (mainPose == NULL)
			continue;
		WpModelPose *shadowPose = NULL;
		WpModelPose *wallShadowPose = NULL;
		WpModelDefineRecord *shadowDef =
			wpFindModelDefine(&m_modelDefs, "m022_star_shadow");
		if (shadowDef != NULL) {
			shadowPose = wpCreateModelPose(shadowDef);
			wallShadowPose = wpCreateModelPose(shadowDef);
		}
		CSurvivalStar *star = new CSurvivalStar();
		if (star != NULL) {
			star->m_seq = this;
			star->m_target = target;
			star->m_isGold = static_cast<uint32_t>(isGold);
			star->m_mainPose = mainPose;
			star->m_shadowPose = shadowPose;
			star->m_wallShadowPose = wallShadowPose;
			float32x4_t basisX = { 1.0f, 0.0f, 0.0f, 0.0f };
			float32x4_t basisY = { 0.0f, 1.0f, 0.0f, 0.0f };
			float32x4_t basisZ = { 0.0f, 0.0f, 1.0f, 0.0f };
			star->m_basis[0] = basisX;
			star->m_basis[1] = basisY;
			star->m_basis[2] = basisZ;
			float32x4_t starPos = { baseX + static_cast<float>(idx) * 20.0f,
						baseY, 0.0f, 0.0f };
			star->m_pos = starPos;
			star->m_scale = 1.0f;
			star->m_visible = 1;
			star->m_state = 0;
			star->m_timer = 0.0f;
			star->m_shaderSrc =
				reinterpret_cast<CSurvivalStarShaderSrc *>(effectHandle);
			m_listB.add(star);
		}
	}

	float32x4_t lightPos = { baseX + 20.0f, baseY, 0.0f, 0.0f };
	CSurvivalStarLight *starLight =
		reinterpret_cast<CSurvivalStarLight *>(m_renderTarget);
	if (starLight != NULL) {
		starLight->m_pos = lightPos;
	} else {
		uint32_t effectHandle = m_textureObj;
		WpModelPose *pose = wpCreateNamedModelPose(&m_modelDefs, "m021_star_silver");
		if (pose != NULL) {
			CSurvivalStarLight *created = new CSurvivalStarLight();
			if (created != NULL) {
				created->m_seq = this;
				created->m_pose = pose;
				created->m_effectHandle = effectHandle;
				sce::Vectormath::Simd::Aos::Vector4 upAxis(0.0f, 1.0f, 0.0f, 0.0f);
				created->m_view.setOrtho(static_cast<int>(reinterpret_cast<uintptr_t>(pose)),
							 static_cast<int>(effectHandle),
							 20.0f, &upAxis);
				created->m_yaw = 0.0f;
				created->m_pos = lightPos;
				m_renderSys.add_view(&created->m_view);
				m_renderTarget = static_cast<uint32_t>(
					reinterpret_cast<uintptr_t>(created));
			}
		} else {
			m_renderTarget = 0;
		}
	}
}

/* 0x81025290 */
void CSurvivalSeq::spawnBall(float minY, float maxY)
{
	float speed = (static_cast<float>(rand()) * 4.656613e-10f) * 100.0f + 120.0f;
	float rad = wpDegToRad(120.0f);
	float velX = cosf(rad) * speed;
	float velY = sinf(rad) * speed;
	float randT = static_cast<float>(rand()) * 4.656613e-10f;
	float radius = (1.0f - randT) * maxY + randT * minY;
	float startY = (g_survivalBoundWidth * 1.3f) * 0.5f;
	float gy = vgetq_lane_f32(g_survivalGravity, 1);
	float disc = velY * velY - (gy * 2.0f) * (startY - radius);
	float sqrtDisc = sqrtf(disc);
	float tNeg = (-velY - sqrtDisc) / gy;
	float tPos = (sqrtDisc - velY) / gy;
	float timeFrac = static_cast<float>(rand()) * 4.656613e-10f;
	float spawnY = velY + gy * ((1.0f - timeFrac) * tPos + timeFrac * tNeg);

	int nextIdx = (m_levelIndex + 1 + static_cast<int>((static_cast<int64_t>(rand()) * 6) >> 31)) % 7;
	m_levelIndex = static_cast<uint32_t>(nextIdx);

	WpModelDefineRecord *ballDef =
		wpFindModelDefine(&m_modelDefs, g_survivalBallModels[nextIdx]);
	if (ballDef == NULL)
		return;
	WpModelDefineRecord *shadowDef = wpFindModelDefine(&m_modelDefs, "m017_shadow");
	if (shadowDef == NULL)
		return;

	WpModelPose *mainPose = wpCreateModelPose(ballDef);
	WpModelPose *shadowPose = wpCreateModelPose(shadowDef);
	WpModelPose *wallShadowPose = wpCreateModelPose(shadowDef);
	float32x4_t initPos = { 120.0f, startY, 0.0f, 0.0f };
	float32x4_t initVel = { velX, spawnY, 0.0f, 0.0f };
	CSurvivalBall *ball = new CSurvivalBall(this, mainPose, shadowPose, wallShadowPose,
						initPos, initVel, radius,
						g_survivalBallColors[nextIdx]);
	if (ball != NULL)
		m_listA.add(ball);
}

/* 0x8102555e */
void CSurvivalSeq::updatePhase()
{
	if (m_phase == 5) {
		m_phaseTimer += 1.0f;
		if (m_scoreVal >= 99990u) {
			wpCharaTopMenuBgmStop(g_charaBgmState, 1.0f);
			m_phase = 7;
			g_charaSndSysStorage.playByName("COM_CLEAR", 0);
			if (m_pictoman != NULL)
				m_pictoman->m_damaged = 1;
			WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
			menu->startApp("bb_result");
			wpMenuSetResultTime(menu, 4, m_scoreVal);
		}
		return;
	}
	if (m_phase == 2) {
		if (!m_listC.isEmpty())
			return;
		wpCharaTopMenuBgmStart(g_charaBgmState);
		wpCharaTopMenuBgmSetVolume(g_charaBgmState, 1.0f);
		if (g_charaBgmStartedFlag == 0) {
			m_phase = 3;
			CSurvivalNarrationTask *task = new CSurvivalNarrationTask();
			if (task != NULL) {
				task->m_reserved = static_cast<uint32_t>(
					reinterpret_cast<uintptr_t>(this));
				task->m_timer = 0.0f;
				task->m_kind = 10;
				task->m_delay = 1.5f;
				task->m_narrationId = 19;
				task->m_force = 0;
				task->m_quad = wpCharaCreateQuadDrawState(&m_renderSys,
									  &m_modelDefs, 10);
			}
			m_listC.add(task);
			return;
		}
	} else if (m_phase == 3) {
		if (!m_listC.isEmpty())
			return;
		m_phase = 4;
		CSurvivalNarrationTask *task = new CSurvivalNarrationTask();
		if (task != NULL) {
			task->m_reserved = static_cast<uint32_t>(
				reinterpret_cast<uintptr_t>(this));
			task->m_timer = 0.0f;
			task->m_kind = 11;
			task->m_delay = 1.5f;
			task->m_narrationId = 31;
			task->m_force = 0;
			task->m_quad = wpCharaCreateQuadDrawState(&m_renderSys,
								  &m_modelDefs, 11);
		}
		m_listC.add(task);
		return;
	} else if (m_phase == 4) {
		if (!m_listC.isEmpty())
			return;
	} else {
		return;
	}

	m_phaseTimer = 0.0f;
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->startApp("bb_app");
	m_paused = 0;
	m_phase = 5;
}

/* 0x81026800 */
void CSurvivalStarLight::update()
{
	using namespace sce::Vectormath::Simd::Aos;

	if (m_pose != NULL) {
		float sinYaw = sinf(m_yaw);
		float cosYaw = cosf(m_yaw);
		const float32x4_t *camBasis = reinterpret_cast<const float32x4_t *>(
			reinterpret_cast<const uint8_t *>(m_seq) + 0x368);
		float32x4_t colX = camBasis[0];
		float32x4_t colY = camBasis[1];
		float32x4_t colZ = camBasis[2];
		float32x4_t outX = vsetq_lane_f32(
			0.0f,
			vmlaq_n_f32(vmulq_n_f32(colX, cosYaw), colZ, -sinYaw), 3);
		float32x4_t outY = vsetq_lane_f32(0.0f, colY, 3);
		float32x4_t outZ = vsetq_lane_f32(
			0.0f,
			vmlaq_n_f32(vmulq_n_f32(colX, sinYaw), colZ, cosYaw), 3);
		float32x4_t posVec = vsetq_lane_f32(1.0f, m_pos, 3);
		float32x4_t *dst = reinterpret_cast<float32x4_t *>(m_pose->m_transform);
		dst[0] = outX;
		dst[1] = outY;
		dst[2] = outZ;
		dst[3] = posVec;
	}
	const float *lightPos = reinterpret_cast<const float *>(
		reinterpret_cast<const uint8_t *>(m_seq) + 0x428);
	Point3 eye(lightPos[0], lightPos[1], lightPos[2]);
	Point3 target(vgetq_lane_f32(m_pos, 0), vgetq_lane_f32(m_pos, 1),
		      vgetq_lane_f32(m_pos, 2));
	m_view.setLookAt(eye, target);
}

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
		sce::Vectormath::Simd::Aos::Vector4 plane(0.0f, 0.0f, 1.0f, -19.8f);
		sce::Vectormath::Simd::Aos::Vector4 lp(lightPos[0], lightPos[1], lightPos[2], lightPos[3]);
		sce::Vectormath::Simd::Aos::Vector4 target(m_pos);
		wpCharaSetupCausticShadow(cmd,
					  reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>(m_shadowPose->m_transform),
					  &m_shaderParamsA, &target, &lp, &plane,
					  80.0f, m_radius, scale, 0.5f, m_color);
	}
	if (m_wallShadowPose != NULL) {
		sce::Vectormath::Simd::Aos::Vector4 plane(0.0f, 1.0f, 0.0f, 0.2f);
		sce::Vectormath::Simd::Aos::Vector4 lp(lightPos[0], lightPos[1], lightPos[2], lightPos[3]);
		sce::Vectormath::Simd::Aos::Vector4 target(m_pos);
		wpCharaSetupCausticShadow(cmd,
					  reinterpret_cast<sce::Vectormath::Simd::Aos::Matrix4 *>(m_wallShadowPose->m_transform),
					  &m_shaderParamsB, &target, &lp, &plane,
					  80.0f, m_radius, scale, 0.5f, m_color);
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

extern "C" {
int sceSndxInstanceSetPan(int handle, float pan, float gain);
}

static uint32_t wpSurvivalCrc32(const char *str)
{
	uint32_t crc = 0xFFFFFFFFu;
	while (str != NULL && *str != '\0') {
		uint32_t val = static_cast<uint8_t>(*str) ^ static_cast<uint8_t>(crc);
		for (int i = 0; i < 8; ++i) {
			if ((val & 1u) != 0)
				val = (val >> 1) ^ 0xEDB88320u;
			else
				val >>= 1;
		}
		crc = (crc >> 8) ^ val;
		++str;
	}
	return crc;
}

/* 0x8101e780 */
CSurvivalPictoman::CSurvivalPictoman(CSurvivalSeq *owner, WpModelPose *mainPose, void *skel,
				     WpModelPose *shadowA, WpModelPose *shadowB)
{
	m_owner = owner;
	memset(m_input, 0, sizeof(m_input));
	m_recorder = NULL;
	m_player = NULL;
	m_target = reinterpret_cast<CSurvivalTargetRect *>(
		reinterpret_cast<uint8_t *>(owner) + 0x494);
	m_hipJointIdx = 0;
	m_mainPose = mainPose;
	m_shadowPoseA = shadowA;
	m_shadowPoseB = shadowB;
	sce::Vectormath::Simd::Aos::Vector4 up(0.0f, 1.0f, 0.0f, 0.0f);
	m_view.setOrtho(reinterpret_cast<int>(mainPose),
			*reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(owner) + 0x448),
			56.0f, &up);
	new (&m_shaderParamsA) WpShaderParams();
	new (&m_shaderParamsB) WpShaderParams();
	m_skel = skel;
	memset(m_motionCtrl, 0, sizeof(m_motionCtrl));
	m_jointMats = NULL;
	memset(m_skinBuf, 0, sizeof(m_skinBuf));
	m_posX = 0.0f;
	m_velY = 0.0f;
	m_posY = 0.0f;
	m_onGround = 1;
	m_damaged = 0;
	m_animId = 0;
	m_prevAnimId = 0;
	m_stateTimer = 0.0f;
	m_animTime = 0.0f;
	m_prevAnimTime = 0.0f;

	const uint16_t *skel16 = static_cast<const uint16_t *>(skel);
	uint32_t jointCount = skel16[8];
	uint32_t extraCount = skel16[9];
	uint32_t allocSize = 4u * ((((48u * ((jointCount + 4u) & ~3u)) + 15u) & 0xFFFFF0u) +
				   (((16u * ((extraCount + 4u) >> 2)) + 15u) & 0xFFFF0u) +
				   (((((jointCount + 3u) & ~3u) + ((extraCount + 3u) & ~3u)) + 15u) & 0x7FFF0u) +
				   16u);
	m_jointMats = static_cast<float32x4_t *>(g_wpHeaps[0].mHeap.allocateAligned(16u, allocSize));
	wpCharaMotInitData(m_motionCtrl, m_jointMats, allocSize,
			   reinterpret_cast<const CharaMotDataHeader *>(skel), 0u);
	uint32_t skinBytes = ((jointCount + 3u) >> 2) << 8;
	void *skinBuf = g_wpHeaps[0].mHeap.allocateAligned(16u, skinBytes);
	*reinterpret_cast<void **>(m_skinBuf) = skinBuf;

	uint32_t targetHash = wpSurvivalCrc32("Hips");
	const uint32_t *skel32 = static_cast<const uint32_t *>(skel);
	uint32_t hashOff = skel32[8];
	int foundIdx = -1;
	if (hashOff != 0) {
		const uint32_t *hashes = reinterpret_cast<const uint32_t *>(
			static_cast<const uint8_t *>(skel) + hashOff + 32);
		for (uint32_t i = 0; i < jointCount; ++i) {
			if (hashes[i] == targetHash) {
				foundIdx = static_cast<int>(i);
				break;
			}
		}
	}
	m_hipJointIdx = foundIdx;

	if (mainPose != NULL) {
		owner->m_lightMain.add_instance(mainPose);
		owner->m_renderSys.add_instance(mainPose);
	}
	if (shadowA != NULL) {
		owner->m_renderSys.add_instance(shadowA);
		*reinterpret_cast<WpShaderParams **>(
			reinterpret_cast<uint8_t *>(shadowA) + 0x60) = &m_shaderParamsA;
	}
	if (shadowB != NULL) {
		owner->m_renderSys.add_instance(shadowB);
		*reinterpret_cast<WpShaderParams **>(
			reinterpret_cast<uint8_t *>(shadowB) + 0x60) = &m_shaderParamsB;
	}
	const void *lightData = reinterpret_cast<const uint8_t *>(
		*reinterpret_cast<uintptr_t *>(reinterpret_cast<uint8_t *>(owner) + 0x448)) + 0x44;
	m_shaderParamsA.setFragmentVector(6u, lightData);
	m_shaderParamsB.setFragmentVector(6u, lightData);
	owner->m_renderSys.add_view(&m_view);
}

/* 0x8101f9bc */
void CSurvivalInputState::toMatrix(float32x4_t outCols[3]) const
{
	using namespace sce::Vectormath::Simd::Aos;
	float rx = wpFixedAngleToRad(m_rotX);
	float ry = wpFixedAngleToRad(m_rotY);
	float rz = wpFixedAngleToRad(m_rotZ);
	Quat q = Quat::rotationZ(rz) * Quat::rotationY(ry) * Quat::rotationX(rx);
	Matrix3 m(q);
	outCols[0] = m.getCol0().get128();
	outCols[1] = m.getCol1().get128();
	outCols[2] = m.getCol2().get128();
}

/* 0x81141fd8 */
__attribute__((noinline))
sce::Vectormath::Simd::Aos::Vector3 wpQuatToEuler(
	sce::Vectormath::Simd::Aos::Quat q, int order)
{
	using namespace sce::Vectormath::Simd::Aos;
	static const float kSignTable[6][4] = {
		{  1.0f,  1.0f, -1.0f,  1.0f },
		{ -1.0f, -1.0f,  1.0f,  1.0f },
		{  1.0f, -1.0f, -1.0f,  1.0f },
		{  1.0f,  1.0f, -1.0f,  1.0f },
		{ -1.0f, -1.0f,  1.0f,  1.0f },
		{  1.0f, -1.0f, -1.0f,  1.0f },
	};
	static const uint8_t kSelTable[6][4] = {
		{ 1, 0, 0, 0 },
		{ 0, 0, 1, 0 },
		{ 0, 1, 0, 1 },
		{ 0, 0, 1, 0 },
		{ 0, 1, 0, 1 },
		{ 1, 0, 0, 0 },
	};
	static const uint32_t kPermTable[6][3] = {
		{ 1, 0, 2 },
		{ 1, 2, 0 },
		{ 0, 1, 2 },
		{ 1, 2, 0 },
		{ 0, 1, 2 },
		{ 1, 0, 2 },
	};
	float x = q.getX();
	float y = q.getY();
	float z = q.getZ();
	float w = q.getW();
	float xx = x * x, yy = y * y, zz = z * z, ww = w * w;
	float diag0 = -xx + yy - zz + ww;
	float diag1 = -xx - yy + zz + ww;
	float diag2 =  xx - yy - zz + ww;
	float termY = 2.0f * (w * y + kSignTable[order][1] * x * z);
	float termX = 2.0f * (w * x + kSignTable[order][0] * y * z);
	float termZ = 2.0f * (w * z + kSignTable[order][2] * x * y);
	const uint8_t *sel = kSelTable[order];
	float sinMid = sel[1] ? termX : (sel[0] ? termY : termZ);
	if (sinMid > 1.0f) sinMid = 1.0f;
	if (sinMid < -1.0f) sinMid = -1.0f;
	float angleMid = asinf(sinMid);
	float angleFirst = atan2f(sel[3] ? termY : termX, sel[2] ? diag0 : diag1);
	float angleSecond = atan2f(sel[2] ? termY : termZ, sel[3] ? diag0 : diag2);
	float angles[3] = { angleMid, angleFirst, angleSecond };
	const uint32_t *perm = kPermTable[order];
	return Vector3(angles[perm[0]], angles[perm[1]], angles[perm[2]]);
}

/* 0x8101f290 */
__attribute__((noinline))
void CSurvivalInputState::fromMatrix(const sce::Vectormath::Simd::Aos::Matrix3 &rot)
{
	using namespace sce::Vectormath::Simd::Aos;
	Quat q(rot);
	Vector3 euler = wpQuatToEuler(q, 0);
	m_rotX = wpRadToFixedAngle(euler.getX());
	m_rotY = wpRadToFixedAngle(euler.getY());
	m_rotZ = wpRadToFixedAngle(euler.getZ());
}

/* 0x8101f4b0 */
void CSurvivalInputState::update()
{
	using namespace sce::Vectormath::Simd::Aos;
	SceMotionState state;
	sceMotionGetState(&state);
	Matrix3 rot(
		Vector3(state.rotationMatrix.fm.x.x, state.rotationMatrix.fm.x.y, state.rotationMatrix.fm.x.z),
		Vector3(state.rotationMatrix.fm.y.x, state.rotationMatrix.fm.y.y, state.rotationMatrix.fm.y.z),
		Vector3(state.rotationMatrix.fm.z.x, state.rotationMatrix.fm.z.y, state.rotationMatrix.fm.z.z));
	fromMatrix(rot);
	float ax = fabsf(state.acceleration.x);
	float wx = fabsf(state.angularVelocity.x);
	m_flags = static_cast<uint16_t>((m_flags & 0xFFFEu) | (wx > 3.5f ? 1u : 0u));
	if (ax >= 0.15f) {
		uint16_t bits = static_cast<uint16_t>(
			(state.acceleration.x > 0.0f ? 4u : 0u) |
			(state.acceleration.x < 0.0f ? 8u : 0u) |
			(ax > 0.35f ? 2u : 0u));
		m_flags = static_cast<uint16_t>((m_flags & 0xFFF1u) | bits);
	} else {
		m_flags = static_cast<uint16_t>(m_flags & 0xFFF1u);
	}
	if (ax >= 0.075f) {
		int16_t dir = (state.acceleration.x < 0.0f) ? -1 : 1;
		if (ax > 0.375f) {
			m_swingFrames = 20;
			m_moveSpeed = static_cast<int16_t>(250 * dir);
		} else {
			int16_t speed = (ax > 0.15f) ? 150 : 70;
			m_moveSpeed = static_cast<int16_t>(dir * speed);
			m_swingFrames = (ax > 0.15f) ? 15 : 10;
		}
	} else {
		m_moveSpeed = 0;
		m_swingFrames = 10;
	}
}

/* 0x81020210 */
void wpCharaAddScorePopup(CSurvivalSeq *seq, int points, const char *seName, int kind,
			  const float32x4_t &pos)
{
	CSurvivalPictoman *pm = seq->m_pictoman;
	if (pm == NULL || g_survivalPictomanAnims[pm->m_animId].m_blockScore != 0 ||
	    pm->m_damaged != 0)
		return;
	int handle = g_charaSndSysStorage.playByName(seName, 1);
	float pan = fminf(fmaxf(vgetq_lane_f32(pos, 0) / 600.0f, -1.0f), 1.0f);
	sceSndxInstanceSetPan(handle, pan, 0.25f);
	survivalAddScore(seq, points);
	float px = vgetq_lane_f32(pos, 0);
	float py = vgetq_lane_f32(pos, 1);
	CSurvivalScorePopup *popup = new (operator new(sizeof(CSurvivalScorePopup)))
		CSurvivalScorePopup(seq->m_digitBank, kind, points, px, py);
	seq->m_listA.add(popup);
}

/* 0x81024302 */
void CSurvivalSeq::syncPictomanLight(float32x4_t *outMat)
{
	if (m_pictoman == NULL)
		return;
	float32x4_t basis[3];
	const CSurvivalInputState *input = reinterpret_cast<const CSurvivalInputState *>(
		reinterpret_cast<const uint8_t *>(m_pictoman) + 4);
	input->toMatrix(basis);
	outMat[0] = vmulq_n_f32(basis[0], 10.0f);
	outMat[1] = vmulq_n_f32(basis[1], 10.0f);
	outMat[2] = vmulq_n_f32(basis[2], 10.0f);
	outMat[3] = vsetq_lane_f32(1.0f, vsetq_lane_f32(100.0f, vdupq_n_f32(300.0f), 1), 3);
}
