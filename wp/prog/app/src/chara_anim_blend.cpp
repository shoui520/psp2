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

void wpCharaEvalSkinMatrices(void *outBuffer, unsigned int localPoseAddr,
			     float *rootTransform, unsigned short *parentTable,
			     int jointCount)
{
	unsigned int pairs = ((unsigned int)jointCount + 1u) >> 1;
	uint8_t *outBytes = (uint8_t *)outBuffer;
	const uint8_t *localBytes = (const uint8_t *)(uintptr_t)localPoseAddr;
	const float32x2_t *rootVecs = (const float32x2_t *)rootTransform;
	float32x4_t rootMat[4];
	unsigned int idx;

	if (pairs == 0u)
		return;

	{
		float32x4_t rootRot = vld1q_f32(rootTransform);
		float32x4_t rootPos = vld1q_f32(rootTransform + 4);
		float32x4_t rootScale2 = vld1q_f32(rootTransform + 8);
		rootScale2 = vaddq_f32(rootScale2, rootScale2);

		float32x4_t rotYZWX = vextq_f32(rootRot, rootRot, 1);
		float32x4_t rotTemp = rootRot;
		rotTemp = vcombine_f32(vget_low_f32(rootRot), vrev64_f32(vget_high_f32(rootRot)));
		rotYZWX = vcombine_f32(vget_low_f32(rotYZWX), vrev64_f32(vget_high_f32(rotYZWX)));
		float32x4_t rotWZYX = vextq_f32(rotTemp, rotTemp, 3);
		float32x4_t half = vdupq_n_f32(0.5f);

		float32x4_t colOffA = vmlsq_lane_f32(vmulq_f32(rotYZWX, rootRot), rotWZYX, vget_high_f32(rootRot), 1);
		float32x4_t colOffB = vmlaq_f32(vmulq_lane_f32(rotYZWX, vget_high_f32(rootRot), 1), rotWZYX, rootRot);
		float32x4_t colDiag = vmlsq_f32(vmlsq_f32(half, rotYZWX, rotYZWX), rotWZYX, rotWZYX);

		float32x4_t basisX = vcombine_f32(
			vbsl_f32(vreinterpret_u32_u64(vdup_n_u64(0xFFFFFFFFULL)), vget_low_f32(colDiag), vget_low_f32(colOffB)),
			vdup_n_f32(0.0f));
		basisX = vsetq_lane_f32(vgetq_lane_f32(colOffA, 2), basisX, 2);

		float32x4_t basisY = vcombine_f32(
			vbsl_f32(vreinterpret_u32_u64(vdup_n_u64(0xFFFFFFFFULL)), vget_low_f32(colOffA), vget_low_f32(colDiag)),
			vdup_n_f32(0.0f));
		basisY = vsetq_lane_f32(vgetq_lane_f32(colOffB, 2), basisY, 2);

		float32x4_t basisZ = vcombine_f32(
			vbsl_f32(vreinterpret_u32_u64(vdup_n_u64(0xFFFFFFFFULL)), vget_low_f32(colOffB), vget_low_f32(colOffA)),
			vdup_n_f32(0.0f));
		basisZ = vsetq_lane_f32(vgetq_lane_f32(colDiag, 2), basisZ, 2);

		rootMat[0] = vmulq_lane_f32(basisX, vget_low_f32(rootScale2), 0);
		rootMat[1] = vmulq_lane_f32(basisY, vget_low_f32(rootScale2), 1);
		rootMat[2] = vmulq_lane_f32(basisZ, vget_high_f32(rootScale2), 0);
		rootMat[3] = rootPos;
	}

	for (idx = 0u; idx < pairs; idx++) {
		unsigned int jointFirst = parentTable[0];
		unsigned int parentRawFirst = parentTable[1];
		unsigned int jointSecond = parentTable[2];
		unsigned int parentRawSecond = parentTable[3];
		parentTable += 4;

		float32x2_t *outFirst = (float32x2_t *)(outBytes + (jointFirst << 6));
		float32x2_t *outSecond = (float32x2_t *)(outBytes + (jointSecond << 6));
		const float32x2_t *locFirst = (const float32x2_t *)(localBytes + jointFirst * 48u);
		const float32x2_t *locSecond = (const float32x2_t *)(localBytes + jointSecond * 48u);

		uint32x2_t inheritScale = { parentRawFirst >> 15, parentRawSecond >> 15 };
		uint32x2_t scaleMask = vtst_u32(inheritScale, inheritScale);
		unsigned int parentIdxFirst = parentRawFirst & 0x7FFFu;
		unsigned int parentIdxSecond = parentRawSecond & 0x7FFFu;

		const float32x2_t *parentMatFirst = (parentIdxFirst < 0x4000u)
			? (const float32x2_t *)(outBytes + (parentIdxFirst << 6))
			: (const float32x2_t *)rootMat;
		const float32x2_t *parentLocFirst = (parentIdxFirst < 0x4000u)
			? (const float32x2_t *)(localBytes + parentIdxFirst * 48u)
			: rootVecs;

		const float32x2_t *parentMatSecond = (parentIdxSecond < 0x4000u)
			? (const float32x2_t *)(outBytes + (parentIdxSecond << 6))
			: (const float32x2_t *)rootMat;
		const float32x2_t *parentLocSecond = (parentIdxSecond < 0x4000u)
			? (const float32x2_t *)(localBytes + parentIdxSecond * 48u)
			: rootVecs;

		float32x2x2_t localRotXY = vtrn_f32(locFirst[0], locSecond[0]);
		float32x2x2_t localRotZW = vtrn_f32(locFirst[1], locSecond[1]);
		float32x2x2_t localPosXY = vtrn_f32(locFirst[2], locSecond[2]);
		float32x2x2_t localPosZW = vtrn_f32(locFirst[3], locSecond[3]);
		float32x2x2_t localScaleXY = vtrn_f32(locFirst[4], locSecond[4]);
		float32x2x2_t localScaleZW = vtrn_f32(locFirst[5], locSecond[5]);

		float32x2_t scale2X = vadd_f32(localScaleXY.val[0], localScaleXY.val[0]);
		float32x2_t scale2Y = vadd_f32(localScaleXY.val[1], localScaleXY.val[1]);
		float32x2_t scale2Z = vadd_f32(localScaleZW.val[0], localScaleZW.val[0]);

		float32x2x2_t parScaleXY = vtrn_f32(parentLocFirst[4], parentLocSecond[4]);
		float32x2x2_t parScaleZW = vtrn_f32(parentLocFirst[5], parentLocSecond[5]);
		float32x2_t invScaleX = vbsl_f32(scaleMask, wpNeonRecip(parScaleXY.val[0]), vdup_n_f32(1.0f));
		float32x2_t invScaleY = vbsl_f32(scaleMask, wpNeonRecip(parScaleXY.val[1]), vdup_n_f32(1.0f));
		float32x2_t invScaleZ = vbsl_f32(scaleMask, wpNeonRecip(parScaleZW.val[0]), vdup_n_f32(1.0f));

		float32x2x2_t parCol0XY = vtrn_f32(parentMatFirst[0], parentMatSecond[0]);
		float32x2x2_t parCol0ZW = vtrn_f32(parentMatFirst[1], parentMatSecond[1]);
		float32x2x2_t parCol1XY = vtrn_f32(parentMatFirst[2], parentMatSecond[2]);
		float32x2x2_t parCol1ZW = vtrn_f32(parentMatFirst[3], parentMatSecond[3]);
		float32x2x2_t parCol2XY = vtrn_f32(parentMatFirst[4], parentMatSecond[4]);
		float32x2x2_t parCol2ZW = vtrn_f32(parentMatFirst[5], parentMatSecond[5]);
		float32x2x2_t parPosXY = vtrn_f32(parentMatFirst[6], parentMatSecond[6]);
		float32x2x2_t parPosZW = vtrn_f32(parentMatFirst[7], parentMatSecond[7]);

		float32x2_t worldPosX = vmla_f32(vmla_f32(vmla_f32(parPosXY.val[0], parCol0XY.val[0], localPosXY.val[0]),
							  parCol1XY.val[0], localPosXY.val[1]),
						 parCol2XY.val[0], localPosZW.val[0]);
		float32x2_t worldPosY = vmla_f32(vmla_f32(vmla_f32(parPosXY.val[1], parCol0XY.val[1], localPosXY.val[0]),
							  parCol1XY.val[1], localPosXY.val[1]),
						 parCol2XY.val[1], localPosZW.val[0]);
		float32x2_t worldPosZ = vmla_f32(vmla_f32(vmla_f32(parPosZW.val[0], parCol0ZW.val[0], localPosXY.val[0]),
							  parCol1ZW.val[0], localPosXY.val[1]),
						 parCol2ZW.val[0], localPosZW.val[0]);

		float32x2_t scaledC0X = vmul_f32(parCol0XY.val[0], invScaleX);
		float32x2_t scaledC0Y = vmul_f32(parCol0XY.val[1], invScaleX);
		float32x2_t scaledC0Z = vmul_f32(parCol0ZW.val[0], invScaleX);
		float32x2_t scaledC1X = vmul_f32(parCol1XY.val[0], invScaleY);
		float32x2_t scaledC1Y = vmul_f32(parCol1XY.val[1], invScaleY);
		float32x2_t scaledC1Z = vmul_f32(parCol1ZW.val[0], invScaleY);
		float32x2_t scaledC2X = vmul_f32(parCol2XY.val[0], invScaleZ);
		float32x2_t scaledC2Y = vmul_f32(parCol2XY.val[1], invScaleZ);
		float32x2_t scaledC2Z = vmul_f32(parCol2ZW.val[0], invScaleZ);

		float32x2_t rx = localRotXY.val[0];
		float32x2_t ry = localRotXY.val[1];
		float32x2_t rz = localRotZW.val[0];
		float32x2_t rw = localRotZW.val[1];
		float32x2_t halfVec = vdup_n_f32(0.5f);

		float32x2_t locCol0X = vmul_f32(vmls_f32(vmls_f32(halfVec, ry, ry), rz, rz), scale2X);
		float32x2_t locCol0Y = vmul_f32(vmla_f32(vmul_f32(rx, ry), rz, rw), scale2X);
		float32x2_t locCol0Z = vmul_f32(vmls_f32(vmul_f32(rx, rz), ry, rw), scale2X);
		float32x2_t locCol1X = vmul_f32(vmls_f32(vmul_f32(rx, ry), rz, rw), scale2Y);
		float32x2_t locCol1Y = vmul_f32(vmls_f32(vmls_f32(halfVec, rx, rx), rz, rz), scale2Y);
		float32x2_t locCol1Z = vmul_f32(vmla_f32(vmul_f32(ry, rz), rx, rw), scale2Y);
		float32x2_t locCol2X = vmul_f32(vmla_f32(vmul_f32(rx, rz), ry, rw), scale2Z);
		float32x2_t locCol2Y = vmul_f32(vmls_f32(vmul_f32(ry, rz), rx, rw), scale2Z);
		float32x2_t locCol2Z = vmul_f32(vmls_f32(vmls_f32(halfVec, rx, rx), ry, ry), scale2Z);

		float32x2_t out0X = vmla_f32(vmla_f32(vmul_f32(locCol0X, scaledC0X), locCol0Y, scaledC1X), locCol0Z, scaledC2X);
		float32x2_t out0Y = vmla_f32(vmla_f32(vmul_f32(locCol0X, scaledC0Y), locCol0Y, scaledC1Y), locCol0Z, scaledC2Y);
		float32x2_t out0Z = vmla_f32(vmla_f32(vmul_f32(locCol0X, scaledC0Z), locCol0Y, scaledC1Z), locCol0Z, scaledC2Z);
		float32x2_t out1X = vmla_f32(vmla_f32(vmul_f32(locCol1X, scaledC0X), locCol1Y, scaledC1X), locCol1Z, scaledC2X);
		float32x2_t out1Y = vmla_f32(vmla_f32(vmul_f32(locCol1X, scaledC0Y), locCol1Y, scaledC1Y), locCol1Z, scaledC2Y);
		float32x2_t out1Z = vmla_f32(vmla_f32(vmul_f32(locCol1X, scaledC0Z), locCol1Y, scaledC1Z), locCol1Z, scaledC2Z);
		float32x2_t out2X = vmla_f32(vmla_f32(vmul_f32(locCol2X, scaledC0X), locCol2Y, scaledC1X), locCol2Z, scaledC2X);
		float32x2_t out2Y = vmla_f32(vmla_f32(vmul_f32(locCol2X, scaledC0Y), locCol2Y, scaledC1Y), locCol2Z, scaledC2Y);
		float32x2_t out2Z = vmla_f32(vmla_f32(vmul_f32(locCol2X, scaledC0Z), locCol2Y, scaledC1Z), locCol2Z, scaledC2Z);

		float32x2x2_t pack0XY = vtrn_f32(out0X, out0Y);
		float32x2x2_t pack0ZW = vtrn_f32(out0Z, vdup_n_f32(0.0f));
		float32x2x2_t pack1XY = vtrn_f32(out1X, out1Y);
		float32x2x2_t pack1ZW = vtrn_f32(out1Z, vdup_n_f32(0.0f));
		float32x2x2_t pack2XY = vtrn_f32(out2X, out2Y);
		float32x2x2_t pack2ZW = vtrn_f32(out2Z, vdup_n_f32(0.0f));
		float32x2x2_t pack3XY = vtrn_f32(worldPosX, worldPosY);
		float32x2x2_t pack3ZW = vtrn_f32(worldPosZ, vdup_n_f32(1.0f));

		outFirst[0] = pack0XY.val[0];
		outFirst[1] = pack0ZW.val[0];
		outFirst[2] = pack1XY.val[0];
		outFirst[3] = pack1ZW.val[0];
		outFirst[4] = pack2XY.val[0];
		outFirst[5] = pack2ZW.val[0];
		outFirst[6] = pack3XY.val[0];
		outFirst[7] = pack3ZW.val[0];

		outSecond[0] = pack0XY.val[1];
		outSecond[1] = pack0ZW.val[1];
		outSecond[2] = pack1XY.val[1];
		outSecond[3] = pack1ZW.val[1];
		outSecond[4] = pack2XY.val[1];
		outSecond[5] = pack2ZW.val[1];
		outSecond[6] = pack3XY.val[1];
		outSecond[7] = pack3ZW.val[1];
	}
}

/* ============================================================================
 * Keyframe animation segment decoders & dispatcher (0x810be680..0x810c21ea)
 * ============================================================================ */

struct WpAnimChannelHeader {
	uint16_t m_headerWords[9];   /* +0x00..0x11 */
	uint16_t m_version;          /* +0x12 */
	uint16_t m_segmentCount;     /* +0x14 */
	uint16_t m_constRotCount;    /* +0x16 */
	uint16_t m_constTransCount;  /* +0x18 */
	uint16_t m_constScaleCount;  /* +0x1A */
	uint16_t m_constScalarCount; /* +0x1C */
	uint16_t m_animRotCount;     /* +0x1E */
	uint16_t m_animTransCount;   /* +0x20 */
	uint16_t m_animScaleCount;   /* +0x22 */
	uint16_t m_animScalarCount;  /* +0x24 */
	uint16_t m_flags;            /* +0x26 */
	uint16_t m_streamMeta[12];   /* +0x28..0x3F */
	uint32_t m_constRotOff;      /* +0x40 */
	uint32_t m_constTransOff;    /* +0x44 */
	uint32_t m_constScaleOff;    /* +0x48 */
	uint32_t m_constScalarOff;   /* +0x4C */
	uint32_t m_fmtOff;           /* +0x50 */
	uint32_t m_extraOffsets[3];  /* +0x54..0x5F */
};

static inline uint32_t wpAnimReadBits(const uint8_t *base, uint32_t bitOff, uint32_t count)
{
	uint32_t val = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t pos = bitOff + i;
		uint32_t bit = (base[pos >> 3] >> (pos & 7u)) & 1u;
		val |= (bit << i);
	}
	return val;
}

static inline uint32_t wpAnimFloatBits(float v)
{
	union { float f; uint32_t u; } conv;
	conv.f = v;
	return conv.u;
}

static inline float wpAnimBitsToFloat(uint32_t u)
{
	union { uint32_t u; float f; } conv;
	conv.u = u;
	return conv.f;
}

static inline float wpAnimUnpackScalar(const uint8_t *base, uint32_t *bitOff,
				       uint32_t signBits, uint32_t expBits, uint32_t mantBits)
{
	uint32_t rawSign = (signBits != 0) ? wpAnimReadBits(base, *bitOff, signBits) : 0u;
	*bitOff += signBits;
	uint32_t rawExp = (expBits != 0) ? wpAnimReadBits(base, *bitOff, expBits) : 0u;
	*bitOff += expBits;
	uint32_t rawMant = (mantBits != 0) ? wpAnimReadBits(base, *bitOff, mantBits) : 0u;
	*bitOff += mantBits;

	if (expBits == 0) {
		if (mantBits == 0)
			return 0.0f;
		uint32_t maxMag = (1u << mantBits) - 1u;
		int32_t signedVal = (int32_t)rawMant;
		if (rawSign != 0)
			signedVal = (int32_t)(rawMant | (0xFFFFFFFFu << mantBits));
		return (float)signedVal / (float)maxMag;
	}

	uint32_t bias = 128u - (1u << (expBits - 1u));
	uint32_t expField = (rawExp + bias) & 0xFFu;
	uint32_t mantField = rawMant << (23u - mantBits);
	return wpAnimBitsToFloat((rawSign << 31) | (expField << 23) | mantField);
}

static inline void wpAnimUnpackQuat48(const uint8_t *src, float outQuat[4])
{
	uint64_t bits = 0;
	for (int i = 0; i < 6; ++i)
		bits |= ((uint64_t)src[i]) << (i * 8);

	uint32_t largest = (uint32_t)(bits & 3u);
	uint32_t rawCompFirst = (uint32_t)((bits >> 2) & 0x7FFFu);
	uint32_t rawCompSecond = (uint32_t)((bits >> 17) & 0x7FFFu);
	uint32_t rawCompThird = (uint32_t)((bits >> 32) & 0x7FFFu);
	const float scale = wpAnimBitsToFloat(0x3835065Du); /* sqrt(2) / 32767 */
	const float offset = wpAnimBitsToFloat(0xBF3504F3u); /* -sqrt(2) / 2 */
	float compFirst = offset + (float)rawCompFirst * scale;
	float compSecond = offset + (float)rawCompSecond * scale;
	float compThird = offset + (float)rawCompThird * scale;
	float wSq = 1.0f - compFirst * compFirst - compSecond * compSecond - compThird * compThird;
	if (wSq < 0.0f)
		wSq = 0.0f;
	float32x2_t wv = wpNeonRsqrt(vdup_n_f32(wSq));
	float missing = wSq * vget_lane_f32(wv, 0);

	if (largest == 0) {
		outQuat[0] = missing; outQuat[1] = compFirst; outQuat[2] = compSecond; outQuat[3] = compThird;
	} else if (largest == 1) {
		outQuat[0] = compFirst; outQuat[1] = missing; outQuat[2] = compSecond; outQuat[3] = compThird;
	} else if (largest == 2) {
		outQuat[0] = compFirst; outQuat[1] = compSecond; outQuat[2] = missing; outQuat[3] = compThird;
	} else {
		outQuat[0] = compFirst; outQuat[1] = compSecond; outQuat[2] = compThird; outQuat[3] = missing;
	}
}

static inline void wpAnimBracketFrame(const uint8_t *maskBase, uint32_t maskBitOff,
				      uint32_t segLen, uint32_t segFrame,
				      uint32_t *outPrevCount, uint32_t *outTotalCount,
				      float *outBlend)
{
	uint32_t prevCount = 0;
	uint32_t totalCount = 0;
	int32_t prevFrame = -1;
	int32_t nextFrame = (int32_t)segLen - 1;

	for (uint32_t i = 0; i < segLen; ++i) {
		uint32_t pos = maskBitOff + i;
		uint32_t bit = (maskBase[pos >> 3] >> (pos & 7u)) & 1u;
		if (bit != 0) {
			if (i <= segFrame) {
				prevFrame = (int32_t)i;
				++prevCount;
			} else if (nextFrame == (int32_t)segLen - 1) {
				nextFrame = (int32_t)i;
			}
			++totalCount;
		}
	}

	*outPrevCount = prevCount;
	*outTotalCount = totalCount;
	if (nextFrame > prevFrame)
		*outBlend = (float)((int32_t)segFrame - prevFrame) / (float)(nextFrame - prevFrame);
	else
		*outBlend = 0.0f;
}

static inline void wpAnimWriteQuat(uint8_t *poseBase, uint16_t idx, const float q[4])
{
	float *dst = reinterpret_cast<float *>(poseBase + idx * 48u);
	dst[0] = q[0]; dst[1] = q[1]; dst[2] = q[2]; dst[3] = q[3];
}

static inline void wpAnimWriteVec3(uint8_t *poseBase, uint16_t idx, const float v[3])
{
	float *dst = reinterpret_cast<float *>(poseBase + idx * 48u);
	dst[0] = v[0]; dst[1] = v[1]; dst[2] = v[2]; dst[3] = 1.0f;
}

static inline void wpAnimWriteScalar(uint8_t *flagsBase, uint16_t idx, uint32_t val)
{
	reinterpret_cast<uint32_t *>(flagsBase)[idx] = val;
}

static inline void wpAnimLerpQuat(const float a[4], const float b[4], float t, float out[4])
{
	float32x2_t blendVec = vdup_n_f32(t);
	uint32x2_t both = vdup_n_u32(0xFFFFFFFFu);
	uint32x2_t none = vdup_n_u32(0u);
	float32x2_t ox, oy, oz, ow;
	wpSlerpQuatPair(vdup_n_f32(a[0]), vdup_n_f32(a[1]), vdup_n_f32(a[2]), vdup_n_f32(a[3]),
			vdup_n_f32(b[0]), vdup_n_f32(b[1]), vdup_n_f32(b[2]), vdup_n_f32(b[3]),
			blendVec, both, none, &ox, &oy, &oz, &ow);
	out[0] = vget_lane_f32(ox, 0);
	out[1] = vget_lane_f32(oy, 0);
	out[2] = vget_lane_f32(oz, 0);
	out[3] = vget_lane_f32(ow, 0);
}

__attribute__((noinline))
static void wpAnimDecodeConstScalars(uint32_t count, const uint32_t *src,
				     const uint16_t *indices, uint8_t *dst)
{
	for (uint32_t i = 0; i < count; ++i)
		wpAnimWriteScalar(dst, indices[i], src[i]);
}

__attribute__((noinline))
static void wpAnimDecodePackedConstScalars(uint32_t count, const uint8_t *src,
					   const uint16_t *indices, const uint32_t *fmt,
					   uint8_t *dst)
{
	if (count == 0)
		return;
	uint32_t fmtWord = *fmt;
	uint32_t signBits = (fmtWord >> 31) & 1u;
	uint32_t expBits = (fmtWord >> 27) & 0xFu;
	uint32_t mantBits = (fmtWord >> 22) & 0x1Fu;
	uint32_t bitOff = 0;
	for (uint32_t i = 0; i < count; ++i) {
		float val = wpAnimUnpackScalar(src, &bitOff, signBits, expBits, mantBits);
		wpAnimWriteScalar(dst, indices[i], wpAnimFloatBits(val));
	}
}

__attribute__((noinline))
static void wpAnimDecodeConstVec3(uint32_t count, const float *src,
				  const uint16_t *indices, uint8_t *dst)
{
	for (uint32_t i = 0; i < count; ++i)
		wpAnimWriteVec3(dst, indices[i], src + i * 3u);
}

__attribute__((noinline))
static void wpAnimDecodePackedConstVec3(uint32_t count, const uint8_t *src,
					const uint16_t *indices, const uint32_t *fmt,
					uint8_t *dst)
{
	if (count == 0)
		return;
	uint32_t fmtWord = *fmt;
	uint32_t sx = (fmtWord >> 31) & 1u, sy = (fmtWord >> 21) & 1u, sz = (fmtWord >> 11) & 1u;
	uint32_t ex = (fmtWord >> 27) & 0xFu, ey = (fmtWord >> 17) & 0xFu, ez = (fmtWord >> 7) & 0xFu;
	uint32_t mx = (fmtWord >> 22) & 0x1Fu, my = (fmtWord >> 12) & 0x1Fu, mz = (fmtWord >> 2) & 0x1Fu;
	uint32_t bitOff = 0;
	for (uint32_t i = 0; i < count; ++i) {
		float vec[3];
		vec[0] = wpAnimUnpackScalar(src, &bitOff, sx, ex, mx);
		vec[1] = wpAnimUnpackScalar(src, &bitOff, sy, ey, my);
		vec[2] = wpAnimUnpackScalar(src, &bitOff, sz, ez, mz);
		wpAnimWriteVec3(dst, indices[i], vec);
	}
}

__attribute__((noinline))
static void wpAnimDecodeConstQuat(uint32_t count, const uint8_t *src,
				  const uint16_t *indices, uint8_t *dst)
{
	for (uint32_t i = 0; i < count; ++i) {
		float quat[4];
		wpAnimUnpackQuat48(src + i * 6u, quat);
		wpAnimWriteQuat(dst, indices[i], quat);
	}
}

__attribute__((noinline))
static void wpAnimDecodePackedConstQuat(uint32_t count, const uint8_t *src,
					const uint16_t *indices, const uint32_t *fmt,
					uint8_t *dst)
{
	if (count == 0)
		return;
	uint32_t fmtWord = *fmt;
	uint32_t sx = (fmtWord >> 31) & 1u, sy = (fmtWord >> 21) & 1u, sz = (fmtWord >> 11) & 1u;
	uint32_t ex = (fmtWord >> 27) & 0xFu, ey = (fmtWord >> 17) & 0xFu, ez = (fmtWord >> 7) & 0xFu;
	uint32_t mx = (fmtWord >> 22) & 0x1Fu, my = (fmtWord >> 12) & 0x1Fu, mz = (fmtWord >> 2) & 0x1Fu;
	uint32_t largest = fmtWord & 3u;
	uint32_t bitOff = 0;
	for (uint32_t i = 0; i < count; ++i) {
		float compFirst = wpAnimUnpackScalar(src, &bitOff, sx, ex, mx);
		float compSecond = wpAnimUnpackScalar(src, &bitOff, sy, ey, my);
		float compThird = wpAnimUnpackScalar(src, &bitOff, sz, ez, mz);
		float wSq = 1.0f - compFirst * compFirst - compSecond * compSecond - compThird * compThird;
		if (wSq < 0.0f)
			wSq = 0.0f;
		float32x2_t wv = wpNeonRsqrt(vdup_n_f32(wSq));
		float missing = wSq * vget_lane_f32(wv, 0);
		float quat[4];
		if (largest == 0) {
			quat[0] = missing; quat[1] = compFirst; quat[2] = compSecond; quat[3] = compThird;
		} else if (largest == 1) {
			quat[0] = compFirst; quat[1] = missing; quat[2] = compSecond; quat[3] = compThird;
		} else if (largest == 2) {
			quat[0] = compFirst; quat[1] = compSecond; quat[2] = missing; quat[3] = compThird;
		} else {
			quat[0] = compFirst; quat[1] = compSecond; quat[2] = compThird; quat[3] = missing;
		}
		wpAnimWriteQuat(dst, indices[i], quat);
	}
}

__attribute__((noinline))
static void wpAnimDecodeAnimScalars(uint32_t count, const uint16_t *indices,
				    const uint32_t *firstKeys, const uint32_t *midKeys,
				    const uint32_t *lastKeys, const uint8_t *maskBase,
				    uint32_t maskBitOff, uint32_t segLen, uint32_t segFrame,
				    uint8_t *dst)
{
	uint32_t midOff = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t prevCount = 0, totalCount = 0;
		float blend = 0.0f;
		wpAnimBracketFrame(maskBase, maskBitOff + i * segLen, segLen, segFrame,
				   &prevCount, &totalCount, &blend);
		float valPrev = wpAnimBitsToFloat(prevCount == 0 ? firstKeys[i] : midKeys[midOff + prevCount - 1u]);
		float valNext = wpAnimBitsToFloat(prevCount >= totalCount ? lastKeys[i] : midKeys[midOff + prevCount]);
		midOff += totalCount;
		wpAnimWriteScalar(dst, indices[i], wpAnimFloatBits(valPrev + (valNext - valPrev) * blend));
	}
}

__attribute__((noinline))
static void wpAnimDecodePackedAnimScalars(uint32_t count, const uint16_t *indices,
					  const uint32_t *fmts, const uint8_t *firstKeys,
					  const uint8_t *midKeys, const uint8_t *lastKeys,
					  const uint8_t *maskBase, uint32_t maskBitOff,
					  uint32_t segLen, uint32_t segFrame, uint8_t *dst)
{
	uint32_t firstBit = 0, midBit = 0, lastBit = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t fmtWord = fmts[i];
		uint32_t signBits = (fmtWord >> 31) & 1u;
		uint32_t expBits = (fmtWord >> 27) & 0xFu;
		uint32_t mantBits = (fmtWord >> 22) & 0x1Fu;
		uint32_t stride = signBits + expBits + mantBits;
		uint32_t prevCount = 0, totalCount = 0;
		float blend = 0.0f;
		wpAnimBracketFrame(maskBase, maskBitOff + i * segLen, segLen, segFrame,
				   &prevCount, &totalCount, &blend);
		uint32_t bitPrev = (prevCount == 0) ? firstBit : (midBit + (prevCount - 1u) * stride);
		uint32_t bitNext = (prevCount >= totalCount) ? lastBit : (midBit + prevCount * stride);
		const uint8_t *srcPrev = (prevCount == 0) ? firstKeys : midKeys;
		const uint8_t *srcNext = (prevCount >= totalCount) ? lastKeys : midKeys;
		float valPrev = wpAnimUnpackScalar(srcPrev, &bitPrev, signBits, expBits, mantBits);
		float valNext = wpAnimUnpackScalar(srcNext, &bitNext, signBits, expBits, mantBits);
		firstBit += stride;
		midBit += totalCount * stride;
		lastBit += stride;
		wpAnimWriteScalar(dst, indices[i], wpAnimFloatBits(valPrev + (valNext - valPrev) * blend));
	}
}

__attribute__((noinline))
static void wpAnimDecodeAnimVec3(uint32_t count, const uint16_t *indices,
				 const float *firstKeys, const float *midKeys,
				 const float *lastKeys, const uint8_t *maskBase,
				 uint32_t maskBitOff, uint32_t segLen, uint32_t segFrame,
				 uint8_t *dst)
{
	uint32_t midOff = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t prevCount = 0, totalCount = 0;
		float blend = 0.0f;
		wpAnimBracketFrame(maskBase, maskBitOff + i * segLen, segLen, segFrame,
				   &prevCount, &totalCount, &blend);
		const float *vecPrev = (prevCount == 0) ? (firstKeys + i * 3u) : (midKeys + (midOff + prevCount - 1u) * 3u);
		const float *vecNext = (prevCount >= totalCount) ? (lastKeys + i * 3u) : (midKeys + (midOff + prevCount) * 3u);
		float outVec[3] = {
			vecPrev[0] + (vecNext[0] - vecPrev[0]) * blend,
			vecPrev[1] + (vecNext[1] - vecPrev[1]) * blend,
			vecPrev[2] + (vecNext[2] - vecPrev[2]) * blend
		};
		midOff += totalCount;
		wpAnimWriteVec3(dst, indices[i], outVec);
	}
}

__attribute__((noinline))
static void wpAnimDecodePackedAnimVec3(uint32_t count, const uint16_t *indices,
				       const uint32_t *fmts, const uint8_t *firstKeys,
				       const uint8_t *midKeys, const uint8_t *lastKeys,
				       const uint8_t *maskBase, uint32_t maskBitOff,
				       uint32_t segLen, uint32_t segFrame, uint8_t *dst)
{
	uint32_t firstBit = 0, midBit = 0, lastBit = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t fmtWord = fmts[i];
		uint32_t sx = (fmtWord >> 31) & 1u, sy = (fmtWord >> 21) & 1u, sz = (fmtWord >> 11) & 1u;
		uint32_t ex = (fmtWord >> 27) & 0xFu, ey = (fmtWord >> 17) & 0xFu, ez = (fmtWord >> 7) & 0xFu;
		uint32_t mx = (fmtWord >> 22) & 0x1Fu, my = (fmtWord >> 12) & 0x1Fu, mz = (fmtWord >> 2) & 0x1Fu;
		uint32_t stride = sx + ex + mx + sy + ey + my + sz + ez + mz;
		uint32_t prevCount = 0, totalCount = 0;
		float blend = 0.0f;
		wpAnimBracketFrame(maskBase, maskBitOff + i * segLen, segLen, segFrame,
				   &prevCount, &totalCount, &blend);
		uint32_t bitPrev = (prevCount == 0) ? firstBit : (midBit + (prevCount - 1u) * stride);
		uint32_t bitNext = (prevCount >= totalCount) ? lastBit : (midBit + prevCount * stride);
		const uint8_t *srcPrev = (prevCount == 0) ? firstKeys : midKeys;
		const uint8_t *srcNext = (prevCount >= totalCount) ? lastKeys : midKeys;
		float vecPrev[3] = {
			wpAnimUnpackScalar(srcPrev, &bitPrev, sx, ex, mx),
			wpAnimUnpackScalar(srcPrev, &bitPrev, sy, ey, my),
			wpAnimUnpackScalar(srcPrev, &bitPrev, sz, ez, mz)
		};
		float vecNext[3] = {
			wpAnimUnpackScalar(srcNext, &bitNext, sx, ex, mx),
			wpAnimUnpackScalar(srcNext, &bitNext, sy, ey, my),
			wpAnimUnpackScalar(srcNext, &bitNext, sz, ez, mz)
		};
		float outVec[3] = {
			vecPrev[0] + (vecNext[0] - vecPrev[0]) * blend,
			vecPrev[1] + (vecNext[1] - vecPrev[1]) * blend,
			vecPrev[2] + (vecNext[2] - vecPrev[2]) * blend
		};
		firstBit += stride;
		midBit += totalCount * stride;
		lastBit += stride;
		wpAnimWriteVec3(dst, indices[i], outVec);
	}
}

__attribute__((noinline))
static void wpAnimDecodeAnimQuat(uint32_t count, const uint16_t *indices,
				 const uint8_t *firstKeys, const uint8_t *midKeys,
				 const uint8_t *lastKeys, const uint8_t *maskBase,
				 uint32_t segLen, uint32_t segFrame, uint8_t *dst)
{
	uint32_t midOff = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t prevCount = 0, totalCount = 0;
		float blend = 0.0f;
		wpAnimBracketFrame(maskBase, i * segLen, segLen, segFrame,
				   &prevCount, &totalCount, &blend);
		float quatPrev[4], quatNext[4], outQuat[4];
		wpAnimUnpackQuat48(prevCount == 0 ? (firstKeys + i * 6u) : (midKeys + (midOff + prevCount - 1u) * 6u), quatPrev);
		wpAnimUnpackQuat48(prevCount >= totalCount ? (lastKeys + i * 6u) : (midKeys + (midOff + prevCount) * 6u), quatNext);
		wpAnimLerpQuat(quatPrev, quatNext, blend, outQuat);
		midOff += totalCount;
		wpAnimWriteQuat(dst, indices[i], outQuat);
	}
}

__attribute__((noinline))
static void wpAnimDecodePackedAnimQuat(uint32_t count, const uint16_t *indices,
				       const uint32_t *fmts, const uint8_t *firstKeys,
				       const uint8_t *midKeys, const uint8_t *lastKeys,
				       const uint8_t *maskBase, uint32_t segLen,
				       uint32_t segFrame, uint8_t *dst)
{
	uint32_t firstBit = 0, midBit = 0, lastBit = 0;
	for (uint32_t i = 0; i < count; ++i) {
		uint32_t fmtWord = fmts[i];
		uint32_t sx = (fmtWord >> 31) & 1u, sy = (fmtWord >> 21) & 1u, sz = (fmtWord >> 11) & 1u;
		uint32_t ex = (fmtWord >> 27) & 0xFu, ey = (fmtWord >> 17) & 0xFu, ez = (fmtWord >> 7) & 0xFu;
		uint32_t mx = (fmtWord >> 22) & 0x1Fu, my = (fmtWord >> 12) & 0x1Fu, mz = (fmtWord >> 2) & 0x1Fu;
		uint32_t largest = fmtWord & 3u;
		uint32_t stride = sx + ex + mx + sy + ey + my + sz + ez + mz;
		uint32_t prevCount = 0, totalCount = 0;
		float blend = 0.0f;
		wpAnimBracketFrame(maskBase, i * segLen, segLen, segFrame,
				   &prevCount, &totalCount, &blend);
		uint32_t bitPrev = (prevCount == 0) ? firstBit : (midBit + (prevCount - 1u) * stride);
		uint32_t bitNext = (prevCount >= totalCount) ? lastBit : (midBit + prevCount * stride);
		const uint8_t *srcPrev = (prevCount == 0) ? firstKeys : midKeys;
		const uint8_t *srcNext = (prevCount >= totalCount) ? lastKeys : midKeys;
		float prevFirst = wpAnimUnpackScalar(srcPrev, &bitPrev, sx, ex, mx);
		float prevSecond = wpAnimUnpackScalar(srcPrev, &bitPrev, sy, ey, my);
		float prevThird = wpAnimUnpackScalar(srcPrev, &bitPrev, sz, ez, mz);
		float prevMissingSq = 1.0f - prevFirst * prevFirst - prevSecond * prevSecond - prevThird * prevThird;
		if (prevMissingSq < 0.0f) prevMissingSq = 0.0f;
		float prevMissing = prevMissingSq * vget_lane_f32(wpNeonRsqrt(vdup_n_f32(prevMissingSq)), 0);
		float quatPrev[4];
		if (largest == 0) {
			quatPrev[0] = prevMissing; quatPrev[1] = prevFirst; quatPrev[2] = prevSecond; quatPrev[3] = prevThird;
		} else if (largest == 1) {
			quatPrev[0] = prevFirst; quatPrev[1] = prevMissing; quatPrev[2] = prevSecond; quatPrev[3] = prevThird;
		} else if (largest == 2) {
			quatPrev[0] = prevFirst; quatPrev[1] = prevSecond; quatPrev[2] = prevMissing; quatPrev[3] = prevThird;
		} else {
			quatPrev[0] = prevFirst; quatPrev[1] = prevSecond; quatPrev[2] = prevThird; quatPrev[3] = prevMissing;
		}

		float nextFirst = wpAnimUnpackScalar(srcNext, &bitNext, sx, ex, mx);
		float nextSecond = wpAnimUnpackScalar(srcNext, &bitNext, sy, ey, my);
		float nextThird = wpAnimUnpackScalar(srcNext, &bitNext, sz, ez, mz);
		float nextMissingSq = 1.0f - nextFirst * nextFirst - nextSecond * nextSecond - nextThird * nextThird;
		if (nextMissingSq < 0.0f) nextMissingSq = 0.0f;
		float nextMissing = nextMissingSq * vget_lane_f32(wpNeonRsqrt(vdup_n_f32(nextMissingSq)), 0);
		float quatNext[4];
		if (largest == 0) {
			quatNext[0] = nextMissing; quatNext[1] = nextFirst; quatNext[2] = nextSecond; quatNext[3] = nextThird;
		} else if (largest == 1) {
			quatNext[0] = nextFirst; quatNext[1] = nextMissing; quatNext[2] = nextSecond; quatNext[3] = nextThird;
		} else if (largest == 2) {
			quatNext[0] = nextFirst; quatNext[1] = nextSecond; quatNext[2] = nextMissing; quatNext[3] = nextThird;
		} else {
			quatNext[0] = nextFirst; quatNext[1] = nextSecond; quatNext[2] = nextThird; quatNext[3] = nextMissing;
		}

		float outQuat[4];
		wpAnimLerpQuat(quatPrev, quatNext, blend, outQuat);
		firstBit += stride;
		midBit += totalCount * stride;
		lastBit += stride;
		wpAnimWriteQuat(dst, indices[i], outQuat);
	}
}

/* 0x810be680 */
void wpCharaEvalKeyframes(unsigned int posePtr, unsigned int flagsPtr,
			  const void *channel, const void *segment,
			  unsigned int segLen, unsigned int segFrame)
{
	const WpAnimChannelHeader *hdr = reinterpret_cast<const WpAnimChannelHeader *>(channel);
	const uint8_t *chBase = reinterpret_cast<const uint8_t *>(channel);
	const uint16_t *seg = reinterpret_cast<const uint16_t *>(segment);
	uint8_t *poseBase = reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(posePtr));
	uint8_t *flagsBase = reinterpret_cast<uint8_t *>(static_cast<uintptr_t>(flagsPtr));

	const uint8_t *constRotData = (hdr->m_constRotOff != 0) ? (chBase + 0x40 + hdr->m_constRotOff) : NULL;
	const uint8_t *constTransData = (hdr->m_constTransOff != 0) ? (chBase + 0x44 + hdr->m_constTransOff) : NULL;
	const uint8_t *constScaleData = (hdr->m_constScaleOff != 0) ? (chBase + 0x48 + hdr->m_constScaleOff) : NULL;
	const uint8_t *constScalarData = (hdr->m_constScalarOff != 0) ? (chBase + 0x4C + hdr->m_constScalarOff) : NULL;
	const uint32_t *fmtCursor = (hdr->m_fmtOff != 0)
		? reinterpret_cast<const uint32_t *>(chBase + 0x50 + hdr->m_fmtOff) : NULL;

	const uint8_t *firstRot = NULL, *firstTrans = NULL, *firstScale = NULL, *firstScalar = NULL;
	const uint8_t *midRot = NULL, *midTrans = NULL, *midScale = NULL, *midScalar = NULL;
	const uint8_t *lastRot = NULL, *lastTrans = NULL, *lastScale = NULL, *lastScalar = NULL;
	const uint8_t *maskBase = NULL;

	if (hdr->m_version >= 2u && seg != NULL) {
		const uint8_t *segBytes = reinterpret_cast<const uint8_t *>(seg);
		firstRot = segBytes + 16;
		firstTrans = firstRot + seg[0];
		firstScale = firstTrans + seg[1];
		firstScalar = firstScale + seg[2];
		maskBase = firstScalar + seg[3];
		uint32_t maskBytes = ((segLen * (hdr->m_animRotCount + hdr->m_animTransCount +
						 hdr->m_animScaleCount + hdr->m_animScalarCount)) + 7u) >> 3;
		midRot = maskBase + maskBytes;
		midTrans = midRot + seg[4];
		midScale = midTrans + seg[5];
		uintptr_t midScalarAddr = (reinterpret_cast<uintptr_t>(midScale + seg[6]) + 3u) & ~3u;
		midScalar = reinterpret_cast<const uint8_t *>(midScalarAddr);
		uintptr_t lastHdrAddr = (reinterpret_cast<uintptr_t>(midScalar + seg[7]) + 15u) & ~15u;
		const uint16_t *lastHdr = reinterpret_cast<const uint16_t *>(lastHdrAddr);
		lastRot = reinterpret_cast<const uint8_t *>(lastHdr + 8);
		lastTrans = lastRot + lastHdr[0];
		lastScale = lastTrans + lastHdr[1];
		lastScalar = lastScale + lastHdr[2];
	}

	const uint8_t *idxBase = chBase + 0x60;
	const uint16_t *constRotIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 16u * ((hdr->m_constRotCount + 7u) >> 3);
	const uint16_t *constTransIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_constTransCount + 3u) >> 2);
	const uint16_t *constScaleIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_constScaleCount + 3u) >> 2);
	const uint16_t *constScalarIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_constScalarCount + 3u) >> 2);
	const uint16_t *animRotIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_animRotCount + 3u) >> 2);
	const uint16_t *animTransIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_animTransCount + 3u) >> 2);
	const uint16_t *animScaleIdx = reinterpret_cast<const uint16_t *>(idxBase);
	idxBase += 8u * ((hdr->m_animScaleCount + 3u) >> 2);
	const uint16_t *animScalarIdx = reinterpret_cast<const uint16_t *>(idxBase);

	uint32_t transMaskBit = hdr->m_animRotCount * segLen;
	uint32_t scaleMaskBit = transMaskBit + hdr->m_animTransCount * segLen;
	uint32_t scalarMaskBit = scaleMaskBit + hdr->m_animScaleCount * segLen;

	if ((hdr->m_flags & 1u) != 0) {
		if (poseBase != NULL) {
			if (hdr->m_constRotCount != 0)
				wpAnimDecodePackedConstQuat(hdr->m_constRotCount, constRotData,
							    constRotIdx, fmtCursor, poseBase);
			if (hdr->m_animRotCount != 0)
				wpAnimDecodePackedAnimQuat(hdr->m_animRotCount, animRotIdx,
							   fmtCursor + 1, firstRot, midRot, lastRot,
							   maskBase, segLen, segFrame, poseBase);
		}
		fmtCursor += hdr->m_animRotCount + 1u;
	} else if (poseBase != NULL) {
		if (hdr->m_constRotCount != 0)
			wpAnimDecodeConstQuat(hdr->m_constRotCount, constRotData, constRotIdx, poseBase);
		if (hdr->m_animRotCount != 0)
			wpAnimDecodeAnimQuat(hdr->m_animRotCount, animRotIdx, firstRot, midRot,
					     lastRot, maskBase, segLen, segFrame, poseBase);
	}

	if ((hdr->m_flags & 2u) != 0) {
		if (poseBase != NULL) {
			if (hdr->m_constTransCount != 0)
				wpAnimDecodePackedConstVec3(hdr->m_constTransCount, constTransData,
							    constTransIdx, fmtCursor, poseBase + 16);
			if (hdr->m_animTransCount != 0)
				wpAnimDecodePackedAnimVec3(hdr->m_animTransCount, animTransIdx,
							   fmtCursor + 1, firstTrans, midTrans, lastTrans,
							   maskBase, transMaskBit, segLen, segFrame, poseBase + 16);
		}
		fmtCursor += hdr->m_animTransCount + 1u;
	} else if (poseBase != NULL) {
		if (hdr->m_constTransCount != 0)
			wpAnimDecodeConstVec3(hdr->m_constTransCount,
					      reinterpret_cast<const float *>(constTransData),
					      constTransIdx, poseBase + 16);
		if (hdr->m_animTransCount != 0)
			wpAnimDecodeAnimVec3(hdr->m_animTransCount, animTransIdx,
					     reinterpret_cast<const float *>(firstTrans),
					     reinterpret_cast<const float *>(midTrans),
					     reinterpret_cast<const float *>(lastTrans),
					     maskBase, transMaskBit, segLen, segFrame, poseBase + 16);
	}

	if ((hdr->m_flags & 4u) != 0) {
		if (poseBase != NULL) {
			if (hdr->m_constScaleCount != 0)
				wpAnimDecodePackedConstVec3(hdr->m_constScaleCount, constScaleData,
							    constScaleIdx, fmtCursor, poseBase + 32);
			if (hdr->m_animScaleCount != 0)
				wpAnimDecodePackedAnimVec3(hdr->m_animScaleCount, animScaleIdx,
							   fmtCursor + 1, firstScale, midScale, lastScale,
							   maskBase, scaleMaskBit, segLen, segFrame, poseBase + 32);
		}
		fmtCursor += hdr->m_animScaleCount + 1u;
	} else if (poseBase != NULL) {
		if (hdr->m_constScaleCount != 0)
			wpAnimDecodeConstVec3(hdr->m_constScaleCount,
					      reinterpret_cast<const float *>(constScaleData),
					      constScaleIdx, poseBase + 32);
		if (hdr->m_animScaleCount != 0)
			wpAnimDecodeAnimVec3(hdr->m_animScaleCount, animScaleIdx,
					     reinterpret_cast<const float *>(firstScale),
					     reinterpret_cast<const float *>(midScale),
					     reinterpret_cast<const float *>(lastScale),
					     maskBase, scaleMaskBit, segLen, segFrame, poseBase + 32);
	}

	if ((hdr->m_flags & 8u) != 0) {
		if (flagsBase != NULL) {
			if (hdr->m_constScalarCount != 0)
				wpAnimDecodePackedConstScalars(hdr->m_constScalarCount, constScalarData,
							       constScalarIdx, fmtCursor, flagsBase);
			if (hdr->m_animScalarCount != 0)
				wpAnimDecodePackedAnimScalars(hdr->m_animScalarCount, animScalarIdx,
							      fmtCursor + 1, firstScalar, midScalar,
							      lastScalar, maskBase, scalarMaskBit,
							      segLen, segFrame, flagsBase);
		}
	} else if (flagsBase != NULL) {
		if (hdr->m_constScalarCount != 0)
			wpAnimDecodeConstScalars(hdr->m_constScalarCount,
						 reinterpret_cast<const uint32_t *>(constScalarData),
						 constScalarIdx, flagsBase);
		if (hdr->m_animScalarCount != 0)
			wpAnimDecodeAnimScalars(hdr->m_animScalarCount, animScalarIdx,
						reinterpret_cast<const uint32_t *>(firstScalar),
						reinterpret_cast<const uint32_t *>(midScalar),
						reinterpret_cast<const uint32_t *>(lastScalar),
						maskBase, scalarMaskBit, segLen, segFrame, flagsBase);
	}
}
