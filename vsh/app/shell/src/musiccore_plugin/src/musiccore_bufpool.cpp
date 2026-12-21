/*
 * musiccore_bufpool.cpp: preallocated decode/IO buffer pool manager for
 * musiccore_plugin (3.650.011-CEX: 0x811D35F0..0x811D3963).
 */
#include "musiccore_bufpool.h"
#include "musiccore_heap.h"
#include <std/new>

extern "C" void *sce_paf_memset(void *dst, int c, SceSize n);

#define MUSICCORE_BUF_ERR_FAIL   ((int)0x8FFF0002u)
#define MUSICCORE_BUF_ERR_NO_MEM ((int)0x8FFF0004u)

static MusicCoreBufPoolMgr g_musicCoreBufPoolMgr;

/* 0x811D35F0 */
MusicCoreBufPoolMgr::MusicCoreBufPoolMgr()
	: m_backing(NULL)
{
	sce_paf_memset(m_slots0, 0, sizeof(m_slots0));
	sce_paf_memset(m_slots1, 0, sizeof(m_slots1));
	sce_paf_memset(m_slots2, 0, sizeof(m_slots2));
}

/* 0x811D3630 */
int MusicCoreBufPoolMgr::Destroy()
{
	for (int i = 0; i < 2; ++i) {
		if (m_slots0[i] != NULL) {
			delete m_slots0[i];
			m_slots0[i] = NULL;
		}
	}
	for (int i = 0; i < 8; ++i) {
		if (m_slots1[i] != NULL) {
			delete m_slots1[i];
			m_slots1[i] = NULL;
		}
	}
	for (int i = 0; i < 5; ++i) {
		if (m_slots2[i] != NULL) {
			delete m_slots2[i];
			m_slots2[i] = NULL;
		}
	}
	if (m_backing != NULL) {
		delete[] static_cast<uint8_t *>(m_backing);
		m_backing = NULL;
	}
	return 0;
}

/* 0x811D369C */
MusicCoreBufPoolMgr::~MusicCoreBufPoolMgr()
{
	Destroy();
}

/* 0x811D36D8 */
MusicCoreBufPoolMgr *MusicCoreBufPoolMgr::GetInstance()
{
	return &g_musicCoreBufPoolMgr;
}

/* 0x811D36E4 */
int MusicCoreBufPoolMgr::Init()
{
	int ret = 0;
	uint8_t *cursor = static_cast<uint8_t *>(musicCoreMalloc(0x1ABEC0u));
	m_backing = cursor;

	for (int i = 0; i < 2; ++i) {
		void *mem = musicCoreMalloc(sizeof(MusicCoreBufSlot));
		MusicCoreBufSlot *slot = NULL;
		if (mem != NULL)
			slot = new (mem) MusicCoreBufSlot(i, 0, cursor, 0x84800u);
		m_slots0[i] = slot;
		if (slot == NULL) {
			ret = MUSICCORE_BUF_ERR_NO_MEM;
			break;
		}
		cursor += 0x84800u;
	}

	for (int i = 0; i < 8; ++i) {
		void *mem = musicCoreMalloc(sizeof(MusicCoreBufSlot));
		MusicCoreBufSlot *slot = NULL;
		if (mem != NULL)
			slot = new (mem) MusicCoreBufSlot(i, 1, cursor, 0x8040u);
		m_slots1[i] = slot;
		if (slot == NULL) {
			ret = MUSICCORE_BUF_ERR_NO_MEM;
			break;
		}
		cursor += 0x8040u;
	}

	for (int i = 0; i < 5; ++i) {
		int kind = i + 2;
		uint32_t rawSize = 0;
		switch (kind) {
		case 2: rawSize = 0x3D400u; break;
		case 3: rawSize = 0x20800u; break;
		case 4: rawSize = 0x4000u;  break;
		case 5: rawSize = 0x4C0u;   break;
		case 6: rawSize = 0xC00u;   break;
		default: break;
		}
		uint32_t alignedSize = ((rawSize - 1u) & ~7u) + 8u;
		void *mem = musicCoreMalloc(sizeof(MusicCoreBufSlot));
		MusicCoreBufSlot *slot = NULL;
		if (mem != NULL)
			slot = new (mem) MusicCoreBufSlot(i, kind, cursor, alignedSize);
		m_slots2[i] = slot;
		if (slot == NULL)
			return MUSICCORE_BUF_ERR_NO_MEM;
		cursor += alignedSize;
	}
	return ret;
}

/* 0x811D3824 */
void *MusicCoreBufPoolMgr::AllocKind0()
{
	void *result = NULL;
	for (int i = 0; i < 2; ++i) {
		MusicCoreBufSlot *slot = m_slots0[i];
		if (slot == NULL)
			break;
		if (slot->m_inUse == 0) {
			result = slot->m_buf;
			uint32_t size = slot->m_size;
			if (result != NULL && size != 0) {
				slot->m_inUse = 1;
				sce_paf_memset(result, 0, size);
			}
			return result;
		}
	}
	return result;
}

/* 0x811D3854 */
int MusicCoreBufPoolMgr::FreeKind0(void *ptr)
{
	for (int i = 0; i < 2; ++i) {
		MusicCoreBufSlot *slot = m_slots0[i];
		if (slot == NULL)
			break;
		if (slot->m_buf == ptr) {
			slot->m_inUse = 0;
			return 0;
		}
	}
	return MUSICCORE_BUF_ERR_FAIL;
}

/* 0x811D3880 */
void *MusicCoreBufPoolMgr::AllocKind1()
{
	void *result = NULL;
	for (int i = 0; i < 8; ++i) {
		MusicCoreBufSlot *slot = m_slots1[i];
		if (slot == NULL)
			break;
		if (slot->m_inUse == 0) {
			result = slot->m_buf;
			uint32_t size = slot->m_size;
			if (result != NULL && size != 0) {
				slot->m_inUse = 1;
				sce_paf_memset(result, 0, size);
			}
			return result;
		}
	}
	return result;
}

/* 0x811D38B0 */
int MusicCoreBufPoolMgr::FreeKind1(void *ptr)
{
	for (int i = 0; i < 8; ++i) {
		MusicCoreBufSlot *slot = m_slots1[i];
		if (slot == NULL)
			break;
		if (slot->m_buf == ptr) {
			slot->m_inUse = 0;
			return 0;
		}
	}
	return MUSICCORE_BUF_ERR_FAIL;
}

/* 0x811D38DC */
void *MusicCoreBufPoolMgr::AllocKind2(int kind)
{
	void *result = NULL;
	for (int i = 0; i < 5; ++i) {
		MusicCoreBufSlot *slot = m_slots2[i];
		if (slot->m_kind == kind) {
			result = slot->m_buf;
			uint32_t size = slot->m_size;
			if (result != NULL && size != 0) {
				slot->m_inUse = 1;
				sce_paf_memset(result, 0, size);
			}
			return result;
		}
	}
	return result;
}

/* 0x811D390C */
int MusicCoreBufPoolMgr::FreeKind2(void *ptr)
{
	for (int i = 0; i < 5; ++i) {
		MusicCoreBufSlot *slot = m_slots2[i];
		if (slot == NULL)
			return MUSICCORE_BUF_ERR_FAIL;
		if (slot->m_buf == ptr) {
			slot->m_inUse = 0;
			return 0;
		}
	}
	return 0;
}
