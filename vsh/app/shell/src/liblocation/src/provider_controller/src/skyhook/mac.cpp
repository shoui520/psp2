#include "wps_spi.h"
#include <cstring>

namespace WPS {

/* 0x8100f59c */
__attribute__((noinline))
void MAC::copyTo(unsigned char *dst) const
{
	if (dst != _bytes)
		std::memmove(dst, _bytes, sizeof(_bytes));
}

/* 0x8100f5b2 */
MAC::MAC(const MAC &other)
{
	other.copyTo(_bytes);
}

/* 0x8100f5c2 */
MAC::MAC()
{
	for (int i = 0; i < 6; ++i)
		_bytes[i] = 0;
}

/* 0x8100f5d2 */
MAC::MAC(const unsigned char *bytes)
{
	std::memmove(_bytes, bytes, sizeof(_bytes));
}

/* 0x8100f5e0 */
MAC &MAC::operator=(const MAC &other)
{
	other.copyTo(_bytes);
	return *this;
}

/* 0x8100f5f0 */
bool MAC::operator==(const MAC &other) const
{
	return std::memcmp(_bytes, other._bytes, sizeof(_bytes)) == 0;
}

/* 0x8100f604 */
int MAC::compare(const MAC &other) const
{
	for (int i = 5; i >= 0; --i) {
		if (_bytes[i] > other._bytes[i])
			return 1;
		if (_bytes[i] < other._bytes[i])
			return -1;
	}
	return 0;
}

/* 0x8100f636 */
bool MAC::operator<(const MAC &other) const
{
	return compare(other) < 0;
}

/* 0x8100f640 */
std::string MAC::toString() const
{
	char buf[16];
	SPI::snprintf(buf, 13, "%02X%02X%02X%02X%02X%02X",
		_bytes[5], _bytes[4], _bytes[3], _bytes[2], _bytes[1], _bytes[0]);
	return std::string(buf);
}

/* 0x8100f6c0 */
const unsigned char *MAC::raw() const
{
	return _bytes;
}

/* 0x8100f6c2 */
uint64_t MAC::toUint64() const
{
	uint64_t value = 0;
	std::memmove(&value, _bytes, sizeof(_bytes));
	return value;
}

} /* namespace WPS */
