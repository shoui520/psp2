/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): GraphMem OS memory block helper.
 */
#include "panorama_mem_block.h"

#include <string.h>
#include <graphics/graphmem/graphmem.h>
#include <kernel.h>

using namespace paf;

PanoramaMemBlock::PanoramaMemBlock()
	: m_addr(NULL),
	  m_size(0)
{
}

PanoramaMemBlock::~PanoramaMemBlock()
{
}

int PanoramaMemBlock::Free()
{
	if (m_addr != NULL) {
		GraphMem::FreeOSMemory(GraphMem::DeviceType_SystemMemory, m_addr);
		m_addr = NULL;
	}
	m_size = 0;
	return 0;
}

int PanoramaMemBlock::Alloc(const char *name, size_t size, bool cdram, size_t align)
{
	Free();

	SceKernelAllocMemBlockOpt memOpt;
	memset(&memOpt, 0, sizeof(memOpt));
	SceKernelAllocMemBlockOpt *optPtr = NULL;

	if (cdram) {
		memOpt.size = sizeof(memOpt);
		memOpt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
		memOpt.alignment = 0x200000;
		optPtr = &memOpt;
	} else if (align != 0) {
		memOpt.size = sizeof(memOpt);
		memOpt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
		memOpt.alignment = align;
		optPtr = &memOpt;
	}

	GraphMem::Option opt;
	opt.type = cdram ? GraphMem::Option::MemoryType_Phycont : GraphMem::Option::MemoryType_Default;
	opt.memblock_option = optPtr;
	opt.gpu_map_type = GraphMem::Option::GpuMapType_Default;
	opt.gpu_map_attrib = 1 | 2;
	opt.gpu_usse_offset = 0;
	opt.report_error = false;

	m_addr = GraphMem::AllocOSMemory(GraphMem::DeviceType_SystemMemory, size, name, &opt);
	if (m_addr == NULL) {
		m_size = 0;
		return -1;
	}
	m_size = size;
	return 0;
}
