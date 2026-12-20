#include "top_obj.h"

#include <math.h>

#include "touch_sys.h"

extern TouchSys g_touchSys;

void CGlobe::init(WpCamera *camera, float size)
{
	CSphereObj::init(camera, size, 0.0f);
	m_touchId = -1;
	m_state = 0;
	m_flickTouchId = -1;
}

void CGlobe::cleanup()
{
	m_globeModel.cleanup();
}

void CGlobe::updateTouch()
{
	TouchPanel *panel = g_touchSys.getPanel(1);
	WpQuat step;
	WpQuat rotation;
	wpQuatInit(&step);
	wpQuatInit(&rotation);
	wpQuatIdentity(&rotation);
	TouchSlot *touches;
	unsigned int num;
	TouchSlot slot;
	if (m_state == 2) {
		float inertia;
		if (panel->getCurrentTouches(&touches, &num) != 0) {
			if (m_flickTouchId == -1) {
				inertia = m_inertia * 0.9f;
				for (unsigned int i = 0; i < num; i++) {
					if (touches[i].m_id != -1)
						m_flickTouchId = touches[i].m_id;
				}
			} else if (panel->getTouchById(&slot, m_flickTouchId) != 0) {
				float dx = (float)(slot.m_x - slot.m_start_x);
				float dy = (float)(slot.m_y - slot.m_start_y);
				float dist = sqrtf(dy * dy + dx * dx);
				inertia = m_inertia * 0.9f;
				if (dist > 5.0f)
					m_state = 1;
			} else {
				m_flickTouchId = -1;
				inertia = m_inertia * 0.9f;
			}
		} else {
			inertia = m_inertia * 0.99f;
		}
		m_inertia = inertia;
		if (inertia < 0.0001f)
			m_state = 0;
		rotation = m_rotation;
		wpQuatAxisAngleVec(&step, &m_spinAxis.x, inertia);
	} else {
		bool idle = false;
		if (panel->getCurrentTouches(&touches, &num) != 0) {
			if (m_touchId == -1) {
				unsigned int i;
				for (i = 0; i < num; i++) {
					if (touches[i].m_id == -1)
						continue;
					slot = touches[i];
					if (slot.m_x >= 384 && slot.m_x < 1536 && slot.m_y >= 272 &&
					    slot.m_y < 816)
						break;
				}
				if (i < num) {
					m_touchId = touches[i].m_id;
					m_grabRotation = m_rotation;
					rotation = m_rotation;
					wpQuatIdentity(&step);
					wpCharaSubSetPair(&m_dragPair, -slot.m_x, -slot.m_y);
					wpCharaSubSetPair(&m_axisPair, -slot.m_x, -slot.m_y);
					m_state = 1;
				} else {
					idle = true;
				}
			} else {
				if (panel->getTouchById(&slot, m_touchId) != 0) {
					rotation = m_grabRotation;
					wpCharaVecPairDrag(&m_dragPair, -slot.m_x, -slot.m_y);
					*wpFloatArrayAtB(&step.x, 0) = *wpFloatArrayAtB(&m_dragPair.m_rotation.x, 0);
					*wpFloatArrayAtB(&step.x, 1) = *wpFloatArrayAtB(&m_dragPair.m_rotation.x, 1);
					*wpFloatArrayAtB(&step.x, 2) = *wpFloatArrayAtB(&m_dragPair.m_rotation.x, 2);
					*wpFloatArrayAtB(&step.x, 3) = *wpFloatArrayAtB(&m_dragPair.m_rotation.x, 3);
					wpCharaVecPairDrag(&m_axisPair, -slot.m_x, -slot.m_y);
					m_spinAxis = m_axisPair.m_axis;
					m_inertia = m_axisPair.m_angle;
					wpCharaSubSetPair(&m_axisPair, -slot.m_x, -slot.m_y);
				} else {
					m_touchId = -1;
					rotation = m_grabRotation;
					wpQuatIdentity(&step);
				}
			}
		} else {
			if (m_touchId >= 0) {
				rotation = m_rotation;
				wpQuatAxisAngleVec(&step, &m_spinAxis.x, m_inertia);
				m_state = 2;
				m_touchId = -1;
			} else {
				idle = true;
			}
		}
		if (idle) {
			wpQuatAxisAngle(&step, 0.0017453294f, -0.3971f, 0.9177f, 0.0f);
			rotation = m_rotation;
		}
	}
	WpQuat result;
	wpQuatMulB(&result, &step, &rotation);
	m_rotation = result;
}

void CGlobe::updateIdle()
{
	WpQuat step;
	WpQuat rotation;
	wpQuatInit(&step);
	wpQuatInit(&rotation);
	wpQuatAxisAngle(&step, 0.0017453294f, -0.3971f, 0.9177f, 0.0f);
	rotation = m_rotation;
	WpQuat result;
	wpQuatMulB(&result, &step, &rotation);
	m_rotation = result;
}

void CGlobe::render(const WpVec4 *lights, unsigned int count)
{
	WpMat4 matrix;
	wpMat4Identity(&matrix);
	wpQuatToMat4(&m_rotation, &matrix);
	WpMat4 copy;
	m_globeModel.setLights(wpMat4Copy(&copy, &matrix), lights, count);
}

void CGlobe::initType(int type)
{
	m_globeModel.init(type);
}

int CGlobe::getTypeNum()
{
	return 4;
}
