#include <manx/NetworkUtility.h>

namespace {

struct PaMarkerState {
	int fd;
	~PaMarkerState() {}
};

static PaMarkerState s_paMarkerState = { -1 };

} // namespace

namespace Manx {

void NetworkUtility::setPrivilegedNetworkBandwidth(BandwidthMode)
{
}

} // namespace Manx

extern "C" {

int pa_push_marker(void)
{
	return 0;
}

int pa_pop_marker(void)
{
	return 0;
}

int pa_sync(void)
{
	return 0;
}

} // extern "C"
