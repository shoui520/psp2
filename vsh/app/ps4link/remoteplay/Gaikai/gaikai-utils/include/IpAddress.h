#ifndef GAIKAI_UTILS_IP_ADDRESS_H
#define GAIKAI_UTILS_IP_ADDRESS_H

#include <stdint.h>
#include <net.h>
#include <ostream>

struct Ipv6Address {
	uint8_t bytes[16];

	Ipv6Address operator&(const Ipv6Address &other) const;
	Ipv6Address &operator&=(const Ipv6Address &other);
	bool operator<(const Ipv6Address &other) const;
	bool operator==(const Ipv6Address &other) const;
};

class IpAddress {
public:
	IpAddress();
	IpAddress(const IpAddress &other);
	explicit IpAddress(const SceNetInAddr &addr);
	IpAddress &operator=(const SceNetInAddr &addr);

	bool isZero() const;
	int getFamily() const;
	const void *getAddr() const;

	bool operator<(const IpAddress &other) const;
	bool operator==(const IpAddress &other) const;

#ifdef GAIKAI_NO_IPV6
	uint32_t m_addr;
#else
	union {
		uint32_t m_addr;
		Ipv6Address m_addr6;
	};
#endif
};

std::ostream &operator<<(std::ostream &os, const IpAddress &addr);

#endif
