/*
 * musiccore_bufpool.h: preallocated decode/IO buffer pool manager for
 * musiccore_plugin (3.650.011-CEX: 0x811D35F0..0x811D3963).
 */
#ifndef MUSICCORE_BUFPOOL_H
#define MUSICCORE_BUFPOOL_H

#include <stddef.h>
#include <stdint.h>

class MusicCoreBufSlot {
public:
	MusicCoreBufSlot(int index, int kind, void *buf, uint32_t size)
		: m_index(index),
		  m_inUse(0),
		  m_kind(kind),
		  m_buf(buf),
		  m_size(size)
	{}
	virtual ~MusicCoreBufSlot() {}

	int m_index;		/* +0x04 */
	uint8_t m_inUse;	/* +0x08 */
	uint8_t m_pad[3];	/* +0x09 */
	int m_kind;		/* +0x0C */
	void *m_buf;		/* +0x10 */
	uint32_t m_size;	/* +0x14 */
};

class MusicCoreBufPoolMgr {
public:
	MusicCoreBufPoolMgr();
	virtual ~MusicCoreBufPoolMgr();

	static MusicCoreBufPoolMgr *GetInstance();

	int Destroy();
	int Init();
	void *AllocKind0();
	int FreeKind0(void *ptr);
	void *AllocKind1();
	int FreeKind1(void *ptr);
	void *AllocKind2(int kind);
	int FreeKind2(void *ptr);

private:
	void *m_backing;			/* +0x04 */
	MusicCoreBufSlot *m_slots0[2];		/* +0x08 */
	MusicCoreBufSlot *m_slots1[8];		/* +0x10 */
	MusicCoreBufSlot *m_slots2[5];		/* +0x30 */
};

#endif /* MUSICCORE_BUFPOOL_H */
