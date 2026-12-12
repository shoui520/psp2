/*
 * A reader of the bits of a buffer, most significant bit first, which stops at the buffer's
 * end: the MPEG-4 audio configurations and the AVC parameter sets are read with it.
 */
#ifndef BE_BIT_READER_H
#define BE_BIT_READER_H

#include <stdint.h>

class BeBitReader {
public:
	__attribute__((always_inline)) BeBitReader(const uint8_t *data, uint32_t size)
		: m_current(data), m_end(data + size), m_available(8) {}

	__attribute__((always_inline)) uint32_t Read(int count)
	{
		uint32_t value = 0;
		while (m_current < m_end && count > 0) {
			int left = m_available - count;
			if (left >= 0) {
				value |= (*m_current >> left) & s_mask[count];
				m_available = left;
				if (!left) {
					++m_current;
					m_available = 8;
				}
				break;
			}
			value |= (*m_current++ & s_mask[m_available]) << -left;
			count -= m_available;
			m_available = 8;
		}
		return value;
	}

	uint32_t Peek(int count) const
	{
		BeBitReader copy = *this;
		return copy.Read(count);
	}

	__attribute__((always_inline)) void Skip(int count)
	{
		m_available -= count;
		if (m_available <= 0) {
			int bytes = (8 - m_available) / 8;
			m_current += bytes;
			m_available += bytes * 8;
		}
	}

	int Remaining() const
	{
		return m_available + 8 * (m_end - m_current);
	}

	/* An unsigned Exp-Golomb code, as the AVC parameter sets hold their fields. */
	__attribute__((always_inline)) uint32_t ReadUe()
	{
		int zeros = 0;

		while (m_current < m_end && Read(1) == 0 && zeros < 32)
			zeros++;
		return (1 << zeros) - 1 + Read(zeros);
	}

private:
	const uint8_t *m_current;
	const uint8_t *m_end;
	int m_available;
	static const uint32_t s_mask[33];
};

#endif
