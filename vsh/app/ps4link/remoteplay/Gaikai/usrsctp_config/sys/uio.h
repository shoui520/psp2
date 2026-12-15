#ifndef GAIKAI_USRSCTP_SYS_UIO_H
#define GAIKAI_USRSCTP_SYS_UIO_H

#include <sys/types.h>

#define UIO_MAXIOV 1024

struct iovec {
	void  *iov_base;
	size_t iov_len;
};

#endif
