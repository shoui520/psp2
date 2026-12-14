/*
 * <aio.h> of the CP's C library: asynchronous input and output (libsonyrt). The control
 * block's layout and the numbers are libsonyrt's own, read from the library.
 */

#ifndef _AIO_H_
#define _AIO_H_

#include <sys/types.h>
#include <sys/signal.h>
#include <sys/time.h>

/* aio_cancel()'s answers */
#define	AIO_ALLDONE	0
#define	AIO_CANCELED	1
#define	AIO_NOTCANCELED	2

/* aio_lio_opcode of a lio_listio() entry */
#define	LIO_READ	0
#define	LIO_WRITE	1
#define	LIO_NOP		2

/* lio_listio()'s modes */
#define	LIO_NOWAIT	3
#define	LIO_WAIT	4

struct aiocb {
	int		aio_fildes;
	void		*aio_buf;
	size_t		aio_nbytes;
	volatile int	aio_reqprio;
	struct sigevent	aio_sigevent;
	volatile int	aio_lio_opcode;
	/* the library's own: aio_error()'s and aio_return()'s answers */
	int		__aio_error;
	int		__aio_return;
	off_t		aio_offset;
	off64_t		__aio_offset64;
};

/* the same block, with the offset the 64-bit calls read */
struct aiocb64 {
	int		aio_fildes;
	void		*aio_buf;
	size_t		aio_nbytes;
	volatile int	aio_reqprio;
	struct sigevent	aio_sigevent;
	volatile int	aio_lio_opcode;
	int		__aio_error;
	int		__aio_return;
	off_t		__aio_offset32;
	off64_t		aio_offset;
};

__BEGIN_DECLS
int	aio_cancel(int, struct aiocb *);
int	aio_error(const struct aiocb *);
int	aio_fsync(int, struct aiocb *);
int	aio_read(struct aiocb *);
ssize_t	aio_return(struct aiocb *);
int	aio_suspend(const struct aiocb *const [], int, const struct timespec *);
int	aio_write(struct aiocb *);
int	lio_listio(int, struct aiocb *const [], int, struct sigevent *);

int	aio_cancel64(int, struct aiocb64 *);
int	aio_error64(const struct aiocb64 *);
int	aio_fsync64(int, struct aiocb64 *);
int	aio_read64(struct aiocb64 *);
ssize_t	aio_return64(struct aiocb64 *);
int	aio_suspend64(const struct aiocb64 *const [], int, const struct timespec *);
int	aio_write64(struct aiocb64 *);
int	lio_listio64(int, struct aiocb64 *const [], int, struct sigevent *);
__END_DECLS

#endif /* !_AIO_H_ */
