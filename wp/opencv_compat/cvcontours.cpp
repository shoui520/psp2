/* Sony built OpenCV 2.1.0 without C++ exceptions; the sole try/catch(...) in cvFindContours is stripped. */
#include "_cv.h"
#define try if (1)
#define catch(...) else if (0)
#define throw
#include "../../../contrib/opencv-2.1.0/src/cv/cvcontours.cpp"
