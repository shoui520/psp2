/* Sony built OpenCV 2.1.0 without C++ exceptions; flann.hpp's unused load() throw is disabled. */
#include "_cxcore.h"
#define throw (void)
#include "../../../contrib/opencv-2.1.0/src/cxcore/cxflann.cpp"
