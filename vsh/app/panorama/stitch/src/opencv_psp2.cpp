#include <opencv2/core/core.hpp>

extern "C" void SceStitcherCoreAdapter_D164056C(int *outRet, int *target, int value, int *outPrev);

namespace cv {

int _interlockedExchangeAdd(int *addr, int delta)
{
	int prev = 0;
	int err = 0;
	SceStitcherCoreAdapter_D164056C(&err, addr, delta, &prev);
	return prev;
}

static int s_stitchError = -1;

void setStitchError(int err)
{
	s_stitchError = err;
}

int getStitchError()
{
	return s_stitchError;
}

} // namespace cv
