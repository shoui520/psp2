/*
 * libsonyc: <sys/klog.h>, the kernel's message buffer.
 */
#ifndef _SYS_KLOG_H_
#define _SYS_KLOG_H_

#include <sys/cdefs.h>

__BEGIN_DECLS
int	klogctl(int, char *, int);
__END_DECLS

#endif /* _SYS_KLOG_H_ */
