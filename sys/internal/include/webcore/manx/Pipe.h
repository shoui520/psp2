#ifndef MANX_PIPE_H
#define MANX_PIPE_H

#include <kernel/threadmgr.h>

namespace Manx {

class PipePool {
public:
	struct Slot {
		SceUID pipe[2][2];
	};

	bool init();
	bool create(int *server, int *client);
	bool read(int handle, unsigned char *buf, unsigned int size, unsigned int *readSize);
	bool write(int handle, const unsigned char *buf, unsigned int size, unsigned int *writtenSize);
	void close(int handle);

	static PipePool *get();

	SceKernelLwMutexWork m_mutex;
	Slot m_slots[32];
};

namespace Pipe {

typedef int Handle;

bool create(Handle *server, Handle *client);
bool read(Handle handle, unsigned char *buf, unsigned int size, unsigned int *readSize);
bool write(Handle handle, const unsigned char *buf, unsigned int size, unsigned int *writtenSize);
void close(Handle handle);

} // namespace Pipe

} // namespace Manx

extern "C" SceUID ScePsp2Compat_24A4D0BD(Manx::PipePool *pool, int handle, bool isWrite);

#endif /* MANX_PIPE_H */
