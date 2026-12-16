#ifndef MANX_DNS_PREFETCH_H
#define MANX_DNS_PREFETCH_H

namespace Manx {
namespace DNSPrefetch {

void initialize();
void finalize();
void addDNSResolveRequest(const char *hostname, void (*callback)());

} // namespace DNSPrefetch
} // namespace Manx

#endif /* MANX_DNS_PREFETCH_H */
