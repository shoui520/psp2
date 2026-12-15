#include "stitch_core_internal.h"
#include <stdlib.h>

// ============================================================================
// FloatMatrix::Inverse & FloatMatrix::PseudoInverse
// ============================================================================
bool FloatMatrix::Inverse(FloatMatrix *outInv) const {
	if (m_data == NULL || outInv == NULL || m_rows == 0 || m_rows != m_cols) {
		return false;
	}
	const uint32_t n = m_rows;
	FloatMatrix work(*this);
	if (!outInv->Allocate(n, n)) {
		return false;
	}

	for (uint32_t r = 0; r < n; ++r) {
		for (uint32_t c = 0; c < n; ++c) {
			outInv->m_data[r][c] = (r == c) ? 1.0f : 0.0f;
		}
	}

	for (uint32_t i = 0; i < n; ++i) {
		uint32_t pivotRow = i;
		float maxAbs = fabsf(work.m_data[i][i]);
		for (uint32_t r = i + 1; r < n; ++r) {
			float val = fabsf(work.m_data[r][i]);
			if (val > maxAbs) {
				maxAbs = val;
				pivotRow = r;
			}
		}
		if (maxAbs < 1e-12f) {
			return false;
		}
		if (pivotRow != i) {
			float *tmpA = work.m_data[i];
			work.m_data[i] = work.m_data[pivotRow];
			work.m_data[pivotRow] = tmpA;

			float *tmpB = outInv->m_data[i];
			outInv->m_data[i] = outInv->m_data[pivotRow];
			outInv->m_data[pivotRow] = tmpB;
		}

		float invPivot = 1.0f / work.m_data[i][i];
		for (uint32_t c = 0; c < n; ++c) {
			work.m_data[i][c] *= invPivot;
			outInv->m_data[i][c] *= invPivot;
		}

		for (uint32_t r = 0; r < n; ++r) {
			if (r == i) {
				continue;
			}
			float factor = work.m_data[r][i];
			if (factor == 0.0f) {
				continue;
			}
			for (uint32_t c = 0; c < n; ++c) {
				work.m_data[r][c] -= factor * work.m_data[i][c];
				outInv->m_data[r][c] -= factor * outInv->m_data[i][c];
			}
		}
	}

	return true;
}

bool FloatMatrix::PseudoInverse(FloatMatrix *outPinv) const {
	if (m_data == NULL || outPinv == NULL || m_rows == 0 || m_cols == 0) {
		return false;
	}
	const uint32_t rows = m_rows;
	const uint32_t cols = m_cols;

	// Fast closed-form 4x4-block Schur-complement inversion for 8x8 DLT systems
	if (rows == 8 && cols == 8) {
		const float kEps = 1.1754944e-37f;
		double blkA[4][4], blkB[4][4], blkC[4][4], blkD[4][4];
		for (int r = 0; r < 4; ++r) {
			for (int c = 0; c < 4; ++c) {
				blkA[r][c] = static_cast<double>(m_data[r][c]);
				blkB[r][c] = static_cast<double>(m_data[r][c + 4]);
				blkC[r][c] = static_cast<double>(m_data[r + 4][c]);
				blkD[r][c] = static_cast<double>(m_data[r + 4][c + 4]);
			}
		}

		// Invert 4x4 block D via cofactors
		double invD[4][4];
		double cofD[4][4];
		for (int r = 0; r < 4; ++r) {
			for (int c = 0; c < 4; ++c) {
				double sub[3][3];
				int sr = 0;
				for (int i = 0; i < 4; ++i) {
					if (i == r) {
						continue;
					}
					int sc = 0;
					for (int j = 0; j < 4; ++j) {
						if (j == c) {
							continue;
						}
						sub[sr][sc++] = blkD[i][j];
					}
					++sr;
				}
				double det3 =
					sub[0][0] * (sub[1][1] * sub[2][2] - sub[1][2] * sub[2][1]) -
					sub[0][1] * (sub[1][0] * sub[2][2] - sub[1][2] * sub[2][0]) +
					sub[0][2] * (sub[1][0] * sub[2][1] - sub[1][1] * sub[2][0]);
				cofD[r][c] = (((r + c) & 1) ? -det3 : det3);
			}
		}
		double detD =
			blkD[0][0] * cofD[0][0] + blkD[0][1] * cofD[0][1] +
			blkD[0][2] * cofD[0][2] + blkD[0][3] * cofD[0][3];
		if (fabs(detD) >= static_cast<double>(kEps)) {
			double rDetD = 1.0 / detD;
			for (int r = 0; r < 4; ++r) {
				for (int c = 0; c < 4; ++c) {
					invD[r][c] = cofD[c][r] * rDetD;
				}
			}

			// BDinv = B * D^-1, DinvC = D^-1 * C, S = A - BDinv * C
			double bdInv[4][4], dInvC[4][4], schur[4][4];
			for (int r = 0; r < 4; ++r) {
				for (int c = 0; c < 4; ++c) {
					double sumBD = 0.0, sumDC = 0.0;
					for (int k = 0; k < 4; ++k) {
						sumBD += blkB[r][k] * invD[k][c];
						sumDC += invD[r][k] * blkC[k][c];
					}
					bdInv[r][c] = sumBD;
					dInvC[r][c] = sumDC;
				}
			}
			for (int r = 0; r < 4; ++r) {
				for (int c = 0; c < 4; ++c) {
					double prod = 0.0;
					for (int k = 0; k < 4; ++k) {
						prod += bdInv[r][k] * blkC[k][c];
					}
					schur[r][c] = blkA[r][c] - prod;
				}
			}

			// Invert 4x4 Schur complement S via cofactors
			double cofS[4][4];
			for (int r = 0; r < 4; ++r) {
				for (int c = 0; c < 4; ++c) {
					double sub[3][3];
					int sr = 0;
					for (int i = 0; i < 4; ++i) {
						if (i == r) {
							continue;
						}
						int sc = 0;
						for (int j = 0; j < 4; ++j) {
							if (j == c) {
								continue;
							}
							sub[sr][sc++] = schur[i][j];
						}
						++sr;
					}
					double det3 =
						sub[0][0] * (sub[1][1] * sub[2][2] - sub[1][2] * sub[2][1]) -
						sub[0][1] * (sub[1][0] * sub[2][2] - sub[1][2] * sub[2][0]) +
						sub[0][2] * (sub[1][0] * sub[2][1] - sub[1][1] * sub[2][0]);
					cofS[r][c] = (((r + c) & 1) ? -det3 : det3);
				}
			}
			double detS =
				schur[0][0] * cofS[0][0] + schur[0][1] * cofS[0][1] +
				schur[0][2] * cofS[0][2] + schur[0][3] * cofS[0][3];
			if (fabs(detS) >= static_cast<double>(kEps)) {
				double rDetS = 1.0 / detS;
				double invS[4][4];
				for (int r = 0; r < 4; ++r) {
					for (int c = 0; c < 4; ++c) {
						invS[r][c] = cofS[c][r] * rDetS;
					}
				}
				if (!outPinv->Allocate(8, 8)) {
					return false;
				}
				double topRight[4][4], botLeft[4][4];
				for (int r = 0; r < 4; ++r) {
					for (int c = 0; c < 4; ++c) {
						double sTR = 0.0, sBL = 0.0;
						for (int k = 0; k < 4; ++k) {
							sTR += invS[r][k] * bdInv[k][c];
							sBL += dInvC[r][k] * invS[k][c];
						}
						topRight[r][c] = -sTR;
						botLeft[r][c] = -sBL;
						outPinv->m_data[r][c] = static_cast<float>(invS[r][c]);
						outPinv->m_data[r][c + 4] = static_cast<float>(topRight[r][c]);
						outPinv->m_data[r + 4][c] = static_cast<float>(botLeft[r][c]);
					}
				}
				for (int r = 0; r < 4; ++r) {
					for (int c = 0; c < 4; ++c) {
						double corr = 0.0;
						for (int k = 0; k < 4; ++k) {
							corr += dInvC[r][k] * topRight[k][c];
						}
						outPinv->m_data[r + 4][c + 4] = static_cast<float>(invD[r][c] - corr);
					}
				}
				return true;
			}
		}
	}

	FloatMatrix ata;
	if (!ata.Allocate(cols, cols)) {
		return false;
	}
	for (uint32_t r = 0; r < cols; ++r) {
		for (uint32_t c = 0; c < cols; ++c) {
			float sum = 0.0f;
			for (uint32_t k = 0; k < rows; ++k) {
				sum += m_data[k][r] * m_data[k][c];
			}
			ata.m_data[r][c] = sum;
		}
	}

	FloatMatrix ataInv;
	if (!ata.Inverse(&ataInv)) {
		return false;
	}

	if (!outPinv->Allocate(cols, rows)) {
		return false;
	}
	for (uint32_t r = 0; r < cols; ++r) {
		for (uint32_t c = 0; c < rows; ++c) {
			float sum = 0.0f;
			for (uint32_t k = 0; k < cols; ++k) {
				sum += ataInv.m_data[r][k] * m_data[c][k];
			}
			outPinv->m_data[r][c] = sum;
		}
	}

	return true;
}

// ============================================================================
// RANSAC
// ============================================================================
void RANSAC::DeleteSpillTree(SpillTreeNode *node) {
	if (node == NULL) {
		return;
	}
	if (node->m_left != NULL) {
		DeleteSpillTree(node->m_left);
		delete node->m_left;
		node->m_left = NULL;
	}
	if (node->m_right != NULL) {
		DeleteSpillTree(node->m_right);
		delete node->m_right;
		node->m_right = NULL;
	}
	node->m_leaves.clear();
}

bool RANSAC::VerifyRANSAC(
	const std::vector<MatchPair> &matches,
	const std::vector<bool> &inlierMask,
	const FloatMatrix &homography,
	float *outSrcRgb,
	float *outDstRgb,
	float *outOverlapRatio) {
	FloatMatrix hInv;
	if (!homography.Inverse(&hInv)) {
		return false;
	}

	const uint32_t srcW = m_srcImage.m_width;
	const uint32_t srcH = m_srcImage.m_height;
	const uint32_t dstW = m_dstImage.m_width;
	const uint32_t dstH = m_dstImage.m_height;
	if (dstW == 0 || dstH == 0) {
		printf("RANSAC::VerifyRANSAC XSize1 or YSize1 is less or equal than 0 [Line:%d]\n", 964);
		return false;
	}
	uint8_t **ppOverlap = new uint8_t *[dstH];
	if (ppOverlap == NULL) {
		printf("RANSAC::VerifyRANSAC Failed to allocate memory [ppOverlap] [Line:%d]\n", 971);
		return false;
	}
	for (uint32_t y = 0; y < dstH; ++y) {
		ppOverlap[y] = new uint8_t[dstW];
		if (ppOverlap[y] == NULL) {
			printf("RANSAC::VerifyRANSAC Failed to allocate memory [ppOverlap[y]] [Line:%d]\n", 979);
			for (uint32_t j = 0; j < y; ++j) {
				delete[] ppOverlap[j];
			}
			delete[] ppOverlap;
			return false;
		}
		memset(ppOverlap[y], 0, dstW);
	}
	for (uint32_t y = 0; y < dstH; ++y) {
		delete[] ppOverlap[y];
	}
	delete[] ppOverlap;
	const uint8_t *srcPixels = static_cast<const uint8_t *>(m_srcImage.m_data);
	const uint8_t *dstPixels = static_cast<const uint8_t *>(m_dstImage.m_data);

	float srcRgb[3] = {0.0f, 0.0f, 0.0f};
	float dstRgb[3] = {0.0f, 0.0f, 0.0f};
	uint32_t overlapPixels = 0;

	const float invH00 = hInv.m_data[0][0];
	const float invH01 = hInv.m_data[0][1];
	const float invH02 = hInv.m_data[0][2];
	const float invH10 = hInv.m_data[1][0];
	const float invH11 = hInv.m_data[1][1];
	const float invH12 = hInv.m_data[1][2];
	const float invH20 = hInv.m_data[2][0];
	const float invH21 = hInv.m_data[2][1];
	const float invH22 = hInv.m_data[2][2];

	for (uint32_t y = 0; y < dstH; ++y) {
		float fy = static_cast<float>(y);
		for (uint32_t x = 0; x < dstW; ++x) {
			float fx = static_cast<float>(x);
			float denom = invH20 * fx + invH21 * fy + invH22;
			if (fabsf(denom) < 1e-6f) {
				continue;
			}
			float invD = 1.0f / denom;
			int sx = static_cast<int>((invH00 * fx + invH01 * fy + invH02) * invD);
			int sy = static_cast<int>((invH10 * fx + invH11 * fy + invH12) * invD);
			if (sx >= 0 && sx < static_cast<int>(srcW) &&
				sy >= 0 && sy < static_cast<int>(srcH)) {
				uint32_t srcOff = (static_cast<uint32_t>(sy) * srcW +
								   static_cast<uint32_t>(sx)) * 4;
				uint32_t dstOff = (y * dstW + x) * 4;
				srcRgb[0] += static_cast<float>(srcPixels[srcOff]);
				srcRgb[1] += static_cast<float>(srcPixels[srcOff + 1]);
				srcRgb[2] += static_cast<float>(srcPixels[srcOff + 2]);
				dstRgb[0] += static_cast<float>(dstPixels[dstOff]);
				dstRgb[1] += static_cast<float>(dstPixels[dstOff + 1]);
				dstRgb[2] += static_cast<float>(dstPixels[dstOff + 2]);
				++overlapPixels;
			}
		}
	}

	if (overlapPixels == 0) {
		return false;
	}

	float invOverlap = 1.0f / static_cast<float>(overlapPixels);
	outSrcRgb[0] = srcRgb[0] * invOverlap;
	outSrcRgb[1] = srcRgb[1] * invOverlap;
	outSrcRgb[2] = srcRgb[2] * invOverlap;
	outDstRgb[0] = dstRgb[0] * invOverlap;
	outDstRgb[1] = dstRgb[1] * invOverlap;
	outDstRgb[2] = dstRgb[2] * invOverlap;
	*outOverlapRatio = static_cast<float>(overlapPixels) / static_cast<float>(dstW * dstH);

	uint32_t inliersInOverlap = 0;
	uint32_t outliersInOverlap = 0;
	for (size_t i = 0; i < matches.size(); ++i) {
		float fx = matches[i].m_dst.x;
		float fy = matches[i].m_dst.y;
		float denom = invH20 * fx + invH21 * fy + invH22;
		if (fabsf(denom) < 1e-6f) {
			continue;
		}
		float invD = 1.0f / denom;
		int sx = static_cast<int>((invH00 * fx + invH01 * fy + invH02) * invD);
		int sy = static_cast<int>((invH10 * fx + invH11 * fy + invH12) * invD);
		if (sx >= 0 && sx < static_cast<int>(srcW) &&
			sy >= 0 && sy < static_cast<int>(srcH)) {
			if (inlierMask[i]) {
				++inliersInOverlap;
			} else {
				++outliersInOverlap;
			}
		}
	}

	float total = static_cast<float>(inliersInOverlap + outliersInOverlap);
	return static_cast<float>(inliersInOverlap) > total * 0.22f + 5.9f;
}

bool RANSAC::CalcHomography(const std::vector<MatchPair> &matches, FloatMatrix *outH) {
	const size_t n = matches.size();
	if (n < 4 || outH == NULL) {
		return false;
	}

	FloatMatrix design;
	if (!design.Allocate(static_cast<uint32_t>(n * 2), 8)) {
		return false;
	}
	float *rhs = new float[n * 2];
	if (rhs == NULL) {
		return false;
	}

	for (size_t i = 0; i < n; ++i) {
		float sx = matches[i].m_src.x;
		float sy = matches[i].m_src.y;
		float dx = matches[i].m_dst.x;
		float dy = matches[i].m_dst.y;

		uint32_t rowX = static_cast<uint32_t>(i * 2);
		uint32_t rowY = rowX + 1;

		design.m_data[rowX][0] = sx;
		design.m_data[rowX][1] = sy;
		design.m_data[rowX][2] = 1.0f;
		design.m_data[rowX][3] = 0.0f;
		design.m_data[rowX][4] = 0.0f;
		design.m_data[rowX][5] = 0.0f;
		design.m_data[rowX][6] = -sx * dx;
		design.m_data[rowX][7] = -sy * dx;
		rhs[rowX] = dx;

		design.m_data[rowY][0] = 0.0f;
		design.m_data[rowY][1] = 0.0f;
		design.m_data[rowY][2] = 0.0f;
		design.m_data[rowY][3] = sx;
		design.m_data[rowY][4] = sy;
		design.m_data[rowY][5] = 1.0f;
		design.m_data[rowY][6] = -sx * dy;
		design.m_data[rowY][7] = -sy * dy;
		rhs[rowY] = dy;
	}

	FloatMatrix pinv;
	bool ok = design.PseudoInverse(&pinv);
	if (ok) {
		if (!outH->Allocate(3, 3)) {
			delete[] rhs;
			return false;
		}
		float hVals[8];
		for (uint32_t r = 0; r < 8; ++r) {
			float sum = 0.0f;
			for (size_t c = 0; c < n * 2; ++c) {
				sum += pinv.m_data[r][c] * rhs[c];
			}
			hVals[r] = sum;
		}
		outH->m_data[0][0] = hVals[0];
		outH->m_data[0][1] = hVals[1];
		outH->m_data[0][2] = hVals[2];
		outH->m_data[1][0] = hVals[3];
		outH->m_data[1][1] = hVals[4];
		outH->m_data[1][2] = hVals[5];
		outH->m_data[2][0] = hVals[6];
		outH->m_data[2][1] = hVals[7];
		outH->m_data[2][2] = 1.0f;
	}

	delete[] rhs;
	return ok;
}

bool RANSAC::ExecuteRansac(
	const std::vector<MatchPair> &matches,
	FloatMatrix *outBestH,
	std::vector<bool> *outBestMask) {
	if (outBestH == NULL || outBestMask == NULL) {
		return false;
	}
	outBestH->Free();

	const uint32_t totalMatches = static_cast<uint32_t>(matches.size());
	outBestMask->assign(totalMatches, false);
	if (totalMatches < 4) {
		printf("RANSAC::ApplyRANSAC NumPointPairs is invalid [Line:%d]\n", 316);
		return false;
	}
	uint8_t *pFlags = new uint8_t[totalMatches];
	if (pFlags == NULL) {
		printf("RANSAC::ApplyRANSAC Failed to allocate memory [pFlags] [Line:%d]\n", 325);
		return false;
	}
	uint8_t *pInlierFlags = new uint8_t[totalMatches];
	if (pInlierFlags == NULL) {
		printf("RANSAC::ApplyRANSAC Failed to allocate memory [pInliearFlags] [Line:%d]\n", 332);
		delete[] pFlags;
		return false;
	}
	delete[] pInlierFlags;
	delete[] pFlags;

	const uint32_t uniformLimit = static_cast<uint32_t>(static_cast<float>(m_maxIter) * 0.7f);
	uint32_t bestInlierCount = 0;
	std::vector<uint32_t> bestInlierIndices;
	std::vector<bool> bestMask;
	bestMask.assign(totalMatches, false);

	for (uint32_t iter = 0; iter < m_maxIter; ++iter) {
		uint32_t sampleIdx[4];
		bool useInlierPool = (iter >= uniformLimit && bestInlierCount >= 10);
		uint32_t poolSize = useInlierPool ? bestInlierCount : totalMatches;

		for (;;) {
			for (int k = 0; k < 4; ++k) {
				m_rngState = m_rngState * 214013u + 2531011u;
				uint32_t r = (m_rngState >> 16) & 0x7FFFu;
				sampleIdx[k] = r % poolSize;
			}
			if (sampleIdx[0] != sampleIdx[1] &&
				sampleIdx[0] != sampleIdx[2] &&
				sampleIdx[0] != sampleIdx[3] &&
				sampleIdx[1] != sampleIdx[2] &&
				sampleIdx[1] != sampleIdx[3] &&
				sampleIdx[2] != sampleIdx[3]) {
				break;
			}
		}

		std::vector<MatchPair> sample(4);
		for (int k = 0; k < 4; ++k) {
			uint32_t idx = useInlierPool ? bestInlierIndices[sampleIdx[k]] : sampleIdx[k];
			sample[k] = matches[idx];
		}

		FloatMatrix candH;
		if (!CalcHomography(sample, &candH)) {
			continue;
		}
		FloatMatrix candHInv;
		if (!candH.Inverse(&candHInv)) {
			continue;
		}

		std::vector<bool> mask;
		mask.assign(totalMatches, false);
		std::vector<uint32_t> inliers;
		inliers.reserve(totalMatches);

		for (uint32_t i = 0; i < totalMatches; ++i) {
			float sx = matches[i].m_src.x;
			float sy = matches[i].m_src.y;
			float dx = matches[i].m_dst.x;
			float dy = matches[i].m_dst.y;

			float fwdW = candH.m_data[2][0] * sx + candH.m_data[2][1] * sy + candH.m_data[2][2];
			if (fabsf(fwdW) < 1e-6f) {
				continue;
			}
			float projDx = (candH.m_data[0][0] * sx + candH.m_data[0][1] * sy + candH.m_data[0][2]) / fwdW;
			float projDy = (candH.m_data[1][0] * sx + candH.m_data[1][1] * sy + candH.m_data[1][2]) / fwdW;
			float ex1 = projDx - dx;
			float ey1 = projDy - dy;
			float err1 = ex1 * ex1 + ey1 * ey1;

			float invW = candHInv.m_data[2][0] * dx + candHInv.m_data[2][1] * dy + candHInv.m_data[2][2];
			if (fabsf(invW) < 1e-6f) {
				continue;
			}
			float projSx = (candHInv.m_data[0][0] * dx + candHInv.m_data[0][1] * dy + candHInv.m_data[0][2]) / invW;
			float projSy = (candHInv.m_data[1][0] * dx + candHInv.m_data[1][1] * dy + candHInv.m_data[1][2]) / invW;
			float ex2 = projSx - sx;
			float ey2 = projSy - sy;
			float err2 = ex2 * ex2 + ey2 * ey2;

			if (err1 <= m_threshSq && err2 <= m_threshSq) {
				mask[i] = true;
				inliers.push_back(i);
			}
		}

		if (inliers.size() > bestInlierCount) {
			bestInlierCount = static_cast<uint32_t>(inliers.size());
			bestInlierIndices.swap(inliers);
			bestMask.swap(mask);
			*outBestH = candH;
		}
	}

	if (bestInlierCount < 4) {
		return false;
	}

	std::vector<MatchPair> finalInliers;
	finalInliers.reserve(bestInlierCount);
	for (uint32_t i = 0; i < totalMatches; ++i) {
		if (bestMask[i]) {
			finalInliers.push_back(matches[i]);
		}
	}

	FloatMatrix refinedH;
	if (CalcHomography(finalInliers, &refinedH)) {
		*outBestH = refinedH;
	}
	outBestMask->swap(bestMask);
	return true;
}

__attribute__((noinline)) uint32_t RANSAC::CalcDescriptorDistance(const uint8_t *descA, const uint8_t *descB) {
	int diff0 = static_cast<int>(descA[0]) - static_cast<int>(descB[0]);
	int diff1 = static_cast<int>(descA[1]) - static_cast<int>(descB[1]);
	int diff2 = static_cast<int>(descA[2]) - static_cast<int>(descB[2]);
	int diff3 = static_cast<int>(descA[3]) - static_cast<int>(descB[3]);
	int diff4 = static_cast<int>(descA[4]) - static_cast<int>(descB[4]);
	int diff5 = static_cast<int>(descA[5]) - static_cast<int>(descB[5]);
	int diff6 = static_cast<int>(descA[6]) - static_cast<int>(descB[6]);
	int diff7 = static_cast<int>(descA[7]) - static_cast<int>(descB[7]);
	int diff8 = static_cast<int>(descA[8]) - static_cast<int>(descB[8]);
	int diff9 = static_cast<int>(descA[9]) - static_cast<int>(descB[9]);
	int diff10 = static_cast<int>(descA[10]) - static_cast<int>(descB[10]);
	int diff11 = static_cast<int>(descA[11]) - static_cast<int>(descB[11]);
	int diff12 = static_cast<int>(descA[12]) - static_cast<int>(descB[12]);
	int diff13 = static_cast<int>(descA[13]) - static_cast<int>(descB[13]);
	int diff14 = static_cast<int>(descA[14]) - static_cast<int>(descB[14]);
	int diff15 = static_cast<int>(descA[15]) - static_cast<int>(descB[15]);
	return static_cast<uint32_t>(
		diff0 * diff0 + diff1 * diff1 + diff2 * diff2 + diff3 * diff3 +
		diff4 * diff4 + diff5 * diff5 + diff6 * diff6 + diff7 * diff7 +
		diff8 * diff8 + diff9 * diff9 + diff10 * diff10 + diff11 * diff11 +
		diff12 * diff12 + diff13 * diff13 + diff14 * diff14 + diff15 * diff15);
}

bool RANSAC::SearchSpillTree(
	const SpillTreeNode *root,
	const LiteFeature *query,
	const LiteFeature **outMatch) {
	if (root == NULL || query == NULL || outMatch == NULL) {
		return false;
	}

	const SpillTreeNode *node = root;
	while (node->m_left != NULL && node->m_right != NULL) {
		if (query->m_desc[node->m_dim] <= node->m_median) {
			node = node->m_left;
		} else {
			node = node->m_right;
		}
	}

	const size_t count = node->m_leaves.size();
	if (count < 2) {
		return false;
	}

	uint32_t bestDist = 0xFFFFFFFFu;
	uint32_t secondDist = 0xFFFFFFFFu;
	int bestIdx = -1;

	for (size_t i = 0; i < count; ++i) {
		const LiteFeature *cand = node->m_leaves[i];
		if (cand == NULL) {
			continue;
		}
		uint32_t dist = CalcDescriptorDistance(query->m_desc, cand->m_desc);
		if (dist < bestDist) {
			secondDist = bestDist;
			bestDist = dist;
			bestIdx = static_cast<int>(i);
		} else if (dist < secondDist) {
			secondDist = dist;
		}
	}

	if (bestIdx < 0) {
		return false;
	}
	if (bestDist * 10u >= secondDist * 4u) {
		return false;
	}

	*outMatch = node->m_leaves[static_cast<size_t>(bestIdx)];
	return true;
}

struct SpillWorkItem {
	SpillTreeNode *m_node;
	std::vector<const LiteFeature *> m_features;
};

bool RANSAC::ConstructSpillTree(
	const std::vector<const LiteFeature *> &features,
	SpillTreeNode *rootNode) {
	if (rootNode == NULL) {
		return false;
	}
	if (features.empty()) {
		printf("RANSAC::ConstructSpillTree FDAllPointers.size() == 0 [Line:%d]\n", 1175);
		return false;
	}

	std::vector<SpillWorkItem> workStack;
	{
		SpillWorkItem rootItem;
		rootItem.m_node = rootNode;
		rootItem.m_features = features;
		workStack.push_back(rootItem);
	}

	std::vector<std::vector<const LiteFeature *> > buckets(256);
	std::vector<int> leftCounts;
	std::vector<int> rightCounts;
	leftCounts.resize(256);
	rightCounts.resize(256);
	std::vector<const LiteFeature *> leftList;
	std::vector<const LiteFeature *> rightList;

	while (!workStack.empty()) {
		SpillTreeNode *node = workStack.back().m_node;
		std::vector<const LiteFeature *> curFeatures = workStack.back().m_features;
		const size_t count = curFeatures.size();

		if (count < m_maxLeafSize) {
			node->m_dim = -1;
			node->m_leaves = curFeatures;
			workStack.pop_back();
			continue;
		}
		if (count == 0) {
			printf("RANSAC::ConstructSpillTree FDPointersSize is 0 [Line:%d]\n", 1206);
			return false;
		}

		const uint8_t **pDescs = new const uint8_t *[count];
		if (pDescs == NULL) {
			printf("RANSAC::ConstructSpillTree Failed to allocate memory [pDescs] [Line:%d]\n", 1212);
			return false;
		}
		for (size_t i = 0; i < count; ++i) {
			pDescs[i] = curFeatures[i]->m_desc;
		}

		int bestDim = 0;
		double maxVar = -1.0;
		for (int d = 0; d < 16; ++d) {
			double sum = 0.0;
			for (size_t i = 0; i < count; ++i) {
				sum += static_cast<double>(pDescs[i][d]);
			}
			double mean = sum / static_cast<double>(count);
			double varSum = 0.0;
			for (size_t i = 0; i < count; ++i) {
				double diff = static_cast<double>(pDescs[i][d]) - mean;
				varSum += diff * diff;
			}
			if (varSum > maxVar) {
				maxVar = varSum;
				bestDim = d;
			}
		}
		delete[] pDescs;

		for (size_t i = 0; i < count; ++i) {
			buckets[curFeatures[i]->m_desc[bestDim]].push_back(curFeatures[i]);
		}

		size_t mid = count / 2;
		size_t spillCount = static_cast<size_t>(floorf(static_cast<float>(count) * m_spillRatio * 0.5f));
		size_t leftTarget = (mid + spillCount < count) ? (mid + spillCount) : count;
		size_t rightStart = (mid > spillCount) ? (mid - spillCount) : 0;

		leftList.clear();
		rightList.clear();
		size_t seen = 0;
		uint8_t medianVal = 0;
		for (int b = 0; b < 256; ++b) {
			std::vector<const LiteFeature *> &bucket = buckets[b];
			for (size_t j = 0; j < bucket.size(); ++j) {
				if (seen == mid) {
					medianVal = static_cast<uint8_t>(b);
				}
				if (seen < leftTarget) {
					leftList.push_back(bucket[j]);
				}
				if (seen >= rightStart) {
					rightList.push_back(bucket[j]);
				}
				++seen;
			}
			bucket.clear();
		}

		workStack.pop_back();

		if (leftList.size() == count || rightList.size() == count) {
			node->m_dim = -1;
			node->m_leaves = curFeatures;
			continue;
		}

		node->m_dim = bestDim;
		node->m_median = medianVal;
		node->m_left = new SpillTreeNode();
		if (node->m_left == NULL) {
			printf("RANSAC::ConstructSpillTree Failed to allocate memory [pSpillTree->pLeft] [Line:%d]\n", 1264);
			return false;
		}
		node->m_right = new SpillTreeNode();
		if (node->m_right == NULL) {
			printf("RANSAC::ConstructSpillTree Failed to allocate memory [pSpillTree->pRight] [Line:%d]\n", 1272);
			return false;
		}
		node->m_left->m_parent = node;
		node->m_right->m_parent = node;

		SpillWorkItem leftItem;
		leftItem.m_node = node->m_left;
		leftItem.m_features = leftList;
		workStack.push_back(leftItem);

		SpillWorkItem rightItem;
		rightItem.m_node = node->m_right;
		rightItem.m_features = rightList;
		workStack.push_back(rightItem);
	}

	return true;
}

struct RankedMatchPair {
	float m_srcX;
	float m_srcY;
	float m_dstX;
	float m_dstY;
	uint32_t m_dist;

	RankedMatchPair() : m_srcX(0.0f), m_srcY(0.0f), m_dstX(0.0f), m_dstY(0.0f), m_dist(0) {}
	RankedMatchPair(const RankedMatchPair &other)
		: m_srcX(other.m_srcX), m_srcY(other.m_srcY), m_dstX(other.m_dstX), m_dstY(other.m_dstY), m_dist(other.m_dist) {}
	RankedMatchPair &operator=(const RankedMatchPair &other) {
		m_srcX = other.m_srcX;
		m_srcY = other.m_srcY;
		m_dstX = other.m_dstX;
		m_dstY = other.m_dstY;
		m_dist = other.m_dist;
		return *this;
	}
};

static __attribute__((noinline)) bool CompareRankedMatchByDist(
	const RankedMatchPair &lhs,
	const RankedMatchPair &rhs) {
	return lhs.m_dist < rhs.m_dist;
}

bool RANSAC::Apply(
	const StitchImage &srcImage,
	const std::vector<LiteFeature> &srcFeatures,
	const StitchImage &dstImage,
	const std::vector<LiteFeature> &dstFeatures,
	float spillRatio,
	uint32_t maxLeafSize,
	uint32_t maxIter,
	float thresh,
	RansacResult *outResult) {
	if (outResult == NULL) {
		return false;
	}

	outResult->m_inliers.clear();
	outResult->m_srcName.assign(srcImage.m_name.c_str());
	outResult->m_dstName.assign(dstImage.m_name.c_str());
	outResult->m_homography.Free();
	outResult->m_srcRgbSum[0] = outResult->m_srcRgbSum[1] = outResult->m_srcRgbSum[2] = 0.0f;
	outResult->m_dstRgbSum[0] = outResult->m_dstRgbSum[1] = outResult->m_dstRgbSum[2] = 0.0f;
	outResult->m_overlapRatio = 0.0f;

	if (srcImage.m_name.empty()) {
		printf("RANSAC::Apply ScaledImage0.ImageName is invalid [Line:%d]\n", 548);
		return false;
	}
	if (srcImage.m_data == NULL) {
		printf("RANSAC::Apply ScaledImage0.pData == NULL [Line:%d]\n", 554);
		return false;
	}
	if (srcImage.m_width < 27 || srcImage.m_height < 27) {
		printf("RANSAC::Apply ScaledImage0 is too small [Line:%d]\n", 560);
		return false;
	}
	if (srcImage.m_width > 0x2000 || srcImage.m_height > 0x2000) {
		printf("RANSAC::Apply ScaledImage0 is too big [Line:%d]\n", 566);
		return false;
	}
	if (dstImage.m_name.empty()) {
		printf("RANSAC::Apply ScaledImage1.ImageName is invalid [Line:%d]\n", 573);
		return false;
	}
	if (dstImage.m_data == NULL) {
		printf("RANSAC::Apply ScaledImage1.pData == NULL [Line:%d]\n", 579);
		return false;
	}
	if (dstImage.m_width < 27 || dstImage.m_height < 27) {
		printf("RANSAC::Apply ScaledImage1 is too small [Line:%d]\n", 585);
		return false;
	}
	if (dstImage.m_width > 0x2000 || dstImage.m_height > 0x2000) {
		printf("RANSAC::Apply ScaledImage1 is too big [Line:%d]\n", 591);
		return false;
	}
	if (srcFeatures.empty()) {
		printf("RANSAC::Apply FDs0 is invalid [Line:%d]\n", 594);
		return false;
	}
	if (dstFeatures.empty()) {
		printf("RANSAC::Apply FDs1 is invalid [Line:%d]\n", 601);
		return false;
	}
	if (maxIter == 0) {
		printf("RANSAC::Apply RANSACLoops is invalid [Line:%d]\n", 614);
		return false;
	}
	if (spillRatio < 0.0f || spillRatio > 1.0f) {
		printf("RANSAC::Apply OverlapRatio is invalid [Line:%d]\n", 620);
		return false;
	}
	if (maxLeafSize == 0) {
		printf("RANSAC::Apply PartitioningLimit is invalid [Line:%d]\n", 626);
		return false;
	}
	if (thresh < 0.0f) {
		printf("RANSAC::Apply ToleranceDistance is invalid [Line:%d]\n", 632);
		return false;
	}

	m_srcImage = srcImage;
	m_dstImage = dstImage;
	m_srcFeatures = srcFeatures;
	m_dstFeatures = dstFeatures;
	m_spillRatio = spillRatio;
	m_maxLeafSize = maxLeafSize;
	m_maxIter = maxIter;
	m_threshSq = thresh * thresh;

	std::vector<const LiteFeature *> treeInputs;
	treeInputs.reserve(m_srcFeatures.size());
	for (size_t i = 0; i < m_srcFeatures.size(); ++i) {
		treeInputs.push_back(&m_srcFeatures[i]);
	}

	SpillTreeNode root;
	if (!ConstructSpillTree(treeInputs, &root)) {
		printf("RANSAC::Apply Failed to execute ConstructSpillTree [Line:%d]\n", 687);
		return false;
	}

	std::vector<RankedMatchPair> rankedMatches;
	for (size_t i = 0; i < m_dstFeatures.size(); ++i) {
		const LiteFeature *matched = NULL;
		if (SearchSpillTree(&root, &m_dstFeatures[i], &matched) && matched != NULL) {
			RankedMatchPair rmp;
			rmp.m_srcX = static_cast<float>(matched->m_x);
			rmp.m_srcY = static_cast<float>(matched->m_y);
			rmp.m_dstX = static_cast<float>(m_dstFeatures[i].m_x);
			rmp.m_dstY = static_cast<float>(m_dstFeatures[i].m_y);
			rmp.m_dist = CalcDescriptorDistance(m_dstFeatures[i].m_desc, matched->m_desc);
			rankedMatches.push_back(rmp);
			if (rankedMatches.size() >= 1024) {
				break;
			}
		}
	}

	std::vector<RankedMatchPair> sortedRanked;
	std::vector<RankedMatchPair> filteredRanked;
	sortedRanked = rankedMatches;
	std::sort(sortedRanked.begin(), sortedRanked.end(), CompareRankedMatchByDist);
	filteredRanked = sortedRanked;
	size_t keepLimit = static_cast<size_t>(ceilf(static_cast<float>(sortedRanked.size())));
	std::vector<MatchPair> matches;
	std::vector<float> matchDistances;
	for (size_t i = 0; i < keepLimit && i < sortedRanked.size(); ++i) {
		MatchPair pair;
		pair.m_src.x = sortedRanked[i].m_srcX;
		pair.m_src.y = sortedRanked[i].m_srcY;
		pair.m_dst.x = sortedRanked[i].m_dstX;
		pair.m_dst.y = sortedRanked[i].m_dstY;
		matches.push_back(pair);
		matchDistances.push_back(static_cast<float>(sortedRanked[i].m_dist));
	}
	std::sort(matchDistances.begin(), matchDistances.end());

	bool ok = false;
	FloatMatrix bestH;
	std::vector<bool> bestMask;

	if (matches.size() >= 4 && ExecuteRansac(matches, &bestH, &bestMask)) {
		float srcRgb[3] = {0.0f, 0.0f, 0.0f};
		float dstRgb[3] = {0.0f, 0.0f, 0.0f};
		float overlapRatio = 0.0f;

		if (VerifyRANSAC(matches, bestMask, bestH, srcRgb, dstRgb, &overlapRatio)) {
			outResult->m_srcName.assign(m_srcImage.m_name.c_str());
			outResult->m_dstName.assign(m_dstImage.m_name.c_str());
			for (size_t i = 0; i < matches.size(); ++i) {
				if (bestMask[i]) {
					outResult->m_inliers.push_back(matches[i]);
				}
			}
			outResult->m_homography = bestH;
			for (int c = 0; c < 3; ++c) {
				outResult->m_srcRgbSum[c] = srcRgb[c];
				outResult->m_dstRgbSum[c] = dstRgb[c];
			}
			outResult->m_overlapRatio = overlapRatio;
			ok = true;
		}
	}

	DeleteSpillTree(&root);
	return ok;
}
