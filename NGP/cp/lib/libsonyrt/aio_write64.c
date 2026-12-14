/*
 * aio_write64(): a write at a 64-bit offset as a request.
 */

#include "aio_request.h"

int
aio_write64(struct aiocb64 *aiocb)
{
	int result = 0;

	if (aiocb == NULL) {
		errno = EINVAL;
		return -1;
	}
	if (aio_check64(aiocb) == -1)
		return -1;
	aiocb->__aio_return = 0;
	if (aiocb->aio_lio_opcode != (LIO_WRITE | AIO_OPCODE_OFFSET64))
		aiocb->aio_lio_opcode = (LIO_WRITE | AIO_OPCODE_OFFSET64);
	aiocb->__aio_error = EINPROGRESS;
	if (aio_request_enqueue((struct aiocb *)aiocb) == NULL)
		result = -1;
	return result;
}
