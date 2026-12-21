#pragma once

#include <arm_neon.h>
#include <stdint.h>
#include <vector>

#include "app_scene.h"
#include "model_resources.h"
#include "render_light_system.h"
#include "render_system.h"
#include "wp_camera.h"
#include "wp_font.h"

class CSurvivalSeq;
class WpMenuDigitBank;

struct CSurvivalTask {
	CSurvivalTask();
	virtual ~CSurvivalTask() {}
	virtual void onAdded() {}
	virtual void drawMain() = 0;
	virtual void drawPassA(int pass) { (void)pass; }
	virtual void drawPassB(int pass) { (void)pass; }
	virtual void update(float dt) = 0;

	union {
		uint32_t m_flags;
		struct {
			uint32_t m_drawable : 1;
			uint32_t m_updatable : 1;
			uint32_t m_alive : 1;
		};
	};
};

struct CSurvivalTargetRect {
	uint32_t m_state;
	float m_x;
	float m_y;
	float m_w;
	float m_h;
};

struct CSurvivalPictomanAnimInfo {
	uint32_t m_id;
	const char *m_name;
	float m_blendTime;
	uint8_t m_looping;
	uint8_t m_blockScore;
	uint8_t m_allowChain;
	uint8_t m_reserved;
};

extern CSurvivalPictomanAnimInfo g_survivalPictomanAnims[13];
extern const float g_survivalBoundWidth;
extern float32x4_t g_survivalGravity;

struct CSurvivalDualList {
	CSurvivalDualList();
	~CSurvivalDualList();
	void flush();
	void update(float dt);
	void drawMain();
	void drawPassA(int pass);
	void drawPassB(int pass);
	void add(CSurvivalTask *task);
	int isEmpty() const;
	void clear(int flag);

	std::vector<CSurvivalTask *> m_active;
	std::vector<CSurvivalTask *> m_pending;
};

struct CSurvivalHintIcons {
	uint32_t m_reserved;
	const void *m_texLeftA;
	const void *m_texLeftB;
	const void *m_texRightA;
	const void *m_texRightB;
	float m_blinkTimer;
	uint8_t m_visible;
};

struct CSurvivalReplayBuf {
	uint8_t m_header[8];
	uint32_t m_count;
	uint16_t m_frames[3600][6];
};

struct CSurvivalReplayStream {
	CSurvivalReplayBuf *m_buf;
	uint32_t m_cursor;
};

struct CSurvivalInputState {
	int16_t m_swingFrames;
	int16_t m_moveSpeed;
	uint16_t m_flags;
	int16_t m_rotX;
	int16_t m_rotY;
	int16_t m_rotZ;

	void update();
	void fromMatrix(const sce::Vectormath::Simd::Aos::Matrix3 &rot);
	void toMatrix(float32x4_t outCols[3]) const;
};

struct CSurvivalPictoman {
	CSurvivalPictoman(CSurvivalSeq *owner, WpModelPose *mainPose, void *skel,
			  WpModelPose *shadowA, WpModelPose *shadowB);
	void updateState(float dt);
	void update(float dt);
	void render(GxmCmdBuffer *cmd);

	CSurvivalSeq *m_owner;
	uint16_t m_input[6];
	CSurvivalReplayStream *m_recorder;
	CSurvivalReplayStream *m_player;
	CSurvivalTargetRect *m_target;
	int m_hipJointIdx;
	WpModelPose *m_mainPose;
	WpModelPose *m_shadowPoseA;
	WpModelPose *m_shadowPoseB;
	uint32_t m_viewAlign;
	WpRenderView m_view;
	WpShaderParams m_shaderParamsA;
	WpShaderParams m_shaderParamsB;
	void *m_skel;
	uint8_t m_motionCtrl[0x3C];
	float32x4_t *m_jointMats;
	uint32_t m_jointAlign;
	uint8_t m_skinBuf[0x30];
	float m_posX;
	float m_velY;
	float m_posY;
	uint8_t m_onGround;
	uint8_t m_damaged;
	uint8_t m_stateAlign[2];
	int m_animId;
	int m_prevAnimId;
	float m_stateTimer;
	float m_animTime;
	float m_prevAnimTime;
};

/* Welcome Park "Digit Space" / "Bounce" (survival / bb_app) minigame scene (0x7E8 bytes). */
class CSurvivalSeq : public WpAppSceneBase {
public:
	CSurvivalSeq();
	virtual ~CSurvivalSeq() {}
	virtual void onEnter();
	virtual void onExit();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();
	virtual int isFinished();

	static void loadResources(WpModelDefineList *models, std::vector<const char *> *names);
	void initStage();
	void updateLightPos(const float32x4_t *mat);
	void syncPictomanLight(float32x4_t *outMat);
	void spawnStar(float dt);
	void spawnBall(float minY, float maxY);
	void updatePhase();
	void updateInput();

	uint32_t m_stateFlag;
	WpModelDefineList m_modelDefs;
	RenderLightSystem m_lightMain;
	RenderLightSystem m_lightSub;
	RenderSystem m_renderSys;
	std::vector<void *> m_items;
	uint32_t m_renderTarget;
	uint32_t m_viewHandle;
	WpPoseList m_poseList;
	WpPoseCollection m_poseCollection;
	uint32_t m_stageState;
	uint8_t m_stageActive;
	uint8_t m_stageAlign[3];
	uint32_t m_stageVars[4];
	CSurvivalPictoman *m_pictoman;
	CSurvivalDualList m_listA;
	CSurvivalDualList m_listB;
	CSurvivalDualList m_listC;
	CSurvivalDualList m_listD;
	uint8_t m_paused;
	uint8_t m_pausedAlign[3];
	uint32_t m_mode;
	uint32_t m_phase;
	float m_phaseTimer;
	uint32_t m_scoreState;
	uint32_t m_levelIndex;
	uint32_t m_modeTail[2];
	WpFont m_font;
	uint32_t m_textureObj;
	uint32_t m_pauseFlag;
	uint32_t m_scoreVal;
	WpMenuDigitBank *m_digitBank;
	uint32_t m_effectA;
	uint32_t m_effectB;
	void *m_starHolder;
	void *m_stageObj;
	CSurvivalHintIcons *m_hintIcons;
};

struct CSurvivalBall : public CSurvivalTask {
	CSurvivalBall(CSurvivalSeq *seq, WpModelPose *mainPose, WpModelPose *shadowPose,
		      WpModelPose *wallShadowPose, float32x4_t pos, float32x4_t vel,
		      float radius, uint32_t color);
	virtual ~CSurvivalBall()
	{
		if (m_mainPose != NULL) {
			m_seq->m_renderSys.remove_instance(m_mainPose);
			m_seq->m_lightMain.remove_instance(m_mainPose);
			WpModelPose::release(m_mainPose);
			m_mainPose = NULL;
		}
		if (m_shadowPose != NULL) {
			m_seq->m_renderSys.remove_instance(m_shadowPose);
			WpModelPose::release(m_shadowPose);
			m_shadowPose = NULL;
		}
		if (m_wallShadowPose != NULL) {
			m_seq->m_renderSys.remove_instance(m_wallShadowPose);
			WpModelPose::release(m_wallShadowPose);
			m_wallShadowPose = NULL;
		}
	}
	virtual void onAdded();
	virtual void drawMain();
	virtual void drawPassA(int pass);
	virtual void update(float dt);

	CSurvivalSeq *m_seq;
	CSurvivalTargetRect *m_target;
	WpModelPose *m_mainPose;
	WpModelPose *m_shadowPose;
	WpModelPose *m_wallShadowPose;
	WpShaderParams m_shaderParamsA;
	WpShaderParams m_shaderParamsB;
	float32x4_t m_basis[3];
	float32x4_t m_pos;
	float32x4_t m_vel;
	float m_radius;
	float m_timeToBound;
	uint32_t m_color;
	int16_t m_prevAngle;
	float m_spinAngle;
	float m_spinTarget;
	uint8_t m_scored;
	const char *m_boundSeName;
};

struct WpQuadDrawState;
struct CSurvivalStarShaderSrc {
	uint8_t m_header[0x44];
	float m_color[4];
};

struct CSurvivalScorePopup : public CSurvivalTask {
	CSurvivalScorePopup(WpMenuDigitBank *digitBank, int kind, int points,
			    float posX, float posY);
	virtual ~CSurvivalScorePopup() {}
	virtual void drawMain() {}
	virtual void drawPassB(int pass);
	virtual void update(float dt);

	WpMenuDigitBank *m_digitBank;
	float m_posX;
	float m_posY;
	int m_kind;
	int m_points;
	float m_timer;
	std::string m_label;
};

struct CSurvivalStar : public CSurvivalTask {
	virtual ~CSurvivalStar()
	{
		if (m_mainPose != NULL) {
			m_seq->m_renderSys.remove_instance(m_mainPose);
			m_seq->m_lightMain.remove_instance(m_mainPose);
			WpModelPose::release(m_mainPose);
			m_mainPose = NULL;
		}
		if (m_shadowPose != NULL) {
			m_seq->m_renderSys.remove_instance(m_shadowPose);
			WpModelPose::release(m_shadowPose);
			m_shadowPose = NULL;
		}
		if (m_wallShadowPose != NULL) {
			m_seq->m_renderSys.remove_instance(m_wallShadowPose);
			WpModelPose::release(m_wallShadowPose);
			m_wallShadowPose = NULL;
		}
	}
	virtual void onAdded();
	virtual void drawMain();
	virtual void drawPassA(int pass);
	virtual void update(float dt);

	CSurvivalSeq *m_seq;
	CSurvivalTargetRect *m_target;
	uint32_t m_isGold;
	WpModelPose *m_mainPose;
	WpModelPose *m_shadowPose;
	WpModelPose *m_wallShadowPose;
	float32x4_t m_basis[3];
	float32x4_t m_pos;
	float m_scale;
	uint8_t m_visible;
	uint32_t m_state;
	float m_timer;
	CSurvivalStarShaderSrc *m_shaderSrc;
	WpShaderParams m_shaderParamsA;
	WpShaderParams m_shaderParamsB;
};

struct CSurvivalNarrationTask : public CSurvivalTask {
	virtual ~CSurvivalNarrationTask();
	virtual void drawMain() {}
	virtual void drawPassB(int pass);
	virtual void update(float dt);

	uint32_t m_reserved;
	float m_timer;
	WpQuadDrawState *m_quad;
	int m_kind;
	float m_delay;
	unsigned int m_narrationId;
	uint8_t m_force;
};

struct CSurvivalStarLight {
	CSurvivalSeq *m_seq;
	WpModelPose *m_pose;
	uint32_t m_effectHandle;
	uint32_t m_reserved;
	WpRenderView m_view;
	float m_yaw;
	uint32_t m_reservedTail;
	float32x4_t m_pos;

	void update();
};

extern const char *const g_survivalBallModels[7];
extern const uint32_t g_survivalBallColors[7];
