#ifndef GAIKAI_UTILS_REED_SOLOMON_H
#define GAIKAI_UTILS_REED_SOLOMON_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GaloisTable {
	uint8_t *logTable;
	uint8_t *ilogTable;
	uint8_t *divTable;
	uint8_t *multTable;
} GaloisTable;

typedef struct CauchyMatrix {
	int k;
	int m;
	GaloisTable *gf;
	int *matrix;
} CauchyMatrix;

void galois_destroy(GaloisTable *gf);
int galois_create_log_tables(GaloisTable *gf);
int galois_create_mult_tables(GaloisTable *gf);
GaloisTable *galois_create(void);
int galois_logtable_multiply(GaloisTable *gf, int x, int y);
int galois_logtable_divide(GaloisTable *gf, int x, int y);
int galois_ilog(GaloisTable *gf, int value);
int galois_log(GaloisTable *gf, int value);
int galois_inverse(GaloisTable *gf, int y);
void galois_region_multiply(GaloisTable *gf, uint8_t *region, int multby, int nbytes, uint8_t *outRegion, int add);
void galois_region_xor(uint8_t *srcA, uint8_t *srcB, uint8_t *dst, int nbytes);

CauchyMatrix *cauchy_create_coding_matrix(int k, int m, GaloisTable *gf);
void cauchy_destroy_coding_matrix(CauchyMatrix *ctx);
void jerasure_matrix_dotprod(CauchyMatrix *ctx, int *row, int *srcIds, int destId, uint8_t **dataPtrs, uint8_t **codingPtrs, size_t size);
int jerasure_invert_matrix(CauchyMatrix *ctx, int *mat, int *inv);
int jerasure_make_decoding_matrix(CauchyMatrix *ctx, int *erased, int *decodingMatrix, int *dmIds);
void jerasure_matrix_encode(CauchyMatrix *ctx, uint8_t **dataPtrs, uint8_t **codingPtrs, size_t size);
int *jerasure_erasures_to_erased(int k, int m, int *erasures);
int jerasure_matrix_decode(CauchyMatrix *ctx, int *erasures, uint8_t **dataPtrs, uint8_t **codingPtrs, size_t size);
void jerasure_print_matrix(int *matrix, int rows, int cols, int w);

#ifdef __cplusplus
}
#endif

#endif
