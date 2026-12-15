#include "stitch_core_internal.h"

static const int kFixedHalfPi = 1608;
static const int kFixedPi = 3216;
static const int kFixedTwoPi = 6433;
static const int kTableSize = 0x10000;
static const int kTableMaxIdx = 0xFFFF;
static const int kSinScale = 20860;

int FastMath::FastAtan2(int y, int x) {
	if (x < 0) {
		if (y < 0) {
			if (x >= y) {
				unsigned int idx = (unsigned int)(((x << 10) / y) << 6);
				if (idx > kTableMaxIdx)
					idx = kTableMaxIdx;
				return -kFixedHalfPi - m_atan2Table[idx];
			} else {
				unsigned int idx = (unsigned int)(((y << 10) / x) << 6);
				if (idx > kTableMaxIdx)
					idx = kTableMaxIdx;
				return m_atan2Table[idx] - kFixedPi;
			}
		} else {
			int negX = -x;
			if (negX >= y) {
				unsigned int idx = (unsigned int)(((y << 10) / negX) << 6);
				if (idx > kTableMaxIdx)
					idx = kTableMaxIdx;
				return kFixedPi - m_atan2Table[idx];
			} else if (y != 0) {
				unsigned int idx = (unsigned int)(((negX << 10) / y) << 6);
				if (idx > kTableMaxIdx)
					idx = kTableMaxIdx;
				return m_atan2Table[idx] + kFixedHalfPi;
			} else {
				return 0;
			}
		}
	} else if (y < 0) {
		int negY = -y;
		if (x >= negY) {
			if (x != 0) {
				unsigned int idx = (unsigned int)(((negY << 10) / x) << 6);
				if (idx > kTableMaxIdx)
					idx = kTableMaxIdx;
				return -m_atan2Table[idx];
			} else {
				return 0;
			}
		} else {
			unsigned int idx = (unsigned int)(((x << 10) / negY) << 6);
			if (idx > kTableMaxIdx)
				idx = kTableMaxIdx;
			return m_atan2Table[idx] - kFixedHalfPi;
		}
	} else if (x < y) {
		if (y != 0) {
			unsigned int idx = (unsigned int)(((x << 10) / y) << 6);
			if (idx > kTableMaxIdx)
				idx = kTableMaxIdx;
			return kFixedHalfPi - m_atan2Table[idx];
		} else {
			return 0;
		}
	} else if (x != 0) {
		unsigned int idx = (unsigned int)(((y << 10) / x) << 6);
		if (idx > kTableMaxIdx)
			idx = kTableMaxIdx;
		return m_atan2Table[idx];
	} else {
		return 0;
	}
}

bool FastMath::InitFastAtan2() {
	m_atan2Table = new int[kTableSize];
	if (m_atan2Table == NULL) {
		printf("InitFastAtan2 Failed to allocate memory [pAtan2Table] [Line:%d]\n", 104);
		return false;
	}
	for (int i = 0; i < kTableSize; ++i) {
		m_atan2Table[i] = (int)(atanf((float)i / 65535.0f) * 1024.0f);
	}
	return true;
}

void FastMath::TermFastAtan2() {
	if (m_atan2Table != NULL) {
		delete[] m_atan2Table;
		m_atan2Table = NULL;
	}
}

int FastMath::FastSin(int angle) {
	while (angle < 0)
		angle += kFixedTwoPi;
	while (angle > kFixedTwoPi)
		angle -= kFixedTwoPi;

	int neg = 0;
	if (angle > kFixedPi) {
		neg = 1;
		angle -= kFixedPi;
	}

	int idx = (kSinScale * angle) >> 10;
	if (idx < 0)
		idx = 0;
	else if (idx > kTableMaxIdx)
		idx = kTableMaxIdx;

	int val = m_sinTable[idx];
	if (neg != 0)
		return -val;
	return val;
}

int FastMath::FastCos(int angle) {
	int a = angle + kFixedHalfPi;
	while (a < 0)
		a += kFixedTwoPi;
	while (a > kFixedTwoPi)
		a -= kFixedTwoPi;

	int neg = 0;
	if (a > kFixedPi) {
		neg = 1;
		a -= kFixedPi;
	}

	int idx = (kSinScale * a) >> 10;
	if (idx < 0)
		idx = 0;
	else if (idx > kTableMaxIdx)
		idx = kTableMaxIdx;

	int val = m_sinTable[idx];
	if (neg != 0)
		return -val;
	return val;
}

bool FastMath::InitFastSinCos() {
	m_sinTable = new int[kTableSize];
	if (m_sinTable == NULL) {
		printf("InitFastSinCos Failed to allocate memory [pSinTable] [Line:%d]\n", 34);
		return false;
	}
	for (int i = 0; i < kTableSize; ++i) {
		m_sinTable[i] = (int)(sinf(((float)i * 3.1415927f) / 65535.0f) * 1024.0f);
	}
	return true;
}

void FastMath::TermFastSinCos() {
	if (m_sinTable != NULL) {
		delete[] m_sinTable;
		m_sinTable = NULL;
	}
}
