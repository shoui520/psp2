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
	virtual ~CSurvivalTask() {}
	virtual void onAdded() = 0;
	virtual void drawMain() = 0;
	virtual void drawPassA(int pass) = 0;
	virtual void drawPassB(int pass) = 0;
	virtual void update(float dt) = 0;

	uint32_t m_flags;
};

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

struct CSurvivalPictoman {
	CSurvivalSeq *m_owner;
	uint32_t m_state[3];
	uint32_t m_renderTarget;
	uint32_t m_vertices;
	uint32_t m_reservedA[2];
	WpModelPose *m_mainPose;
	WpModelPose *m_shadowPoseA;
	WpModelPose *m_shadowPoseB;
	uint32_t m_reservedB[100];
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

	void loadResources(WpModelDefineList *models, std::vector<const char *> *names);
	void initStage();
	void updateCameraFromPictoman();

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
	uint32_t m_ownedA;
	uint32_t m_ownedB;
	void *m_starHolder;
	void *m_stageObj;
	CSurvivalHintIcons *m_hintIcons;
};
