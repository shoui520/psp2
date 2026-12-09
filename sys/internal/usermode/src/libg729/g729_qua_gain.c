#include "g729_internal.h"

int32_t g729QuaGain6k(const float *code, const float *gCoeff, int32_t subfrLen,
                      float *gainPit, float *gainCod, int32_t tameFlag, G729CoderState *coder)
{
	float gcode0;

	g729GainPredict(coder->pastQuaEnergy, code, subfrLen, &gcode0);

	float coeffYy = gCoeff[0];
	float coeffXy = gCoeff[1];
	float coeffCc = gCoeff[2];
	float coeffXc = gCoeff[3];
	float coeffYc = gCoeff[4];
	float invDet = -1.0f / (4.0f * coeffYy * coeffCc - coeffYc * coeffYc);
	float gpOpt = invDet * (2.0f * coeffCc * coeffXy - coeffXc * coeffYc);
	float gcOpt = invDet * (2.0f * coeffYy * coeffXc - coeffXy * coeffYc);

	if (tameFlag == 1 && gpOpt > 0.94f)
		gpOpt = 0.94f;

	float yProj = (gcOpt - (gpOpt * 36.632507f + 0.073709f) * gcode0) * -0.027599f;
	float xProj = ((gcode0 * 0.399259f) * (gpOpt * 36.632507f - 2.514171f) - gcOpt * 36.632507f) * -0.027599f;

	int32_t candStartA;
	int32_t candStartB;
	if (gcode0 > 0.0f) {
		if (xProj <= gcode0 * g_g729GainThr1_6k[0])
			candStartA = 0;
		else if (xProj <= gcode0 * g_g729GainThr1_6k[1])
			candStartA = 1;
		else
			candStartA = 2;

		if (yProj <= gcode0 * g_g729GainThr2_6k[0])
			candStartB = 0;
		else if (yProj <= gcode0 * g_g729GainThr2_6k[1])
			candStartB = 1;
		else
			candStartB = 2;
	} else {
		if (xProj >= gcode0 * g_g729GainThr1_6k[0])
			candStartA = 0;
		else if (xProj >= gcode0 * g_g729GainThr1_6k[1])
			candStartA = 1;
		else
			candStartA = 2;

		if (yProj >= gcode0 * g_g729GainThr2_6k[0])
			candStartB = 0;
		else if (yProj >= gcode0 * g_g729GainThr2_6k[1])
			candStartB = 1;
		else
			candStartB = 2;
	}

	float minDist = 1.0e38f;
	int32_t bestIdxA = 0;
	int32_t bestIdxB = 0;
	for (int32_t i = candStartA; i < candStartA + 6; i++) {
		for (int32_t j = candStartB; j < candStartB + 6; j++) {
			float gpCand = g_g729GainCodebookA6k[i][0] + g_g729GainCodebookB6k[j][0];
			if (tameFlag == 1 && gpCand >= 0.9999f)
				continue;
			float gcCand = (g_g729GainCodebookA6k[i][1] + g_g729GainCodebookB6k[j][1]) * gcode0;
			float dist = gpCand * (gpCand * coeffYy + coeffXy + gcCand * coeffYc) + gcCand * (gcCand * coeffCc + coeffXc);
			if (dist < minDist) {
				minDist = dist;
				bestIdxA = i;
				bestIdxB = j;
			}
		}
	}

	float gFactor = g_g729GainCodebookA6k[bestIdxA][1] + g_g729GainCodebookB6k[bestIdxB][1];
	*gainPit = g_g729GainCodebookA6k[bestIdxA][0] + g_g729GainCodebookB6k[bestIdxB][0];
	*gainCod = gFactor * gcode0;
	if (gFactor < 0.2f)
		gFactor = 0.2f;
	g729GainUpdate(coder->pastQuaEnergy, gFactor);

	return g_g729GainImap2_6k[bestIdxB] + 8 * g_g729GainImap1_6k[bestIdxA];
}

int32_t g729QuaGain(const float *code, const float *gCoeff, int32_t subfrLen,
                    float *gainPit, float *gainCod, int32_t tameFlag, G729CoderState *coder)
{
	float gcode0;

	g729GainPredict(coder->pastQuaEnergy, code, subfrLen, &gcode0);

	float coeffYy = gCoeff[0];
	float coeffXy = gCoeff[1];
	float coeffCc = gCoeff[2];
	float coeffXc = gCoeff[3];
	float coeffYc = gCoeff[4];
	float invDet = -1.0f / (4.0f * coeffYy * coeffCc - coeffYc * coeffYc);
	float gpOpt = invDet * (2.0f * coeffCc * coeffXy - coeffXc * coeffYc);
	float gcOpt = invDet * (2.0f * coeffYy * coeffXc - coeffXy * coeffYc);

	if (tameFlag == 1 && gpOpt > 0.94f)
		gpOpt = 0.94f;

	float yProj = (gcOpt - (gpOpt * 31.134575f + 0.053056f) * gcode0) * -0.032623f;
	float xProj = ((gcode0 * 0.481389f) * (gpOpt * 31.134575f - 1.612322f) - gcOpt * 31.134575f) * -0.032623f;

	int32_t candStartA = 0;
	int32_t candStartB = 0;
	if (gcode0 > 0.0f) {
		while (candStartA < 4 && xProj > gcode0 * g_g729GainThr1[candStartA])
			candStartA++;
		while (candStartB < 8 && yProj > gcode0 * g_g729GainThr2[candStartB])
			candStartB++;
	} else {
		while (candStartA < 4 && xProj < gcode0 * g_g729GainThr1[candStartA])
			candStartA++;
		while (candStartB < 8 && yProj < gcode0 * g_g729GainThr2[candStartB])
			candStartB++;
	}

	float minDist = 1.0e38f;
	int32_t bestIdxA = 0;
	int32_t bestIdxB = 0;
	for (int32_t i = candStartA; i < candStartA + 4; i++) {
		for (int32_t j = candStartB; j < candStartB + 8; j++) {
			float gpCand = g_g729GainCodebookA[i][0] + g_g729GainCodebookB[j][0];
			if (tameFlag == 1 && gpCand >= 0.9999f)
				continue;
			float gcCand = (g_g729GainCodebookA[i][1] + g_g729GainCodebookB[j][1]) * gcode0;
			float dist = gpCand * (gpCand * coeffYy + coeffXy + gcCand * coeffYc) + gcCand * (gcCand * coeffCc + coeffXc);
			if (dist < minDist) {
				minDist = dist;
				bestIdxA = i;
				bestIdxB = j;
			}
		}
	}

	float gFactor = g_g729GainCodebookA[bestIdxA][1] + g_g729GainCodebookB[bestIdxB][1];
	*gainPit = g_g729GainCodebookA[bestIdxA][0] + g_g729GainCodebookB[bestIdxB][0];
	*gainCod = gFactor * gcode0;
	g729GainUpdate(coder->pastQuaEnergy, gFactor);

	return g_g729GainImap2[bestIdxB] + 16 * g_g729GainImap1[bestIdxA];
}
