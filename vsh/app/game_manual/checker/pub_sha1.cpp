#include <std/string.h>
#include "pub_sha1.h"

#define ROTATE_LEFT(value, bits)	(((value) << (bits)) | ((value) >> (32 - (bits))))

int CSha1::init()
{
	m_used = 0;
	Init(m_context);
	return 0;
}

CSha1::CSha1() : m_context(NULL)
{
	m_context = new Context;
	init();
}

CSha1::~CSha1()
{
	delete m_context;
}

void CSha1::Transform(Context *context, const uint8_t *block)
{
	uint32_t w[80];
	uint32_t state[5];
	uint64_t bitNum = context->bitNum;

	for (int i = 0; i < 16; i++) {
		w[i] = (block[0] << 24) | (block[1] << 16) | (block[2] << 8) | block[3];
		block += 4;
	}
	for (int i = 16; i < 80; i++) {
		uint32_t value = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
		w[i] = ROTATE_LEFT(value, 1);
	}
	for (int i = 0; i < 5; i++)
		state[i] = context->state[i];

	uint32_t a = state[0];
	uint32_t b = state[1];
	uint32_t c = state[2];
	uint32_t d = state[3];
	uint32_t e = state[4];
	uint32_t value;
	for (int i = 0; i < 20; i++) {
		value = ROTATE_LEFT(a, 5) + ((b & c) | (~b & d)) + e + w[i] + 0x5a827999;
		e = d;
		d = c;
		c = ROTATE_LEFT(b, 30);
		b = a;
		a = value;
	}
	for (int i = 20; i < 40; i++) {
		value = ROTATE_LEFT(a, 5) + (b ^ c ^ d) + e + w[i] + 0x6ed9eba1;
		e = d;
		d = c;
		c = ROTATE_LEFT(b, 30);
		b = a;
		a = value;
	}
	for (int i = 40; i < 60; i++) {
		value = ROTATE_LEFT(a, 5) + ((b & (c | d)) | (c & d)) + e + w[i] + 0x8f1bbcdc;
		e = d;
		d = c;
		c = ROTATE_LEFT(b, 30);
		b = a;
		a = value;
	}
	for (int i = 60; i < 80; i++) {
		value = ROTATE_LEFT(a, 5) + (b ^ c ^ d) + e + w[i] + 0xca62c1d6;
		e = d;
		d = c;
		c = ROTATE_LEFT(b, 30);
		b = a;
		a = value;
	}
	state[0] = a;
	state[1] = b;
	state[2] = c;
	state[3] = d;
	state[4] = e;

	for (int i = 0; i < 5; i++)
		context->state[i] += state[i];
	context->bitNum = bitNum + SHA1_BLOCK_SIZE * 8;
}

void CSha1::update(const void *data, int size)
{
	const uint8_t *from = (const uint8_t *)data;

	do {
		if (m_used > 0 || size < SHA1_BLOCK_SIZE) {
			int length = size;
			if (m_used + length > SHA1_BLOCK_SIZE)
				length = SHA1_BLOCK_SIZE - m_used;
			sce_paf_memcpy(&m_buffer[m_used], from, length);
			m_used += length;
			from += length;
			size -= length;
			if (m_used == SHA1_BLOCK_SIZE) {
				Transform(m_context, m_buffer);
				m_used = 0;
			}
		}
		while (size >= SHA1_BLOCK_SIZE) {
			Transform(m_context, from);
			size -= SHA1_BLOCK_SIZE;
			from += SHA1_BLOCK_SIZE;
		}
	} while (size != 0);
}

void CSha1::final(uint8_t *digest)
{
	uint8_t data[8];
	uint64_t bitNum = m_context->bitNum + m_used * 8;

	data[0] = 0x80;
	update(data, 1);
	data[0] = 0;
	while (m_used != SHA1_BLOCK_SIZE - 8)
		update(data, 1);
	data[0] = bitNum >> 56;
	data[1] = bitNum >> 48;
	data[2] = bitNum >> 40;
	data[3] = bitNum >> 32;
	data[4] = bitNum >> 24;
	data[5] = bitNum >> 16;
	data[6] = bitNum >> 8;
	data[7] = bitNum;
	update(data, 8);

	for (int i = 0; i < 5; i++) {
		uint32_t value = m_context->state[i];

		digest[0] = value >> 24;
		digest[1] = value >> 16;
		digest[2] = value >> 8;
		digest[3] = value;
		digest += 4;
	}
}
