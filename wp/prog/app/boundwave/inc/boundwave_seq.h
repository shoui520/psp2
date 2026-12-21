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

class CBoundWaveSeq;
class CharaObject;

struct CBoundWaveSoundRes {
	int m_startSlot;
	int m_endSlot;
	int m_sampleCount;
	void *m_pcmBuf;
	unsigned int m_sndxSize;
	void *m_sndxBuf;
	int m_resId;
};

struct CBoundWaveAnimParams {
	float m_cur;
	float m_start;
	float m_end;
	float m_limit;
	float32x4_t m_pos;
	float m_out;
	float m_t;
};

struct CBoundWaveVoice {
	CBoundWaveVoice(CBoundWaveSeq *owner, WpModelPose *mainPose, WpModelPose *shadowPose)
		: m_owner(owner)
		, m_mainPose(mainPose)
		, m_shadowPose(shadowPose)
	{
	}
	CBoundWaveSeq *m_owner;
	WpModelPose *m_mainPose;
	WpModelPose *m_shadowPose;
	WpShaderParams m_shaderParams;
	float32x4_t m_position;
	float m_radius;
	float m_phase;
	int m_kind;
	CBoundWaveSoundRes *m_soundRes;
	int m_playHandle;
	int m_flags;
	uint64_t m_startTime;
	uint32_t m_reservedA;
	uint32_t m_reservedB;
	CBoundWaveAnimParams *m_anim;
	float m_animTime;
	int m_state;
	float m_scale;
};

struct CBoundWaveMusicIcons {
	~CBoundWaveMusicIcons()
	{
		for (std::vector<WpModelPose *>::iterator it = m_poses.begin();
		     it != m_poses.end(); ++it) {
			if (*it != NULL) {
				m_renderSys->remove_gauge(*it);
				WpModelPose::release(*it);
			}
		}
		m_poses.clear();
	}
	RenderSystem *m_renderSys;
	std::vector<WpModelPose *> m_poses;
};

/* Welcome Park "Loop Voice" (boundwave / sw_app) minigame scene (0x9B8 bytes). */
class CBoundWaveSeq : public WpAppSceneBase {
public:
	CBoundWaveSeq();
	virtual ~CBoundWaveSeq() {}
	virtual void onEnter();
	virtual void onExit();
	virtual void onPause();
	virtual WpAppSceneBase *update();
	virtual int render();
	virtual int isFinished();

	int setVoiceSlot(unsigned int slot);
	int initAssets();
	void cleanupVoices();
	void spawnVoice();
	void updateGuideAndHint();

	WpModelDefineList m_modelDefs;
	uint32_t m_defState[3];
	RenderLightSystem m_lightMain;
	RenderLightSystem m_lightSub;
	RenderSystem m_renderSys;
	bool m_cameraDragging;
	uint8_t m_cameraAlign[7];
	float m_camElevation;
	float m_camDist;
	uint32_t m_camReserved[2];
	uint32_t m_touchActive;
	uint32_t m_touchTimer;
	uint32_t m_dragReserved[4];
	WpPoseList m_poseList;
	WpPoseCollection m_poseCollection;
	int m_bgmHandle;
	uint32_t m_recording;
	uint32_t m_recReserved[1];
	std::vector<CBoundWaveVoice *> m_activeVoices;
	std::vector<CBoundWaveVoice *> m_fadingVoices;
	uint32_t m_voiceState[9];
	int m_bgmDirty;
	unsigned int m_bgmSlot;
	uint32_t m_micReserved[7];
	WpModelPose *m_centerSphere;
	WpModelPose *m_bgModel;
	std::vector<void *> m_ringItems;
	uint32_t m_ringMeta[3];
	const void *m_lightParam;
	CBoundWaveMusicIcons *m_musicIcons;
	int m_guideState;
	float m_idleTimer;
	WpFont m_font;
	WpGlyph *m_glyph;
	WpCamera m_camera;
	CharaObject *m_touchMeObj;
	WpModelPose *m_deletePose;
	uint32_t m_sceneTail[5];
};

WpAppSceneBase *wpCreateSwSeq(int arg);
