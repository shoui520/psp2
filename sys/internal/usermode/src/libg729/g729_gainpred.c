#include "g729_internal.h"

void g729GainPredict(const float *pastQuaEn, const float *codeVec, int32_t subfrLen, float *outGcode)
{
	float energy = 0.01f;
	for (int32_t i = 0; i < subfrLen; i++) {
		energy += *codeVec * *codeVec;
		codeVec++;
	}

	float enerLog = g729Log10f(energy / (float)subfrLen);
	float pred = pastQuaEn[0] * g_g729GainPred[0] + pastQuaEn[1] * g_g729GainPred[1];
	pred = pred + 36.0f + pastQuaEn[2] * g_g729GainPred[2] - enerLog * 10.0f + pastQuaEn[3] * g_g729GainPred[3];

	*outGcode = pred;
	*outGcode = g729Powf(10.0f, *outGcode * 0.05f);
}

G729_VFP void g729GainUpdate(float *pastQuaEn, float codeGain)
{
	for (int32_t i = 3; i > 0; i--)
		pastQuaEn[i] = pastQuaEn[i - 1];
	pastQuaEn[0] = 20.0f * g729Log10f(codeGain);
}

void g729GainUpdateErasure(float *pastQuaEn)
{
	float prevTwo = pastQuaEn[2];
	float prevZero = pastQuaEn[0];
	float prevOne = pastQuaEn[1];
	float prevThree = pastQuaEn[3];
	float avgPred = (((prevTwo + prevZero) + prevOne) + prevThree) * 0.25f - 4.0f;

	pastQuaEn[3] = prevTwo;
	pastQuaEn[1] = prevZero;
	pastQuaEn[2] = prevOne;
	if (avgPred < -14.0f)
		avgPred = -14.0f;
	pastQuaEn[0] = avgPred;
}
