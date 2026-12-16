/*
 * psp2io_static.c: direct SceIofilemgr I/O backend and _sceLibcInit/_sceLibcTerm for
 * modules that statically link SceLibc without FIOS2 (such as liblocation_dolce_provider
 * and liblocation_provider).
 */
#include <errno.h>
#include <sceerror.h>
#include <kernel/iofilemgr.h>
#include <kernel/processmgr.h>

#include "psp2io.h"
#include "libc_internal.h"

SceUID _StdinFd;
SceUID _StdoutFd;
SceUID _StderrFd;

static inline int sceErrorToErrno(int err)
{
	int e = EIO;

	if (SCE_ERROR_FACILITY(err) == SCE_ERROR_FACILITY_ERRNO)
		e = (unsigned short)err;
	return e;
}

int _Write(int fd, const void *buf, size_t nbyte)
{
	int res;

	if (fd == 1) {
		fd = _StdoutFd;
		if (fd < 0)
			return _NOT_OPEN;
	}
	if (fd == 2) {
		fd = _StderrFd;
		if (fd < 0)
			return _NOT_OPEN;
	}
	res = sceIoWrite(fd, buf, nbyte);
	if (res < 0) {
		errno = sceErrorToErrno(res);
		return -1;
	}
	return res;
}

int _Read(int fd, void *buf, size_t nbyte)
{
	int res;

	if (fd == 0) {
		fd = _StdinFd;
		if (fd < 0)
			return _NOT_OPEN;
	}
	res = sceIoRead(fd, buf, nbyte);
	if (res < 0) {
		errno = sceErrorToErrno(res);
		return -1;
	}
	return res;
}

long long _Lseek(int fd, long long offset, int whence)
{
	SceOff res = sceIoLseek(fd, offset, whence);

	if (res < 0) {
		errno = sceErrorToErrno((int)res);
		return -1;
	}
	return res;
}

int _Close(int fd)
{
	int res;

	if (fd < 3)
		return 0;
	res = sceIoClose(fd);
	if (res < 0) {
		errno = sceErrorToErrno(res);
		return -1;
	}
	return res;
}

int remove(const char *filename)
{
	int res = sceIoRemove(filename);

	if (res < 0) {
		errno = sceErrorToErrno(res);
		return -1;
	}
	return res;
}

void _sceLibcInit(void)
{
	_MallocInit();
	_InitLocks();
	_InitStdFiles();
	_StdinFd = sceKernelGetStdin();
	_StdoutFd = sceKernelGetStdout();
	_StderrFd = sceKernelGetStderr();
}

void _sceLibcTerm(void)
{
	_Fcloseall(0);
	_TermLocks();
	_MallocTerm();
}
