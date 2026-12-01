/*
 * aio_fsync(): a file's data written out, as a request.
 */

#include "aio_request.h"

int
aio_fsync(int op, struct aiocb *aiocb)
{
	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	if (fcntl(aiocb->aio_fildes, F_GETFL) < 0) {
		errno = EBADF;
		return -1;
	}
	if (op != O_SYNC) {
		errno = EINVAL;
		return -1;
	}
	aiocb->aio_lio_opcode = AIO_OPCODE_SYNC;
	aiocb->aio_reqprio = 0;
	if (aio_request_enqueue(aiocb) == NULL)
		return -1;
	return 0;
}
