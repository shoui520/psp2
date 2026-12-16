#ifndef MANX_NETWORK_UTILITY_H
#define MANX_NETWORK_UTILITY_H

namespace Manx {

class NetworkUtility {
public:
	enum BandwidthMode {
		BandwidthModeDefault = 0,
		BandwidthModePrivileged = 1,
	};

	static void setPrivilegedNetworkBandwidth(BandwidthMode mode);
};

} // namespace Manx

#endif /* MANX_NETWORK_UTILITY_H */
