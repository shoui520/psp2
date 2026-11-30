/*
 * glibc's <kernel-features.h>, for the kernel the library runs on (Linux 2.6.23): what its
 * ARM sources ask about.
 */
#ifndef _KERNEL_FEATURES_H_
#define _KERNEL_FEATURES_H_

/* mmap2() is there (since 2.3.31) */
#define __ASSUME_MMAP2_SYSCALL	1
/* the real-time signal calls are there (since 2.1.68) */
#define __ASSUME_REALTIME_SIGNALS	1
/* signal frames have the layout of 2.6.18 */
#define __ASSUME_SIGFRAME_V2	1

#endif /* _KERNEL_FEATURES_H_ */
