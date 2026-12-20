#pragma once

#include <stdint.h>

#include "chara.h"
#include "clear_obj.h"
#include "surface_psp2.h"
#include "wp_camera.h"

struct SceGxmProgramParameter;

/* Picture frame on the top menu: the character model is rendered into an
 * offscreen surface, which is drawn as a textured quad over a fading shadow.
 * Idle animations chain randomly through a weighted transition table. */
class CPict {
public:
	enum {
		ANIM_NEXT_NUM = 4,
	};

	struct AnimData {
		const char *m_name;
		unsigned int m_nextNum;
		unsigned int m_rate[ANIM_NEXT_NUM];
		unsigned int m_next[ANIM_NEXT_NUM];
	};

	void init(WpCamera *camera);
	void cleanup();
	void update();
	void render();
	void renderSurface();
	bool isIconLoop();

	WpCamera *m_camera;
	CharaObject m_model;
	CharaObject m_icon;
	unsigned int m_animNum;
	unsigned int m_animIndex;
	uint8_t m_iconShown;
	AnimData *m_anims;
	WpSndxMtState m_random;
	unsigned short m_touchWidth;
	unsigned short m_touchHeight;
	unsigned short m_touchX;
	unsigned short m_touchY;
	int m_state;
	int m_iconState;
	int m_reserved;
	int m_shadowJoint;
	WpCamera m_surfaceCamera;
	WpVertexBuffer m_shadowMesh;
	WpVertexBuffer m_reflectMesh;
	const SceGxmProgramParameter *m_mvpParam;
	ColorSurfacePsp2 m_surface;
	float m_shadowBaseY;
	SceGxmVertexProgram *m_shadowVertexProgram;
	SceGxmFragmentProgram *m_shadowFragmentProgram;
	SceGxmVertexProgram *m_reflectVertexProgram;
	SceGxmFragmentProgram *m_reflectFragmentProgram;

private:
	unsigned int findAnim(const char *name);
};
