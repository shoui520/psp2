#include <arm_neon.h>
#include <stddef.h>
#include <stdint.h>

static inline float32x2_t wpNeonRecip(float32x2_t value)
{
	float32x2_t est = vrecpe_f32(value);
	est = vmul_f32(est, vrecps_f32(est, value));
	est = vmul_f32(est, vrecps_f32(est, value));
	return est;
}

static inline float32x2_t wpNeonRsqrt(float32x2_t value)
{
	float32x2_t est = vrsqrte_f32(value);
	est = vmul_f32(est, vrsqrts_f32(vmul_f32(est, est), value));
	est = vmul_f32(est, vrsqrts_f32(vmul_f32(est, est), value));
	return est;
}

static inline float32x2_t wpNeonAcosUnit(float32x2_t absDot)
{
	float32x2_t one = vdup_n_f32(1.0f);
	float32x2_t diff = vsub_f32(one, absDot);
	float32x2_t rsq = wpNeonRsqrt(diff);
	float32x2_t sqrtTerm = vmls_f32(rsq, rsq, absDot);
	float32x2_t poly = vmul_f32(vdup_n_f32(0.050174303f), absDot); /* 0x3D4D8392 */
	poly = vmls_f32(vdup_n_f32(0.088978998f), poly, absDot);      /* 0x3DB63A9E */
	poly = vmls_f32(vdup_n_f32(0.2145988f), poly, absDot);        /* 0x3E5BBFCA */
	poly = vmls_f32(vdup_n_f32(1.5707963f), poly, absDot);        /* 0x3FC90FDA */
	return vmul_f32(sqrtTerm, poly);
}

static inline float32x2_t wpNeonSinApprox(float32x2_t angle)
{
	float32x2_t angleSq = vmul_f32(angle, angle);
	float32x2_t poly = vmla_f32(vdup_n_f32(-0.000198409f), vdup_n_f32(0.000002633f), angleSq);
	poly = vmla_f32(vdup_n_f32(0.00833333f), poly, angleSq);
	poly = vmla_f32(vdup_n_f32(-0.16666667f), poly, angleSq);
	poly = vmla_f32(vdup_n_f32(1.0f), poly, angleSq);
	return vmul_f32(poly, angle);
}

static inline uint32x2_t wpLoadPairU8(const uint8_t *ptr)
{
	uint32x2_t pair = { (uint32_t)ptr[0], (uint32_t)ptr[1] };
	return pair;
}

static inline void wpStorePairU8(uint8_t *ptr, uint32x2_t val)
{
	ptr[0] = (uint8_t)vget_lane_u32(val, 0);
	ptr[1] = (uint8_t)vget_lane_u32(val, 1);
}

static inline void wpSlerpQuatPair(
	float32x2_t qFirstX, float32x2_t qFirstY, float32x2_t qFirstZ, float32x2_t qFirstW,
	float32x2_t qSecondX, float32x2_t qSecondY, float32x2_t qSecondZ, float32x2_t qSecondW,
	float32x2_t blendFactor, uint32x2_t bothValid, uint32x2_t onlySecond,
	float32x2_t *outX, float32x2_t *outY, float32x2_t *outZ, float32x2_t *outW)
{
	float32x2_t dot = vmul_f32(qFirstX, qSecondX);
	dot = vmla_f32(dot, qFirstY, qSecondY);
	dot = vmla_f32(dot, qFirstZ, qSecondZ);
	dot = vmla_f32(dot, qFirstW, qSecondW);

	uint32x2_t signBit = vshl_n_u32(vshr_n_u32(vreinterpret_u32_f32(dot), 31), 31);
	float32x2_t absDot = vabs_f32(dot);
	float32x2_t theta = wpNeonAcosUnit(absDot);
	float32x2_t sinTheta = wpNeonSinApprox(theta);
	float32x2_t invSin = wpNeonRecip(sinTheta);
	float32x2_t targetTheta = vmul_f32(theta, blendFactor);
	float32x2_t remainTheta = vmls_f32(theta, theta, blendFactor);

	uint32x2_t isClose = vcgt_f32(absDot, vdup_n_f32(0.999f));
	float32x2_t weightFirst = vbsl_f32(isClose, vsub_f32(vdup_n_f32(1.0f), blendFactor),
					   vmul_f32(wpNeonSinApprox(remainTheta), invSin));
	float32x2_t weightSecond = vbsl_f32(isClose, blendFactor,
					    vmul_f32(wpNeonSinApprox(targetTheta), invSin));

	float32x2_t alignedSecondX = vreinterpret_f32_u32(veor_u32(signBit, vreinterpret_u32_f32(qSecondX)));
	float32x2_t alignedSecondY = vreinterpret_f32_u32(veor_u32(signBit, vreinterpret_u32_f32(qSecondY)));
	float32x2_t alignedSecondZ = vreinterpret_f32_u32(veor_u32(signBit, vreinterpret_u32_f32(qSecondZ)));
	float32x2_t alignedSecondW = vreinterpret_f32_u32(veor_u32(signBit, vreinterpret_u32_f32(qSecondW)));

	float32x2_t blendX = vmla_f32(vmul_f32(qFirstX, weightFirst), alignedSecondX, weightSecond);
	float32x2_t blendY = vmla_f32(vmul_f32(qFirstY, weightFirst), alignedSecondY, weightSecond);
	float32x2_t blendZ = vmla_f32(vmul_f32(qFirstZ, weightFirst), alignedSecondZ, weightSecond);
	float32x2_t blendW = vmla_f32(vmul_f32(qFirstW, weightFirst), alignedSecondW, weightSecond);

	*outX = vbsl_f32(onlySecond, qSecondX, vbsl_f32(bothValid, blendX, qFirstX));
	*outY = vbsl_f32(onlySecond, qSecondY, vbsl_f32(bothValid, blendY, qFirstY));
	*outZ = vbsl_f32(onlySecond, qSecondZ, vbsl_f32(bothValid, blendZ, qFirstZ));
	*outW = vbsl_f32(onlySecond, qSecondW, vbsl_f32(bothValid, blendW, qFirstW));
}

void wpCharaBlendJoints(unsigned int dstAddr, unsigned int dstFlagsAddr,
			unsigned int firstAddr, unsigned int firstFlagsAddr,
			unsigned int secondAddr, unsigned int secondFlagsAddr,
			unsigned int count, float rate)
{
	unsigned int pairs = (count + 1u) >> 1;
	float32x2_t *dst = (float32x2_t *)(uintptr_t)dstAddr;
	uint8_t *dstFlags = (uint8_t *)(uintptr_t)dstFlagsAddr;
	const float32x2_t *first = (const float32x2_t *)(uintptr_t)firstAddr;
	const uint8_t *firstFlags = (const uint8_t *)(uintptr_t)firstFlagsAddr;
	const float32x2_t *second = (const float32x2_t *)(uintptr_t)secondAddr;
	const uint8_t *secondFlags = (const uint8_t *)(uintptr_t)secondFlagsAddr;
	const float32x2_t invByteMax = vdup_n_f32(1.0f / 255.0f);
	const float32x2_t byteMaxF = vdup_n_f32(255.0f);
	const uint32x2_t byteMaxU = vdup_n_u32(255u);
	const uint32x2_t zeroU = vdup_n_u32(0u);
	const float32x2_t rateVec = vdup_n_f32(rate);
	uint32_t defFirst = 0u;
	uint32_t defSecond = 0u;
	unsigned int idx;

	if (pairs == 0u)
		return;
	if (firstFlags == NULL) {
		firstFlags = dstFlags;
		defFirst = 255u;
	}
	if (secondFlags == NULL) {
		secondFlags = dstFlags;
		defSecond = 255u;
	}

	uint32x2_t maskFirst = vdup_n_u32(defFirst);
	uint32x2_t maskSecond = vdup_n_u32(defSecond);

	for (idx = 0u; idx < pairs; idx++) {
		uint32x2_t rawFirst = wpLoadPairU8(firstFlags);
		uint32x2_t rawSecond = wpLoadPairU8(secondFlags);
		firstFlags += 2;
		secondFlags += 2;

		uint32x2_t firstWeightU = vorr_u32(maskFirst, vbic_u32(rawFirst, maskFirst));
		uint32x2_t secondWeightU = vorr_u32(maskSecond, vbic_u32(rawSecond, maskSecond));
		uint32x2_t hasFirst = vtst_u32(firstWeightU, firstWeightU);
		uint32x2_t hasSecond = vtst_u32(secondWeightU, secondWeightU);
		uint32x2_t bothValid = vand_u32(hasFirst, hasSecond);
		uint32x2_t onlyFirst = vbic_u32(hasFirst, bothValid);
		uint32x2_t onlySecond = vbic_u32(hasSecond, bothValid);

		float32x2_t firstWeightF = vmul_f32(vcvt_f32_u32(firstWeightU), invByteMax);
		float32x2_t secondWeightF = vmul_f32(vcvt_f32_u32(secondWeightU), invByteMax);
		float32x2_t maxWeight = vmax_f32(firstWeightF, secondWeightF);
		float32x2_t invMax = wpNeonRecip(maxWeight);
		float32x2_t weightNum = vbsl_f32(vcgt_f32(secondWeightF, firstWeightF),
						 vsub_f32(vmla_f32(secondWeightF, firstWeightF, rateVec), firstWeightF),
						 vmul_f32(secondWeightF, rateVec));
		float32x2_t blendFactor = vmul_f32(weightNum, invMax);

		float32x2_t blendAlpha = vmla_f32(vmls_f32(firstWeightF, firstWeightF, blendFactor),
						  secondWeightF, blendFactor);
		uint32x2_t outAlphaU = vmax_u32(vmin_u32(vcvt_u32_f32(vmul_f32(blendAlpha, byteMaxF)), byteMaxU), zeroU);
		outAlphaU = vbsl_u32(onlySecond, secondWeightU, vbsl_u32(onlyFirst, firstWeightU, vand_u32(bothValid, outAlphaU)));
		wpStorePairU8(dstFlags, outAlphaU);
		dstFlags += 2;

		float32x2x2_t firstRotXY = vtrn_f32(first[0], first[6]);
		float32x2x2_t firstRotZW = vtrn_f32(first[1], first[7]);
		float32x2x2_t firstPosXY = vtrn_f32(first[2], first[8]);
		float32x2x2_t firstPosZW = vtrn_f32(first[3], first[9]);
		float32x2x2_t firstScaleXY = vtrn_f32(first[4], first[10]);
		float32x2x2_t firstScaleZW = vtrn_f32(first[5], first[11]);
		first += 12;

		float32x2x2_t secondRotXY = vtrn_f32(second[0], second[6]);
		float32x2x2_t secondRotZW = vtrn_f32(second[1], second[7]);
		float32x2x2_t secondPosXY = vtrn_f32(second[2], second[8]);
		float32x2x2_t secondPosZW = vtrn_f32(second[3], second[9]);
		float32x2x2_t secondScaleXY = vtrn_f32(second[4], second[10]);
		float32x2x2_t secondScaleZW = vtrn_f32(second[5], second[11]);
		second += 12;

		float32x2_t outPosX = vbsl_f32(onlySecond, secondPosXY.val[0],
					       vbsl_f32(bothValid, vmla_f32(vmls_f32(firstPosXY.val[0], firstPosXY.val[0], blendFactor), secondPosXY.val[0], blendFactor), firstPosXY.val[0]));
		float32x2_t outPosY = vbsl_f32(onlySecond, secondPosXY.val[1],
					       vbsl_f32(bothValid, vmla_f32(vmls_f32(firstPosXY.val[1], firstPosXY.val[1], blendFactor), secondPosXY.val[1], blendFactor), firstPosXY.val[1]));
		float32x2_t outPosZ = vbsl_f32(onlySecond, secondPosZW.val[0],
					       vbsl_f32(bothValid, vmla_f32(vmls_f32(firstPosZW.val[0], firstPosZW.val[0], blendFactor), secondPosZW.val[0], blendFactor), firstPosZW.val[0]));
		float32x2_t outScaleX = vbsl_f32(onlySecond, secondScaleXY.val[0],
						 vbsl_f32(bothValid, vmla_f32(vmls_f32(firstScaleXY.val[0], firstScaleXY.val[0], blendFactor), secondScaleXY.val[0], blendFactor), firstScaleXY.val[0]));
		float32x2_t outScaleY = vbsl_f32(onlySecond, secondScaleXY.val[1],
						 vbsl_f32(bothValid, vmla_f32(vmls_f32(firstScaleXY.val[1], firstScaleXY.val[1], blendFactor), secondScaleXY.val[1], blendFactor), firstScaleXY.val[1]));
		float32x2_t outScaleZ = vbsl_f32(onlySecond, secondScaleZW.val[0],
						 vbsl_f32(bothValid, vmla_f32(vmls_f32(firstScaleZW.val[0], firstScaleZW.val[0], blendFactor), secondScaleZW.val[0], blendFactor), firstScaleZW.val[0]));

		float32x2x2_t packedPosXY = vtrn_f32(outPosX, outPosY);
		float32x2x2_t packedPosZW = vtrn_f32(outPosZ, vdup_n_f32(1.0f));
		float32x2x2_t packedScaleXY = vtrn_f32(outScaleX, outScaleY);
		float32x2x2_t packedScaleZW = vtrn_f32(outScaleZ, vdup_n_f32(1.0f));

		dst[2] = packedPosXY.val[0];
		dst[3] = packedPosZW.val[0];
		dst[4] = packedScaleXY.val[0];
		dst[5] = packedScaleZW.val[0];
		dst[8] = packedPosXY.val[1];
		dst[9] = packedPosZW.val[1];
		dst[10] = packedScaleXY.val[1];
		dst[11] = packedScaleZW.val[1];

		float32x2_t resRotX, resRotY, resRotZ, resRotW;
		wpSlerpQuatPair(firstRotXY.val[0], firstRotXY.val[1], firstRotZW.val[0], firstRotZW.val[1],
				secondRotXY.val[0], secondRotXY.val[1], secondRotZW.val[0], secondRotZW.val[1],
				blendFactor, bothValid, onlySecond, &resRotX, &resRotY, &resRotZ, &resRotW);

		float32x2x2_t packedRotXY = vtrn_f32(resRotX, resRotY);
		float32x2x2_t packedRotZW = vtrn_f32(resRotZ, resRotW);
		dst[0] = packedRotXY.val[0];
		dst[1] = packedRotZW.val[0];
		dst[6] = packedRotXY.val[1];
		dst[7] = packedRotZW.val[1];
		dst += 12;
	}
}

void wpCharaBlendJointsMasked(unsigned int dstAddr, unsigned int dstFlagsAddr,
			      unsigned int firstAddr, unsigned int firstFlagsAddr,
			      unsigned int secondAddr, unsigned int secondFlagsAddr,
			      int mode, unsigned int count, float rate)
{
	unsigned int pairs = (count + 1u) >> 1;
	float32x2_t *dst = (float32x2_t *)(uintptr_t)dstAddr;
	uint8_t *dstFlags = (uint8_t *)(uintptr_t)dstFlagsAddr;
	const float32x2_t *first = (const float32x2_t *)(uintptr_t)firstAddr;
	const uint8_t *firstFlags = (const uint8_t *)(uintptr_t)firstFlagsAddr;
	const float32x2_t *second = (const float32x2_t *)(uintptr_t)secondAddr;
	const uint8_t *secondFlags = (const uint8_t *)(uintptr_t)secondFlagsAddr;
	const float32x2_t scaledRate = vdup_n_f32(rate * (1.0f / 255.0f));
	const uint32x2_t byteMaxU = vdup_n_u32(255u);
	uint32_t defFirst = 0u;
	uint32_t defSecond = 0u;
	uint32_t isSub = (mode == 17) ? 0xFFFFFFFFu : 0u;
	uint32_t isAdd = (mode == 16) ? 0xFFFFFFFFu : 0u;
	uint32_t isOverride = isSub | isAdd;
	float32x2_t signScale = vdup_n_f32((mode == 17) ? -1.0f : 1.0f);
	unsigned int idx;

	if (pairs == 0u)
		return;
	if (firstFlags == NULL) {
		firstFlags = dstFlags;
		defFirst = 255u;
	}
	if (secondFlags == NULL) {
		secondFlags = dstFlags;
		defSecond = 255u;
	}

	uint32x2_t maskFirst = vdup_n_u32(defFirst);
	uint32x2_t maskSecond = vdup_n_u32(defSecond);
	uint32x2_t subMask = vdup_n_u32(isSub);
	uint32x2_t overMask = vdup_n_u32(isOverride);

	for (idx = 0u; idx < pairs; idx++) {
		uint32x2_t rawFirst = wpLoadPairU8(firstFlags);
		uint32x2_t rawSecond = wpLoadPairU8(secondFlags);
		firstFlags += 2;
		secondFlags += 2;

		uint32x2_t firstWeightU = vorr_u32(maskFirst, vbic_u32(rawFirst, maskFirst));
		uint32x2_t secondWeightU = vorr_u32(maskSecond, vbic_u32(rawSecond, maskSecond));
		uint32x2_t hasFirst = vtst_u32(firstWeightU, firstWeightU);
		uint32x2_t hasSecond = vtst_u32(secondWeightU, secondWeightU);
		uint32x2_t bothValid = vand_u32(hasFirst, hasSecond);
		uint32x2_t onlyFirst = vbic_u32(vbic_u32(hasFirst, subMask), bothValid);
		uint32x2_t onlySecond = vbic_u32(vbic_u32(vand_u32(hasSecond, overMask), subMask), bothValid);

		float32x2_t blendFactor = vbsl_f32(overMask, vdup_n_f32(1.0f),
						   vmul_f32(vcvt_f32_u32(secondWeightU), scaledRate));

		uint32x2_t outAlphaU = vmin_u32(vadd_u32(firstWeightU, secondWeightU), byteMaxU);
		outAlphaU = vbsl_u32(onlySecond, secondWeightU, vbsl_u32(onlyFirst, firstWeightU, vand_u32(bothValid, outAlphaU)));
		wpStorePairU8(dstFlags, outAlphaU);
		dstFlags += 2;

		float32x2x2_t firstRotXY = vtrn_f32(first[0], first[6]);
		float32x2x2_t firstRotZW = vtrn_f32(first[1], first[7]);
		float32x2x2_t firstPosXY = vtrn_f32(first[2], first[8]);
		float32x2x2_t firstPosZW = vtrn_f32(first[3], first[9]);
		float32x2x2_t firstScaleXY = vtrn_f32(first[4], first[10]);
		float32x2x2_t firstScaleZW = vtrn_f32(first[5], first[11]);
		first += 12;

		float32x2x2_t secondRotXY = vtrn_f32(second[0], second[6]);
		float32x2x2_t secondRotZW = vtrn_f32(second[1], second[7]);
		float32x2x2_t secondPosXY = vtrn_f32(second[2], second[8]);
		float32x2x2_t secondPosZW = vtrn_f32(second[3], second[9]);
		float32x2x2_t secondScaleXY = vtrn_f32(second[4], second[10]);
		float32x2x2_t secondScaleZW = vtrn_f32(second[5], second[11]);
		second += 12;

		float32x2_t outPosX = vbsl_f32(onlySecond, secondPosXY.val[0],
					       vbsl_f32(bothValid, vmla_f32(vmls_f32(firstPosXY.val[0], firstPosXY.val[0], blendFactor), vmla_f32(firstPosXY.val[0], secondPosXY.val[0], signScale), blendFactor), firstPosXY.val[0]));
		float32x2_t outPosY = vbsl_f32(onlySecond, secondPosXY.val[1],
					       vbsl_f32(bothValid, vmla_f32(vmls_f32(firstPosXY.val[1], firstPosXY.val[1], blendFactor), vmla_f32(firstPosXY.val[1], secondPosXY.val[1], signScale), blendFactor), firstPosXY.val[1]));
		float32x2_t outPosZ = vbsl_f32(onlySecond, secondPosZW.val[0],
					       vbsl_f32(bothValid, vmla_f32(vmls_f32(firstPosZW.val[0], firstPosZW.val[0], blendFactor), vmla_f32(firstPosZW.val[0], secondPosZW.val[0], signScale), blendFactor), firstPosZW.val[0]));

		float32x2_t modScaleX = vbsl_f32(subMask, wpNeonRecip(secondScaleXY.val[0]), secondScaleXY.val[0]);
		float32x2_t modScaleY = vbsl_f32(subMask, wpNeonRecip(secondScaleXY.val[1]), secondScaleXY.val[1]);
		float32x2_t modScaleZ = vbsl_f32(subMask, wpNeonRecip(secondScaleZW.val[0]), secondScaleZW.val[0]);

		float32x2_t outScaleX = vbsl_f32(onlySecond, secondScaleXY.val[0],
						 vbsl_f32(bothValid, vmla_f32(vmls_f32(firstScaleXY.val[0], firstScaleXY.val[0], blendFactor), vmul_f32(firstScaleXY.val[0], modScaleX), blendFactor), firstScaleXY.val[0]));
		float32x2_t outScaleY = vbsl_f32(onlySecond, secondScaleXY.val[1],
						 vbsl_f32(bothValid, vmla_f32(vmls_f32(firstScaleXY.val[1], firstScaleXY.val[1], blendFactor), vmul_f32(firstScaleXY.val[1], modScaleY), blendFactor), firstScaleXY.val[1]));
		float32x2_t outScaleZ = vbsl_f32(onlySecond, secondScaleZW.val[0],
						 vbsl_f32(bothValid, vmla_f32(vmls_f32(firstScaleZW.val[0], firstScaleZW.val[0], blendFactor), vmul_f32(firstScaleZW.val[0], modScaleZ), blendFactor), firstScaleZW.val[0]));

		float32x2x2_t packedPosXY = vtrn_f32(outPosX, outPosY);
		float32x2x2_t packedPosZW = vtrn_f32(outPosZ, vdup_n_f32(1.0f));
		float32x2x2_t packedScaleXY = vtrn_f32(outScaleX, outScaleY);
		float32x2x2_t packedScaleZW = vtrn_f32(outScaleZ, vdup_n_f32(1.0f));

		dst[2] = packedPosXY.val[0];
		dst[3] = packedPosZW.val[0];
		dst[4] = packedScaleXY.val[0];
		dst[5] = packedScaleZW.val[0];
		dst[8] = packedPosXY.val[1];
		dst[9] = packedPosZW.val[1];
		dst[10] = packedScaleXY.val[1];
		dst[11] = packedScaleZW.val[1];

		float32x2_t invX = vmul_f32(secondRotXY.val[0], signScale);
		float32x2_t invY = vmul_f32(secondRotXY.val[1], signScale);
		float32x2_t invZ = vmul_f32(secondRotZW.val[0], signScale);

		float32x2_t lhsX = vbsl_f32(subMask, firstRotXY.val[0], invX);
		float32x2_t lhsY = vbsl_f32(subMask, firstRotXY.val[1], invY);
		float32x2_t lhsZ = vbsl_f32(subMask, firstRotZW.val[0], invZ);
		float32x2_t lhsW = vbsl_f32(subMask, firstRotZW.val[1], secondRotZW.val[1]);

		float32x2_t rhsX = vbsl_f32(subMask, invX, firstRotXY.val[0]);
		float32x2_t rhsY = vbsl_f32(subMask, invY, firstRotXY.val[1]);
		float32x2_t rhsZ = vbsl_f32(subMask, invZ, firstRotZW.val[0]);
		float32x2_t rhsW = vbsl_f32(subMask, secondRotZW.val[1], firstRotZW.val[1]);

		float32x2_t prodX = vmls_f32(vmla_f32(vmla_f32(vmul_f32(lhsX, rhsW), lhsW, rhsX), lhsZ, rhsY), lhsY, rhsZ);
		float32x2_t prodY = vmla_f32(vmla_f32(vmls_f32(vmul_f32(lhsY, rhsW), lhsZ, rhsX), lhsW, rhsY), lhsX, rhsZ);
		float32x2_t prodZ = vmla_f32(vmls_f32(vmla_f32(vmul_f32(lhsZ, rhsW), lhsY, rhsX), lhsX, rhsY), lhsW, rhsZ);
		float32x2_t prodW = vmls_f32(vmls_f32(vmls_f32(vmul_f32(lhsW, rhsW), lhsX, rhsX), lhsY, rhsY), lhsZ, rhsZ);

		float32x2_t resRotX, resRotY, resRotZ, resRotW;
		wpSlerpQuatPair(firstRotXY.val[0], firstRotXY.val[1], firstRotZW.val[0], firstRotZW.val[1],
				prodX, prodY, prodZ, prodW, blendFactor, bothValid, onlySecond,
				&resRotX, &resRotY, &resRotZ, &resRotW);

		float32x2x2_t packedRotXY = vtrn_f32(resRotX, resRotY);
		float32x2x2_t packedRotZW = vtrn_f32(resRotZ, resRotW);
		dst[0] = packedRotXY.val[0];
		dst[1] = packedRotZW.val[0];
		dst[6] = packedRotXY.val[1];
		dst[7] = packedRotZW.val[1];
		dst += 12;
	}
}

void wpCharaBlendFields(unsigned int dstAddr, unsigned int dstFlagsAddr,
			unsigned int firstAddr, unsigned int firstFlagsAddr,
			unsigned int secondAddr, unsigned int secondFlagsAddr,
			const void *clampFlagsPtr, unsigned int count, float rate)
{
	unsigned int pairs = (count + 1u) >> 1;
	float32x2_t *dst = (float32x2_t *)(uintptr_t)dstAddr;
	uint8_t *dstFlags = (uint8_t *)(uintptr_t)dstFlagsAddr;
	const float32x2_t *first = (const float32x2_t *)(uintptr_t)firstAddr;
	const uint8_t *firstFlags = (const uint8_t *)(uintptr_t)firstFlagsAddr;
	const float32x2_t *second = (const float32x2_t *)(uintptr_t)secondAddr;
	const uint8_t *secondFlags = (const uint8_t *)(uintptr_t)secondFlagsAddr;
	const uint8_t *clampFlags = (const uint8_t *)clampFlagsPtr;
	const float32x2_t invByteMax = vdup_n_f32(1.0f / 255.0f);
	const float32x2_t byteMaxF = vdup_n_f32(255.0f);
	const uint32x2_t byteMaxU = vdup_n_u32(255u);
	const uint32x2_t zeroU = vdup_n_u32(0u);
	const float32x2_t rateVec = vdup_n_f32(rate);
	uint32_t defClamp = 255u;
	uint32_t defFirst = 0u;
	uint32_t defSecond = 0u;
	unsigned int idx;

	if (pairs == 0u)
		return;
	if (clampFlags == NULL) {
		clampFlags = dstFlags;
		defClamp = 0u;
	}
	if (firstFlags == NULL) {
		firstFlags = dstFlags;
		defFirst = 255u;
	}
	if (secondFlags == NULL) {
		secondFlags = dstFlags;
		defSecond = 255u;
	}

	uint32x2_t maskClamp = vdup_n_u32(defClamp);
	uint32x2_t maskFirst = vdup_n_u32(defFirst);
	uint32x2_t maskSecond = vdup_n_u32(defSecond);

	for (idx = 0u; idx < pairs; idx++) {
		uint32x2_t rawFirst = wpLoadPairU8(firstFlags);
		uint32x2_t rawSecond = wpLoadPairU8(secondFlags);
		uint32x2_t rawClamp = wpLoadPairU8(clampFlags);
		firstFlags += 2;
		secondFlags += 2;
		clampFlags += 2;

		uint32x2_t firstWeightU = vorr_u32(maskFirst, vbic_u32(rawFirst, maskFirst));
		uint32x2_t secondWeightU = vorr_u32(maskSecond, vbic_u32(rawSecond, maskSecond));
		uint32x2_t clampBits = vand_u32(rawClamp, maskClamp);

		float32x2_t firstWeightF = vmul_f32(vcvt_f32_u32(firstWeightU), invByteMax);
		float32x2_t secondWeightF = vmul_f32(vcvt_f32_u32(secondWeightU), invByteMax);
		float32x2_t maxWeight = vmax_f32(firstWeightF, secondWeightF);
		float32x2_t invMax = wpNeonRecip(maxWeight);
		float32x2_t weightNum = vbsl_f32(vcgt_f32(secondWeightF, firstWeightF),
						 vsub_f32(vmla_f32(secondWeightF, firstWeightF, rateVec), firstWeightF),
						 vmul_f32(secondWeightF, rateVec));
		float32x2_t blendFactor = vmul_f32(weightNum, invMax);

		uint32x2_t doClamp = vtst_u32(clampBits, vdup_n_u32(1u));
		uint32x2_t hasFirst = vtst_u32(firstWeightU, firstWeightU);
		uint32x2_t hasSecond = vtst_u32(secondWeightU, secondWeightU);
		uint32x2_t bothValid = vand_u32(hasFirst, hasSecond);
		uint32x2_t onlyFirst = vbic_u32(hasFirst, bothValid);
		uint32x2_t onlySecond = vbic_u32(hasSecond, bothValid);

		float32x2_t valFirst = *first++;
		float32x2_t valSecond = *second++;
		float32x2_t blendVal = vmla_f32(vmls_f32(valFirst, valFirst, blendFactor), valSecond, blendFactor);
		float32x2_t blendAlpha = vmla_f32(vmls_f32(firstWeightF, firstWeightF, blendFactor), secondWeightF, blendFactor);
		uint32x2_t outAlphaU = vmax_u32(vmin_u32(vcvt_u32_f32(vmul_f32(blendAlpha, byteMaxF)), byteMaxU), zeroU);

		blendVal = vbsl_f32(onlySecond, valSecond,
				    vbsl_f32(onlyFirst, valFirst,
					     vreinterpret_f32_u32(vand_u32(bothValid, vreinterpret_u32_f32(blendVal)))));
		outAlphaU = vbsl_u32(onlySecond, secondWeightU,
				     vbsl_u32(onlyFirst, firstWeightU, vand_u32(bothValid, outAlphaU)));

		float32x2_t clamped = vmax_f32(vmin_f32(blendVal, vdup_n_f32(1.0f)), vdup_n_f32(0.0f));
		*dst++ = vbsl_f32(doClamp, clamped, blendVal);
		wpStorePairU8(dstFlags, outAlphaU);
		dstFlags += 2;
	}
}

void wpCharaBlendFieldsMasked(unsigned int dstAddr, unsigned int dstFlagsAddr,
			      unsigned int firstAddr, unsigned int firstFlagsAddr,
			      unsigned int secondAddr, unsigned int secondFlagsAddr,
			      const void *clampFlagsPtr, int mode, unsigned int count, float rate)
{
	unsigned int pairs = (count + 1u) >> 1;
	float32x2_t *dst = (float32x2_t *)(uintptr_t)dstAddr;
	uint8_t *dstFlags = (uint8_t *)(uintptr_t)dstFlagsAddr;
	const float32x2_t *first = (const float32x2_t *)(uintptr_t)firstAddr;
	const uint8_t *firstFlags = (const uint8_t *)(uintptr_t)firstFlagsAddr;
	const float32x2_t *second = (const float32x2_t *)(uintptr_t)secondAddr;
	const uint8_t *secondFlags = (const uint8_t *)(uintptr_t)secondFlagsAddr;
	const uint8_t *clampFlags = (const uint8_t *)clampFlagsPtr;
	const float32x2_t scaledRate = vdup_n_f32(rate * (1.0f / 255.0f));
	const uint32x2_t byteMaxU = vdup_n_u32(255u);
	uint32_t defClamp = 255u;
	uint32_t defFirst = 0u;
	uint32_t defSecond = 0u;
	uint32_t isSub = (mode == 17) ? 0xFFFFFFFFu : 0u;
	uint32_t isAdd = (mode == 16) ? 0xFFFFFFFFu : 0u;
	uint32_t isOverride = isSub | isAdd;
	unsigned int idx;

	if (pairs == 0u)
		return;
	if (clampFlags == NULL) {
		clampFlags = dstFlags;
		defClamp = 0u;
	}
	if (firstFlags == NULL) {
		firstFlags = dstFlags;
		defFirst = 255u;
	}
	if (secondFlags == NULL) {
		secondFlags = dstFlags;
		defSecond = 255u;
	}

	uint32x2_t maskClamp = vdup_n_u32(defClamp);
	uint32x2_t maskFirst = vdup_n_u32(defFirst);
	uint32x2_t maskSecond = vdup_n_u32(defSecond);
	uint32x2_t subMask = vdup_n_u32(isSub);
	uint32x2_t overMask = vdup_n_u32(isOverride);

	for (idx = 0u; idx < pairs; idx++) {
		uint32x2_t rawFirst = wpLoadPairU8(firstFlags);
		uint32x2_t rawSecond = wpLoadPairU8(secondFlags);
		uint32x2_t rawClamp = wpLoadPairU8(clampFlags);
		firstFlags += 2;
		secondFlags += 2;
		clampFlags += 2;

		uint32x2_t firstWeightU = vorr_u32(maskFirst, vbic_u32(rawFirst, maskFirst));
		uint32x2_t secondWeightU = vorr_u32(maskSecond, vbic_u32(rawSecond, maskSecond));
		uint32x2_t clampBits = vand_u32(rawClamp, maskClamp);

		float32x2_t signedWeight = vreinterpret_f32_u32(
			veor_u32(vshl_n_u32(subMask, 31),
				 vreinterpret_u32_f32(vbsl_f32(overMask, vdup_n_f32(1.0f),
							       vmul_f32(vcvt_f32_u32(secondWeightU), scaledRate)))));

		uint32x2_t doClamp = vtst_u32(clampBits, vdup_n_u32(1u));
		uint32x2_t doMinMax = vtst_u32(clampBits, vdup_n_u32(2u));
		uint32x2_t hasFirst = vtst_u32(firstWeightU, firstWeightU);
		uint32x2_t hasSecond = vtst_u32(secondWeightU, secondWeightU);
		uint32x2_t bothValid = vand_u32(hasFirst, hasSecond);
		uint32x2_t onlyFirst = vbic_u32(vbic_u32(hasFirst, subMask), bothValid);
		uint32x2_t onlySecond = vbic_u32(vbic_u32(vand_u32(hasSecond, overMask), subMask), bothValid);

		float32x2_t valFirst = *first++;
		float32x2_t valSecond = *second++;
		uint32x2_t pickSecond = vorr_u32(vand_u32(subMask, vcgt_f32(valSecond, valFirst)),
						 vand_u32(vmvn_u32(subMask), vcgt_f32(valFirst, valSecond)));
		uint32x2_t selFirst = vorr_u32(onlyFirst, vand_u32(vand_u32(bothValid, doMinMax), pickSecond));
		uint32x2_t selSecond = vorr_u32(onlySecond, vand_u32(vand_u32(bothValid, doMinMax), vmvn_u32(pickSecond)));

		float32x2_t blendVal = vmla_f32(valFirst, valSecond, signedWeight);
		blendVal = vbsl_f32(selSecond, valSecond,
				    vbsl_f32(selFirst, valFirst,
					     vreinterpret_f32_u32(vand_u32(bothValid, vreinterpret_u32_f32(blendVal)))));

		uint32x2_t outAlphaU = vmin_u32(vadd_u32(firstWeightU, secondWeightU), byteMaxU);
		outAlphaU = vbsl_u32(onlySecond, secondWeightU,
				     vbsl_u32(onlyFirst, firstWeightU, vand_u32(bothValid, outAlphaU)));

		float32x2_t clamped = vmin_f32(vmax_f32(blendVal, vdup_n_f32(0.0f)), vdup_n_f32(1.0f));
		*dst++ = vbsl_f32(doClamp, clamped, blendVal);
		wpStorePairU8(dstFlags, outAlphaU);
		dstFlags += 2;
	}
}
