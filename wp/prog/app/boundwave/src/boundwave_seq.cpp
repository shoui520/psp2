#include "boundwave_seq.h"
#include "render_queue.h"

#include <audioin.h>
#include <kernel.h>
#include <math.h>
#include <motion.h>
#include <new>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "chara.h"
#include "display_buffers_psp2.h"
#include "menu.h"
#include "sh_heap.h"
#include "shd_patcher.h"
#include "snd_sys.h"
#include "topmenu2_seq.h"
#include "wp_font.h"

#include <map>
#include <string>
#include <vectormath/cpp/vectormath_aos.h>

extern SndSys g_charaSndSysStorage;
extern CharaInputState g_charaInputStateStorage;
extern unsigned char g_charaDisplayStorage[];
extern unsigned char g_hintAppState[];
extern unsigned char g_charaRenderContext[];
unsigned int g_wpDefaultFontId;
bool g_swMicActiveFlag;
unsigned char g_charaLanguageFlag;

extern "C" {
int sceGxmTextureSetUAddrModeSafe(SceGxmTexture *texture, int mode);
int sceGxmTextureSetVAddrModeSafe(SceGxmTexture *texture, int mode);
int sceGxmShaderPatcherReleaseVertexProgram(SceGxmShaderPatcher *shaderPatcher,
					    SceGxmVertexProgram *vertexProgram);
int sceGxmShaderPatcherReleaseFragmentProgram(SceGxmShaderPatcher *shaderPatcher,
					      SceGxmFragmentProgram *fragmentProgram);
int sceSndxInstancePlay(int resId, int loop, int delay);
int sceSndxInstanceSetVolume(int handle, float volume);
int sceSndxInstanceSetFilterInLevel(int handle, float level);
int sceSndxInstanceSetFilterOutLevel(int handle, float level);
int sceSndxInstanceSetCategoryFlags(int handle, unsigned int flags);
int sceSndxBuilderGetSndxNeededMemorySize(const void *desc, unsigned int *outSize, void *outInfo);
int sceSndxBuildPackSndxd(const void *desc, void *outBuf, unsigned int bufSize,
			  void *bodyBuf, unsigned int bodySize);
extern "C" int sceSndxCategorySetVolume(unsigned int categoryId, float volume);
}

extern WpModelPose *wpCreateNamedModelPose(WpModelDefineList *list, const char *name);
extern void wpCharaSetupResourceDir(const char *name);
extern void wpCharaReleaseResourceDir(const char *name);
extern int wpCharaStopNarration(float fade = 0.0f);
extern int wpCharaPlayNarrationForce(int id);
extern int wpCharaSndSysIsCurrentPlaying();
extern unsigned long long wpCharaInputIncrementCycleCounter(CharaInputState *state);
extern "C" int wpCharaTrophyRequest(CharaTrophyRequestState *state, int trophyId);
extern void *wpTrophyDialogStateInit(void *storage);
extern void wpCharaInitAppObjectCSubB(void *obj);
extern void wpCharaReleaseVoiceRes(int channel, int arg);
extern int wpCharaSndSysPlayVoice(SndSys *sys, int id, int group, int loop);
extern void wpCharaManagerBeginScene(unsigned char *manager, GxmCmdBuffer *cmd, WpCamera *camera);
extern void wpCharaDrawOverlayMask(GxmCmdBuffer *cmd, unsigned int color);
extern void wpCharaMaterialSetAlphaValue(GxmCmdBuffer *cmdBuffer, WpModelPose *pose, float alpha);
extern int wpCharaSetupCausticShadow(GxmCmdBuffer *cmd,
				     sce::Vectormath::Simd::Aos::Matrix4 *outWorld,
				     WpShaderParams *params,
				     const sce::Vectormath::Simd::Aos::Vector4 *targetPos,
				     const sce::Vectormath::Simd::Aos::Vector4 *lightPos,
				     const sce::Vectormath::Simd::Aos::Vector4 *lightColor,
				     float height, float radius, float scale, float planeY,
				     unsigned int tintRgb);
extern void wpCharaUpdateLightUniforms(RenderLightSystem *light, GxmCmdBuffer *cmd,
				       const void *viewMat);
extern void wpCharaUpdateVoiceBillboard(void *anim, GxmCmdBuffer *cmd, const void *mat);
extern void wpCharaInitMicRing(void *ring, int size, int initVal);
extern void *wpFreeOwnedPtrA(void **ptr);
extern int wpCharaTopMenuBgmStop(void *state, float fade);
extern void wpCharaSetBasePathStorages(const char *soundPath, const char *basePath);
extern int wpCharaReloadSoundBank(int *state, const char *name);
extern void wpCharaLoadModelMap(WpModelDefineList *list, const char *dir,
				const std::map<std::string, int> &modelMap);
void *wpCharaCreateWaveTex(const char *name, const char *brightness) __attribute__((noinline));
struct WpBoundWaveTexSet4;
struct WpBoundWaveEffect;
WpBoundWaveEffect *wpCharaCreateWaveEffect(WpBoundWaveEffect *fx, WpBoundWaveTexSet4 *tex, int mode);
void *wpCharaCreateWaveDefault() __attribute__((noinline));
#include "menu.h"
#include "touch_sys.h"

extern TouchSys g_touchSys;
struct CharaCtrlSample;
extern CharaCtrlSample g_charaCtrlSample;
extern void wpCharaUpdateTouchInput(CBoundWaveSeq *seq, bool *outPressed, char *outBack);
void wpCharaStepRecordState(void *state) __attribute__((noinline));
extern void wpCharaUpdateMicCapture(CBoundWaveSeq *seq, bool active) __attribute__((noinline));
void wpCharaUpdateVoicePhysics(CBoundWaveVoice *voice, unsigned int frame) __attribute__((noinline));
extern void wpMsgDialogShowSystemMsg(int msgId, int mode);
unsigned char g_charaMotionReady;
extern unsigned char g_charaBgmState[];
struct CharaCtrlSample;
extern CharaCtrlSample g_charaCtrlSample;

extern "C" {
int sceDisplayWaitSetFrameBuf(void);
int sceMsgDialogGetStatus(void);
int sceMsgDialogTerm(void);
int sceMotionSetDeadband(int enable);
int sceMotionSetTiltCorrection(int enable);
int sceAudioInGetStatus(int flag);
}

static const int kCommonDialogStatusNone = 0;
static const int kCommonDialogStatusFinished = 2;

extern void *g_trophyDialogState;

static const char *s_boundWaveBgmNames[4] = {
	NULL,
	"SW_RHYTHM_LOOP",
	"SW_RHYTHM_LOOP_JAZZ",
	"SW_RHYTHM_LOOP_ROCK",
};

static const char *s_boundWaveVoiceModelNames[6] = {
	"m010_base",
	"m011_base",
	"m012_base",
	"m013_base",
	"m014_base",
	"m015_base",
};

static const char *s_boundWaveMusicIconNames[4] = {
	"m030_music00",
	"m031_music01",
	"m032_music02",
	"m033_music03",
};

static const char *s_boundWaveCenterModelName = "m006_center_sphere";
static const char *s_boundWaveBgModelName = "m004_bg";

static SceUID s_micThreadId = -1;
volatile int g_bwMicThreadState = 0;
unsigned int g_bwMicFrameIndex = 0;
static int s_micWriteCursor = 0;
static int s_voiceModelCursor = 0;
static sce::Vectormath::Simd::Aos::Vector4 s_boundWaveShadowLightPos(0.0f, 0.0f, 0.0f, 0.0f);
int16_t g_bwMicRingBuffer[256 * 256];
static std::vector<int> s_micHistoryA;
static std::vector<int> s_micHistoryB;

#define s_micThreadState g_bwMicThreadState
#define s_micFrameIndex g_bwMicFrameIndex
#define s_micRingBuffer g_bwMicRingBuffer

extern int wpBoundWaveMicThread(SceSize args, void *argp);

__attribute__((noinline))
static CBoundWaveMusicIcons *wpBoundWaveInitMusicIcons(CBoundWaveMusicIcons *icons,
						       WpModelDefineList *models,
						       RenderSystem *renderSys)
{
	new (&icons->m_poses) std::vector<WpModelPose *>(4, NULL);
	icons->m_renderSys = renderSys;
	for (unsigned int i = 0; i < 4; i++) {
		icons->m_poses[i] = wpCreateNamedModelPose(models, s_boundWaveMusicIconNames[i]);
		if (icons->m_poses[i] != NULL) {
			icons->m_poses[i]->m_index = 0;
			icons->m_renderSys->add_gauge(icons->m_poses[i]);
		} else {
			printf("%s unfound\n", s_boundWaveMusicIconNames[i]);
		}
	}
	return icons;
}

CBoundWaveSeq::CBoundWaveSeq()
	: m_cameraDragging(false)
	, m_camElevation(wpDegToRad(20.0f))
	, m_camDist(300.0f)
	, m_touchActive(0)
	, m_touchTimer(0)
	, m_poseList(&m_lightMain, &m_renderSys)
	, m_poseCollection(&m_lightMain, &m_renderSys)
	, m_bgmHandle(-1)
	, m_recording(0)
	, m_bgmDirty(0)
	, m_bgmSlot(4)
	, m_centerSphere(NULL)
	, m_bgModel(NULL)
	, m_lightParam(NULL)
	, m_musicIcons(NULL)
	, m_guideState(5)
	, m_idleTimer(0.0f)
	, m_glyph(NULL)
	, m_touchMeObj(NULL)
	, m_deletePose(NULL)
{
	m_defState[0] = 0;
	m_defState[1] = 0;
	m_defState[2] = 0;
	memset(m_voiceState, 0, sizeof(m_voiceState));
	memset(m_recReserved, 0, sizeof(m_recReserved));
	memset(m_micReserved, 0, sizeof(m_micReserved));
	memset(m_ringMeta, 0, sizeof(m_ringMeta));
	memset(m_sceneTail, 0, sizeof(m_sceneTail));
	wpCharaInitAppObjectCSubB(m_micReserved + 2);

	float32x4_t amb = { 0.0f, 0.0f, 0.0f, 0.0f };
	float32x4_t dir = { 0.0f, 1.0f, 0.0f, 0.0f };
	float32x4_t colA = { 0.0f, 0.0f, 0.0f, 0.0f };
	float32x4_t colB = { 2.6f, 2.6f, 2.6f, 0.0f };
	float32x4_t colC = { 0.2f, 0.2f, 0.2f, 0.0f };
	float32x4_t pos = { 0.0f, 10000.0f, 0.0f, 0.0f };
	float32x4_t posCol = { 2.0f, 2.0f, 2.0f, 0.0f };

	m_lightMain.source().setPrimary(dir, amb);
	m_lightMain.source().setSecondary(dir, colB, colC);
	m_lightMain.source().setPosition(pos, posCol, 500.0f, 50.0f);

	m_lightSub.source().setPrimary(dir, amb);
	m_lightSub.source().setSecondary(dir, colB, colC);
	m_lightSub.source().setPosition(pos, posCol, 500.0f, 50.0f);
	(void)colA;
}

int CBoundWaveSeq::isFinished()
{
	return 0;
}

int CBoundWaveSeq::setVoiceSlot(unsigned int slot)
{
	if (m_bgmHandle >= 0) {
		g_charaSndSysStorage.stopSound(m_bgmHandle);
		m_bgmHandle = -1;
	}
	m_bgmSlot = slot;
	if (slot < 4 && s_boundWaveBgmNames[slot] != NULL) {
		int handle = g_charaSndSysStorage.playByName(s_boundWaveBgmNames[slot], 4, 1);
		m_bgmHandle = handle;
		if (handle >= 0)
			sceSndxInstanceSetCategoryFlags(handle, 4u);
	} else {
		m_bgmHandle = -1;
	}

	unsigned int curSlot = m_bgmSlot;
	unsigned int count = static_cast<unsigned int>(m_musicIcons->m_poses.size());
	for (unsigned int i = 0; i < count; i++) {
		WpModelPose *pose = m_musicIcons->m_poses[i];
		if (pose == NULL)
			break;
		pose->m_index = (i == curSlot) ? -1 : 0;
	}
	m_bgmDirty = 1;
	return 1;
}

int CBoundWaveSeq::initAssets()
{
	WpAppMenu *menu = reinterpret_cast<WpAppMenu *>(g_hintAppState);
	menu->startApp("sw_app");
	sceMotionStartSampling();
	sceSndxCategorySetVolume(1u, 1.0f);
	sceSndxCategorySetVolume(2u, 1.0f);

	m_recording = 0;
	WpModelPose *center = wpCreateNamedModelPose(&m_modelDefs, s_boundWaveCenterModelName);
	if (center != NULL)
		m_poseCollection.addMain(center);
	else
		printf("%s unfound\n", s_boundWaveCenterModelName);

	m_deletePose = wpCreateNamedModelPose(&m_modelDefs, "m025_delete");
	if (m_deletePose != NULL)
		m_poseCollection.addFront(m_deletePose);
	else
		printf("m025_delete unfound\n");

	WpModelPose *bg = wpCreateNamedModelPose(&m_modelDefs, s_boundWaveBgModelName);
	if (bg != NULL)
		m_poseCollection.addBack(bg);
	else
		printf("%s unfound\n", s_boundWaveBgModelName);

	CBoundWaveMusicIcons *icons = new CBoundWaveMusicIcons();
	if (icons != NULL)
		wpBoundWaveInitMusicIcons(icons, &m_modelDefs, &m_renderSys);
	m_musicIcons = icons;
	if (m_musicIcons != NULL) {
		for (unsigned int i = 0; i < m_musicIcons->m_poses.size(); i++) {
			WpModelPose *pose = m_musicIcons->m_poses[i];
			if (pose == NULL)
				break;
			pose->m_index = (i == m_bgmSlot) ? -1 : 0;
		}
	}

	if (m_touchMeObj != NULL)
		m_touchMeObj->setPendingModeReset();

	m_font.create(g_wpDefaultFontId, 5);
	m_font.setSize(20.25f, 10.125f);
	const char *label = menu->getLocalizedString(0);
	if (label != NULL) {
		WpGlyph *glyph = m_font.createGlyph(reinterpret_cast<const unsigned char *>(label), 0);
		m_glyph = glyph;
		if (glyph != NULL) {
			glyph->m_alignX = 1;
			glyph->m_alignY = 2;
		}
	}

	s_micThreadState = 0;
	memset(s_micRingBuffer, 0, sizeof(s_micRingBuffer));
	s_micFrameIndex = 0;
	s_micThreadId = sceKernelCreateThread("microphone", wpBoundWaveMicThread,
					      0x10000100, 0x1000u, 0, 0x70000, NULL);
	if (s_micThreadId >= 0) {
		sceKernelStartThread(s_micThreadId, 0, NULL);
		s_micHistoryA.resize(900, 0);
		s_micHistoryB.resize(900, 0);
		s_micWriteCursor = 0;
	} else {
		printf("Error: sceKernelCreateThread micThread 0x%08x\n", s_micThreadId);
	}

	m_guideState = (g_charaLanguageFlag != 0) ? 5 : 0;
	m_idleTimer = 0.0f;
	g_swMicActiveFlag = 1;
	return setVoiceSlot(4u);
}

static inline void wpBoundWaveDeleteSoundRes(CBoundWaveSoundRes *res)
{
	if (res->m_resId >= 0) {
		int err = sceSndxResourceUnregister(res->m_resId, 0, 0);
		if (err < 0)
			printf("[warning] sceSndxResourceUnregister(%d, 0, 0) -> %x\n",
			       res->m_resId, err);
		else
			res->m_resId = -1;
	}
	if (res->m_sndxBuf != NULL) {
		free(res->m_sndxBuf);
		res->m_sndxBuf = NULL;
	}
	if (res->m_pcmBuf != NULL) {
		free(res->m_pcmBuf);
		res->m_pcmBuf = NULL;
	}
	delete res;
}

static inline void wpBoundWaveDeleteVoice(CBoundWaveVoice *voice)
{
	if (voice->m_mainPose != NULL) {
		voice->m_owner->m_renderSys.remove_instance(voice->m_mainPose);
		voice->m_owner->m_lightMain.remove_instance(voice->m_mainPose);
		WpModelPose::release(voice->m_mainPose);
		voice->m_mainPose = NULL;
	}
	if (voice->m_shadowPose != NULL) {
		voice->m_owner->m_renderSys.remove_instance(voice->m_shadowPose);
		WpModelPose::release(voice->m_shadowPose);
		voice->m_shadowPose = NULL;
	}
	if (voice->m_soundRes != NULL)
		wpBoundWaveDeleteSoundRes(voice->m_soundRes);
	voice->m_soundRes = NULL;
	if (voice->m_anim != NULL)
		delete voice->m_anim;
	voice->m_anim = NULL;
	delete voice;
}

void CBoundWaveSeq::cleanupVoices()
{
	for (std::vector<CBoundWaveVoice *>::iterator it = m_activeVoices.begin();
	     it != m_activeVoices.end(); ++it) {
		if (*it != NULL)
			wpBoundWaveDeleteVoice(*it);
	}
	m_activeVoices.clear();
	for (std::vector<CBoundWaveVoice *>::iterator it = m_fadingVoices.begin();
	     it != m_fadingVoices.end(); ++it) {
		if (*it != NULL)
			wpBoundWaveDeleteVoice(*it);
	}
	m_fadingVoices.clear();
}

static CBoundWaveVoice *wpBoundWaveCreateVoice(CBoundWaveSeq *owner,
						 WpModelDefineList *models,
						 int kind, CBoundWaveAnimParams *anim,
						 float radius, float phase)
{
	WpModelPose *mainPose = wpCreateNamedModelPose(models, s_boundWaveVoiceModelNames[kind]);
	if (mainPose == NULL)
		return NULL;
	WpModelPose *shadowPose = wpCreateNamedModelPose(models, "m019_shadow_low");
	if (shadowPose == NULL) {
		WpModelPose::release(mainPose);
		return NULL;
	}

	CBoundWaveVoice *voice = new CBoundWaveVoice(owner, mainPose, shadowPose);
	if (voice == NULL)
		return NULL;

	float sx = radius * sinf(phase);
	float cz = radius * cosf(phase);
	sce::Vectormath::Simd::Aos::Vector4 pos(sx, 2.0f, cz, 0.0f);
	voice->m_position = pos.get128();
	voice->m_radius = radius;
	voice->m_phase = phase;
	voice->m_kind = kind;
	voice->m_soundRes = NULL;
	voice->m_playHandle = -1;
	voice->m_startTime = 0;
	voice->m_reservedA = 0;
	voice->m_reservedB = 0;
	voice->m_anim = anim;
	voice->m_animTime = -1.0f;
	voice->m_state = 0;
	voice->m_scale = 2.0f;
	anim->m_pos = pos.get128();

	voice->m_owner->m_lightMain.add_instance(mainPose);
	voice->m_owner->m_renderSys.add_instance(mainPose);
	voice->m_shaderParams.setVertexVector(
		0, static_cast<const unsigned char *>(voice->m_owner->m_lightParam) + 8);
	voice->m_shaderParams.setFragmentVector(
		5, static_cast<const unsigned char *>(voice->m_owner->m_lightParam) + 8);
	if (voice->m_shadowPose != NULL) {
		voice->m_owner->m_renderSys.add_instance(shadowPose);
		voice->m_shadowPose->m_renderData = reinterpret_cast<WpLightDesc *>(&voice->m_shaderParams);
	}
	return voice;
}

void CBoundWaveSeq::spawnVoice()
{
	if (m_activeVoices.size() >= 12) {
		CBoundWaveVoice *oldest = m_activeVoices.front();
		if (oldest->m_state == 0 || oldest->m_state == 1)
			oldest->m_state = 2;
		m_fadingVoices.push_back(oldest);
		m_activeVoices.erase(m_activeVoices.begin());
	}

	int count = static_cast<int>(wpCharaInputIncrementCycleCounter(&g_charaInputStateStorage));
	if (count == 20) {
		void *trophy = wpTrophyDialogStateInit(g_trophyDialogState);
		wpCharaTrophyRequest(reinterpret_cast<CharaTrophyRequestState *>(trophy), 11);
	} else if (count == 500) {
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->postMasterActivity(4);
	}
	if (count > 0 && count <= 500 && count % 50 == 0)
		reinterpret_cast<WpAppMenu *>(g_hintAppState)->postMilestoneActivity(4, count);

	if (m_guideState == 0 || m_guideState == 1 || m_guideState == 2)
		m_guideState = 3;

	float radius = 0.0f;
	if (m_recReserved[0] != 0)
		radius = *reinterpret_cast<const float *>(m_recReserved[0] + 0x20);
	float angle = (static_cast<float>(rand()) / 2147483648.0f) * 3.1415927f * 2.0f;
	(void)sinf(angle);
	(void)cosf(angle);
	if (m_bgModel != NULL) {
		CBoundWaveAnimParams *anim = new CBoundWaveAnimParams();
		if (anim != NULL) {
			anim->m_cur = *reinterpret_cast<const float *>(&m_bgModel);
			anim->m_start = 13.0f;
			anim->m_end = 90.0f;
			anim->m_limit = 30.0f;
			anim->m_pos = vdupq_n_f32(0.0f);
			anim->m_out = 13.0f;
			anim->m_t = 0.0f;
			CBoundWaveVoice *voice = wpBoundWaveCreateVoice(
				this, &m_modelDefs, s_voiceModelCursor, anim, radius, angle);
			if (voice != NULL) {
				m_activeVoices.push_back(voice);
				s_voiceModelCursor++;
				if (static_cast<unsigned int>(s_voiceModelCursor) >= 6u)
					s_voiceModelCursor -= 6;
			} else {
				delete anim;
			}
		}
	}
}

void CBoundWaveSeq::updateGuideAndHint()
{
	if (!m_activeVoices.empty() || m_recording != 0 || m_bgmSlot >= 4) {
		m_idleTimer = 0.0f;
		if (m_touchMeObj != NULL && m_touchMeObj->isModeCurrent() != 0)
			m_touchMeObj->setPendingModeTwo();
	} else {
		m_idleTimer += 1.0f / 60.0f;
		if (m_idleTimer >= 5.0f && m_touchMeObj != NULL &&
		    m_touchMeObj->isModeCurrent() == 0)
			m_touchMeObj->setPendingModeReset();
	}

	switch (m_guideState) {
	case 0:
		if (m_recording == 0) {
			wpCharaPlayNarrationForce(20);
			m_guideState = 1;
		}
		break;
	case 1:
		if (m_recording != 0) {
			wpCharaStopNarration();
			m_guideState = 0;
		} else if (wpCharaSndSysIsCurrentPlaying() == 0) {
			m_guideState = 2;
		}
		break;
	case 2:
		break;
	case 3:
		if (m_recording == 0) {
			wpCharaPlayNarrationForce(21);
			m_guideState = 4;
		}
		break;
	case 4:
		if (m_recording != 0) {
			wpCharaStopNarration();
			m_guideState = 3;
		} else if (wpCharaSndSysIsCurrentPlaying() == 0) {
			m_guideState = 5;
			g_charaLanguageFlag = 1;
		}
		break;
	default:
		break;
	}
}

__attribute__((noinline))
static void wpBoundWaveUpdateVoiceMaterial(CBoundWaveVoice *voice, GxmCmdBuffer *cmd)
{
	using namespace sce::Vectormath::Simd::Aos;
	float t = (voice->m_radius - 50.0f) / 250.0f;
	t = fminf(fmaxf(t, 0.0f), 1.0f);
	float emissive = (1.0f - t) * 2.0f + t * 20.0f;

	WpModelPose *pose = voice->m_mainPose;
	if (pose == NULL)
		return;
	unsigned int count = pose->m_partCount;
	for (unsigned int i = 0; i < count; i++) {
		WpPosePart *part = voice->m_mainPose->part(i, 0);
		const void *src = part->m_program->materialSecondary();
		unsigned int *dst = static_cast<unsigned int *>(cmd->m_third.allocAligned(80, 16));
		memcpy(dst, src, 80);
		part->m_state[1] = reinterpret_cast<unsigned int>(dst);
		Vector4 v = *reinterpret_cast<const Vector4 *>(dst + 12);
		v.setW(emissive);
		*reinterpret_cast<Vector4 *>(dst + 12) = v;
	}
}

__attribute__((noinline))
static void wpBoundWaveUpdateVoiceTransform(CBoundWaveVoice *voice, GxmCmdBuffer *cmd)
{
	using namespace sce::Vectormath::Simd::Aos;
	float scale = voice->m_scale / 10.0f;
	WpModelPose *pose = voice->m_mainPose;
	Vector3 pos(voice->m_position);
	if (pose != NULL) {
		Matrix4 mat = Matrix4::scale(Vector3(scale));
		mat.setTranslation(pos);
		*reinterpret_cast<Matrix4 *>(pose) = mat;
	}
	if (voice->m_shadowPose != NULL) {
		Vector4 lightColor(0.0f, 1.0f, 0.0f, 0.0f);
		wpCharaSetupCausticShadow(cmd,
					  reinterpret_cast<Matrix4 *>(voice->m_shadowPose->m_transform),
					  reinterpret_cast<WpShaderParams *>(&voice->m_shaderParams),
					  reinterpret_cast<const Vector4 *>(&voice->m_position),
					  &s_boundWaveShadowLightPos,
					  &lightColor,
					  30.0f, voice->m_scale, scale, 1.5f, 0u);
	}
}

void CBoundWaveSeq::onEnter()
{
	using namespace sce::Vectormath::Simd::Aos;

	wpGetShaderPatcher(reinterpret_cast<unsigned char *>(g_shaderPatcherObject));

	Matrix4 viewMat = Matrix4::lookAt(Point3(0.0f, 240.0f, 240.0f), Point3(0.0f, 0.0f, 0.0f),
					  Vector3(0.0f, 1.0f, 0.0f));
	Matrix4 projMat =
		Matrix4::perspective(wpDegToRad(37.0f), 16.0f / 9.0f, 0.1f, 32768.0f);
	(void)viewMat;
	(void)projMat;

	wpCharaTopMenuBgmStop(g_charaBgmState, 0.1f);
	g_charaLanguageFlag = 1;
	g_charaMotionReady = 1;
	sceMotionSetDeadband(1);
	sceMotionSetTiltCorrection(1);
	m_lightParam = wpCreateShadowLutTexture(0.3f);

	unsigned int bufW = 960;
	unsigned int bufH = 544;
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	display->getBuffers(&bufW, &bufH);
	m_camera.setup(16.0f, 9.0f, static_cast<float>(bufW), static_cast<float>(bufH), 0.1f, 1.0f);

	Matrix4 orthoView = Matrix4::lookAt(Point3(0.0f, 0.0f, 1000.0f), Point3(0.0f, 0.0f, 0.0f),
					    Vector3(0.0f, 1.0f, 0.0f));
	WpMat4 view;
	wpMat4Identity(&view);
	memcpy(&view, &orthoView, 0x40u);
	m_camera.setViewMatrix(&view);
	m_camera.setOrthographic(1.0f, -1000.0f, 10000.0f);

	onExit();
	initAssets();
}

void CBoundWaveSeq::onExit()
{
	wpCharaSetupResourceDir("boundwave");

	std::map<std::string, int> models;
	models["m004_bg"] = 1;
	models["m006_center_sphere"] = 1;
	models["m010_base"] = 1;
	models["m011_base"] = 1;
	models["m012_base"] = 1;
	models["m013_base"] = 1;
	models["m014_base"] = 1;
	models["m015_base"] = 1;
	models["m016_base"] = 1;
	models["m025_delete"] = 1;
	models["m030_music00"] = 1;
	models["m031_music01"] = 1;
	models["m032_music02"] = 1;
	models["m033_music03"] = 1;
	models["m019_shadow"] = 128;
	models["m019_shadow_low"] = 128;
	wpCharaLoadModelMap(&m_modelDefs, "graphics/boundwave/", models);

	wpCharaSetBasePathStorages("sound/", "");
	g_charaSndSysStorage.loadResource("WP_SW_SE.sxd", 1);
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->loadGroup(4);

	void *texWave = wpCharaCreateWaveTex("tex_wave", "tex_brightness");
	m_defState[0] = reinterpret_cast<uintptr_t>(texWave);
	if (texWave != NULL) {
		WpBoundWaveEffect *fx = wpCharaCreateWaveEffect(
			reinterpret_cast<WpBoundWaveEffect *>(operator new(0x18u)),
			static_cast<WpBoundWaveTexSet4 *>(texWave), 0);
		m_centerSphere = reinterpret_cast<WpModelPose *>(fx);
	}
	void *texWaveS = wpCharaCreateWaveTex("tex_wave_s", "tex_brightness_s");
	m_defState[1] = reinterpret_cast<uintptr_t>(texWaveS);
	if (texWaveS != NULL) {
		WpBoundWaveEffect *fx = wpCharaCreateWaveEffect(
			reinterpret_cast<WpBoundWaveEffect *>(operator new(0x18u)),
			static_cast<WpBoundWaveTexSet4 *>(texWaveS), 1);
		m_bgModel = reinterpret_cast<WpModelPose *>(fx);
	}
	m_defState[2] = reinterpret_cast<uintptr_t>(wpCharaCreateWaveDefault());

	if (m_touchMeObj == NULL) {
		WpMenuTouchMeView *obj = new WpMenuTouchMeView();
		m_touchMeObj = obj;
		if (obj != NULL) {
			obj->initCustom(&m_camera, "mm001_touch_me_in_lv.animpsp2", "mm001_touch_me_loop_lv.animpsp2");
			obj->m_initializedState[0] = 0;
		}
	}
}

WpAppSceneBase *CBoundWaveSeq::update()
{
	if (m_voiceState[7] != 0) {
		m_micReserved[0] = 0;
		m_voiceState[7] = 0;
	} else {
		unsigned int tick = m_micReserved[0] + 1;
		m_micReserved[0] = tick;
		if (m_bgmHandle < 0) {
			if (m_bgmSlot >= 4 && tick >= 60u)
				setVoiceSlot(1u);
		} else if (tick >= 255u) {
			setVoiceSlot(m_bgmSlot);
			m_voiceState[7] = 2;
		}
	}

	bool pressed = false;
	char back = 0;
	wpCharaUpdateTouchInput(this, &pressed, &back);
	pressed = pressed && (m_bgmSlot < 4u);
	wpCharaStepRecordState(&m_micReserved[1]);

	wpCharaUpdateMicCapture(this, pressed);
	m_poseList.resetMatrices();
	m_poseCollection.resetMatrices();

	int nextRec = 0;
	if (back != 0) {
		nextRec = 1;
	} else if (m_recording == 1 || m_recording == 2) {
		nextRec = 2;
	}
	if (static_cast<int>(m_recording) != nextRec) {
		sceSndxCategorySetVolume(1u, 1.0f);
		sceSndxCategorySetVolume(2u, 1.0f);
		m_recording = static_cast<unsigned int>(nextRec);
	}

	updateGuideAndHint();
	int status = sceMsgDialogGetStatus();
	if (status == kCommonDialogStatusFinished) {
		sceMsgDialogTerm();
	} else if (status == kCommonDialogStatusNone && m_recording != 0 &&
		   m_bgmSlot == 4 &&
		   (sceAudioInGetAdopt(SCE_AUDIO_IN_PORT_TYPE_VOICE) == 0 ||
		    sceAudioInGetStatus(1) == 1)) {
		wpMsgDialogShowSystemMsg(4, 0);
	}

	for (size_t i = 0; i < m_fadingVoices.size();) {
		CBoundWaveVoice *voice = m_fadingVoices[i];
		if (voice != NULL && voice->m_state == 3) {
			if (voice->m_mainPose != NULL) {
				m_renderSys.remove_instance(voice->m_mainPose);
				m_lightMain.remove_instance(voice->m_mainPose);
				WpModelPose::release(voice->m_mainPose);
				voice->m_mainPose = NULL;
			}
			if (voice->m_shadowPose != NULL) {
				m_renderSys.remove_instance(voice->m_shadowPose);
				WpModelPose::release(voice->m_shadowPose);
				voice->m_shadowPose = NULL;
			}
			if (voice->m_soundRes != NULL) {
				if (voice->m_soundRes->m_resId >= 0) {
					int err = sceSndxResourceUnregister(voice->m_soundRes->m_resId, 0, 0);
					if (err < 0)
						printf("[warning] sceSndxResourceUnregister(%d, 0, 0) -> %x\n",
						       voice->m_soundRes->m_resId, err);
				}
				delete voice->m_soundRes;
				voice->m_soundRes = NULL;
			}
			delete voice->m_anim;
			delete voice;
			m_fadingVoices.erase(m_fadingVoices.begin() + static_cast<ptrdiff_t>(i));
		} else {
			i++;
		}
	}

	unsigned int frame = m_micReserved[0] & 0x7Fu;
	for (size_t i = 0; i < m_fadingVoices.size(); i++)
		wpCharaUpdateVoicePhysics(m_fadingVoices[i], frame);
	for (size_t i = 0; i < m_activeVoices.size(); i++)
		wpCharaUpdateVoicePhysics(m_activeVoices[i], frame);

	if (m_touchMeObj != NULL)
		m_touchMeObj->update(1.0f / 60.0f);

	if (m_recording == 3) {
		void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CTopMenu2Seq), false);
		if (mem != NULL)
			return new (mem) CTopMenu2Seq();
		return NULL;
	}
	return NULL;
}

struct WpBoundWaveTexSet4 {
	SceGxmTexture *m_tex[4];
	WpBoundWaveTexSet4()
	{
		m_tex[0] = NULL;
		m_tex[1] = NULL;
		m_tex[2] = NULL;
		m_tex[3] = NULL;
	}
};

struct WpBoundWaveTexSet5 {
	SceGxmTexture *m_tex[5];
	WpBoundWaveTexSet5()
	{
		m_tex[0] = NULL;
		m_tex[1] = NULL;
		m_tex[2] = NULL;
		m_tex[3] = NULL;
		m_tex[4] = NULL;
	}
};

struct WpBoundWaveEffect {
	WpBoundWaveTexSet4 *m_texSet;
	SceGxmVertexProgram *m_vertProg;
	SceGxmFragmentProgram *m_fragProg;
	const SceGxmProgramParameter *m_mvpParam;
	const SceGxmProgramParameter *m_param;
	uint8_t m_simpleMode;
};

void CBoundWaveSeq::onPause()
{
	g_swMicActiveFlag = 0;
	if (m_bgmHandle >= 0) {
		g_charaSndSysStorage.stopSound(m_bgmHandle);
		m_bgmHandle = -1;
	}
	g_charaSndSysStorage.releaseResource(1);
	sceSndxCategorySetVolume(1u, 1.0f);
	sceSndxCategorySetVolume(2u, 1.0f);

	if (m_recReserved[0] != 0)
		operator delete(reinterpret_cast<void *>(m_recReserved[0]));
	m_recReserved[0] = 0;
	cleanupVoices();
	m_poseList.clear();
	m_poseCollection.clear();

	sceMotionStopSampling();
	if (s_micThreadState == 1)
		s_micThreadState = 2;
	int stat;
	SceUInt timeout = 1000000;
	int err = sceKernelWaitThreadEnd(s_micThreadId, &stat, &timeout);
	if (err != 0)
		printf("[error] sceKernelWaitThreadEnd() %x\n", err);
	sceKernelDeleteThread(s_micThreadId);
	s_micThreadId = -1;
	s_micThreadState = 0;

	if (m_touchMeObj != NULL) {
		m_touchMeObj->cleanup();
		delete m_touchMeObj;
		m_touchMeObj = NULL;
	}
	if (m_glyph != NULL)
		delete m_glyph;
	m_glyph = NULL;

	if (m_centerSphere != NULL) {
		WpBoundWaveEffect *fx = reinterpret_cast<WpBoundWaveEffect *>(m_centerSphere);
		SceGxmShaderPatcher *patcher =
			wpGetShaderPatcher(reinterpret_cast<unsigned char *>(g_shaderPatcherObject));
		sceGxmShaderPatcherReleaseVertexProgram(patcher, fx->m_vertProg);
		sceGxmShaderPatcherReleaseFragmentProgram(patcher, fx->m_fragProg);
		operator delete(fx);
	}
	m_centerSphere = NULL;

	if (m_bgModel != NULL) {
		WpBoundWaveEffect *fx = reinterpret_cast<WpBoundWaveEffect *>(m_bgModel);
		SceGxmShaderPatcher *patcher =
			wpGetShaderPatcher(reinterpret_cast<unsigned char *>(g_shaderPatcherObject));
		sceGxmShaderPatcherReleaseVertexProgram(patcher, fx->m_vertProg);
		sceGxmShaderPatcherReleaseFragmentProgram(patcher, fx->m_fragProg);
		operator delete(fx);
	}
	m_bgModel = NULL;

	if (m_lightParam != NULL)
		operator delete(wpFreeOwnedPtrA(reinterpret_cast<void **>(const_cast<void *>(m_lightParam))));
	m_lightParam = NULL;

	if (m_musicIcons != NULL)
		delete m_musicIcons;
	m_musicIcons = NULL;

	if (m_defState[2] != 0) {
		WpBoundWaveTexSet5 *set = reinterpret_cast<WpBoundWaveTexSet5 *>(m_defState[2]);
		WpModelTextureManager *mgr = g_charaHeapManager.m_textureManager;
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[0]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[1]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[2]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[3]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[4]));
		delete set;
	}
	m_defState[2] = 0;

	if (m_defState[1] != 0) {
		WpBoundWaveTexSet4 *set = reinterpret_cast<WpBoundWaveTexSet4 *>(m_defState[1]);
		WpModelTextureManager *mgr = g_charaHeapManager.m_textureManager;
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[1]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[2]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[0]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[3]));
		delete set;
	}
	m_defState[1] = 0;

	if (m_defState[0] != 0) {
		WpBoundWaveTexSet4 *set = reinterpret_cast<WpBoundWaveTexSet4 *>(m_defState[0]);
		WpModelTextureManager *mgr = g_charaHeapManager.m_textureManager;
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[1]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[2]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[0]));
		mgr->release(reinterpret_cast<WpModelTexture *>(set->m_tex[3]));
		delete set;
	}
	m_defState[0] = 0;

	wpCharaReleaseResourceDir("boundwave");
}

int CBoundWaveSeq::render()
{
	ColorDisplayBuffersPsp2 *display =
		reinterpret_cast<ColorDisplayBuffersPsp2 *>(g_charaDisplayStorage);
	GxmCmdBuffer *cmd = reinterpret_cast<GxmCmdBuffer *>(g_charaDisplayStorage + 0x2c);

	wpCharaManagerBeginScene(reinterpret_cast<unsigned char *>(&g_charaHeapManager), cmd, &m_camera);
	m_renderSys.uploadPosePalettes(cmd);

	for (size_t i = 0; i < m_fadingVoices.size(); i++) {
		wpBoundWaveUpdateVoiceTransform(m_fadingVoices[i], cmd);
		wpBoundWaveUpdateVoiceMaterial(m_fadingVoices[i], cmd);
	}
	for (size_t i = 0; i < m_activeVoices.size(); i++) {
		wpBoundWaveUpdateVoiceTransform(m_activeVoices[i], cmd);
		wpBoundWaveUpdateVoiceMaterial(m_activeVoices[i], cmd);
	}
	if (m_deletePose != NULL)
		wpCharaMaterialSetAlphaValue(cmd, m_deletePose, 1.0f);

	display->beginScene(NULL, NULL, 1);
	wpDisplayFlushStream(reinterpret_cast<unsigned int *>(display));

	if (m_recording != 3) {
		m_renderSys.renderBgGauges(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
		m_renderSys.renderObjects(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
		wpRenderFadeQuad(cmd, 0.6f, 0);
		cmd->emit(39, 0);
		cmd->emit(20, 0x00100000u);

		m_renderSys.renderGauges(cmd, reinterpret_cast<WpRenderQueue *>(g_charaRenderContext));
		wpCharaManagerFinalizeSubmit(g_charaRenderContext);
		cmd->emit(20, 0);

		if (m_touchMeObj != NULL) {
			m_touchMeObj->render(0);
			wpCharaManagerSubmitData(reinterpret_cast<unsigned char *>(&g_charaHeapManager));
		}
	}

	reinterpret_cast<WpAppMenu *>(g_hintAppState)->render(cmd);
	display->endScene(1);
	wpCharaManagerFinalizeSubmit(g_charaRenderContext);
	return 0;
}

WpAppSceneBase *wpCreateSwSeq(int arg)
{
	(void)arg;
	void *mem = g_wpHeaps[4].mHeap.allocate(sizeof(CBoundWaveSeq), false);
	if (mem != NULL)
		return new (mem) CBoundWaveSeq();
	return NULL;
}

/* 0x81017112 */
__attribute__((noinline)) void *wpCharaCreateWaveTex(const char *name, const char *brightness)
{
	wpCharaSetBasePathStorages("graphics/boundwave/", "");
	WpModelTextureManager *mgr = g_charaHeapManager.m_textureManager;
	SceGxmTexture *texA = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load(name)));
	SceGxmTexture *texJiraA = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load("tex_jira_a")));
	SceGxmTexture *texJiraB = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load("tex_jira_b")));
	SceGxmTexture *texB = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load(brightness)));
	if (texJiraA != NULL && texJiraB != NULL && texA != NULL && texB != NULL) {
		sceGxmTextureSetVAddrModeSafe(texJiraA, 0);
		sceGxmTextureSetUAddrModeSafe(texJiraA, 0);
		sceGxmTextureSetVAddrModeSafe(texJiraB, 0);
		sceGxmTextureSetUAddrModeSafe(texJiraB, 0);
		WpBoundWaveTexSet4 *set = new WpBoundWaveTexSet4;
		set->m_tex[0] = texA;
		set->m_tex[1] = texJiraA;
		set->m_tex[2] = texJiraB;
		set->m_tex[3] = texB;
		return set;
	}
	if (texA != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texA));
	if (texJiraA != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texJiraA));
	if (texJiraB != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texJiraB));
	if (texB != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texB));
	return NULL;
}

/* 0x8101723e */
__attribute__((noinline)) void *wpCharaCreateWaveDefault()
{
	wpCharaSetBasePathStorages("graphics/boundwave/", "");
	WpModelTextureManager *mgr = g_charaHeapManager.m_textureManager;
	SceGxmTexture *texGauge = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load("tex_level_gauge")));
	SceGxmTexture *texBar = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load("tex_level_bar")));
	SceGxmTexture *texMic = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load("tex_mic_normal_big")));
	SceGxmTexture *texRec = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load("tex_mic_rec")));
	SceGxmTexture *texBroken = reinterpret_cast<SceGxmTexture *>(const_cast<WpModelTexture *>(mgr->load("tex_mic_broken")));
	if (texGauge != NULL && texBar != NULL && texMic != NULL &&
	    texRec != NULL && texBroken != NULL) {
		sceGxmTextureSetVAddrModeSafe(texGauge, 2);
		sceGxmTextureSetUAddrModeSafe(texBar, 2);
		sceGxmTextureSetVAddrModeSafe(texMic, 2);
		sceGxmTextureSetUAddrModeSafe(texRec, 2);
		sceGxmTextureSetUAddrModeSafe(texBroken, 2);
		WpBoundWaveTexSet5 *set = new WpBoundWaveTexSet5;
		set->m_tex[0] = texGauge;
		set->m_tex[1] = texBar;
		set->m_tex[2] = texMic;
		set->m_tex[3] = texRec;
		set->m_tex[4] = texBroken;
		return set;
	}
	if (texGauge != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texGauge));
	if (texBar != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texBar));
	if (texMic != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texMic));
	if (texRec != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texRec));
	if (texBroken != NULL)
		mgr->release(reinterpret_cast<WpModelTexture *>(texBroken));
	return NULL;
}

struct WpBoundWaveCamera {
	float m_fovY;
	float m_aspect;
	float m_width;
	float m_height;
	float m_near;
	float m_tiltRad;
	float32x4_t m_eyePos;
};

/* 0x81017e34 */
__attribute__((noinline)) void wpBoundWaveUpdateCamera(WpBoundWaveCamera *cam,
						       WpMat4 *outView, WpMat4 *outProj)
{
	using namespace sce::Vectormath::Simd::Aos;

	cam->m_height = cam->m_aspect / (tanf(cam->m_fovY * 0.5f) * 2.0f);
	cam->m_width = cam->m_aspect / (sinf(cam->m_fovY * 0.5f) * 2.0f);
	cam->m_tiltRad = wpDegToRad(-30.0f);

	float s = sinf(cam->m_tiltRad);
	float eyeY = cam->m_width * s + cam->m_height;
	float c = cosf(cam->m_tiltRad);
	float eyeZ = cam->m_width * c + cam->m_aspect * 0.5f;
	Point3 eye(0.0f, eyeY, eyeZ);
	Point3 target(0.0f, -15.0f, 0.0f);
	cam->m_eyePos = eye.get128();

	*reinterpret_cast<Matrix4 *>(outView) = Matrix4::lookAt(eye, target, Vector3::yAxis());
	*reinterpret_cast<Matrix4 *>(outProj) = Matrix4::perspective(cam->m_fovY, 16.0f / 9.0f, 0.1f, 32768.0f);
}

struct WpBoundWaveMotionState {
	int m_axisState[3];
	int m_axisTrigger[3];
};

/* 0x810183a4 */
static inline int wpBoundWaveStepAxis(int &state, float v, float thresh)
{
	if (state == 1) {
		if (v <= 0.0f)
			state = 0;
	} else if (state == 2) {
		if (v >= 0.0f)
			state = 0;
	}
	if (state == 0) {
		if (v > thresh) {
			state = 1;
			return 1;
		}
		if (v < -thresh) {
			state = 2;
			return 2;
		}
	}
	return 0;
}

__attribute__((noinline)) void wpCharaStepRecordState(void *statePtr)
{
	WpBoundWaveMotionState *st = static_cast<WpBoundWaveMotionState *>(statePtr);
	SceMotionState motion;

	sceMotionGetState(&motion);
	st->m_axisTrigger[0] = wpBoundWaveStepAxis(st->m_axisState[0], motion.angularVelocity.x, 7.5f);
	st->m_axisTrigger[1] = wpBoundWaveStepAxis(st->m_axisState[1], motion.angularVelocity.y, 5.0f);
	st->m_axisTrigger[2] = wpBoundWaveStepAxis(st->m_axisState[2], motion.angularVelocity.z, 3.6f);
}

/* 0x8101b414 */
__attribute__((noinline)) void wpCharaUpdateVoicePhysics(
	CBoundWaveVoice *voice, unsigned int frame)
{
	switch (voice->m_state) {
	case 0:
		voice->m_scale += (2.0f / 3.0f);
		if (voice->m_scale > 10.0f) {
			voice->m_scale = 10.0f;
			voice->m_state = 1;
		}
		break;
	case 2:
		voice->m_scale -= 0.5f;
		if (voice->m_scale < 0.0f) {
			voice->m_scale = 0.0f;
			voice->m_state = 3;
		}
		break;
	default:
		break;
	}

	float stepRad = wpDegToRad(25.0f);
	float animTime = voice->m_animTime;
	CBoundWaveAnimParams *anim = voice->m_anim;
	float clamped = (animTime < 0.0f) ? 0.0f : animTime;
	float cur = 0.0f;
	float outT = 0.0f;
	if (!(clamped < 0.0f)) {
		float start = anim->m_start;
		float end = anim->m_end;
		cur = (1.0f - clamped) * start + clamped * end;
		outT = clamped;
	}
	anim->m_out = cur;
	anim->m_t = outT;

	if (animTime >= 0.0f) {
		voice->m_animTime = animTime + (1.0f / 60.0f);
		if (voice->m_animTime > 1.0f)
			voice->m_animTime = -1.0f;
	}

	float phase = fmodf(voice->m_phase + stepRad * (1.0f / 60.0f), 6.2831855f);
	voice->m_phase = phase;
	float radius = voice->m_radius;
	float x = radius * sinf(phase);
	float z = radius * cosf(phase);
	sce::Vectormath::Simd::Aos::Vector4 pos(x, 0.0f, z, voice->m_scale);
	voice->m_position = pos.get128();
	voice->m_anim->m_pos = pos.get128();

	if (voice->m_soundRes != NULL) {
		int signedFrame = static_cast<int>(frame);
		if ((signedFrame + 1) % 128 == voice->m_soundRes->m_startSlot) {
			int handle = sceSndxInstancePlay(voice->m_soundRes->m_resId, 0, 0);
			voice->m_playHandle = handle;
			if (handle >= 0) {
				sceSndxInstanceSetCategoryFlags(handle, 2u);
				sceSndxInstanceSetVolume(voice->m_playHandle, 1.0f);
				sceSndxInstanceSetFilterInLevel(voice->m_playHandle, 1.0f);
				sceSndxInstanceSetFilterOutLevel(voice->m_playHandle, 4.0f);
			}
		}
		if (signedFrame == voice->m_soundRes->m_endSlot)
			voice->m_animTime = 0.0f;
	}
}

struct WpSndxBuilderWaveDesc {
	int m_words[25];
};

struct WpSndxBuilderToneDesc {
	int m_flags;
	const char *m_name;
	int m_pad[5];
	float m_gain;
	int m_tail;
};

struct WpSndxBuilderKeyRegionDesc {
	int m_flags;
	int m_keyLow;
	int m_velocity;
	int m_velocityLow;
	int m_pitchBend;
	int m_rootKey;
	int m_tail[3];
};

struct WpSndxBuilderInstDesc {
	int m_midiProg;
	int m_regionCount;
	WpSndxBuilderKeyRegionDesc *m_regions;
};

struct WpSndxBuilderInstList {
	int m_count;
	WpSndxBuilderInstDesc *m_items;
};

struct WpSndxBuilderBankDesc {
	const char *m_name;
	int m_waveCount;
	WpSndxBuilderWaveDesc *m_waves;
	int m_seqCount;
	void *m_seqs;
	int m_toneCount;
	WpSndxBuilderToneDesc *m_tones;
	int m_instListCount;
	WpSndxBuilderInstList *m_instLists;
};

struct CBoundWaveMicSample {
	int m_startSlot;
	int m_endSlot;
	int m_sampleCount;
	int16_t *m_pcmBuf;
	unsigned int m_sndxSize;
	void *m_sndxBuf;
	int m_resId;
};

static inline __attribute__((always_inline)) std::vector<int> &wpBoundWaveMicAvgHistory()
{
	static std::vector<int> s_history;
	return s_history;
}

static inline __attribute__((always_inline)) std::vector<int> &wpBoundWaveMicPeakHistory()
{
	static std::vector<int> s_history;
	return s_history;
}

/* 0x81016f92 */
__attribute__((noinline)) static CBoundWaveMicSample *wpBoundWaveMicSampleInit(
	CBoundWaveMicSample *sample, int startSlot, int endSlot, int sampleCount)
{
	int endMod = (endSlot + 3) % 128;
	sample->m_startSlot = startSlot;
	sample->m_sampleCount = sampleCount;
	sample->m_endSlot = endMod;
	sample->m_pcmBuf = NULL;
	sample->m_sndxSize = 0;
	sample->m_sndxBuf = NULL;
	sample->m_resId = -1;

	size_t pcmBytes = static_cast<size_t>(sampleCount) * sizeof(int16_t);
	int16_t *pcm = static_cast<int16_t *>(malloc(pcmBytes));
	sample->m_pcmBuf = pcm;

	WpSndxBuilderWaveDesc wave;
	memset(&wave, 0, sizeof(wave));
	wave.m_words[0] = 1;
	wave.m_words[1] = 4;
	wave.m_words[2] = 1;
	float sampleRate = 16000.0f;
	memcpy(&wave.m_words[3], &sampleRate, sizeof(float));
	float gain = 1.0f;
	memcpy(&wave.m_words[5], &gain, sizeof(float));
	wave.m_words[6] = 0;
	wave.m_words[7] = sampleCount;
	wave.m_words[8] = -1;
	wave.m_words[9] = -1;
	wave.m_words[10] = static_cast<int>(reinterpret_cast<uintptr_t>(pcm));
	wave.m_words[11] = static_cast<int>(pcmBytes);

	WpSndxBuilderToneDesc tone;
	memset(&tone, 0, sizeof(tone));
	tone.m_name = "MIC";
	tone.m_gain = 1.0f;

	WpSndxBuilderKeyRegionDesc region;
	memset(&region, 0, sizeof(region));
	region.m_velocity = 127;
	region.m_pitchBend = 0x3FFF;
	region.m_rootKey = 60;

	WpSndxBuilderInstDesc inst;
	inst.m_midiProg = 123;
	inst.m_regionCount = 1;
	inst.m_regions = &region;

	unsigned int buildInfo;
	WpSndxBuilderInstList instList;
	instList.m_count = 1;
	instList.m_items = &inst;

	WpSndxBuilderBankDesc bank;
	bank.m_name = "Test-data";
	bank.m_waveCount = 1;
	bank.m_waves = &wave;
	bank.m_seqCount = 0;
	bank.m_seqs = NULL;
	bank.m_toneCount = 1;
	bank.m_tones = &tone;
	bank.m_instListCount = 1;
	bank.m_instLists = &instList;

	int err = sceSndxBuilderGetSndxNeededMemorySize(&bank, &sample->m_sndxSize, &buildInfo);
	if (err < 0) {
		printf("Error: sceSndxBuilderGetSndxNeededMemorySize() %x\n", err);
		__builtin_trap();
	}
	sample->m_sndxBuf = malloc(sample->m_sndxSize);
	err = sceSndxBuildPackSndxd(&bank, sample->m_sndxBuf, sample->m_sndxSize, NULL, 0u);
	if (err < 0) {
		printf("Error: sceSndxBuildPackSndxd() -> %x\n", err);
		__builtin_trap();
	}
	int resId = wpSndxRegisterResource(sample->m_sndxBuf, NULL, 0, 0, 0);
	sample->m_resId = resId;
	if (resId < 0)
		printf("[warning] sceSndxResourceRegister -> %x\n", resId);
	return sample;
}

/* 0x8101bad8 */
__attribute__((noinline))
static int wpBoundWaveAnalyzeMic(unsigned int slot, float *outLevel)
{
	unsigned int sum = 0;
	int peak = 0;
	const int16_t *samples = &s_micRingBuffer[(slot & 0xFFu) * 256u];
	for (unsigned int i = 0; i < 256u; ++i) {
		int v = abs(static_cast<int>(samples[i]));
		sum += static_cast<unsigned int>(v);
		if (v > peak)
			peak = v;
	}
	int avg = static_cast<int>(sum >> 8);
	unsigned int cur = static_cast<unsigned int>(s_micWriteCursor);
	unsigned int idx = cur % s_micHistoryB.size();
	s_micHistoryB[idx] = avg;
	s_micHistoryA[idx] = peak;
	s_micWriteCursor = static_cast<int>(cur + 1u);

	float level = fminf(sqrtf(static_cast<float>(avg)) / 60.0f, 1.0f);
	*outLevel = level;
	if (peak > 1600 && avg > 900 && (static_cast<float>(peak) / static_cast<float>(avg)) < 10.0f)
		return 3;
	*outLevel = fminf(level, 0.49f);
	if (avg < 400)
		return 0;
	if (avg < 700)
		return 1;
	return 2;
}

/* 0x8101bc0e */
__attribute__((noinline))
static CBoundWaveMicSample *wpBoundWaveBuildMicSample(
	uint64_t startFrame, uint64_t peakFrame, uint64_t endFrame,
	char clockLow, char beatTick)
{
	uint64_t startTick = (15360ULL * startFrame) / 16000ULL;
	uint64_t peakTick = (15360ULL * peakFrame) / 16000ULL;
	uint64_t durationTick = (15360ULL * endFrame) / 16000ULL - (startTick - 1ULL);
	uint64_t startSample = (16000ULL * startTick) / 60ULL;
	uint64_t sampleCount = (16000ULL * durationTick) / 60ULL;

	int relStart = (((beatTick + static_cast<int>(startTick) - clockLow + 122) & 0x7F) + 128) % 128;
	int relPeak = (((beatTick + static_cast<int>(peakTick) - clockLow + 122) & 0x7F) + 128) % 128;

	CBoundWaveMicSample *sample = new CBoundWaveMicSample();
	if (sample != NULL)
		wpBoundWaveMicSampleInit(sample, relStart, relPeak, static_cast<int>(sampleCount));

	unsigned int ringOffset = static_cast<unsigned int>(startSample) & 0xFFFFu;
	unsigned int toEnd = 0x10000u - ringOffset;
	if (sampleCount > toEnd) {
		memcpy(sample->m_pcmBuf, &s_micRingBuffer[ringOffset], toEnd * sizeof(int16_t));
		memcpy(sample->m_pcmBuf + toEnd, s_micRingBuffer,
		       static_cast<unsigned int>(sampleCount - toEnd) * sizeof(int16_t));
	} else {
		memcpy(sample->m_pcmBuf, &s_micRingBuffer[ringOffset],
		       static_cast<unsigned int>(sampleCount) * sizeof(int16_t));
	}
	return sample;
}

/* 0x8101be00 */
__attribute__((noinline)) void wpCharaUpdateMicCapture(CBoundWaveSeq *seq, bool active)
{
	unsigned int frame = s_micFrameIndex;
	uint64_t *micClock = reinterpret_cast<uint64_t *>(&seq->m_voiceState[7]);
	uint64_t curClock = *micClock;
	uint64_t targetClock = (15360u * frame) / 16000u;
	if (targetClock <= curClock + 3ULL)
		targetClock = curClock + 1ULL;
	*micClock = targetClock;

	unsigned int micState = seq->m_voiceState[0];
	unsigned int debounce = seq->m_voiceState[5];
	if (micState == 0) {
		if (active) {
			seq->m_voiceState[0] = 1;
			seq->m_voiceState[5] = 0;
		}
	} else if (micState == 1) {
		if (active) {
			debounce = debounce + 1;
			seq->m_voiceState[5] = debounce;
			if (debounce > 5)
				seq->m_voiceState[0] = 2;
		} else {
			seq->m_voiceState[0] = 0;
		}
	} else if (micState == 2 && !active) {
		seq->m_voiceState[0] = 0;
	}

	unsigned int cursor = seq->m_voiceState[4];
	float *micLevel = reinterpret_cast<float *>(&seq->m_ringMeta[1]);
	while (cursor != frame) {
		int kind = wpBoundWaveAnalyzeMic(cursor, micLevel);
		if (seq->m_voiceState[0] != 2 || cursor < 10u) {
			*micLevel = fminf(*micLevel, 0.49f);
			kind = 0;
		}
		int capState = static_cast<int>(seq->m_voiceState[1]);
		if (capState <= 0) {
			if (kind == 3) {
				seq->m_voiceState[2] = cursor;
				seq->m_voiceState[1] = 2;
				seq->m_voiceState[3] = cursor;
				seq->m_voiceState[5] = 0;
				seq->spawnVoice();
			} else if (kind != 0) {
				seq->m_voiceState[2] = cursor;
				seq->m_voiceState[1] = 1;
			}
		} else if (capState == 1) {
			if (kind == 3) {
				seq->m_voiceState[3] = cursor;
				seq->m_voiceState[1] = 2;
				seq->m_voiceState[5] = 0;
				seq->spawnVoice();
			} else if (kind == 0 || cursor > seq->m_voiceState[2] + 100u) {
				seq->m_voiceState[1] = 0;
			}
		} else if (capState == 2) {
			unsigned int silence = (kind == 0) ? (seq->m_voiceState[5] + 1u) : 0u;
			seq->m_voiceState[5] = silence;
			if (silence > 8u || cursor > seq->m_voiceState[2] + 100u) {
				if (!seq->m_activeVoices.empty() && seq->m_activeVoices.back()->m_soundRes == NULL) {
					CBoundWaveMicSample *sample = wpBoundWaveBuildMicSample(
						static_cast<uint64_t>(seq->m_voiceState[2]),
						static_cast<uint64_t>(seq->m_voiceState[3]),
						static_cast<uint64_t>(cursor - 4u),
						static_cast<char>(*micClock),
						static_cast<char>(seq->m_micReserved[0]));
					if (sample != NULL) {
						CBoundWaveVoice *voice = seq->m_activeVoices.back();
						if (voice->m_soundRes != NULL)
							wpBoundWaveDeleteSoundRes(voice->m_soundRes);
						voice->m_soundRes = reinterpret_cast<CBoundWaveSoundRes *>(sample);
					}
				}
				seq->m_voiceState[1] = 0;
				seq->m_voiceState[2] = static_cast<unsigned int>(-1);
				seq->m_voiceState[3] = static_cast<unsigned int>(-1);
			}
		}
		++cursor;
	}
	seq->m_voiceState[4] = frame;
}

static const char *const kBoundWaveScratchSounds[16] = {
	"SW_SCRATCH9", "SW_M_CLAP",    "SW_SCRATCH7",  "SW_TAMBOURINE",
	"SW_SCRATCH9", "SW_SCRATCH10", "SW_SCRATCH15", "SW_H_CYMBAL",
	"SW_SCRATCH9", "SW_J_VOX",     "SW_J_VIB",     "SW_J_CYMBAL",
	"SW_SCRATCH9", "SW_R_HARM",    "SW_R_GTR",     "SW_R_CYMBAL",
};

struct WpBoundWaveRearTouch {
	void *m_reserved;
	std::vector<int> m_prevIds;
	uint8_t m_hitRight;
	uint8_t m_hitLeft;
};

/* 0x81016940 moved to boundwave_reartouch.cpp */
extern void wpBoundWaveRearTouchUpdate(WpBoundWaveRearTouch *rt, TouchPanel *panel);

struct CharaCtrlSample {
	unsigned int isTriggered(unsigned int mask) const;
};

/* 0x8101c092 */
__attribute__((noinline))
void wpCharaUpdateTouchInput(CBoundWaveSeq *seq, bool *outPressed, char *outBack)
{
	g_touchSys.update();
	TouchPanel *front = g_touchSys.getPanel(0);
	WpMenuUpdateResult menuRes;
	reinterpret_cast<WpAppMenu *>(g_hintAppState)->update(&menuRes);

	if (menuRes.m_appState == 3 && menuRes.m_action == 5)
		seq->m_voiceState[1] = 3u;
	if (menuRes.m_appState == 3 && menuRes.m_action == 2) {
		seq->cleanupVoices();
		seq->setVoiceSlot(seq->m_bgmSlot);
	}

	const SceTouchPanelInfo &info = front->getPanelInfo();
	float width = static_cast<float>(info.maxAaX - info.minAaX);
	float height = static_cast<float>(info.maxAaY - info.minAaY);
	float minX = static_cast<float>(info.minAaX);
	float minY = static_cast<float>(info.minAaY);

	unsigned int nextSlot = seq->m_bgmSlot;
	TouchSlot slot;
	if (seq->m_bgmHandle == 0 && menuRes.m_appState == 4 &&
	    front->getHistoryInRect(&slot,
				    static_cast<unsigned short>(minX + width * 0.6354167f),
				    static_cast<unsigned short>(minY + height * 0.7996324f),
				    static_cast<unsigned short>(minX + width * 0.7395833f),
				    static_cast<unsigned short>(minY + height * 0.9834559f),
				    0u) != 0) {
		nextSlot = (seq->m_bgmSlot + 1u) & 3u;
	} else {
		CharaCtrlSample *ctrl = reinterpret_cast<CharaCtrlSample *>(&g_charaCtrlSample);
		if (ctrl->isTriggered(0x40u) != 0)
			nextSlot = 0u;
		else if (ctrl->isTriggered(0x80u) != 0)
			nextSlot = 1u;
		else if (ctrl->isTriggered(0x10u) != 0)
			nextSlot = 2u;
		else if (ctrl->isTriggered(0x20u) != 0)
			nextSlot = 3u;
	}
	if (nextSlot != seq->m_bgmSlot)
		seq->setVoiceSlot(nextSlot);

	if (seq->m_bgmHandle == 0 && menuRes.m_appState == 4 &&
	    front->getHistoryInRect(&slot,
				    static_cast<unsigned short>(minX + width * 0.25520834f),
				    static_cast<unsigned short>(minY + height * 0.7996324f),
				    static_cast<unsigned short>(minX + width * 0.359375f),
				    static_cast<unsigned short>(minY + height * 0.9834559f),
				    0u) != 0) {
		if (!seq->m_activeVoices.empty()) {
			CBoundWaveVoice *voice = seq->m_activeVoices.back();
			seq->m_activeVoices.pop_back();
			seq->m_fadingVoices.push_back(voice);
			if (voice->m_state < 2)
				voice->m_state = 2;
		}
	}

	bool hitA = front->isTouchInRect(
		static_cast<unsigned short>(minX + width * 0.6354167f),
		static_cast<unsigned short>(minY + height * 0.7996324f),
		static_cast<unsigned short>(minX + width * 0.7395833f),
		static_cast<unsigned short>(minY + height * 0.9834559f)) != 0;
	bool hitB = front->isTouchInRect(
		static_cast<unsigned short>(minX + width * 0.25520834f),
		static_cast<unsigned short>(minY + height * 0.7996324f),
		static_cast<unsigned short>(minX + width * 0.359375f),
		static_cast<unsigned short>(minY + height * 0.9834559f)) != 0;
	bool hitC = front->isTouchInRect(
		static_cast<unsigned short>(minX + width * 0.921875f),
		static_cast<unsigned short>(minY + height * 0.8639706f),
		static_cast<unsigned short>(minX + width * 1.0f),
		static_cast<unsigned short>(minY + height * 1.0f)) != 0;
	bool hitD = front->isTouchInRect(
		static_cast<unsigned short>(minX + width * 0.0f),
		static_cast<unsigned short>(minY + height * 0.8639706f),
		static_cast<unsigned short>(minX + width * 0.072916664f),
		static_cast<unsigned short>(minY + height * 1.0f)) != 0;
	bool blocked = hitA || hitB || hitC || hitD;

	bool back = (menuRes.m_appState != 4);
	*outBack = static_cast<char>(back ? 1 : 0);
	bool pressed = false;
	if (!back && menuRes.m_action < 0)
		pressed = !blocked;
	*outPressed = pressed;

	WpBoundWaveRearTouch *rt = reinterpret_cast<WpBoundWaveRearTouch *>(&seq->m_ringItems);
	wpBoundWaveRearTouchUpdate(rt, g_touchSys.getPanel(1));
	CharaCtrlSample *ctrl = reinterpret_cast<CharaCtrlSample *>(&g_charaCtrlSample);
	if (seq->m_guideState == 5 &&
	    (rt->m_hitRight != 0u || rt->m_hitLeft != 0u || ctrl->isTriggered(0x4000u) != 0)) {
		int handle = g_charaSndSysStorage.playByName(
			kBoundWaveScratchSounds[seq->m_bgmSlot * 4u + 3u], 1);
		if (handle >= 0)
			sceSndxInstanceSetCategoryFlags(handle, 2u);
	}
}

#include "wp_embedded_shaders.h"
extern unsigned int wpGetProgramParameterRegIndex(const SceGxmProgram *prog, const char *name);
extern "C" const void *sceGxmProgramFindParameterByName(const void *program, const char *name);

SceGxmShaderPatcherId g_boundWaveVertProgId;
SceGxmShaderPatcherId g_boundWaveFragProgId;
SceGxmShaderPatcherId g_boundWaveSimpleVertProgId;
SceGxmShaderPatcherId g_boundWaveSimpleFragProgId;
SceGxmShaderPatcherId g_boundWaveSpriteFragProgId;

/* 0x810173ae */
WpBoundWaveEffect *wpCharaCreateWaveEffect(WpBoundWaveEffect *fx, WpBoundWaveTexSet4 *tex, int mode)
{
	fx->m_texSet = tex;
	fx->m_vertProg = NULL;
	fx->m_fragProg = NULL;
	fx->m_mvpParam = NULL;
	fx->m_simpleMode = static_cast<uint8_t>(mode);

	const SceGxmProgram *prog = reinterpret_cast<const SceGxmProgram *>(g_wpProgModelV);
	SceGxmShaderPatcherId vprogId = g_boundWaveVertProgId;
	SceGxmShaderPatcherId fprogId = g_boundWaveFragProgId;
	if (fx->m_simpleMode != 0u) {
		prog = reinterpret_cast<const SceGxmProgram *>(g_wpProgModelSimpleV);
		vprogId = g_boundWaveSimpleVertProgId;
		fprogId = g_boundWaveSimpleFragProgId;
	}

	SceGxmVertexAttribute attrs[3];
	attrs[0].streamIndex = 0;
	attrs[0].offset = 0;
	attrs[0].format = 9;
	attrs[0].componentCount = 3;
	attrs[0].regIndex = static_cast<uint16_t>(wpGetProgramParameterRegIndex(prog, "vert"));
	attrs[1].streamIndex = 1;
	attrs[1].offset = 0;
	attrs[1].format = 6;
	attrs[1].componentCount = 2;
	attrs[1].regIndex = static_cast<uint16_t>(wpGetProgramParameterRegIndex(prog, "st0"));
	attrs[2].streamIndex = 2;
	attrs[2].offset = 0;
	attrs[2].format = 6;
	attrs[2].componentCount = 3;
	attrs[2].regIndex = static_cast<uint16_t>(wpGetProgramParameterRegIndex(prog, "st1"));

	SceGxmVertexStream streams[3];
	streams[0].stride = 16;
	streams[0].indexSource = 0;
	streams[1].stride = 4;
	streams[1].indexSource = 0;
	streams[2].stride = 6;
	streams[2].indexSource = 0;

	SceGxmShaderPatcher *patcher =
		wpGetShaderPatcher(reinterpret_cast<unsigned char *>(g_shaderPatcherObject));
	sceGxmShaderPatcherCreateVertexProgram(patcher, reinterpret_cast<unsigned int>(vprogId),
					       attrs, 3u, streams, 3u, &fx->m_vertProg);

	SceGxmBlendInfo blendInfo;
	blendInfo.colorMask = 0x0Fu;
	blendInfo.colorFunc = 1;
	blendInfo.alphaFunc = 1;
	blendInfo.colorSrc = 4;
	blendInfo.colorDst = 1;
	blendInfo.alphaSrc = 1;
	blendInfo.alphaDst = 0;
	sceGxmShaderPatcherCreateFragmentProgram(patcher, reinterpret_cast<unsigned int>(fprogId),
						 1, 0, &blendInfo, prog, &fx->m_fragProg);

	fx->m_mvpParam = reinterpret_cast<const SceGxmProgramParameter *>(
		sceGxmProgramFindParameterByName(prog, "mvp"));
	fx->m_param = reinterpret_cast<const SceGxmProgramParameter *>(
		sceGxmProgramFindParameterByName(prog, "param"));
	return fx;
}

static inline void wpBoundWaveEmitUniform4(GxmCmdBuffer *cmd,
					   const SceGxmProgramParameter *param,
					   const float *vals,
					   unsigned int count)
{
	unsigned int byteSize = 12u + count * 4u;
	uint32_t *rec = cmd->m_second.reserve(byteSize);
	if (rec == NULL)
		return;
	rec[0] = reinterpret_cast<uintptr_t>(param);
	rec[1] = 0;
	rec[2] = count;
	memcpy(rec + 3, vals, count * 4u);
	cmd->m_second.m_cur += byteSize;
	cmd->emit(69u, reinterpret_cast<uintptr_t>(rec));
}

static inline void wpBoundWaveEmitStream(GxmCmdBuffer *cmd, unsigned int index, const void *ptr)
{
	uint32_t *rec = cmd->m_second.reserve(8u);
	if (rec == NULL)
		return;
	rec[0] = reinterpret_cast<uintptr_t>(ptr);
	rec[1] = index;
	cmd->m_second.m_cur += 8u;
	cmd->emit(81u, reinterpret_cast<uintptr_t>(rec));
}

/* 0x81017548 */
__attribute__((noinline)) void wpBoundWaveDrawRing(WpBoundWaveEffect *fx, GxmCmdBuffer *cmd,
						   const WpMat4 *mvp, float32x4_t center,
						   float outerRadius, float ringWidth,
						   float wavePhase, float period)
{
	cmd->setTexture(0u, reinterpret_cast<const uint32_t *>(fx->m_texSet->m_tex[0]));
	cmd->setTexture(3u, reinterpret_cast<const uint32_t *>(fx->m_texSet->m_tex[3]));
	if (fx->m_simpleMode == 0u) {
		cmd->setTexture(1u, reinterpret_cast<const uint32_t *>(fx->m_texSet->m_tex[1]));
		cmd->setTexture(2u, reinterpret_cast<const uint32_t *>(fx->m_texSet->m_tex[2]));
	}
	cmd->emit(64u, reinterpret_cast<uintptr_t>(fx->m_vertProg));
	cmd->emit(66u, reinterpret_cast<uintptr_t>(fx->m_fragProg));

	wpBoundWaveEmitUniform4(cmd, fx->m_mvpParam, reinterpret_cast<const float *>(mvp), 16u);

	float innerRadius = outerRadius - ringWidth;
	float normOuter = outerRadius / period;
	float normInner = innerRadius / period;
	float twoPi = 6.2831855f;
	float waveParams[4];
	waveParams[0] = 12.0f;
	waveParams[1] = 3.0f;
	waveParams[2] = sinf(normOuter * twoPi) * 0.5f + 0.5f;
	waveParams[3] = -wavePhase;
	wpBoundWaveEmitUniform4(cmd, fx->m_param, waveParams, 4u);

	float maxChord = acosf(0.2f);
	float denom = 1.0f - (0.2f / outerRadius);
	unsigned int segments = static_cast<unsigned int>(ceilf(3.1415927f / denom));
	(void)maxChord;
	unsigned int vertCount = segments * 2u;

	float *posBuf = static_cast<float *>(cmd->m_second.allocAligned(segments * 32u, 4u));
	if (posBuf != NULL)
		wpBoundWaveEmitStream(cmd, 0u, posBuf);
	uint16_t *uv0Buf = static_cast<uint16_t *>(cmd->m_second.allocAligned(segments * 8u, 4u));
	if (uv0Buf != NULL)
		wpBoundWaveEmitStream(cmd, 1u, uv0Buf);
	uint16_t *uv1Buf = static_cast<uint16_t *>(cmd->m_second.allocAligned(segments * 12u, 4u));
	if (uv1Buf != NULL)
		wpBoundWaveEmitStream(cmd, 2u, uv1Buf);

	uint16_t outerU = static_cast<uint16_t>(normOuter * 65535.0f);
	uint16_t innerU = static_cast<uint16_t>(normInner * 65535.0f);
	float outerJitter = normOuter * 32767.0f;
	float innerJitter = normInner * 32767.0f;

	for (unsigned int i = 0; i < segments; ++i) {
		float t = static_cast<float>(i) / static_cast<float>(segments - 1u);
		float angle = t * twoPi;
		float sx = sinf(angle);
		float cx = cosf(angle);
		float32x4_t outerOff = { sx * outerRadius, 0.0f, cx * outerRadius, 0.0f };
		float32x4_t innerOff = { sx * innerRadius, 0.0f, cx * innerRadius, 0.0f };
		float32x4_t pOut = vaddq_f32(outerOff, center);
		float32x4_t pIn = vaddq_f32(innerOff, center);
		posBuf[0] = vgetq_lane_f32(pOut, 0);
		posBuf[1] = vgetq_lane_f32(pOut, 1);
		posBuf[2] = vgetq_lane_f32(pOut, 2);
		posBuf[3] = 0.0f;
		posBuf[4] = vgetq_lane_f32(pIn, 0);
		posBuf[5] = vgetq_lane_f32(pIn, 1);
		posBuf[6] = vgetq_lane_f32(pIn, 2);
		posBuf[7] = 0.0f;
		posBuf += 8;

		uint16_t uvOut = static_cast<uint16_t>(angle * outerJitter + 32768.0f);
		uint16_t uvIn = static_cast<uint16_t>(angle * innerJitter + 32768.0f);
		uv0Buf[0] = uvOut;
		uv0Buf[1] = uvOut;
		uv0Buf[2] = uvIn;
		uv0Buf[3] = uvIn;
		uv0Buf += 4;

		uint16_t segU = static_cast<uint16_t>(t * 65535.0f);
		uv1Buf[0] = segU;
		uv1Buf[1] = outerU;
		uv1Buf[2] = 0u;
		uv1Buf[3] = segU;
		uv1Buf[4] = innerU;
		uv1Buf[5] = 0xFFFFu;
		uv1Buf += 6;
	}

	uint16_t *idxBuf = static_cast<uint16_t *>(cmd->m_second.allocAligned(segments * 4u, 4u));
	for (unsigned int i = 0; i < vertCount; ++i)
		idxBuf[i] = static_cast<uint16_t>(i);

	uint32_t *drawRec = cmd->m_second.reserve(16u);
	if (drawRec == NULL)
		return;
	drawRec[0] = reinterpret_cast<uintptr_t>(idxBuf);
	drawRec[1] = 0x0C000000u;
	drawRec[2] = 0u;
	drawRec[3] = vertCount;
	cmd->m_second.m_cur += 16u;
	cmd->emit(82u, reinterpret_cast<uintptr_t>(drawRec));
}

/* 0x8101d69c */
__attribute__((noinline)) void wpBoundWaveRenderHud(CBoundWaveSeq *seq, GxmCmdBuffer *cmd,
						    float level, float alpha)
{
	bool isRecording = (seq->m_voiceState[1] == 2u);
	uint32_t color = (static_cast<uint32_t>(alpha * 255.0f) << 24) + 0xFFFFFFu;

	WpSprite2D gauge(reinterpret_cast<WpBoundWaveTexSet5 *>(seq->m_defState[2])->m_tex[1]);
	gauge.m_fragmentProgram = reinterpret_cast<void *>(g_boundWaveSpriteFragProgId);
	float gaugeFill = level * 0.99607843f;
	uint32_t gaugeBits = 0;
	memcpy(&gaugeBits, &gaugeFill, sizeof(gaugeBits));
	gauge.m_fragmentUniforms.push_back(gaugeBits);
	gauge.m_scale = 1.0f;
	gauge.m_color = color;
	gauge.draw(cmd, 0.0f, 0.0f);

	if (isRecording) {
		WpBoundWaveTexSet5 *texSet = reinterpret_cast<WpBoundWaveTexSet5 *>(seq->m_defState[2]);
		const SceGxmTexture *iconTex = (level > 0.9f) ? texSet->m_tex[4] : texSet->m_tex[3];
		WpSprite2D icon(iconTex);
		icon.m_scale = 1.0f;
		icon.m_color = color;
		icon.draw(cmd, 0.0f, 0.0f);
	} else {
		WpSprite2D icon(reinterpret_cast<WpBoundWaveTexSet5 *>(seq->m_defState[2])->m_tex[2]);
		icon.m_scale = (level + 1.0f) * 0.5f;
		icon.m_color = color;
		icon.draw(cmd, 0.0f, 0.0f);
	}

	WpSprite2D frame(reinterpret_cast<WpBoundWaveTexSet5 *>(seq->m_defState[2])->m_tex[0]);
	frame.m_scale = 1.0f;
	frame.m_color = color;
	frame.draw(cmd, 0.0f, 0.0f);

	if (seq->m_glyph != NULL) {
		float scale = isRecording ? 2.0f : 1.0f;
		wpCmdDrawGlyphQuad(seq->m_glyph, cmd, color, 0.0f, 0.5f, scale);
	}
}
