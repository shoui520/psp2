#include "stitch_core_internal.h"
#include <arm_neon.h>
#include <stdlib.h>

namespace {

struct CornerCandidate {
	int x;
	int y;
	int score;
};

bool CompareCornerScore(const CornerCandidate &a, const CornerCandidate &b) {
	return a.score > b.score;
}

} // namespace

LiteFeatureDetector::LiteFeatureDetector() : m_initialized(false) {
	m_fastMath.m_atan2Table = NULL;
	m_fastMath.m_sinTable = NULL;
}

LiteFeatureDetector::~LiteFeatureDetector() {
	m_fastMath.TermFastAtan2();
	m_fastMath.TermFastSinCos();
}

bool LiteFeatureDetector::Init() {
	if (!m_fastMath.InitFastAtan2()) {
		return false;
	}
	if (!m_fastMath.InitFastSinCos()) {
		m_fastMath.TermFastAtan2();
		return false;
	}
	m_initialized = true;
	return true;
}

void LiteFeatureDetector::ApplyGaussBlur(
	int *src,
	uint32_t width,
	uint32_t height,
	int *tmp,
	int *dst) {
	if (width == 0 || height == 0) {
		printf("LiteFeatureDetector::ApplyGaussBlur Width or Height is 0 [Line:%d]\n", __LINE__);
		return;
	}
	if (width < 5 || height < 5) {
		printf("LiteFeatureDetector::ApplyGaussBlur Image size is too small [Line:%d]\n\n", __LINE__);
		return;
	}
	if (tmp == NULL) {
		printf("LiteFeatureDetector::ApplyGaussBlur Failed to allocate memory [ptmp] [Line:%d]\n", __LINE__);
		return;
	}

	// Horizontal 5-tap Gaussian [1, 4, 6, 4, 1] / 16
	for (uint32_t y = 0; y < height; ++y) {
		const int *rowSrc = src + y * width;
		int *rowTmp = tmp + y * width;

		rowTmp[0] = (rowSrc[0] * 11 + rowSrc[1] * 4 + rowSrc[2]) >> 4;
		rowTmp[1] = (rowSrc[0] * 5 + rowSrc[1] * 6 + rowSrc[2] * 4 + rowSrc[3]) >> 4;

		uint32_t x = 2;
		const uint32_t limit = width - 2;
		for (; x + 4 <= limit; x += 4) {
			int32x4_t tapLeft2 = vld1q_s32(rowSrc + x - 2);
			int32x4_t tapLeft1 = vld1q_s32(rowSrc + x - 1);
			int32x4_t tapCenter = vld1q_s32(rowSrc + x);
			int32x4_t tapRight1 = vld1q_s32(rowSrc + x + 1);
			int32x4_t tapRight2 = vld1q_s32(rowSrc + x + 2);

			int32x4_t sum = vaddq_s32(tapLeft2, tapRight2);
			int32x4_t mid = vaddq_s32(tapLeft1, tapRight1);
			sum = vaddq_s32(sum, vshlq_n_s32(mid, 2));
			sum = vaddq_s32(sum, vaddq_s32(vshlq_n_s32(tapCenter, 2), vshlq_n_s32(tapCenter, 1)));
			vst1q_s32(rowTmp + x, vshrq_n_s32(sum, 4));
		}
		for (; x < limit; ++x) {
			rowTmp[x] = (rowSrc[x - 2] + rowSrc[x - 1] * 4 + rowSrc[x] * 6 +
						 rowSrc[x + 1] * 4 + rowSrc[x + 2]) >> 4;
		}

		rowTmp[width - 2] = (rowSrc[width - 4] + rowSrc[width - 3] * 4 +
							 rowSrc[width - 2] * 6 + rowSrc[width - 1] * 5) >> 4;
		rowTmp[width - 1] = (rowSrc[width - 3] + rowSrc[width - 2] * 4 +
							 rowSrc[width - 1] * 11) >> 4;
	}

	// Vertical 5-tap Gaussian [1, 4, 6, 4, 1] / 16
	for (uint32_t x = 0; x < width; ++x) {
		dst[x] = (tmp[x] * 11 + tmp[width + x] * 4 + tmp[2 * width + x]) >> 4;
		dst[width + x] = (tmp[x] * 5 + tmp[width + x] * 6 +
						  tmp[2 * width + x] * 4 + tmp[3 * width + x]) >> 4;

		for (uint32_t y = 2; y < height - 2; ++y) {
			dst[y * width + x] =
				(tmp[(y - 2) * width + x] +
				 tmp[(y - 1) * width + x] * 4 +
				 tmp[y * width + x] * 6 +
				 tmp[(y + 1) * width + x] * 4 +
				 tmp[(y + 2) * width + x]) >> 4;
		}

		dst[(height - 2) * width + x] =
			(tmp[(height - 4) * width + x] +
			 tmp[(height - 3) * width + x] * 4 +
			 tmp[(height - 2) * width + x] * 6 +
			 tmp[(height - 1) * width + x] * 5) >> 4;
		dst[(height - 1) * width + x] =
			(tmp[(height - 3) * width + x] +
			 tmp[(height - 2) * width + x] * 4 +
			 tmp[(height - 1) * width + x] * 11) >> 4;
	}
}

bool LiteFeatureDetector::Detect(
	const StitchImage *image,
	uint32_t maxFeatures,
	std::vector<LiteFeature> *outFeatures) {
	if (!m_initialized || image == NULL || image->m_data == NULL || outFeatures == NULL) {
		printf("LiteFeatureDetector::Detect Image is invalid [Line:%d]\n", __LINE__);
		return false;
	}
	if (image->m_width < 27 || image->m_height < 27) {
		printf("LiteFeatureDetector::Detect Image size is too small [Line:%d]\n", __LINE__);
		return false;
	}
	if (image->m_width > 0x2000 || image->m_height > 0x2000) {
		printf("LiteFeatureDetector::Detect Image is too big [Line:%d]\n", __LINE__);
		return false;
	}

	outFeatures->clear();

	const uint32_t width = image->m_width;
	const uint32_t height = image->m_height;
	const uint32_t pixelCount = width * height;

	int *gray = new int[pixelCount];
	if (gray == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [pGray] [Line:%d]\n", __LINE__);
		return false;
	}
	int *blurred = new int[pixelCount];
	int *tmpBuf = new int[pixelCount];
	if (blurred == NULL || tmpBuf == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [ptmp] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		return false;
	}
	int *gradX = new int[pixelCount];
	if (gradX == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [pIx] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		return false;
	}
	int *gradY = new int[pixelCount];
	if (gradY == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [pIy] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		delete[] gradX;
		return false;
	}
	int *ix2 = new int[pixelCount];
	if (ix2 == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [pIx2] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		delete[] gradX;
		delete[] gradY;
		return false;
	}
	int *iy2 = new int[pixelCount];
	if (iy2 == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [pIy2] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		delete[] gradX;
		delete[] gradY;
		delete[] ix2;
		return false;
	}
	int *ixy = new int[pixelCount];
	if (ixy == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [pIxy] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		delete[] gradX;
		delete[] gradY;
		delete[] ix2;
		delete[] iy2;
		return false;
	}
	int *harris = new int[pixelCount];
	if (harris == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [pHarris] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		delete[] gradX;
		delete[] gradY;
		delete[] ix2;
		delete[] iy2;
		delete[] ixy;
		return false;
	}
	uint8_t **searchRegion = new uint8_t *[height];
	if (searchRegion == NULL) {
		printf("LiteFeatureDetector::Detect Failed to allocate memory [ppSearchRegion] [Line:%d]\n", __LINE__);
		delete[] gray;
		delete[] blurred;
		delete[] tmpBuf;
		delete[] gradX;
		delete[] gradY;
		delete[] ix2;
		delete[] iy2;
		delete[] ixy;
		delete[] harris;
		return false;
	}
	for (uint32_t i = 0; i < height; ++i) {
		searchRegion[i] = new uint8_t[width];
		if (searchRegion[i] == NULL) {
			printf("LiteFeatureDetector::Detect Failed to allocate memory [ppSearchRegion[i]] [Line:%d]\n", __LINE__);
			for (uint32_t j = 0; j < i; ++j) {
				delete[] searchRegion[j];
			}
			delete[] searchRegion;
			delete[] gray;
			delete[] blurred;
			delete[] tmpBuf;
			delete[] gradX;
			delete[] gradY;
			delete[] ix2;
			delete[] iy2;
			delete[] ixy;
			delete[] harris;
			return false;
		}
		memset(searchRegion[i], 0, width);
	}
	for (uint32_t i = 0; i < height; ++i) {
		delete[] searchRegion[i];
	}
	delete[] searchRegion;

	// Convert ABGR8888 to grayscale: R + 2*G + B
	const uint8_t *rgba = static_cast<const uint8_t *>(image->m_data);
	for (uint32_t i = 0; i < pixelCount; ++i) {
		uint32_t base = i * 4;
		gray[i] = static_cast<int>(rgba[base]) +
				  static_cast<int>(rgba[base + 1]) * 2 +
				  static_cast<int>(rgba[base + 2]);
	}

	ApplyGaussBlur(gray, width, height, tmpBuf, blurred);

	memset(gradX, 0, pixelCount * sizeof(int));
	memset(gradY, 0, pixelCount * sizeof(int));
	memset(ix2, 0, pixelCount * sizeof(int));
	memset(iy2, 0, pixelCount * sizeof(int));
	memset(ixy, 0, pixelCount * sizeof(int));
	memset(harris, 0, pixelCount * sizeof(int));

	// Central-difference gradients & structure tensor products
	for (uint32_t y = 1; y < height - 1; ++y) {
		for (uint32_t x = 1; x < width - 1; ++x) {
			uint32_t idx = y * width + x;
			int gx = blurred[idx + 1] - blurred[idx - 1];
			int gy = blurred[idx + width] - blurred[idx - width];
			gradX[idx] = gx;
			gradY[idx] = gy;
			ix2[idx] = (gx * gx) >> 10;
			iy2[idx] = (gy * gy) >> 10;
			ixy[idx] = (gx * gy) >> 10;
		}
	}

	ApplyGaussBlur(ix2, width, height, tmpBuf, ix2);
	ApplyGaussBlur(iy2, width, height, tmpBuf, iy2);
	ApplyGaussBlur(ixy, width, height, tmpBuf, ixy);

	// Noble/Harris corner response: det / (trace + 1)
	for (uint32_t y = 1; y < height - 1; ++y) {
		for (uint32_t x = 1; x < width - 1; ++x) {
			uint32_t idx = y * width + x;
			int xx = ix2[idx];
			int yy = iy2[idx];
			int xy = ixy[idx];
			int denom = xx + yy + 1;
			harris[idx] = (xx * yy - xy * xy) / denom;
		}
	}

	// 3x3 non-maximum suppression within [13, width - 13) x [13, height - 13)
	std::vector<CornerCandidate> corners;
	for (uint32_t y = 13; y < height - 13; ++y) {
		for (uint32_t x = 13; x < width - 13; ++x) {
			uint32_t idx = y * width + x;
			int val = harris[idx];
			if (val <= 0) {
				continue;
			}
			bool isMax = true;
			for (int dy = -1; dy <= 1 && isMax; ++dy) {
				for (int dx = -1; dx <= 1; ++dx) {
					if (dx == 0 && dy == 0) {
						continue;
					}
					if (harris[(y + dy) * width + (x + dx)] >= val) {
						isMax = false;
						break;
					}
				}
			}
			if (isMax) {
				CornerCandidate cand;
				cand.x = static_cast<int>(x);
				cand.y = static_cast<int>(y);
				cand.score = abs(gradX[idx]) + abs(gradY[idx]);
				if (val > 1000) {
					corners.push_back(cand);
				} else if (val > 100) {
					corners.push_back(cand);
				} else {
					corners.push_back(cand);
				}
			}
		}
	}

	std::sort(corners.begin(), corners.end(), CompareCornerScore);
	if (maxFeatures > 0 && corners.size() > maxFeatures) {
		corners.resize(maxFeatures);
	}
	if (corners.empty()) {
		corners.resize(0);
	}

	// Orientation assignment & 16-byte descriptor extraction
	for (size_t c = 0; c < corners.size(); ++c) {
		int cx = static_cast<int>(corners[c].x);
		int cy = static_cast<int>(corners[c].y);

		int hist[32];
		memset(hist, 0, sizeof(hist));

		for (int dy = -8; dy <= 8; ++dy) {
			for (int dx = -8; dx <= 8; ++dx) {
				if (dx * dx + dy * dy > 64) {
					continue;
				}
				uint32_t idx = static_cast<uint32_t>(cy + dy) * width +
							   static_cast<uint32_t>(cx + dx);
				int gx = gradX[idx];
				int gy = gradY[idx];
				int mag = abs(gx) + abs(gy);
				int ang = m_fastMath.FastAtan2(gy, gx);
				int bin = ((ang * 32) / 360) & 31;
				hist[bin] += mag;
			}
		}

		int maxHist = 0;
		for (int b = 0; b < 32; ++b) {
			if (hist[b] > maxHist) {
				maxHist = hist[b];
			}
		}
		if (maxHist <= 0) {
			continue;
		}

		int peakThresh = (maxHist * 4) / 5;
		std::vector<float> peakAngles;
		for (int b = 0; b < 32; ++b) {
			int prev = hist[(b + 31) & 31];
			int curr = hist[b];
			int next = hist[(b + 1) & 31];
			if (curr < peakThresh || curr < prev || curr < next) {
				continue;
			}
			int denom = prev - 2 * curr + next;
			float offset = 0.0f;
			if (denom != 0) {
				offset = 0.5f * static_cast<float>(prev - next) / static_cast<float>(denom);
			}
			float peakAngle = (static_cast<float>(b) + offset) * (360.0f / 32.0f);
			if (peakAngle < 0.0f) {
				peakAngles.push_back(peakAngle + 360.0f);
			} else {
				peakAngles.push_back(peakAngle);
			}
		}

		for (size_t pIdx = 0; pIdx < peakAngles.size(); ++pIdx) {
			int domAngle = static_cast<int>(peakAngles[pIdx]);
			int cosVal = m_fastMath.FastCos(domAngle);
			int sinVal = m_fastMath.FastSin(domAngle);

			int descAccum[16];
			memset(descAccum, 0, sizeof(descAccum));

			for (int dy = -8; dy <= 8; ++dy) {
				for (int dx = -8; dx <= 8; ++dx) {
					int radiusSq = dx * dx + dy * dy;
					if (radiusSq > 64) {
						continue;
					}
					int rx = (dx * cosVal + dy * sinVal) >> 12;
					int ry = (-dx * sinVal + dy * cosVal) >> 12;
					int ring = (rx * rx + ry * ry > 16) ? 1 : 0;

					uint32_t idx = static_cast<uint32_t>(cy + dy) * width +
								   static_cast<uint32_t>(cx + dx);
					int gx = gradX[idx];
					int gy = gradY[idx];
					int mag = abs(gx) + abs(gy);
					int relAng = m_fastMath.FastAtan2(gy, gx) - domAngle;
					while (relAng < 0) {
						relAng += 360;
					}
					while (relAng >= 360) {
						relAng -= 360;
					}
					int orientBin = (relAng * 8) / 360;
					if (orientBin > 7) {
						orientBin = 7;
					}
					descAccum[ring * 8 + orientBin] += mag;
				}
			}

			int maxDesc = 1;
			for (int k = 0; k < 16; ++k) {
				if (descAccum[k] > maxDesc) {
					maxDesc = descAccum[k];
				}
			}

			LiteFeature feat;
			feat.m_x = corners[c].x;
			feat.m_y = corners[c].y;
			for (int k = 0; k < 16; ++k) {
				int normVal = (descAccum[k] * 255) / maxDesc;
				if (normVal > 255) {
					normVal = 255;
				}
				feat.m_desc[k] = static_cast<uint8_t>(normVal);
			}
			outFeatures->push_back(feat);
		}
	}

	delete[] gray;
	delete[] blurred;
	delete[] tmpBuf;
	delete[] gradX;
	delete[] gradY;
	delete[] ix2;
	delete[] iy2;
	delete[] ixy;
	delete[] harris;
	return true;
}
