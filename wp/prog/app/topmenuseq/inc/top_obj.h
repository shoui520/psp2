#pragma once

#include <stdint.h>

#include "chara.h"
#include "clear_obj.h"
#include "wp_math.h"

class WpCamera;

/* Rotating sphere shown on the top menu: its CharaObject is spun by
 * m_rotation around the scene origin at distance m_radius. */
class CSphereObj {
public:
	virtual ~CSphereObj() {}
	virtual CharaObject *getModel() { return &m_model; }

	void init(WpCamera *camera, float size, float radius);

	float m_size;
	float m_radius;
	WpQuat m_rotation;
	CharaObject m_model;
};

/* Application icon ball: rolls on the sphere surface, leaves a trail and
 * blinks its additive transparency model while selected. */
class CIconBall : public CSphereObj {
public:
	struct TrailVertex {
		float m_position[3];
		float m_normal[3];
		uint32_t m_color;
		float m_uv[2];
	};

	__attribute__((always_inline)) CIconBall() {}
	void setSpinSpeed(float speed);
	void rewindCollision(WpVec4 *myPos, WpVec4 *otherPos, CIconBall *other);
	void init(WpCamera *camera, float size, float radius, const WpVec4 *basePos);
	void cleanup();
	void update();
	void render(GxmCmdBuffer *buffer, int variant);
	void renderTrail(GxmCmdBuffer *buffer);
	void updatePosition(const WpMat4 *matrix);
	void load(int group, int index, unsigned int *params, int mode);
	void setScale(float x, float y, float z);
	void setBlink(unsigned char blink);
	void calcSpin();
	void collide(CIconBall *other);

	WpVec4 getVelocity()
	{
		float speed = m_radius * 2.0f * 3.141592f * (m_spinSpeed / 360.0f);
		WpVec4 pos;
		WpVec4 next;
		WpVec4 dir;
		wpVec4Init(&pos);
		wpVec4Init(&next);
		wpVec4Init(&dir);
		WpQuat rotation;
		WpQuat step;
		wpQuatInit(&rotation);
		wpQuatInit(&step);
		WpMat4 matrix;
		wpMat4Identity(&matrix);
		pos = m_worldPos;
		rotation = m_rotation;
		wpQuatAxisAngleVec(&step, &m_spinAxis.x, 0.00017453293f);
		WpQuat spun;
		wpQuatMulB(&spun, &step, &rotation);
		rotation = spun;
		wpQuatToMat4(&rotation, &matrix);
		wpMat4MulVec(&matrix, &next, &m_basePos);
		WpVec4 delta;
		wpVec4Sub(&delta, &next, &pos);
		dir = delta;
		wpVec4Normalize(&dir);
		WpVec4 velocity;
		wpVec4Mul(&velocity, &dir, speed);
		return velocity;
	}

	void setVelocity(const WpVec4 *newVelocity)
	{
		WpVec4 velocity;
		wpVec4Copy(&velocity, newVelocity);
		float speed = wpVec4Length(&velocity) * 360.0f / (m_radius * 2.0f * 3.141592f);
		if (speed > 9.0f)
			speed = 9.0f;
		m_spinSpeed = speed;
		WpVec4 pos;
		wpVec4Copy(&pos, &m_worldPos);
		WpVec4 axis;
		wpVec4Cross(&axis, &pos, &velocity);
		m_spinAxis = axis;
		wpVec4Normalize(&m_spinAxis);
	}

	WpVec4 m_basePos;
	WpVec4 m_worldPos;
	WpVec4 m_spinFrom;
	WpVec4 m_spinTo;
	float m_spinSpeed;
	WpVec4 m_spinAxis;
	int m_timer;
	WpVec4 m_homeDir;
	CharaObject m_transModel;
	uint8_t m_blink;
	float m_alpha;
	float m_alphaStep;
	uint8_t m_held;
	int m_trailHead;
	int m_trailWrite;
	int m_trailCount;
	uint8_t m_trailWrapped;
	WpVec4 m_trail[30];
	WpVertexBuffer m_trailMesh;
};

/* Earth/moon globe model: binds its cube/layer textures and the light
 * colour cycle before drawing. */
class CGlobeModel : public CharaObject {
public:
	void setupDraw();
	virtual void cleanup();
	virtual void render(int variant);
	void init(int type);
	void setLights(const WpMat4 *matrix, const WpVec4 *lights, unsigned int count);

	int m_type;
	WpMat4 m_lightMatrix;
	WpVec4 m_lights[6];
	unsigned int m_lightCount;
};

/* Centre globe: rotated by touch drags (with inertia) and idle spin. */
class CGlobe : public CSphereObj {
public:
	virtual CharaObject *getModel() { return &m_globeModel; }

	void init(WpCamera *camera, float size);
	void cleanup();
	void updateTouch();
	void updateIdle();
	void render(const WpVec4 *lights, unsigned int count);
	void initType(int type);
	int getTypeNum();

	int m_touchId;
	int m_state;
	WpVec4 m_spinAxis;
	float m_inertia;
	int m_flickTouchId;
	WpQuat m_grabRotation;
	WpCharaVecPair m_dragPair;
	WpCharaVecPair m_axisPair;
	CGlobeModel m_globeModel;
};
