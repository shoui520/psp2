/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): GraphMem OS memory block helper.
 */
#ifndef PANORAMA_MEM_BLOCK_H
#define PANORAMA_MEM_BLOCK_H

#include <stddef.h>
#include <stdint.h>

struct PanoramaMemBlock {
	void *m_addr;
	size_t m_size;

	PanoramaMemBlock();
	~PanoramaMemBlock();

	int Alloc(const char *name, size_t size, bool cdram, size_t align);
	int Free();
};

#endif /* PANORAMA_MEM_BLOCK_H */
