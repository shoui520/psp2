#include <manx/DNSPrefetch.h>

namespace Manx {
namespace DNSPrefetch {

void initialize()
{
}

void finalize()
{
}

void addDNSResolveRequest(const char *hostname, void (*callback)())
{
	(void)hostname;
	(void)callback;
}

} // namespace DNSPrefetch
} // namespace Manx
