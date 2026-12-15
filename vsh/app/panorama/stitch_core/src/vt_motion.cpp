#include "stitch_core_internal.h"

using namespace sce::Vectormath::Simd;
using namespace sce::Vectormath::Simd::Aos;

static __attribute__((always_inline)) inline void Mat4ToQuat(const SceUMatrix4 &m, float *q) {
	float rot00 = m.f[0][0], rot10 = m.f[0][1], rot20 = m.f[0][2];
	float rot01 = m.f[1][0], rot11 = m.f[1][1], rot21 = m.f[1][2];
	float rot02 = m.f[2][0], rot12 = m.f[2][1], rot22 = m.f[2][2];
	float trace = rot00 + rot11 + rot22;
	if (trace > 0.0f) {
		float scale = sqrtf(trace + 1.0f) * 2.0f;
		q[0] = (rot21 - rot12) / scale; q[1] = (rot02 - rot20) / scale; q[2] = (rot10 - rot01) / scale; q[3] = 0.25f * scale;
	} else if (rot00 > rot11 && rot00 > rot22) {
		float scale = sqrtf(1.0f + rot00 - rot11 - rot22) * 2.0f;
		q[0] = 0.25f * scale; q[1] = (rot01 + rot10) / scale; q[2] = (rot02 + rot20) / scale; q[3] = (rot21 - rot12) / scale;
	} else if (rot11 > rot22) {
		float scale = sqrtf(1.0f + rot11 - rot00 - rot22) * 2.0f;
		q[0] = (rot01 + rot10) / scale; q[1] = 0.25f * scale; q[2] = (rot12 + rot21) / scale; q[3] = (rot02 - rot20) / scale;
	} else {
		float scale = sqrtf(1.0f + rot22 - rot00 - rot11) * 2.0f;
		q[0] = (rot02 + rot20) / scale; q[1] = (rot12 + rot21) / scale; q[2] = 0.25f * scale; q[3] = (rot10 - rot01) / scale;
	}
}

static SceUMatrix4 SlerpRotationMatrix(const SceUMatrix4 &cur, const SceUMatrix4 &prev, float alpha) {
	float qCur[4], qPrev[4];
	Mat4ToQuat(cur, qCur);
	Mat4ToQuat(prev, qPrev);

	float curX = qCur[0], curY = qCur[1], curZ = qCur[2], curW = qCur[3];
	float prevX = qPrev[0], prevY = qPrev[1], prevZ = qPrev[2], prevW = qPrev[3];

	float cosAngle = curX * prevX + curY * prevY + curZ * prevZ + curW * prevW;
	if (cosAngle < 0.0f) {
		cosAngle = -cosAngle;
		prevX = -prevX; prevY = -prevY; prevZ = -prevZ; prevW = -prevW;
	}
	float scale0, scale1;
	if (cosAngle < 0.999f) {
		float angle = acosf(cosAngle);
		float recipSin = 1.0f / sinf(angle);
		scale0 = sinf((1.0f - alpha) * angle) * recipSin;
		scale1 = sinf(alpha * angle) * recipSin;
	} else {
		scale0 = 1.0f - alpha;
		scale1 = alpha;
	}
	float qx = scale0 * curX + scale1 * prevX;
	float qy = scale0 * curY + scale1 * prevY;
	float qz = scale0 * curZ + scale1 * prevZ;
	float qw = scale0 * curW + scale1 * prevW;

	float xx = qx * qx, yy = qy * qy, zz = qz * qz;
	float xy = qx * qy, xz = qx * qz, yz = qy * qz;
	float wx = qw * qx, wy = qw * qy, wz = qw * qz;

	SceUMatrix4 result;
	memset(&result, 0, sizeof(result));
	result.f[0][0] = 1.0f - 2.0f * (yy + zz);
	result.f[0][1] = 2.0f * (xy + wz);
	result.f[0][2] = 2.0f * (xz - wy);
	result.f[1][0] = 2.0f * (xy - wz);
	result.f[1][1] = 1.0f - 2.0f * (xx + zz);
	result.f[1][2] = 2.0f * (yz + wx);
	result.f[2][0] = 2.0f * (xz + wy);
	result.f[2][1] = 2.0f * (yz - wx);
	result.f[2][2] = 1.0f - 2.0f * (xx + yy);
	result.f[3][3] = 1.0f;
	return result;
}

VtMotion::VtMotion()
	: m_samplingThread(0),
	  m_mutex(0),
	  m_endFlag(0),
	  m_velX(0.0f),
	  m_velY(0.0f),
	  m_velZ(0.0f),
	  m_posX(0.0f),
	  m_posY(0.0f),
	  m_posZ(0.0f),
	  m_slerpAlpha(0.0f) {
	memset(&m_state, 0, sizeof(m_state));
}

VtMotion *VtMotion::GetInstance() {
	static VtMotion s_instance;
	return &s_instance;
}

int VtMotion::Init() {
	sceMotionSetDeadband(1);
	sceMotionSetTiltCorrection(1);
	sceMotionReset();
	sceMotionStartSampling();
	sceMotionMagnetometerOn();
	m_mutex = sceKernelCreateMutex("VtMotion mutex", 0, 0, NULL);
	m_endFlag = sceKernelCreateEventFlag("VtMotion end flag", 0, 0, NULL);
	m_samplingThread = sceKernelCreateThread(
		"VtMotion sampling thread",
		SamplingThreadEntry,
		0x100000E4,
		0x40000,
		0,
		0,
		NULL);
	return sceKernelStartThread(m_samplingThread, 0, NULL);
}

int VtMotion::Term() {
	sceKernelSetEventFlag(m_endFlag, 1);
	sceKernelWaitThreadEnd(m_samplingThread, NULL, NULL);
	sceKernelDeleteThread(m_samplingThread);
	sceKernelDeleteEventFlag(m_endFlag);
	sceKernelDeleteMutex(m_mutex);
	sceMotionMagnetometerOff();
	return sceMotionStopSampling();
}

void VtMotion::UpdateVelocity() {
	sceKernelLockMutex(m_mutex, 1, NULL);
	Vector4 acc(m_state.acceleration.x, m_state.acceleration.y, m_state.acceleration.z, 1.0f);
	Matrix4 rot;
	for (int c = 0; c < 4; ++c) {
		for (int r = 0; r < 4; ++r) {
			rot.setElem(c, r, m_state.rotationMatrix.f[c][r]);
		}
	}
	Vector4 worldAcc = rot * acc;
	worldAcc.setY(worldAcc.getY() + 1.0f);
	worldAcc *= 9.80665f;
	m_velX += (float)worldAcc.getX() / 120.0f;
	m_velY += (float)worldAcc.getY() / 120.0f;
	m_velZ += (float)worldAcc.getZ() / 120.0f;
	sceKernelUnlockMutex(m_mutex, 1);
}

void VtMotion::Update() {
	sceKernelLockMutex(m_mutex, 1, NULL);
	SceUMatrix4 prevMat = m_state.nedMatrix;
	sceMotionGetState(&m_state);
	SceUMatrix4 curMat = m_state.nedMatrix;
	m_state.nedMatrix = SlerpRotationMatrix(curMat, prevMat, m_slerpAlpha);
	sceKernelUnlockMutex(m_mutex, 1);

	UpdateVelocity();

	sceKernelLockMutex(m_mutex, 1, NULL);
	m_posX += m_velX / 120.0f;
	m_posY += m_velY / 120.0f;
	m_posZ += m_velZ / 120.0f;
	sceKernelUnlockMutex(m_mutex, 1);
}

int VtMotion::RotateYaw(float radians) {
	return sceMotionRotateYaw(radians);
}

SceFVector3 VtMotion::GetAngularVelocity() {
	sceKernelLockMutex(m_mutex, 1, NULL);
	SceFVector3 v = m_state.angularVelocity;
	sceKernelUnlockMutex(m_mutex, 1);
	return v;
}

SceFVector3 VtMotion::GetAcceleration() {
	sceKernelLockMutex(m_mutex, 1, NULL);
	SceFVector3 v = m_state.acceleration;
	sceKernelUnlockMutex(m_mutex, 1);
	return v;
}

SceFVector3 VtMotion::GetDeviceAngles() {
	sceKernelLockMutex(m_mutex, 1, NULL);
	Quat q(m_state.deviceQuat.x, m_state.deviceQuat.y, m_state.deviceQuat.z, m_state.deviceQuat.w);
	sceKernelUnlockMutex(m_mutex, 1);
	Vector3 e = Quat::euler(q, kZXY);
	SceFVector3 res;
	res.x = e.getX();
	res.y = e.getY();
	res.z = e.getZ();
	return res;
}

int VtMotion::SamplingThreadEntry(SceSize args, void *argp) {
	(void)args;
	(void)argp;
	VtMotion *motion = GetInstance();
	SceUInt timeout;
	int ret;
	do {
		timeout = 8333;
		ret = sceKernelWaitEventFlag(motion->m_endFlag, 1, 0, NULL, &timeout);
		if (ret == 0)
			break;
		motion->Update();
	} while (ret == (int)SCE_KERNEL_ERROR_WAIT_TIMEOUT);
	return 0;
}
