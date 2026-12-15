#include "stitch_core_internal.h"

using namespace sce::Vectormath::Simd::Aos;

static const Vector3 kTopPoleEuler = Vector3(88.0f, 0.0f, -128.0f) * 3.1415927f / 180.0f;
static const Vector3 kBottomPoleEuler = Vector3(-86.0f, 0.0f, 0.0f) * 3.1415927f / 180.0f;

PhotoList::PhotoList()
	: m_rwLock(-1),
	  m_locationHandle(-1) {
	for (int i = 0; i < 42; ++i) {
		GraphicsMemBlock block;
		block.m_type = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RWDATA;
		block.m_size = 0x12C000;
		block.m_align = 0x40000;
		block.m_attribOrOffset = SCE_GXM_MEMORY_ATTRIB_READ;
		GraphicsAlloc(&block);
		m_freeBuffers.push_front(block);
	}
	sceLocationInit(1, 0);
	m_rwLock = sceKernelCreateRWLock("PhotoListAccessLock", 0x2000u, NULL);
}

PhotoList::~PhotoList() {
	GraphicsContext::GetInstance()->Finish();
	sceKernelLockWriteRWLock(m_rwLock, NULL);
	for (size_t i = 0; i < m_photos.size(); ++i) {
		m_freeBuffers.push_front(m_photos[i].m_imageMem);
	}
	m_photos.clear();
	for (size_t i = 0; i < m_freeBuffers.size(); ++i) {
		GraphicsFree(&m_freeBuffers[i]);
	}
	m_freeBuffers.clear();
	sceKernelUnlockWriteRWLock(m_rwLock);
	sceKernelDeleteRWLock(m_rwLock);
	GraphicsFree(&m_workMem);
}

Vector3 PhotoList::AdjustPoleEuler(const Vector3 &euler, const Vector3 &poleEuler) {
	Quat qSrc = Quat::rotation(euler, kZXY);
	Matrix4 mSrc(qSrc, Vector3(0.0f));
	Vector4 dirSrc = mSrc * Vector4(0.0f, 0.0f, 1.0f, 0.0f);
	dirSrc.setY(0.0f);

	Vector3 adjusted = poleEuler;
	Quat qPole = Quat::rotation(poleEuler, kZXY);
	Matrix4 mPole(qPole, Vector3(0.0f));
	Vector4 dirPole = mPole * Vector4(0.0f, 0.0f, 1.0f, 0.0f);
	dirPole.setY(0.0f);

	Vector3 nSrc = normalize(dirSrc.getXYZ());
	Vector3 nPole = normalize(dirPole.getXYZ());
	float angle = acosf(dot(nSrc, nPole));
	Vector3 crossVec = cross(nSrc, nPole);
	if (crossVec.getY() >= 0.0f) {
		angle = -angle;
	}
	adjusted.setY(angle);
	Quat::rotation(euler, kZXY);
	Quat::rotation(adjusted, kZXY);
	return adjusted;
}

int PhotoList::AddPhoto(const Vector3 &euler, const Matrix4 &rotMat) {
	sceKernelLockReadRWLock(m_rwLock, NULL);
	bool full = (m_photos.size() >= 42);
	sceKernelUnlockReadRWLock(m_rwLock);
	if (full) {
		return -1;
	}

	PhotoEntry entry;
	std::string emptyTag("");
	(void)emptyTag;
	sceKernelLockWriteRWLock(m_rwLock, NULL);
	entry.m_imageMem = m_freeBuffers.back();
	m_freeBuffers.pop_back();
	sceKernelUnlockWriteRWLock(m_rwLock);

	memcpy_s(entry.m_imageMem.m_base, entry.m_imageMem.m_size,
		VtCamera::GetInstance()->GetCurrentBuffer(), entry.m_imageMem.m_size);
	entry.m_timestamp = VtCamera::GetInstance()->GetCurrentTimestamp();
	entry.m_eulerAngles = euler;
	entry.m_rotationMatrix = rotMat;

	if (entry.m_eulerAngles.getX() >= 1.5009831f) {
		entry.m_eulerAngles = AdjustPoleEuler(entry.m_eulerAngles, kTopPoleEuler);
	}
	if (entry.m_eulerAngles.getX() <= -1.5009831f) {
		entry.m_eulerAngles = AdjustPoleEuler(entry.m_eulerAngles, kBottomPoleEuler);
	}

	entry.m_ev = VtCamera::GetInstance()->GetEV();
	int w = 0;
	int h = 0;
	VtCamera::GetInstance()->GetResolution(&w, &h);
	entry.m_width = w;
	entry.m_height = h;

	sceKernelLockWriteRWLock(m_rwLock, NULL);
	m_photos.push_back(entry);
	sceKernelUnlockWriteRWLock(m_rwLock);
	return 0;
}

void PhotoList::PopPhoto() {
	sceKernelLockReadRWLock(m_rwLock, NULL);
	bool empty = m_photos.empty();
	sceKernelUnlockReadRWLock(m_rwLock);
	if (empty) {
		return;
	}
	sceKernelLockWriteRWLock(m_rwLock, NULL);
	PhotoEntry back = m_photos.back();
	m_photos.pop_back();
	m_freeBuffers.push_front(back.m_imageMem);
	sceKernelUnlockWriteRWLock(m_rwLock);
}

int PhotoList::Clear() {
	GraphicsContext::GetInstance()->Finish();
	sceKernelLockWriteRWLock(m_rwLock, NULL);
	for (size_t i = 0; i < m_photos.size(); ++i) {
		m_freeBuffers.push_front(m_photos[i].m_imageMem);
	}
	m_photos.clear();
	return sceKernelUnlockWriteRWLock(m_rwLock);
}

int PhotoList::GetCount() {
	sceKernelLockReadRWLock(m_rwLock, NULL);
	int count = (int)m_photos.size();
	sceKernelUnlockReadRWLock(m_rwLock);
	return count;
}

PhotoEntry PhotoList::GetPhoto(int index) {
	sceKernelLockReadRWLock(m_rwLock, NULL);
	PhotoEntry copy = m_photos[index];
	sceKernelUnlockReadRWLock(m_rwLock);
	return copy;
}

int PhotoList::GetPhotoEulerDegrees(int index, float *yaw, float *pitch, float *roll) {
	sceKernelLockReadRWLock(m_rwLock, NULL);
	const Vector3 &e = m_photos[index].m_eulerAngles;
	*pitch = (float)((e.getX() * 180.0f) / 3.141592653589793);
	*yaw = (float)((e.getY() * -180.0f) / 3.141592653589793);
	*roll = (float)((e.getZ() * -180.0f) / 3.141592653589793);
	return sceKernelUnlockReadRWLock(m_rwLock);
}
