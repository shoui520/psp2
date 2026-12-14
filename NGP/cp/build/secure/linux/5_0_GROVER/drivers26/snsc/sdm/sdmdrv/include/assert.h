/* the SDM driver's build of OpenSSL's AES: no assertions in the kernel */
#ifndef SDMDRV_ASSERT_H
#define SDMDRV_ASSERT_H
#define assert(e)	((void)0)
#endif
