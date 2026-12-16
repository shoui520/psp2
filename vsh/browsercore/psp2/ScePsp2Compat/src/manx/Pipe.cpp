#include <manx/Pipe.h>
#include <manx/GlobalStorage.h>
#include <kernel/threadmgr.h>
#include <algorithm>
#include <stdio.h>

extern "C" {
SceUID sceKernelOpenMsgPipe(const char *name);
int sceKernelCloseMsgPipe(SceUID uid);

char *ScePsp2Compat_C6797113(int slot, char *buf, bool isServer)
{
	snprintf(buf, 0x20, "SceManxPipePool%c%x", isServer ? 'S' : 'C', slot);
	return buf;
}

SceUID ScePsp2Compat_24A4D0BD(Manx::PipePool *pool, int handle, bool isWrite)
{
	int isClient = (handle & 1) == 0;
	int slot = handle >> 16;

	sceKernelLockLwMutex(&pool->m_mutex, 1, 0);
	SceUID uid = pool->m_slots[slot].pipe[isWrite ? 0 : 1][isClient];
	if (isClient && uid == -1) {
		char name[32];
		ScePsp2Compat_C6797113(slot, name, !isWrite);
		uid = sceKernelOpenMsgPipe(name);
		if (uid >= 0)
			pool->m_slots[slot].pipe[isWrite ? 0 : 1][isClient] = uid;
	}
	sceKernelUnlockLwMutex(&pool->m_mutex, 1);
	return uid;
}
}

namespace Manx {

static const unsigned int kPipeMaxWriteSize = 0x400;

bool PipePool::create(int *server, int *client)
{
	int slot = -1;
	*server = -1;
	*client = -1;

	sceKernelLockLwMutex(&m_mutex, 1, 0);
	for (int i = 0; i < 32; ++i) {
		if (m_slots[i].pipe[0][0] == -1 && m_slots[i].pipe[1][0] == -1) {
			slot = i;
			break;
		}
	}

	if (slot != -1) {
		char name[32];
		ScePsp2Compat_C6797113(slot, name, true);
		SceUID pipeS = sceKernelCreateMsgPipe(name, 64, 396, 0x400, 0);
		ScePsp2Compat_C6797113(slot, name, false);
		SceUID pipeC = sceKernelCreateMsgPipe(name, 64, 396, 0x400, 0);
		if ((pipeS | pipeC) >= 0) {
			m_slots[slot].pipe[0][0] = pipeS;
			m_slots[slot].pipe[1][0] = pipeC;
		} else {
			if (pipeS >= 0)
				sceKernelDeleteMsgPipe(pipeS);
			if (pipeC >= 0)
				sceKernelDeleteMsgPipe(pipeC);
			slot = -1;
		}
	}

	sceKernelUnlockLwMutex(&m_mutex, 1);
	if (slot == -1)
		return false;

	*server = (slot << 16) | 1;
	*client = slot << 16;
	return true;
}

PipePool *PipePool::get()
{
	GlobalStorage *storage = GlobalStorage::get();
	if (storage)
		return reinterpret_cast<PipePool *>(storage->pipeArea);
	return 0;
}

bool Pipe::create(Handle *server, Handle *client)
{
	PipePool *pool = PipePool::get();
	if (pool)
		return pool->create(server, client);
	return false;
}

bool PipePool::read(int handle, unsigned char *buf, unsigned int size, unsigned int *readSize)
{
	SceUID uid = ScePsp2Compat_24A4D0BD(this, handle, false);
	if (uid < 0)
		return false;

	unsigned int received = 0;
	int ret = sceKernelTryReceiveMsgPipe(uid, buf, size, 0, &received);
	*readSize = received;
	return ret >= 0;
}

bool Pipe::read(Handle handle, unsigned char *buf, unsigned int size, unsigned int *readSize)
{
	PipePool *pool = PipePool::get();
	if (pool)
		return pool->read(handle, buf, size, readSize);
	return false;
}

bool PipePool::write(int handle, const unsigned char *buf, unsigned int size, unsigned int *writtenSize)
{
	SceUID uid = ScePsp2Compat_24A4D0BD(this, handle, true);
	if (uid < 0)
		return false;

	unsigned int sent = 0;
	unsigned int chunk = std::min(size, kPipeMaxWriteSize);
	int ret = sceKernelSendMsgPipe(uid, buf, chunk, 1, &sent, 0);
	*writtenSize = sent;
	return ret >= 0;
}

bool Pipe::write(Handle handle, const unsigned char *buf, unsigned int size, unsigned int *writtenSize)
{
	PipePool *pool = PipePool::get();
	if (pool)
		return pool->write(handle, buf, size, writtenSize);
	return false;
}

void PipePool::close(int handle)
{
	sceKernelLockLwMutex(&m_mutex, 1, 0);
	int side = (handle & 1) == 0 ? 1 : 0;
	int slot = handle >> 16;
	sceKernelCloseMsgPipe(m_slots[slot].pipe[0][side]);
	sceKernelCloseMsgPipe(m_slots[slot].pipe[1][side]);
	m_slots[slot].pipe[0][side] = -1;
	m_slots[slot].pipe[1][side] = -1;
	sceKernelUnlockLwMutex(&m_mutex, 1);
}

void Pipe::close(Handle handle)
{
	PipePool *pool = PipePool::get();
	if (pool)
		pool->close(handle);
}

bool PipePool::init()
{
	if (sceKernelCreateLwMutex(&m_mutex, "SceManxPipePoolSlots", 0x2002, 0, 0) < 0)
		return false;

	sceKernelLockLwMutex(&m_mutex, 1, 0);
	for (int i = 0; i < 32; ++i) {
		m_slots[i].pipe[0][0] = -1;
		m_slots[i].pipe[0][1] = -1;
		m_slots[i].pipe[1][0] = -1;
		m_slots[i].pipe[1][1] = -1;
	}
	sceKernelUnlockLwMutex(&m_mutex, 1);
	return true;
}

} // namespace Manx
