#include "g729_internal.h"

__attribute__((noinline))
void g729GetLspPol(const float *lsp, float *poly)
{
	poly[0] = 1.0f;
	poly[1] = -2.0f * lsp[0];
	lsp += 2;
	float *f = &poly[2];

	for (int32_t i = 2; i <= G729_NC_ORDER; i++) {
		float b = -2.0f * (*lsp);
		*f = b * f[-1] + 2.0f * f[-2];
		for (int32_t j = i - 1; j > 1; j--)
			poly[j] = poly[j] + poly[j - 2] + b * poly[j - 1];
		poly[1] += b;
		f++;
		lsp += 2;
	}
}

__attribute__((noinline))
void g729LspAz(const float *lsp, float *lpc)
{
	float evenPoly[G729_NC_ORDER + 1];
	float oddPoly[G729_NC_ORDER + 1];

	g729GetLspPol(&lsp[0], evenPoly);
	g729GetLspPol(&lsp[1], oddPoly);

	for (int32_t i = G729_NC_ORDER; i > 0; i--) {
		evenPoly[i] += evenPoly[i - 1];
		oddPoly[i] -= oddPoly[i - 1];
	}

	lpc[0] = 1.0f;
	for (int32_t i = 1, j = G729_LPC_ORDER; i <= G729_NC_ORDER; i++, j--) {
		lpc[i] = 0.5f * (evenPoly[i] + oddPoly[i]);
		lpc[j] = 0.5f * (evenPoly[i] - oddPoly[i]);
	}
}

void g729LspLsf(const float *lsp, float *lsf, int32_t order)
{
	for (int32_t i = 0; i < order; i++)
		lsf[i] = g729Acosf(lsp[i]);
}

G729_VFP void g729WeightAz(const float *lpc, float gamma, int32_t order, float *weighted)
{
	weighted[0] = lpc[0];
	float fac = gamma;
	for (uint32_t i = 1; i < order; i++) {
		weighted[i] = fac * lpc[i];
		fac *= gamma;
	}
	weighted[order] = fac * lpc[order];
}

void g729IntQlpc(const float *lspOld, const float *lspNew, float *azBoth)
{
	float lspMid[G729_LPC_ORDER];

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspMid[i] = 0.5f * (lspOld[i] + lspNew[i]);

	g729LspAz(lspMid, &azBoth[0]);
	g729LspAz(lspNew, &azBoth[G729_LPC_ORDER + 1]);
}

void g729IntLpc(const float *lspOld, const float *lspNew, float *lsfInt, float *lsfNew, float *azBoth)
{
	float lspMid[G729_LPC_ORDER];

	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lspMid[i] = 0.5f * (lspOld[i] + lspNew[i]);

	g729LspAz(lspMid, azBoth);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsfInt[i] = g729Acosf(lspMid[i]);
	for (int32_t i = 0; i < G729_LPC_ORDER; i++)
		lsfNew[i] = g729Acosf(lspNew[i]);
}
