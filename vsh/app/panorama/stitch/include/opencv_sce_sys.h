#ifndef OPENCV_SCE_SYS_H
#define OPENCV_SCE_SYS_H

/* PSP2 OpenCV 2.4.3 system.cpp delta (sprintf_s used) */
#define __STDC_WANT_LIB_EXT1__ 1
#include <stdio.h>
#define sprintf(buf, ...) sprintf_s((buf), sizeof(buf), __VA_ARGS__)

#ifdef __cplusplus
extern "C" {
#endif
unsigned long long sceKernelGetProcessTimeWide(void);
#ifdef __cplusplus
}
#endif

#endif /* OPENCV_SCE_SYS_H */
