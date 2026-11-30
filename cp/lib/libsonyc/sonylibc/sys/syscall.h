/*
 * The system-call stubs the library keeps to itself (sys/syscalls.list, "hidden"): the
 * kernel's calls behind functions the library writes in C.
 */
#ifndef _SONYLIBC_SYS_SYSCALL_H_
#define _SONYLIBC_SYS_SYSCALL_H_

#include <sys/types.h>

struct statfs;
struct timeval;

#define SYSCALL_HIDDEN	__attribute__((__visibility__("hidden")))

int	__syscall_fstatfs(int, struct statfs *) SYSCALL_HIDDEN;
int	__syscall_ioctl(int, unsigned long, void *) SYSCALL_HIDDEN;
int	__syscall_mknod(const char *, mode_t, dev_t) SYSCALL_HIDDEN;
int	__syscall_set_tls(void *) SYSCALL_HIDDEN;
int	__syscall_setresgid(gid_t, gid_t, gid_t) SYSCALL_HIDDEN;
int	__syscall_setresuid(uid_t, uid_t, uid_t) SYSCALL_HIDDEN;
int	__syscall_utimes(const char *, const struct timeval *) SYSCALL_HIDDEN;

#endif /* _SONYLIBC_SYS_SYSCALL_H_ */
