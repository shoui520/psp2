#include <manx/util.h>
#include <libsfmt19937.h>
#include <stdint.h>

extern "C" {

SceSfmt19937Context sfmt19937_context;

void sfmt19937_init_by_array(unsigned long init_key[], int key_length)
{
	sceSfmt19937InitByArray(&sfmt19937_context, reinterpret_cast<const SceUInt32 *>(init_key),
		static_cast<SceUInt32>(key_length));
}

double sfmt19937_genrand_res53(void)
{
	uint32_t a = sceSfmt19937GenRand32(&sfmt19937_context) >> 5;
	uint32_t b = sceSfmt19937GenRand32(&sfmt19937_context) >> 6;
	return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
}

void sfmt19937_genrand_buffer(unsigned char *buffer, size_t length)
{
	if (!buffer)
		return;

	uint32_t value;
	unsigned char *src;
	for (size_t i = 0; i < length; ++i) {
		if ((i & 3) == 0) {
			value = sceSfmt19937GenRand32(&sfmt19937_context);
			src = reinterpret_cast<unsigned char *>(&value);
		}
		*buffer++ = *src++;
	}
}

} // extern "C"
