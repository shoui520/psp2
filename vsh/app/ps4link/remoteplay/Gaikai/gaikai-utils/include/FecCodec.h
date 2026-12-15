#ifndef GAIKAI_UTILS_FEC_CODEC_H
#define GAIKAI_UTILS_FEC_CODEC_H

#include "ReedSolomon.h"

#include <stdint.h>

class FecCodec {
public:
	FecCodec();
	~FecCodec();

	bool init(int k, int packetSize, int m);
	bool encode(uint8_t **dataPtrs, uint8_t **codingPtrs);
	bool decode(uint8_t **dataPtrs, uint8_t **codingPtrs, int *erasures);

	void writeBE16(uint8_t *dst, uint16_t val);
	uint16_t readBE16(const uint8_t *src);

	bool m_initialized;
	int m_k;
	int m_packetSize;
	int m_m;
	GaloisTable *m_gf;
	CauchyMatrix *m_matrix;
};

#endif
