#include "FecCodec.h"
#include "ByteOrder.h"

FecCodec::FecCodec()
	: m_initialized(false)
	, m_k(0)
	, m_packetSize(0)
	, m_m(0)
	, m_gf(0)
	, m_matrix(0)
{
	m_gf = galois_create();
}

FecCodec::~FecCodec()
{
	cauchy_destroy_coding_matrix(m_matrix);
	galois_destroy(m_gf);
}

bool FecCodec::init(int k, int packetSize, int m)
{
	if ((packetSize & 3) != 0) {
		m_initialized = false;
		return false;
	}
	int prevK = m_k;
	int prevM = m_m;
	m_k = k;
	m_packetSize = packetSize;
	m_m = m;
	if (!m_matrix || m != prevM || k != prevK) {
		cauchy_destroy_coding_matrix(m_matrix);
		m_matrix = cauchy_create_coding_matrix(m_k, m_m, m_gf);
		if (!m_matrix)
			return false;
	}
	m_initialized = true;
	return true;
}

bool FecCodec::encode(uint8_t **dataPtrs, uint8_t **codingPtrs)
{
	if (m_initialized) {
		jerasure_matrix_encode(m_matrix, dataPtrs, codingPtrs, (size_t)m_packetSize);
	}
	return m_initialized;
}

bool FecCodec::decode(uint8_t **dataPtrs, uint8_t **codingPtrs, int *erasures)
{
	if (!m_initialized || !dataPtrs || !codingPtrs || !erasures)
		return false;
	return jerasure_matrix_decode(m_matrix, erasures, dataPtrs, codingPtrs, (size_t)m_packetSize) >= 0;
}

void FecCodec::writeBE16(uint8_t *dst, uint16_t val)
{
	gk_writeBE16(dst, val);
}

uint16_t FecCodec::readBE16(const uint8_t *src)
{
	return (uint16_t)gk_readBE16(src);
}
