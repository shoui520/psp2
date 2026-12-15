#include "IpAddress.h"
#include "GaikaiSocket.h"

#include <string.h>

Ipv6Address Ipv6Address::operator&(const Ipv6Address &other) const
{
	Ipv6Address result;
	memset(&result, 0, sizeof(result));
	for (int i = 0; i < 16; ++i) {
		result.bytes[i] = bytes[i] & other.bytes[i];
	}
	return result;
}

Ipv6Address &Ipv6Address::operator&=(const Ipv6Address &other)
{
	for (int i = 0; i < 16; ++i) {
		bytes[i] &= other.bytes[i];
	}
	return *this;
}

bool Ipv6Address::operator<(const Ipv6Address &other) const
{
	int i = 0;
	while (bytes[i] == other.bytes[i] && i < 15) {
		++i;
	}
	return bytes[i] < other.bytes[i];
}

bool Ipv6Address::operator==(const Ipv6Address &other) const
{
	return memcmp(bytes, other.bytes, sizeof(bytes)) == 0;
}

IpAddress::IpAddress()
	: m_addr(0)
{
}

IpAddress::IpAddress(const IpAddress &other)
	: m_addr(other.m_addr)
{
}

IpAddress::IpAddress(const SceNetInAddr &addr)
	: m_addr(addr.s_addr)
{
}

IpAddress &IpAddress::operator=(const SceNetInAddr &addr)
{
	m_addr = addr.s_addr;
	return *this;
}

bool IpAddress::isZero() const
{
	return m_addr == 0;
}

int IpAddress::getFamily() const
{
	return 1;
}

const void *IpAddress::getAddr() const
{
	return &m_addr;
}

bool IpAddress::operator<(const IpAddress &other) const
{
	return m_addr < other.m_addr;
}

bool IpAddress::operator==(const IpAddress &other) const
{
	return m_addr == other.m_addr;
}

std::ostream &operator<<(std::ostream &os, const IpAddress &addr)
{
	return os << GaikaiSocket::ipToString(addr);
}
