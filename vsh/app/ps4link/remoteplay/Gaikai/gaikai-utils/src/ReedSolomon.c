#include "ReedSolomon.h"
#include "heap.h"

#include <stdio.h>
#include <string.h>

void galois_destroy(GaloisTable *gf)
{
	if (!gf)
		return;
	if (gf->ilogTable) {
		gk_aligned_free(gf->ilogTable - 255);
		gf->ilogTable = 0;
	}
	gk_aligned_free(gf->logTable);
	gk_aligned_free(gf->multTable);
	gk_aligned_free(gf->divTable);
	gk_free(gf);
}

int galois_create_log_tables(GaloisTable *gf)
{
	if (gf->logTable)
		return 0;
	gf->logTable = (uint8_t *)gk_aligned_malloc(64, 256);
	if (!gf->logTable)
		return -1;
	gf->ilogTable = (uint8_t *)gk_aligned_malloc(64, 768);
	if (!gf->ilogTable) {
		gk_aligned_free(gf->logTable);
		gf->logTable = 0;
		return -1;
	}

	int i;
	for (i = 0; i < 256; ++i) {
		gf->logTable[i] = 255;
		gf->ilogTable[i] = 0;
	}

	int b = 1;
	for (i = 0; i < 255; ++i) {
		if (gf->logTable[b] != 255) {
			gk_aligned_free(gf->logTable);
			gf->logTable = 0;
			gk_aligned_free(gf->ilogTable);
			gf->ilogTable = 0;
			return -1;
		}
		gf->logTable[b] = (uint8_t)i;
		gf->ilogTable[i] = (uint8_t)b;
		b <<= 1;
		if (b & 0x100)
			b ^= 0x11D;
	}

	for (i = 0; i < 255; ++i) {
		gf->ilogTable[i + 255] = gf->ilogTable[i];
		gf->ilogTable[i + 510] = gf->ilogTable[i];
	}
	gf->ilogTable += 255;
	return 0;
}

int galois_create_mult_tables(GaloisTable *gf)
{
	if (gf->multTable)
		return 0;
	gf->multTable = (uint8_t *)gk_aligned_malloc(64, 0x10000);
	if (!gf->multTable)
		return -1;
	gf->divTable = (uint8_t *)gk_aligned_malloc(64, 0x10000);
	if (!gf->divTable) {
		gk_aligned_free(gf->multTable);
		gf->multTable = 0;
		return -1;
	}

	if (!gf->logTable && galois_create_log_tables(gf) < 0) {
		gk_aligned_free(gf->multTable);
		gk_aligned_free(gf->divTable);
		gf->divTable = 0;
		gf->multTable = 0;
		return -1;
	}

	int j = 0;
	gf->multTable[j] = 0;
	gf->divTable[j] = 255;
	j++;
	int y;
	for (y = 1; y < 256; ++y) {
		gf->multTable[j] = 0;
		gf->divTable[j] = 0;
		j++;
	}
	int x;
	for (x = 1; x < 256; ++x) {
		gf->multTable[j] = 0;
		gf->divTable[j] = 255;
		j++;
		int logx = gf->logTable[x];
		for (y = 1; y < 256; ++y) {
			gf->multTable[j] = gf->ilogTable[logx + gf->logTable[y]];
			gf->divTable[j] = gf->ilogTable[logx - gf->logTable[y]];
			j++;
		}
	}
	return 0;
}

GaloisTable *galois_create(void)
{
	GaloisTable *gf = (GaloisTable *)gk_malloc(sizeof(GaloisTable));
	if (!gf)
		return 0;
	memset(gf, 0, sizeof(GaloisTable));
	if (galois_create_log_tables(gf) < 0 || galois_create_mult_tables(gf) < 0) {
		galois_destroy(gf);
		return 0;
	}
	return gf;
}

int galois_logtable_multiply(GaloisTable *gf, int x, int y)
{
	if (x == 0 || y == 0)
		return 0;
	return gf->ilogTable[gf->logTable[x] + gf->logTable[y]];
}

int galois_logtable_divide(GaloisTable *gf, int x, int y)
{
	if (y == 0)
		return 255;
	if (x == 0)
		return 0;
	return gf->ilogTable[gf->logTable[x] - gf->logTable[y]];
}

int galois_ilog(GaloisTable *gf, int value)
{
	return gf->ilogTable[value];
}

int galois_log(GaloisTable *gf, int value)
{
	return gf->logTable[value];
}

int galois_inverse(GaloisTable *gf, int y)
{
	if (y == 0)
		return -1;
	return gf->divTable[0x100 | y];
}

void galois_region_multiply(GaloisTable *gf, uint8_t *region, int multby, int nbytes, uint8_t *outRegion, int add)
{
	uint8_t *dst = outRegion ? outRegion : region;
	const uint8_t *prod = gf->multTable + (multby << 8);
	__builtin_prefetch(prod);
	__builtin_prefetch(prod + 64);
	__builtin_prefetch(prod + 128);
	__builtin_prefetch(prod + 196);

	if (outRegion && add) {
		uint32_t *dst32 = (uint32_t *)dst;
		int i;
		for (i = 0; i < nbytes; i += 4) {
			uint32_t w = (uint32_t)prod[region[0]] |
				((uint32_t)prod[region[1]] << 8) |
				((uint32_t)prod[region[2]] << 16) |
				((uint32_t)prod[region[3]] << 24);
			*dst32++ ^= w;
			region += 4;
		}
	} else {
		int i;
		for (i = 0; i < nbytes; i += 4) {
			dst[0] = prod[region[0]];
			dst[1] = prod[region[1]];
			dst[2] = prod[region[2]];
			dst[3] = prod[region[3]];
			region += 4;
			dst += 4;
		}
	}
}

__attribute__((noinline)) void galois_region_xor(uint8_t *srcA, uint8_t *srcB, uint8_t *dst, int nbytes)
{
	uint32_t *ptrA = (uint32_t *)srcA;
	uint32_t *ptrB = (uint32_t *)srcB;
	uint32_t *ptrDst = (uint32_t *)dst;
	uint32_t *end = (uint32_t *)(srcA + nbytes);
	while (ptrA < end) {
		*ptrDst++ = *ptrA++ ^ *ptrB++;
	}
}

CauchyMatrix *cauchy_create_coding_matrix(int k, int m, GaloisTable *gf)
{
	CauchyMatrix *ctx = (CauchyMatrix *)gk_malloc(sizeof(CauchyMatrix));
	if (!ctx)
		return 0;
	ctx->k = k;
	ctx->m = m;
	ctx->gf = gf;
	ctx->matrix = (int *)gk_malloc(sizeof(int) * k * m);
	if (!ctx->matrix) {
		gk_free(ctx);
		return 0;
	}

	int i, j;
	for (i = 0; i < m; ++i) {
		for (j = 0; j < k; ++j) {
			ctx->matrix[i * k + j] = gf->divTable[0x100 | (i ^ (m + j))];
		}
	}
	return ctx;
}

void cauchy_destroy_coding_matrix(CauchyMatrix *ctx)
{
	if (!ctx)
		return;
	ctx->gf = 0;
	gk_free(ctx->matrix);
	gk_free(ctx);
}

void jerasure_matrix_dotprod(CauchyMatrix *ctx, int *row, int *srcIds, int destId,
	uint8_t **dataPtrs, uint8_t **codingPtrs, size_t size)
{
	int k = ctx->k;
	uint8_t *dptr = (destId < k) ? dataPtrs[destId] : codingPtrs[destId - k];
	int init = 0;
	int i;

	for (i = 0; i < k; ++i) {
		if (row[i] == 1) {
			uint8_t *sptr;
			if (!srcIds) {
				sptr = dataPtrs[i];
			} else if (srcIds[i] < k) {
				sptr = dataPtrs[srcIds[i]];
			} else {
				sptr = codingPtrs[srcIds[i] - k];
			}
			if (init == 0) {
				memcpy(dptr, sptr, size);
				init = 1;
			} else {
				galois_region_xor(sptr, dptr, dptr, (int)size);
			}
		}
	}

	for (i = 0; i < k; ++i) {
		if (row[i] != 0 && row[i] != 1) {
			uint8_t *sptr;
			if (!srcIds) {
				sptr = dataPtrs[i];
			} else if (srcIds[i] < k) {
				sptr = dataPtrs[srcIds[i]];
			} else {
				sptr = codingPtrs[srcIds[i] - k];
			}
			galois_region_multiply(ctx->gf, sptr, row[i], (int)size, dptr, init);
			init = 1;
		}
	}
}

int jerasure_invert_matrix(CauchyMatrix *ctx, int *mat, int *inv)
{
	int cols = ctx->k;
	int i, j, k = 0;
	for (i = 0; i < cols; ++i) {
		for (j = 0; j < cols; ++j) {
			inv[k++] = (i == j) ? 1 : 0;
		}
	}

	for (i = 0; i < cols; ++i) {
		int rowStart = i * cols;
		int tmp = mat[rowStart + i];
		if (tmp == 0) {
			for (j = i + 1; j < cols && mat[j * cols + i] == 0; ++j) {
			}
			if (j == cols)
				return -1;
			int swapRow = j * cols;
			for (k = 0; k < cols; ++k) {
				int t = mat[rowStart + k];
				mat[rowStart + k] = mat[swapRow + k];
				mat[swapRow + k] = t;
				t = inv[rowStart + k];
				inv[rowStart + k] = inv[swapRow + k];
				inv[swapRow + k] = t;
			}
			tmp = mat[rowStart + i];
		}

		if (tmp != 1) {
			int inverse = ctx->gf->divTable[0x100 | tmp];
			for (j = 0; j < cols; ++j) {
				int mval = mat[rowStart + j];
				mat[rowStart + j] = (mval && inverse) ? ctx->gf->multTable[(mval << 8) | inverse] : 0;
				int ival = inv[rowStart + j];
				inv[rowStart + j] = (ival && inverse) ? ctx->gf->multTable[(ival << 8) | inverse] : 0;
			}
		}

		for (j = i + 1; j < cols; ++j) {
			int rs2 = j * cols;
			int factor = mat[rs2 + i];
			if (factor != 0) {
				if (factor == 1) {
					for (k = 0; k < cols; ++k) {
						mat[rs2 + k] ^= mat[rowStart + k];
						inv[rs2 + k] ^= inv[rowStart + k];
					}
				} else {
					for (k = 0; k < cols; ++k) {
						int mval = mat[rowStart + k];
						mat[rs2 + k] ^= mval ? ctx->gf->multTable[(factor << 8) | mval] : 0;
						int ival = inv[rowStart + k];
						inv[rs2 + k] ^= ival ? ctx->gf->multTable[(factor << 8) | ival] : 0;
					}
				}
			}
		}
	}

	for (i = cols - 1; i >= 0; --i) {
		for (j = 0; j < i; ++j) {
			int factor = mat[j * cols + i];
			if (factor != 0) {
				mat[j * cols + i] = 0;
				for (k = 0; k < cols; ++k) {
					int ival = inv[i * cols + k];
					inv[j * cols + k] ^= ival ? ctx->gf->multTable[(factor << 8) | ival] : 0;
				}
			}
		}
	}
	return 0;
}

int jerasure_make_decoding_matrix(CauchyMatrix *ctx, int *erased, int *decodingMatrix, int *dmIds)
{
	int k = ctx->k;
	int i = 0, j = 0;
	while (j < k) {
		if (erased[i] == 0) {
			dmIds[j] = i;
			j++;
		}
		i++;
	}

	int *tmpmat = (int *)gk_malloc(sizeof(int) * k * k);
	if (!tmpmat)
		return -1;
	for (i = 0; i < k; ++i) {
		if (dmIds[i] < k) {
			for (j = 0; j < k; ++j)
				tmpmat[i * k + j] = 0;
			tmpmat[i * k + dmIds[i]] = 1;
		} else {
			for (j = 0; j < k; ++j)
				tmpmat[i * k + j] = ctx->matrix[(dmIds[i] - k) * k + j];
		}
	}

	int ret = jerasure_invert_matrix(ctx, tmpmat, decodingMatrix);
	gk_free(tmpmat);
	return ret;
}

void jerasure_matrix_encode(CauchyMatrix *ctx, uint8_t **dataPtrs, uint8_t **codingPtrs, size_t size)
{
	int i;
	for (i = 0; i < ctx->m; ++i) {
		jerasure_matrix_dotprod(ctx, ctx->matrix + (i * ctx->k), 0, ctx->k + i, dataPtrs, codingPtrs, size);
	}
}

int *jerasure_erasures_to_erased(int k, int m, int *erasures)
{
	int *erased = (int *)gk_malloc(sizeof(int) * (k + m));
	if (!erased)
		return 0;
	int i;
	for (i = 0; i < k + m; ++i)
		erased[i] = 0;
	int td = k + m;
	for (i = 0; erasures[i] != -1; ++i) {
		if (erased[erasures[i]] == 0) {
			erased[erasures[i]] = 1;
			td--;
			if (td < k) {
				gk_free(erased);
				return 0;
			}
		}
	}
	return erased;
}

int jerasure_matrix_decode(CauchyMatrix *ctx, int *erasures, uint8_t **dataPtrs, uint8_t **codingPtrs, size_t size)
{
	int k = ctx->k;
	int m = ctx->m;
	int *erased = jerasure_erasures_to_erased(k, m, erasures);
	if (!erased)
		return -1;

	int edd = 0;
	int i;
	for (i = 0; i < k; ++i) {
		if (erased[i])
			edd++;
	}

	int *dmIds = 0;
	int *decodingMatrix = 0;
	if (edd > 0) {
		dmIds = (int *)gk_malloc(sizeof(int) * k);
		if (!dmIds) {
			gk_free(erased);
			return -1;
		}
		decodingMatrix = (int *)gk_malloc(sizeof(int) * k * k);
		if (!decodingMatrix) {
			gk_free(erased);
			gk_free(dmIds);
			return -1;
		}
		if (jerasure_make_decoding_matrix(ctx, erased, decodingMatrix, dmIds) < 0) {
			gk_free(erased);
			gk_free(dmIds);
			gk_free(decodingMatrix);
			return -1;
		}
	}

	int rem = edd;
	for (i = 0; rem > 0 && i < k; ++i) {
		if (erased[i]) {
			jerasure_matrix_dotprod(ctx, decodingMatrix + (i * k), dmIds, i, dataPtrs, codingPtrs, size);
			rem--;
		}
	}

	gk_free(erased);
	gk_free(dmIds);
	gk_free(decodingMatrix);
	return 0;
}

void jerasure_print_matrix(int *matrix, int rows, int cols, int w)
{
	char buf[30];
	size_t fw;
	if (w == 32) {
		fw = 10;
	} else {
		snprintf(buf, sizeof(buf), "%u", (unsigned int)((1 << w) - 1));
		fw = strlen(buf);
	}

	int i, j;
	for (i = 0; i < rows; ++i) {
		for (j = 0; j < cols; ++j) {
			if (j != 0)
				printf(" ");
			printf("%*u", (int)fw, matrix[i * cols + j]);
		}
		printf("\n");
	}
}
