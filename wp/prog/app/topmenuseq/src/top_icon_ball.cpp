#include "top_obj.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "render_queue.h"
#include "shd_patcher.h"
#include "wp_camera.h"

extern unsigned int g_iconTrailVprogId;
extern unsigned int g_iconTrailFprogId;

static SceGxmVertexProgram *s_trailVertexProgram = NULL;
static SceGxmFragmentProgram *s_trailFragmentProgram = NULL;
static const SceGxmProgramParameter *s_trailMvpParam = NULL;

void CIconBall::setSpinSpeed(float speed)
{
	if (speed > 9.0f)
		speed = 9.0f;
	m_spinSpeed = speed;
}

void CIconBall::rewindCollision(WpVec4 *myPos, WpVec4 *otherPos, CIconBall *other)
{
	WpQuat myStep;
	WpQuat otherStep;
	WpQuat myRotation;
	WpQuat otherRotation;
	wpQuatInit(&myStep);
	wpQuatInit(&otherStep);
	wpQuatInit(&myRotation);
	wpQuatInit(&otherRotation);

	WpVec4 myAxis;
	WpVec4 otherAxis;
	wpVec4Mul(&myAxis, &m_spinAxis, -1.0f);
	wpVec4Mul(&otherAxis, &other->m_spinAxis, -1.0f);
	wpQuatAxisAngleVec(&myStep, &myAxis.x, m_spinSpeed / 10.0f * 3.1415927f / 180.0f);
	myRotation = m_rotation;
	wpQuatAxisAngleVec(&otherStep, &otherAxis.x,
			   other->m_spinSpeed / 10.0f * 3.1415927f / 180.0f);
	otherRotation = other->m_rotation;

	WpVec4 myBase;
	WpVec4 otherBase;
	WpVec4 myCur;
	WpVec4 otherCur;
	wpVec4Copy(&myBase, &m_basePos);
	wpVec4Copy(&otherBase, &other->m_basePos);
	wpVec4Copy(&myCur, &m_worldPos);
	wpVec4Copy(&otherCur, &other->m_worldPos);

	WpMat4 myMatrix;
	WpMat4 otherMatrix;
	wpMat4Identity(&myMatrix);
	wpMat4Identity(&otherMatrix);

	for (int i = 0; i < 10; i++) {
		WpQuat rotated;
		WpVec4 diff;
		wpQuatMulB(&rotated, &myStep, &myRotation);
		myRotation = rotated;
		wpQuatToMat4(&myRotation, &myMatrix);
		wpMat4MulVec(&myMatrix, &myCur, &myBase);
		wpVec4Sub(&diff, &myCur, &otherCur);
		if (80.0f - wpVec4Length(&diff) <= 0.0f)
			break;

		wpQuatMulB(&rotated, &otherStep, &otherRotation);
		otherRotation = rotated;
		wpQuatToMat4(&otherRotation, &otherMatrix);
		wpMat4MulVec(&otherMatrix, &otherCur, &otherBase);
		wpVec4Sub(&diff, &myCur, &otherCur);
		if (80.0f - wpVec4Length(&diff) <= 0.0f)
			break;
	}

	*myPos = myCur;
	*otherPos = otherCur;
}

void CIconBall::init(WpCamera *camera, float size, float radius, const WpVec4 *basePos)
{
	CSphereObj::init(camera, size, radius);
	m_transModel.initMenuObject(camera);

	unsigned int random = wpCharaNextRandom();
	m_spinAxis.x = (random & 1) ? (float)random : -(float)random;
	random = wpCharaNextRandom();
	m_spinAxis.y = (random & 1) ? (float)random : -(float)random;
	random = wpCharaNextRandom();
	m_spinAxis.z = (random & 1) ? (float)random : -(float)random;
	m_spinAxis.w = 1.0f;
	wpVec4Normalize(&m_spinAxis);

	m_spinSpeed = 0.0f;
	m_timer = 180;
	m_basePos = *basePos;
	m_blink = 0;
	m_alpha = 0.0f;
	m_alphaStep = 0.0066666664f;
	m_held = 0;

	if (s_trailVertexProgram == NULL && s_trailFragmentProgram == NULL) {
		WpVprogVattrInfo vattr;
		vattr.m_attr_num = 2;
		vattr.m_stride = sizeof(TrailVertex);
		vattr.m_attrs[0].m_semantic = 11;
		vattr.m_attrs[0].m_semanticIndex = 0;
		vattr.m_attrs[0].m_componentCount = 3;
		vattr.m_attrs[0].m_format = 9;
		vattr.m_attrs[0].m_offset = 0;
		vattr.m_attrs[1].m_semantic = 6;
		vattr.m_attrs[1].m_semanticIndex = 0;
		vattr.m_attrs[1].m_componentCount = 4;
		vattr.m_attrs[1].m_format = 4;
		vattr.m_attrs[1].m_offset = 24;

		SceGxmBlendInfo blend;
		blend.colorMask = 15;
		blend.colorFunc = 1;
		blend.alphaFunc = 1;
		blend.colorSrc = 4;
		blend.colorDst = 1;
		blend.alphaSrc = 4;
		blend.alphaDst = 1;

		wpCreateShaderPrograms(reinterpret_cast<SceGxmShaderPatcher **>(g_shaderPatcherObject),
				       &s_trailVertexProgram, &s_trailFragmentProgram,
				       reinterpret_cast<SceGxmShaderPatcherId>(g_iconTrailVprogId),
				       reinterpret_cast<SceGxmShaderPatcherId>(g_iconTrailFprogId),
				       &vattr, &blend);
		s_trailMvpParam = wpFindProgramParameter(g_iconTrailVprogId, "mvp");
	}
}

void CIconBall::cleanup()
{
	getModel()->cleanup();
	m_transModel.cleanup();
	m_trailMesh.reset();
}

void CIconBall::update()
{
	getModel()->update(0.0f);
	if (m_blink != 0) {
		float alpha = m_alpha + m_alphaStep;
		if (alpha < 0.0f) {
			m_alphaStep = 0.01f;
			alpha = m_alpha + 0.01f;
		} else if (alpha > 0.55f) {
			m_alphaStep = -0.01f;
			alpha = m_alpha + -0.01f;
		}
		m_alpha = alpha;
		WpCharaAlphaParam *transparency = m_transModel.getTransparency();
		transparency->m_alpha = m_alpha;
	}
	m_transModel.update(0.0f);
}

void CIconBall::render(GxmCmdBuffer *buffer, int variant)
{
	(void)buffer;
	getModel()->render(variant);
	if (m_alpha > 0.0f)
		m_transModel.render(variant);
}

void CIconBall::renderTrail(GxmCmdBuffer *buffer)
{
	WpMat4 *mvp = static_cast<WpMat4 *>(buffer->m_second.allocAligned(sizeof(WpMat4), 16));
	memcpy(mvp, getModel()->m_camera->getViewProjectionMatrix(), sizeof(WpMat4));
	buffer->m_first.push(64, reinterpret_cast<uint32_t>(s_trailVertexProgram));
	buffer->m_first.push(66, reinterpret_cast<uint32_t>(s_trailFragmentProgram));
	buffer->setUniformDataF(s_trailMvpParam, 0, 16, mvp->m);

	WpVec4 side;
	WpVec4 normal;
	wpVec4Init(&side);
	wpVec4Init(&normal);
	m_trailMesh.allocVertexData(buffer, 2 * sizeof(TrailVertex) * m_trailCount);
	TrailVertex *vertex = reinterpret_cast<TrailVertex *>(m_trailMesh.m_vertexData);
	unsigned char started = 0;
	unsigned int vertexCount = 0;
	for (int i = m_trailCount - 1; i >= 0; i--) {
		WpVec4 *point = &m_trail[(m_trailHead + i) % 30];
		if (started == 0) {
			WpVec4 diff;
			wpVec4Sub(&diff, point, &m_worldPos);
			if (wpVec4Length(&diff) < 40.0f)
				continue;
			started = 1;
		}
		WpVec4 result;
		wpVec4Sub(&result, point, &m_trail[(m_trailHead + i + 1) % 30]);
		side = result;
		wpVec4Cross(&result, &side, point);
		normal = result;
		wpVec4Normalize(&normal);
		wpVec4ScaleTo(&normal, 5.0f);
		uint32_t color = (uint32_t)(i * 0x03000000) | 0x909090;
		float x = point->x;
		vertex[0].m_position[0] = x + normal.x;
		vertex[1].m_position[0] = x - normal.x;
		float y = point->y;
		vertex[0].m_position[1] = y + normal.y;
		vertex[1].m_position[1] = y - normal.y;
		float z = point->z;
		vertex[0].m_position[2] = z + normal.z;
		vertex[1].m_position[2] = z - normal.z;
		vertex[0].m_color = color;
		vertex[1].m_color = color;
		vertex += 2;
		vertexCount += 2;
	}
	if (vertexCount == 0)
		return;

	m_trailMesh.allocIndexData(buffer, vertexCount);
	uint16_t *index = m_trailMesh.m_indexData;
	for (unsigned int i = 0; i < vertexCount; i++)
		*index++ = (uint16_t)i;
	buffer->m_first.push(39, 0);
	m_trailMesh.emitVertexData(buffer);
}

void CIconBall::updatePosition(const WpMat4 *matrix)
{
	WpVec4 position;
	wpVec4Init(&position);
	wpMat4MulVec(matrix, &position, &m_basePos);
	m_worldPos = position;
	getModel()->m_position = position;
	m_transModel.m_position = position;

	int write = m_trailWrite;
	int count = m_trailCount;
	if (m_trailWrapped == 0) {
		if (write >= 30) {
			m_trailWrapped = 1;
			m_trailHead = (m_trailHead + 1) % 30;
		}
	} else {
		m_trailHead = (m_trailHead + 1) % 30;
	}
	if (count < 30)
		m_trailCount = count + 1;
	m_trailWrite = write % 30;
	WpVec4 *point = &m_trail[m_trailWrite];
	point->x = position.x;
	point->y = position.y;
	point->z = position.z - 5.0f;
	point->w = position.w;
	m_trailWrite++;
}

void CIconBall::load(int group, int index, unsigned int *params, int mode)
{
	char name[260];
	sprintf(name, "md0%d%d_icon_ball%d.irm", group + 1, index + 1, index + 1);
	getModel()->allocateHeapHandle(name, params, mode);
	sprintf(name, "md0%d%d_icon_ball%d_tr.irm", group + 1, index + 1, index + 1);
	m_transModel.allocateHeapHandle(name, params, mode);
	m_transModel.ensureAlphaParam();
	m_transModel.getTransparency()->m_enabled = 1;
	m_transModel.getTransparency()->m_alpha = 0.0f;
}

void CIconBall::setScale(float x, float y, float z)
{
	CharaObject *model = getModel();
	model->m_scaleX = x;
	model->m_scaleY = y;
	model->m_scaleZ = z;
	m_transModel.m_scaleX = x;
	m_transModel.m_scaleY = y;
	m_transModel.m_scaleZ = z;
}

void CIconBall::setBlink(unsigned char blink)
{
	m_blink = blink;
	m_alpha = 0.0f;
	m_alphaStep = 0.0066666664f;
}

void CIconBall::calcSpin()
{
	WpVec4 from;
	WpVec4 to;
	WpVec4 axis;
	WpQuat rotation;
	wpVec4Init(&from);
	wpVec4Init(&to);
	wpVec4Init(&axis);
	wpQuatInit(&rotation);
	from = m_spinFrom;
	to = m_spinTo;
	wpVec4Normalize(&from);
	wpVec4Normalize(&to);
	float cosAngle = wpVec4Dot(&from, &to);
	if (cosAngle < -1.0f)
		cosAngle = -1.0f;
	else if (cosAngle > 1.0f)
		cosAngle = 1.0f;
	float angle = acosf(cosAngle) * 180.0f / 3.1415927f;
	if (angle > 9.0f)
		angle = 9.0f;
	m_spinSpeed = angle;
	WpVec4 cross;
	wpVec4Cross(&cross, &from, &to);
	axis = cross;
	wpVec4Normalize(&axis);
	m_spinAxis = axis;
}

void CIconBall::collide(CIconBall *other)
{
	WpVec4 myVelocity;
	WpVec4 otherVelocity;
	WpVec4 myNewVelocity;
	WpVec4 otherNewVelocity;
	WpVec4 normal;
	WpVec4 myContact;
	WpVec4 otherContact;
	wpVec4Init(&myVelocity);
	wpVec4Init(&otherVelocity);
	wpVec4Init(&myNewVelocity);
	wpVec4Init(&otherNewVelocity);
	wpVec4Init(&normal);
	wpVec4Init(&myContact);
	wpVec4Init(&otherContact);

	rewindCollision(&myContact, &otherContact, other);
	WpVec4 diff;
	wpVec4Sub(&diff, &otherContact, &myContact);
	normal = diff;
	wpVec4Normalize(&normal);

	myVelocity = getVelocity();
	otherVelocity = other->getVelocity();

	WpVec4 scaled;
	WpVec4 relative;
	WpVec4 impulse;
	WpVec4 sum;
	wpVec4Scale(&scaled, &normal, -1.0f);
	wpVec4Sub(&relative, &myVelocity, &otherVelocity);
	wpVec4Mul(&impulse, &scaled, wpVec4Dot(&relative, &normal));
	wpVec4Add(&sum, &impulse, &myVelocity);
	myNewVelocity = sum;

	wpVec4Sub(&impulse, &myVelocity, &otherVelocity);
	wpVec4Mul(&scaled, &normal, wpVec4Dot(&impulse, &normal));
	wpVec4Add(&relative, &scaled, &otherVelocity);
	otherNewVelocity = relative;

	if (m_held != 0) {
		WpVec4 still;
		myNewVelocity = *wpVec4Set(&still, 0.0f, 0.0f, 0.0f, 1.0f);
	} else if (other->m_held != 0) {
		WpVec4 still;
		otherNewVelocity = *wpVec4Set(&still, 0.0f, 0.0f, 0.0f, 1.0f);
	}

	setVelocity(&myNewVelocity);
	other->setVelocity(&otherNewVelocity);
}
