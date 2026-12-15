#include "stitch_core_internal.h"
#include <float.h>

using namespace sce::Vectormath::Simd::Aos;

static const int kGuideOrderSphere[39] = {
	0,  9, 17, 23, 24, 32, 38, 33, 25,  1, 10, 18, 11,
	2, 26, 34, 27,  3, 12, 19, 20, 13,  4,  5, 28, 35,
	36, 29,  6, 14, 21, 22, 15,  7, 30, 37, 31,  8, 16
};

static const int kGuideOrderHoriz[9] = {
	0, 1, 2, 3, 4, 5, 6, 7, 8
};

static const int kGuideOrderVert[5] = {
	32, 24, 0, 9, 17
};

static const int kGuideOrderGrid[9] = {
	0, 24, 31, 8, 16, 9, 10, 1, 25
};

CaptureGuide::CaptureGuide()
	: m_horizCount(7),
	  m_vertCount(3),
	  m_enableZenith(false),
	  m_enableNadir(false),
	  m_reverseYaw(true),
	  m_reservedAlign(0),
	  m_nearestIndex(0),
	  m_nearestDist(0.0f),
	  m_mode(0) {
}

CaptureGuide::~CaptureGuide() {
}

float CaptureGuide::CalcQuatDistance(const Quat &lhsQuat, const Quat &rhsQuat) {
	Quat sum = lhsQuat + rhsQuat;
	float sumSq = 0.0f;
	for (int i = 0; i < 4; ++i) {
		sumSq += sum.getElem(i) * sum.getElem(i);
	}
	Quat diff = lhsQuat - rhsQuat;
	float diffSq = 0.0f;
	for (int i = 0; i < 4; ++i) {
		diffSq += diff.getElem(i) * diff.getElem(i);
	}
	return (sumSq <= diffSq) ? sumSq : diffSq;
}

void CaptureGuide::UpdateCurrentPose(const Vector3 &euler) {
	Quat curQuat = Quat::rotation(euler, kZXY);
	m_nearestDist = FLT_MAX;
	for (size_t i = 0; i < m_entries.size(); ++i) {
		Quat entryQuat = Quat::rotation(m_entries[i].m_eulerAngles, kZXY);
		float dist = CalcQuatDistance(curQuat, entryQuat);
		if (dist < m_nearestDist) {
			m_nearestIndex = (int)i;
			m_nearestDist = dist;
		}
	}
	for (size_t i = 0; i < m_entries.size(); ++i) {
		m_entries[i].m_flags &= ~0xCu;
	}
	if (m_nearestDist <= StitcherConfig::GetInstance()->m_guideAngleThreshold) {
		m_entries[m_nearestIndex].m_flags |= 0xCu;
	} else {
		m_entries[m_nearestIndex].m_flags |= 0x4u;
	}
}

void CaptureGuide::UpdateCapturedFlags(PhotoList *photoList) {
	for (size_t i = 0; i < m_entries.size(); ++i) {
		m_entries[i].m_flags &= ~0x3u;
	}
	int count = photoList->GetCount();
	for (int i = 0; i < count; ++i) {
		PhotoEntry photo = photoList->GetPhoto(i);
		Quat photoQuat = Quat::rotation(photo.m_eulerAngles, kZXY);
		float bestDist = FLT_MAX;
		size_t bestIdx = 0;
		for (size_t j = 0; j < m_entries.size(); ++j) {
			Quat entryQuat = Quat::rotation(m_entries[j].m_eulerAngles, kZXY);
			float dist = CalcQuatDistance(photoQuat, entryQuat);
			if (dist < bestDist) {
				bestIdx = j;
				bestDist = dist;
			}
		}
		m_entries[bestIdx].m_flags |= 0x1u;
	}
	for (size_t i = 0; i < m_entries.size(); ++i) {
		if ((m_entries[i].m_flags & 0x1u) == 0) {
			m_entries[i].m_flags |= 0x2u;
			break;
		}
	}
}

int CaptureGuide::GetGuideCount() {
	return (int)m_entries.size();
}

const GuideEntry *CaptureGuide::GetGuideEntry(int index) {
	return &m_entries[index];
}

int CaptureGuide::GetNearestIndex() {
	return m_nearestIndex;
}

void CaptureGuide::ComputeEntryTransform(GuideEntry *entry) {
	const float kFovRad = 1.0821042f;
	Matrix4 rot = Matrix4::rotationY(entry->m_eulerAngles.getY())
		* Matrix4::rotationX(entry->m_eulerAngles.getX())
		* Matrix4::rotationZ(entry->m_eulerAngles.getZ());
	float scaleY = tanf(kFovRad);
	float scaleX = tanf(kFovRad * (4.0f / 3.0f));
	entry->m_transform = rot
		* Matrix4::translation(Vector3(0.0f, 0.0f, -1.0f))
		* Matrix4::scale(Vector3(scaleX, scaleY, 1.0f));
}

static inline void SetGuideEntry(std::vector<GuideEntry> &entries, const int *orderTable, int slotId, float pitchDeg, float yawDeg) {
	const float kPi = 3.1415927f;
	Vector3 euler((pitchDeg / 180.0f) * kPi, (yawDeg / 180.0f) * kPi, 0.0f);
	for (size_t i = 0; i < entries.size(); ++i) {
		if (orderTable[i] == slotId) {
			entries[i].m_flags = 0;
			entries[i].m_transform = Matrix4(Vector4(0.0f), Vector4(0.0f), Vector4(0.0f), Vector4(0.0f));
			entries[i].m_eulerAngles = euler;
			break;
		}
	}
}

void CaptureGuide::BuildGuides() {
	m_entries.clear();
	const int *orderTable = kGuideOrderSphere;
	switch (m_mode) {
	case 0:
		m_entries.resize(9);
		orderTable = kGuideOrderHoriz;
		break;
	case 1:
		m_entries.resize(5);
		orderTable = kGuideOrderVert;
		break;
	case 2:
		m_entries.resize(9);
		orderTable = kGuideOrderGrid;
		break;
	case 3:
	case 4:
		m_entries.resize(39);
		orderTable = kGuideOrderSphere;
		break;
	default:
		orderTable = kGuideOrderSphere;
		break;
	}

	float yawSign = m_reverseYaw ? -1.0f : 1.0f;
	int slotId = 0;

	for (int i = 0; i < 9; ++i, ++slotId) {
		float yawDeg = (yawSign * 40.0f) * (float)i;
		printf("Guide test angle X, Y: %f, %f\n", 0.0f, yawDeg);
		SetGuideEntry(m_entries, orderTable, slotId, 0.0f, yawDeg);
	}
	for (int i = 0; i < 8; ++i, ++slotId) {
		float yawDeg = (yawSign * 45.0f) * (float)i;
		printf("Guide test angle X, Y: %f, %f\n", 30.0f, yawDeg);
		SetGuideEntry(m_entries, orderTable, slotId, 30.0f, yawDeg);
	}
	for (int i = 0; i < 6; ++i, ++slotId) {
		float yawDeg = (yawSign * 60.0f) * (float)i;
		printf("Guide test angle X, Y: %f, %f\n", 60.0f, yawDeg);
		SetGuideEntry(m_entries, orderTable, slotId, 60.0f, yawDeg);
	}
	SetGuideEntry(m_entries, orderTable, slotId++, 90.0f, 0.0f);

	for (int i = 0; i < 8; ++i, ++slotId) {
		float yawDeg = (yawSign * 45.0f) * (float)i;
		printf("Guide test angle X, Y: %f, %f\n", -30.0f, yawDeg);
		SetGuideEntry(m_entries, orderTable, slotId, -30.0f, yawDeg);
	}
	for (int i = 0; i < 6; ++i, ++slotId) {
		float yawDeg = (yawSign * 60.0f) * (float)i;
		printf("Guide test angle X, Y: %f, %f\n", -60.0f, yawDeg);
		SetGuideEntry(m_entries, orderTable, slotId, -60.0f, yawDeg);
	}
	SetGuideEntry(m_entries, orderTable, slotId++, -90.0f, 0.0f);

	for (size_t i = 0; i < m_entries.size(); ++i) {
		ComputeEntryTransform(&m_entries[i]);
	}
	if (!m_entries.empty()) {
		m_entries[0].m_flags = 2;
	}
}

void CaptureGuide::Configure(int horizCount, int vertCount, bool enableZenith, bool enableNadir, bool reverseYaw, int mode) {
	m_enableNadir = enableNadir;
	m_reverseYaw = reverseYaw;
	m_horizCount = horizCount;
	m_vertCount = vertCount;
	m_mode = mode;
	m_enableZenith = enableZenith;
	BuildGuides();
}

int CaptureGuide::GetMode() {
	return m_mode;
}
