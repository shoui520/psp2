/*
 * The AVC decoder component: see be_avcdec.h.
 */
#include <stdint.h>
#include <scetypes.h>
#include <videodec.h>
#include <avcdec.h>
#include <codecengine.h>
#include <kernel/sysmem/memblock.h>
#include "be_avcdec.h"
#include "be_au_desc.h"
#include "be_auman.h"
#include "be_avcdec_property.h"
#include "be_cc_component.h"
#include "be_codec_property.h"
#include "be_mport_property.h"
#include "be_vframebuf_property.h"

BePropertySet *g_beAvcdecCapabilities;

/* The video decoder library's memory, when it is the codec engine's. */
static SceUIntVAddr g_beAvcdecLibraryMemory;

/* The sample aspect ratios aspect_ratio_idc 0 to 16 stand for. */
static const struct BeAvcSampleAspectRatio {
	uint16_t width;
	uint16_t height;
} g_beAvcSampleAspectRatios[] = {
	{ 0, 0 }, { 1, 1 }, { 12, 11 }, { 10, 11 }, { 16, 11 }, { 40, 33 }, { 24, 11 }, { 20, 11 },
	{ 32, 11 }, { 80, 33 }, { 18, 11 }, { 15, 11 }, { 64, 33 }, { 160, 99 }, { 4, 3 }, { 3, 2 },
	{ 2, 1 }
};

/* aspect_ratio_idc: the stream carries the ratio itself */
#define BE_AVC_ASPECT_RATIO_EXTENDED	255

static BeAvComponent *beAvcdecCreate(int kind, BePropertySet *properties);
static int beAvcdecThreadEntry(SceSize argSize, void *argBlock);

BeAvcdec::BeAvcdec()
{
	m_inPort = 0;
	m_outPort = 0;
	m_mutex = 0;
	m_thread = 0;
	m_flags = 0;
	m_keyFound = false;
	m_memBlock = -1;
	m_unmapBlock = -1;
	m_frameMemory = 0;
	m_bitrate = 0;
	m_seekMode = BE_AVCDEC_SEEK_MODE;
	m_decodeMode = 0;
	m_libraryInitialized = false;
	m_kind = BE_KIND_AVCDEC;
	g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
}

bool BeAvcdec::Close()
{
	int result;

	if (m_thread != 0) {
		m_flags = 0;
		m_mutex->Lock();
		m_mutex->Signal(BE_AVCDEC_COND_PLAYING);
		m_mutex->Signal(BE_AVCDEC_COND_FLUSHING);
		m_mutex->Signal(BE_AVCDEC_COND_FLUSHED);
		m_mutex->Signal(1);
		m_mutex->Signal(BE_AVCDEC_COND_PAUSED);
		m_mutex->Unlock();
		beOsThreadJoin(m_thread);
		m_thread = 0;
	}
	if (m_inPort != 0) {
		delete m_inPort;
		m_inPort = 0;
	}
	if (m_outPort != 0) {
		delete m_outPort;
		m_outPort = 0;
	}
	if (m_mutex != 0) {
		delete m_mutex;
		m_mutex = 0;
	}
	m_owner = 0;
	if (m_properties != 0)
		delete m_properties;
	m_properties = 0;
	m_aus.Term(true);
	sceAvcdecDeleteDecoder(&m_ctrl);
	if (m_libraryInitialized) {
		m_libraryInitialized = false;
		sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
	}
	result = 0;
	if (m_unmapBlock > 0) {
		if (g_beAvcdecLibraryMemory != 0)
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, g_beAvcdecLibraryMemory);
		if (m_frameMemory != 0)
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_frameMemory);
		result = sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
		m_unmapBlock = -1;
		m_frameMemory = 0;
		g_beAvcdecLibraryMemory = 0;
	}
	if (m_memBlock > 0) {
		sceKernelFreeMemBlock(m_memBlock);
		m_memBlock = -1;
	}
	return result == 0;
}

BeAvcdec::~BeAvcdec()
{
	Close();
}

bool BeAvcdec::CreateDecoder(BeEventListener *owner)
{
	BeProperty *refFramesProperty = m_properties->Find("avc-refframes");
	BeProperty *maxHeightProperty = m_properties->Find("avc-max-height");
	BeProperty *maxWidthProperty = m_properties->Find("avc-max-width");
	BeProperty *memBlockTypeProperty = m_properties->Find("avc-memblock-type");
	BeProperty *unmapMemProperty = m_properties->Find("avc-initwith-unmapmem");
	BeProperty *priorityProperty;
	BeProperty *stackSizeProperty;
	SceUInt32 refFrames = BE_AVCDEC_REF_FRAMES;
	SceUInt32 memBlockType = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW;
	SceUInt32 height = BE_AVCDEC_MAX_HEIGHT;
	SceUInt32 width = BE_AVCDEC_MAX_WIDTH;
	int priority;
	SceSize stackSize;

	if (refFramesProperty != 0 && refFramesProperty->GetValue(0) != 0)
		refFrames = refFramesProperty->GetValue(0)->value.uint32Value;
	if (maxHeightProperty != 0 && maxHeightProperty->GetValue(0) != 0)
		height = maxHeightProperty->GetValue(0)->value.uint32Value;
	height = (height + 15) & ~15;
	if (maxWidthProperty != 0 && maxWidthProperty->GetValue(0) != 0)
		width = maxWidthProperty->GetValue(0)->value.uint32Value;
	width = (width + 15) & ~15;
	if (memBlockTypeProperty != 0 && memBlockTypeProperty->GetValue(0) != 0)
		memBlockType = memBlockTypeProperty->GetValue(0)->value.uint32Value;
	if (unmapMemProperty != 0 && unmapMemProperty->GetValue(0) != 0 &&
	    unmapMemProperty->GetValue(0)->value.uint8Value == 1) {
		/* the frame memory is the codec engine's */
		SceKernelAllocMemBlockOpt opt;
		SceSize blockSize;
		void *base;

		g_beClibMemset(&m_query, 0, sizeof(m_query));
		g_beClibMemset(&m_info, 0, sizeof(m_info));
		m_query.horizontal = width;
		m_query.vertical = height;
		m_query.numOfRefFrames = refFrames;
		if (sceAvcdecQueryDecoderMemSize(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_query, &m_info) < 0)
			return false;
		opt.size = sizeof(opt);
		opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
		switch (memBlockType) {
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW:
			opt.alignment = 0x100000;
			break;
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW:
			opt.alignment = 0x100000;
			break;
		default:
			opt.alignment = 0x1000;
			break;
		}
		blockSize = (m_info.frameMemSize + opt.alignment + 0x1FFF) & ~(opt.alignment - 1);
		if (memBlockType == SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW)
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType, blockSize, 0);
		else
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType, blockSize, &opt);
		if (m_memBlock < 0)
			return false;
		base = 0;
		if (sceKernelGetMemBlockBase(m_memBlock, &base) < 0 || base == 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		m_unmapBlock = sceCodecEngineOpenUnmapMemBlock(base, blockSize);
		if (m_unmapBlock < 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		m_frameMemory = sceCodecEngineAllocMemoryFromUnmapMemBlock(m_unmapBlock, m_info.frameMemSize,
									   BE_AVCDEC_FRAME_ALIGN);
		if (m_frameMemory == 0) {
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_unmapBlock = -1;
			m_frameMemory = 0;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		m_ctrl.handle = 0;
		m_ctrl.frameBuf.pBuf = (void *)m_frameMemory;
		m_ctrl.frameBuf.size = m_info.frameMemSize;
		if (sceAvcdecCreateDecoder(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_ctrl, &m_query) < 0) {
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_frameMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_unmapBlock = -1;
			m_frameMemory = 0;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		priorityProperty = m_properties->Find("thread-prio");
		stackSizeProperty = m_properties->Find("thread-stacksize");
		priority = BE_AVCDEC_THREAD_PRIORITY;
		stackSize = BE_AVCDEC_THREAD_STACK_SIZE;
		if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
			priority = priorityProperty->GetValue(0)->value.int32Value;
		if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
			stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
		m_flags = BE_AVCDEC_RUNNING;
		m_owner = owner;
		if (!m_aus.Init(BE_AVCDEC_AU_COUNT, BeAvcdecAu::Delete)) {
			/* Sony's: the library this function never initialized is terminated here */
			sceAvcdecDeleteDecoder(&m_ctrl);
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_frameMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_unmapBlock = -1;
			m_frameMemory = 0;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			m_flags = 0;
			return false;
		}
		m_keyFound = false;
		m_thread = beOsThreadCreate("SceBeAvcDecThread", beAvcdecThreadEntry, this, stackSize);
		if (m_thread < 0) {
			m_aus.Term(true);
			sceAvcdecDeleteDecoder(&m_ctrl);
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_frameMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_unmapBlock = -1;
			m_frameMemory = 0;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			m_thread = 0;
			m_flags = 0;
			return false;
		}
		beOsSetThreadPriority(m_thread, priority);
	} else {
		SceKernelAllocMemBlockOpt opt;
		void *base;

		g_beClibMemset(&m_query, 0, sizeof(m_query));
		g_beClibMemset(&m_info, 0, sizeof(m_info));
		m_query.horizontal = width;
		m_query.vertical = height;
		m_query.numOfRefFrames = refFrames;
		if (sceAvcdecQueryDecoderMemSize(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_query, &m_info) < 0)
			return false;
		opt.size = sizeof(opt);
		opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
		switch (memBlockType) {
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW:
			opt.alignment = 0x100000;
			break;
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW:
			opt.alignment = 0x100000;
			break;
		default:
			opt.alignment = 0x1000;
			break;
		}
		m_info.frameMemSize = (m_info.frameMemSize + opt.alignment - 1) & ~(opt.alignment - 1);
		if (memBlockType == SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW)
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType,
							    m_info.frameMemSize, 0);
		else
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType,
							    m_info.frameMemSize, &opt);
		if (m_memBlock < 0)
			return false;
		base = 0;
		if (sceKernelGetMemBlockBase(m_memBlock, &base) < 0 || base == 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		m_ctrl.handle = 0;
		m_ctrl.frameBuf.pBuf = base;
		m_ctrl.frameBuf.size = m_info.frameMemSize;
		if (sceAvcdecCreateDecoder(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_ctrl, &m_query) < 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		priorityProperty = m_properties->Find("thread-prio");
		stackSizeProperty = m_properties->Find("thread-stacksize");
		priority = BE_AVCDEC_THREAD_PRIORITY;
		stackSize = BE_AVCDEC_THREAD_STACK_SIZE;
		if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
			priority = priorityProperty->GetValue(0)->value.int32Value;
		if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
			stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
		m_flags = BE_AVCDEC_RUNNING;
		m_owner = owner;
		if (!m_aus.Init(BE_AVCDEC_AU_COUNT, BeAvcdecAu::Delete)) {
			sceAvcdecDeleteDecoder(&m_ctrl);
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			m_flags = 0;
			return false;
		}
		m_keyFound = false;
		m_thread = beOsThreadCreate("SceBeAvcDecThread", beAvcdecThreadEntry, this, stackSize);
		if (m_thread < 0) {
			m_aus.Term(true);
			sceAvcdecDeleteDecoder(&m_ctrl);
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			m_thread = 0;
			m_flags = 0;
			return false;
		}
		beOsSetThreadPriority(m_thread, priority);
	}
	m_seekMode = BE_AVCDEC_SEEK_MODE;
	return true;
}

bool BeAvcdec::InitLibraryAndCreateDecoder(BeEventListener *owner)
{
	BeProperty *refFramesProperty = m_properties->Find("avc-refframes");
	BeProperty *maxHeightProperty = m_properties->Find("avc-max-height");
	BeProperty *maxWidthProperty = m_properties->Find("avc-max-width");
	BeProperty *memBlockTypeProperty = m_properties->Find("avc-memblock-type");
	BeProperty *unmapMemProperty = m_properties->Find("avc-initwith-unmapmem");
	BeProperty *priorityProperty;
	BeProperty *stackSizeProperty;
	SceVideodecQueryInitInfo initInfo;
	SceUInt32 refFrames = BE_AVCDEC_REF_FRAMES;
	bool unmapMem = false;
	SceUInt32 memBlockType = SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW;
	SceUInt32 height = BE_AVCDEC_MAX_HEIGHT;
	SceUInt32 width = BE_AVCDEC_MAX_WIDTH;
	int priority;
	SceSize stackSize;

	if (refFramesProperty != 0 && refFramesProperty->GetValue(0) != 0)
		refFrames = refFramesProperty->GetValue(0)->value.uint32Value;
	if (maxHeightProperty != 0 && maxHeightProperty->GetValue(0) != 0)
		height = maxHeightProperty->GetValue(0)->value.uint32Value;
	height = (height + 15) & ~15;
	if (maxWidthProperty != 0 && maxWidthProperty->GetValue(0) != 0)
		width = maxWidthProperty->GetValue(0)->value.uint32Value;
	width = (width + 15) & ~15;
	if (memBlockTypeProperty != 0 && memBlockTypeProperty->GetValue(0) != 0)
		memBlockType = memBlockTypeProperty->GetValue(0)->value.uint32Value;
	if (unmapMemProperty != 0 && unmapMemProperty->GetValue(0) != 0 &&
	    unmapMemProperty->GetValue(0)->value.uint8Value == 1)
		unmapMem = true;
	g_beClibMemset(&initInfo, 0, sizeof(initInfo));
	initInfo.hwAvc.size = sizeof(initInfo.hwAvc);
	initInfo.hwAvc.horizontal = width;
	initInfo.hwAvc.vertical = height;
	initInfo.hwAvc.numOfRefFrames = refFrames;
	initInfo.hwAvc.numOfStreams = 1;
	g_beClibMemset(&m_ctrl, 0, sizeof(m_ctrl));
	sceAvcdecSetInterlacedStreamMode(SCE_VIDEODEC_TYPE_HW_AVCDEC, SCE_AVCDEC_INTERLACED_STREAM_MODE_ENABLE);
	if (!unmapMem) {
		SceKernelAllocMemBlockOpt opt;
		void *base;

		if (sceVideodecInitLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC, &initInfo) < 0)
			return false;
		g_beClibMemset(&m_query, 0, sizeof(m_query));
		g_beClibMemset(&m_info, 0, sizeof(m_info));
		m_query.horizontal = width;
		m_query.vertical = height;
		m_query.numOfRefFrames = refFrames;
		if (sceAvcdecQueryDecoderMemSize(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_query, &m_info) < 0) {
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			return false;
		}
		opt.size = sizeof(opt);
		opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
		switch (memBlockType) {
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW:
			opt.alignment = 0x100000;
			break;
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW:
			opt.alignment = 0x100000;
			break;
		default:
			opt.alignment = 0x1000;
			break;
		}
		m_info.frameMemSize = (m_info.frameMemSize + opt.alignment - 1) & ~(opt.alignment - 1);
		if (memBlockType == SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW)
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType,
							    m_info.frameMemSize, 0);
		else
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType,
							    m_info.frameMemSize, &opt);
		if (m_memBlock < 0) {
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			return false;
		}
		base = 0;
		if (sceKernelGetMemBlockBase(m_memBlock, &base) < 0 || base == 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			return false;
		}
		m_ctrl.handle = 0;
		m_ctrl.frameBuf.pBuf = base;
		m_ctrl.frameBuf.size = m_info.frameMemSize;
		if (sceAvcdecCreateDecoder(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_ctrl, &m_query) < 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			return false;
		}
		priorityProperty = m_properties->Find("thread-prio");
		stackSizeProperty = m_properties->Find("thread-stacksize");
		priority = BE_AVCDEC_THREAD_PRIORITY;
		stackSize = BE_AVCDEC_THREAD_STACK_SIZE;
		if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
			priority = priorityProperty->GetValue(0)->value.int32Value;
		if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
			stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
		m_flags = BE_AVCDEC_RUNNING;
		m_owner = owner;
		if (!m_aus.Init(BE_AVCDEC_AU_COUNT, BeAvcdecAu::Delete)) {
			sceAvcdecDeleteDecoder(&m_ctrl);
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			m_flags = 0;
			return false;
		}
		m_keyFound = false;
		m_thread = beOsThreadCreate("SceBeAvcDecThread", beAvcdecThreadEntry, this, stackSize);
		if (m_thread < 0) {
			m_aus.Term(true);
			sceAvcdecDeleteDecoder(&m_ctrl);
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			m_thread = 0;
			m_flags = 0;
			return false;
		}
		beOsSetThreadPriority(m_thread, priority);
	} else {
		/* the library's memory and the frame memory are the codec engine's */
		SceVideodecMemInfo memInfo;
		SceVideodecCtrl libraryCtrl;
		SceKernelAllocMemBlockOpt opt;
		SceSize blockSize;
		void *base;

		if (sceVideodecQueryMemSize(SCE_VIDEODEC_TYPE_HW_AVCDEC, &initInfo, &memInfo) < 0)
			return false;
		g_beClibMemset(&m_query, 0, sizeof(m_query));
		g_beClibMemset(&m_info, 0, sizeof(m_info));
		m_query.horizontal = width;
		m_query.vertical = height;
		m_query.numOfRefFrames = refFrames;
		if (sceAvcdecQueryDecoderMemSize(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_query, &m_info) < 0)
			return false;
		opt.size = sizeof(opt);
		opt.attr = SCE_KERNEL_ALLOC_MEMBLOCK_ATTR_HAS_ALIGNMENT;
		switch (memBlockType) {
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW:
			opt.alignment = 0x100000;
			break;
		case SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW:
			opt.alignment = 0x100000;
			break;
		default:
			opt.alignment = 0x1000;
			break;
		}
		blockSize = (m_info.frameMemSize + memInfo.memSize + opt.alignment + 0x1FFF) & ~(opt.alignment - 1);
		if (memBlockType == SCE_KERNEL_MEMBLOCK_TYPE_USER_MAIN_PHYCONT_NC_RW)
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType, blockSize, 0);
		else
			m_memBlock = sceKernelAllocMemBlock("SceBeAvcDecBufBlock", memBlockType, blockSize, &opt);
		if (m_memBlock < 0)
			return false;
		base = 0;
		if (sceKernelGetMemBlockBase(m_memBlock, &base) < 0 || base == 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		m_unmapBlock = sceCodecEngineOpenUnmapMemBlock(base, blockSize);
		if (m_unmapBlock < 0) {
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		g_beAvcdecLibraryMemory = sceCodecEngineAllocMemoryFromUnmapMemBlock(m_unmapBlock, memInfo.memSize,
										     BE_AVCDEC_LIBRARY_ALIGN);
		if (g_beAvcdecLibraryMemory == 0) {
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_unmapBlock = -1;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		libraryCtrl.vaContext = g_beAvcdecLibraryMemory;
		libraryCtrl.contextSize = memInfo.memSize;
		if (sceVideodecInitLibraryWithUnmapMem(SCE_VIDEODEC_TYPE_HW_AVCDEC, &libraryCtrl, &initInfo) < 0) {
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, g_beAvcdecLibraryMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			g_beAvcdecLibraryMemory = 0;
			m_unmapBlock = -1;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			return false;
		}
		m_frameMemory = sceCodecEngineAllocMemoryFromUnmapMemBlock(m_unmapBlock, m_info.frameMemSize,
									   BE_AVCDEC_FRAME_ALIGN);
		if (m_frameMemory == 0) {
			if (g_beAvcdecLibraryMemory != 0)
				sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, g_beAvcdecLibraryMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_frameMemory = 0;
			g_beAvcdecLibraryMemory = 0;
			m_unmapBlock = -1;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			return false;
		}
		m_ctrl.handle = 0;
		m_ctrl.frameBuf.pBuf = (void *)m_frameMemory;
		m_ctrl.frameBuf.size = m_info.frameMemSize;
		if (sceAvcdecCreateDecoder(SCE_VIDEODEC_TYPE_HW_AVCDEC, &m_ctrl, &m_query) < 0) {
			if (g_beAvcdecLibraryMemory != 0)
				sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, g_beAvcdecLibraryMemory);
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_frameMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_frameMemory = 0;
			g_beAvcdecLibraryMemory = 0;
			m_unmapBlock = -1;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			return false;
		}
		priorityProperty = m_properties->Find("thread-prio");
		stackSizeProperty = m_properties->Find("thread-stacksize");
		priority = BE_AVCDEC_THREAD_PRIORITY;
		stackSize = BE_AVCDEC_THREAD_STACK_SIZE;
		if (priorityProperty != 0 && priorityProperty->GetValue(0) != 0)
			priority = priorityProperty->GetValue(0)->value.int32Value;
		if (stackSizeProperty != 0 && stackSizeProperty->GetValue(0) != 0)
			stackSize = stackSizeProperty->GetValue(0)->value.uint32Value;
		m_flags = BE_AVCDEC_RUNNING;
		m_owner = owner;
		if (!m_aus.Init(BE_AVCDEC_AU_COUNT, BeAvcdecAu::Delete)) {
			sceAvcdecDeleteDecoder(&m_ctrl);
			if (g_beAvcdecLibraryMemory != 0)
				sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, g_beAvcdecLibraryMemory);
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_frameMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_frameMemory = 0;
			g_beAvcdecLibraryMemory = 0;
			m_unmapBlock = -1;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			m_flags = 0;
			return false;
		}
		m_keyFound = false;
		m_thread = beOsThreadCreate("SceBeAvcDecThread", beAvcdecThreadEntry, this, stackSize);
		if (m_thread < 0) {
			m_aus.Term(true);
			sceAvcdecDeleteDecoder(&m_ctrl);
			if (g_beAvcdecLibraryMemory != 0)
				sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, g_beAvcdecLibraryMemory);
			sceCodecEngineFreeMemoryFromUnmapMemBlock(m_unmapBlock, m_frameMemory);
			sceCodecEngineCloseUnmapMemBlock(m_unmapBlock);
			m_frameMemory = 0;
			g_beAvcdecLibraryMemory = 0;
			m_unmapBlock = -1;
			sceKernelFreeMemBlock(m_memBlock);
			m_memBlock = -1;
			sceVideodecTermLibrary(SCE_VIDEODEC_TYPE_HW_AVCDEC);
			m_thread = 0;
			m_flags = 0;
			return false;
		}
		beOsSetThreadPriority(m_thread, priority);
	}
	m_seekMode = BE_AVCDEC_SEEK_MODE;
	m_libraryInitialized = true;
	return true;
}

bool BeAvcdec::Open(BePropertySet *properties, BeEventListener *owner)
{
	if (g_beAvcdecCapabilities != 0)
		g_beAvcdecCapabilities->AcceptsAll(properties);
	m_inPort = 0;
	m_outPort = 0;
	m_properties = new BePropertySet;
	if (m_properties == 0)
		return false;
	if (!m_properties->Init()) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	if (!properties->CopyTo(m_properties)) {
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	m_mutex = new BeMutex;
	if (m_mutex == 0 || m_mutex->Create(BE_AVCDEC_COND_COUNT) < 0) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	properties->Find("avc-initwith-unmapmem");
	if (!InitLibraryAndCreateDecoder(owner)) {
		if (m_mutex != 0) {
			delete m_mutex;
			m_mutex = 0;
		}
		if (m_properties != 0)
			delete m_properties;
		m_properties = 0;
		return false;
	}
	m_decodeMode = 0;
	return true;
}

bool BeAvcdec::OnPayloadArrived(int count, BePortBase *port)
{
	return port == m_inPort || port == 0;
}

bool BeAvcdec::OnPayloadTaken(int count, BePortBase *port)
{
	return port == m_outPort || port == 0;
}

bool BeAvcdec::OnPortMessage(BePortBase *port)
{
	return port == m_inPort || port == 0;
}

BePortBase *BeAvcdec::CreatePort(BePropertySet *properties)
{
	BeProperty *kind;
	BeMportNoProperty *number;
	BeAvcdecInPort *inPort;
	BeAvcdecOutPort *outPort;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT) {
		inPort = 0;
		if (m_inPort == 0) {
			inPort = beAvcdecInPortCreate(this);
			if (inPort != 0) {
				if (!inPort->Open(this, properties)) {
					delete inPort;
					return 0;
				}
				number = new BeMportNoProperty;
				if (number != 0 && number->Set(0) && inPort->AddProperty(number)) {
					m_inPort = inPort;
				} else {
					delete inPort;
					inPort = 0;
					if (number != 0)
						delete number;
				}
			}
		}
		return inPort;
	}
	outPort = 0;
	if (m_outPort == 0) {
		outPort = beAvcdecOutPortCreate(this);
		if (outPort != 0) {
			if (!outPort->Open(this, properties)) {
				delete outPort;
				return 0;
			}
			number = new BeMportNoProperty;
			if (number != 0 && number->Set(0) && outPort->AddProperty(number)) {
				m_outPort = outPort;
			} else {
				delete outPort;
				outPort = 0;
				if (number != 0)
					delete number;
			}
		}
	}
	return outPort;
}

BePortBase *BeAvcdec::GetPort(BePropertySet *properties)
{
	BeProperty *kind;
	BeProperty *number;
	BePortBase *port = 0;

	if (properties == 0)
		return 0;
	kind = properties->Find("mportkind");
	if (kind == 0)
		return 0;
	number = properties->Find("mportno");
	if (number != 0 && kind->GetValueCount() == 1 && number->GetValueCount() == 1 &&
	    kind->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32 &&
	    number->GetValue(0)->type == BE_PROPERTY_TYPE_UINT32) {
		if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_INPUT &&
		    number->GetValue(0)->value.uint32Value == 0) {
			port = m_inPort;
			if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
				return 0;
		} else if (kind->GetValue(0)->value.uint32Value == BE_MPORT_KIND_OUTPUT &&
			   number->GetValue(0)->value.uint32Value == 0) {
			port = m_outPort;
			if (port != 0 && !port->GetProperties()->AcceptsAll(properties))
				return 0;
		}
	}
	return port;
}

static inline void beAvcdecInportCapabilitiesDestroy(void)
{
	if (g_beAvcdecInportCapabilities != 0) {
		delete g_beAvcdecInportCapabilities;
		g_beAvcdecInportCapabilities = 0;
	}
}

static inline void beAvcdecOutportCapabilitiesDestroy(void)
{
	if (g_beAvcdecOutportCapabilities != 0) {
		delete g_beAvcdecOutportCapabilities;
		g_beAvcdecOutportCapabilities = 0;
	}
}

/*
 * The input port's capabilities, made on first use: any port number and kind, access units,
 * no data cap.
 */
static inline BePropertySet *beAvcdecInportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeMportNoProperty *number;
	BeMportKindProperty *kind;
	BeAvDataIdProperty *dataId;
	BeMportDataCapProperty *dataCap;

	if (g_beAvcdecInportCapabilities == 0) {
		g_beAvcdecInportCapabilities = new BePropertySet;
		if (g_beAvcdecInportCapabilities == 0)
			return 0;
		if (!g_beAvcdecInportCapabilities->Init()) {
			beAvcdecInportCapabilitiesDestroy();
			return 0;
		}
		capabilities = g_beAvcdecInportCapabilities;
		if (capabilities == 0)
			return 0;
		do {
			number = new BeMportNoProperty;
			if (number == 0)
				break;
			if (!number->SetSupported() || !capabilities->Add(number)) {
				delete number;
				break;
			}
			kind = new BeMportKindProperty;
			if (kind == 0)
				break;
			if (!kind->SetSupported() || !capabilities->Add(kind)) {
				delete kind;
				break;
			}
			dataId = new BeAvDataIdProperty;
			if (dataId == 0)
				break;
			if (!dataId->Set(BE_AVDATAID_ACESUNIT) || !capabilities->Add(dataId)) {
				delete dataId;
				break;
			}
			dataCap = new BeMportDataCapProperty;
			if (dataCap == 0)
				break;
			if (!dataCap->Set(0) || !capabilities->Add(dataCap)) {
				delete dataCap;
				break;
			}
			return g_beAvcdecInportCapabilities;
		} while (0);
		beAvcdecInportCapabilitiesDestroy();
		return 0;
	}
	return g_beAvcdecInportCapabilities;
}

/*
 * The output port's capabilities, made on first use: any port number, kind, frame buffer size
 * and largest width and height; video frames, no data cap.
 */
static inline BePropertySet *beAvcdecOutportCapabilitiesGet(void)
{
	BePropertySet *capabilities;
	BeProperty *portProperty;
	BeProperty *property;

	if (g_beAvcdecOutportCapabilities == 0) {
		g_beAvcdecOutportCapabilities = new BePropertySet;
		do {
			if (g_beAvcdecOutportCapabilities == 0)
				break;
			if (!g_beAvcdecOutportCapabilities->Init()) {
				beAvcdecOutportCapabilitiesDestroy();
				break;
			}
			capabilities = g_beAvcdecOutportCapabilities;
			do {
				if (capabilities == 0)
					break;
				portProperty = new BeMportNoProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportNoProperty *>(portProperty)->SetSupported() ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeMportKindProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportKindProperty *>(portProperty)->SetSupported() ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeAvDataIdProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_VFRAME) ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				portProperty = new BeMportDataCapProperty;
				if (portProperty == 0)
					break;
				if (!static_cast<BeMportDataCapProperty *>(portProperty)->Set(0) ||
				    !capabilities->Add(portProperty)) {
					delete portProperty;
					break;
				}
				do {
					property = new BeVframebufSizeProperty;
					if (property == 0 ||
					    !static_cast<BeVframebufSizeProperty *>(property)->SetSupported() ||
					    !g_beAvcdecOutportCapabilities->Add(property))
						break;
					property = new BeAvcMaxWidthProperty;
					if (property == 0 ||
					    !static_cast<BeAvcMaxWidthProperty *>(property)->SetSupported() ||
					    !g_beAvcdecOutportCapabilities->Add(property))
						break;
					property = new BeAvcMaxHeightProperty;
					if (property == 0 ||
					    !static_cast<BeAvcMaxHeightProperty *>(property)->SetSupported() ||
					    !g_beAvcdecOutportCapabilities->Add(property))
						break;
					return g_beAvcdecOutportCapabilities;
				} while (0);
				beAvcdecOutportCapabilitiesDestroy();
				if (property != 0)
					delete property;
				return 0;
			} while (0);
			beAvcdecOutportCapabilitiesDestroy();
		} while (0);
		return 0;
	}
	return g_beAvcdecOutportCapabilities;
}

BeComponentCreator beAvcdecComponentRegister(void)
{
	BePropertyValue priorities[2];
	BePropertyValue stackSizes[2];
	BeProperty *property;

	if (beAvcdecInportCapabilitiesGet() == 0)
		return 0;
	if (beAvcdecOutportCapabilitiesGet() == 0) {
		beAvcdecInportCapabilitiesDestroy();
		return 0;
	}
	if (g_beAvcdecCapabilities == 0) {
		g_beAvcdecCapabilities = new BePropertySet;
		if (g_beAvcdecCapabilities == 0 || !g_beAvcdecCapabilities->Init()) {
			if (g_beAvcdecCapabilities != 0)
				delete g_beAvcdecCapabilities;
			g_beAvcdecCapabilities = 0;
			return 0;
		}
		/*
		 * the decoder id, the stream's limits, the pixel type, thread priority and stack size
		 * ranges, the frame memory's kind and place, the wait for room in the decoder
		 */
		do {
			property = new BeAvcVdecProperty;
			if (property == 0 || !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeAvcRefFramesProperty;
			if (property == 0 ||
			    !static_cast<BeAvcRefFramesProperty *>(property)->SetSupported() ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeAvcMaxWidthProperty;
			if (property == 0 ||
			    !static_cast<BeAvcMaxWidthProperty *>(property)->SetSupported() ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeAvcMaxHeightProperty;
			if (property == 0 ||
			    !static_cast<BeAvcMaxHeightProperty *>(property)->SetSupported() ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeVdecPixelTypeProperty;
			if (property == 0 ||
			    !static_cast<BeVdecPixelTypeProperty *>(property)->SetSupported() ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeThreadPrioProperty;
			if (property == 0)
				break;
			priorities[0].type = BE_PROPERTY_TYPE_INT32;
			priorities[0].value.int32Value = 191;
			priorities[1].type = BE_PROPERTY_TYPE_INT32;
			priorities[1].value.int32Value = 1;
			if (!property->Set("thread-prio", BE_PROPERTY_KIND_RANGE_REVERSED, priorities, 2) ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeThreadStackSizeProperty;
			if (property == 0)
				break;
			stackSizes[0].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[0].value.uint32Value = 0x2000;
			stackSizes[1].type = BE_PROPERTY_TYPE_UINT32;
			stackSizes[1].value.uint32Value = 0x40000;
			if (!property->Set("thread-stacksize", BE_PROPERTY_KIND_RANGE, stackSizes, 2) ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeAvcMemBlockTypeProperty;
			if (property == 0 ||
			    !static_cast<BeAvcMemBlockTypeProperty *>(property)->SetSupported() ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeAvcInitWithUnmapMemProperty;
			if (property == 0 ||
			    !static_cast<BeAvcInitWithUnmapMemProperty *>(property)->SetSupported() ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			property = new BeAvcAuInsertWaitProperty;
			if (property == 0 ||
			    !static_cast<BeAvcAuInsertWaitProperty *>(property)->SetSupported() ||
			    !g_beAvcdecCapabilities->Add(property))
				break;
			if (beComponentRegister(BE_KIND_AVCDEC, beAvcdecCreate, g_beAvcdecCapabilities) == true)
				return beAvcdecCreate;
			return 0;
		} while (0);
		if (property != 0)
			delete property;
		if (g_beAvcdecCapabilities != 0)
			delete g_beAvcdecCapabilities;
		g_beAvcdecCapabilities = 0;
		return 0;
	}
	return 0;
}

void beAvcdecComponentUnregister(void)
{
	beComponentUnregister(BE_KIND_AVCDEC);
	if (g_beAvcdecCapabilities != 0) {
		delete g_beAvcdecCapabilities;
		g_beAvcdecCapabilities = 0;
	}
	if (g_beAvcdecInportCapabilities != 0) {
		delete g_beAvcdecInportCapabilities;
		g_beAvcdecInportCapabilities = 0;
	}
	if (g_beAvcdecOutportCapabilities != 0) {
		delete g_beAvcdecOutportCapabilities;
		g_beAvcdecOutportCapabilities = 0;
	}
}

bool BeAvcdec::GetInfo(BeComponentInfo *info)
{
	if (info == 0)
		return false;
	if (info->m_kind != m_kind)
		return false;
	static_cast<BeAvcdecInfo *>(info)->m_bitrate = m_bitrate;
	return true;
}

bool BeAvcdec::HandleMessage(BeMessage *message, BePortBase *port)
{
	bool result;

	if (message == 0)
		return false;
	result = true;
	switch (message->GetId()) {
	case BE_MESSAGE_REPORT_PORTS:
		if (m_outPort != 0 && m_outPort->m_peer == 0) {
			BePortEvent event;

			event.m_data.port = m_outPort;
			event.m_data.descKind = BE_DESC_KIND_VFRAME;
			beComponentSendEvent(this, &event);
		}
		break;
	case BE_MESSAGE_AVCDEC_SET_MODE:
		if (m_mutex != 0) {
			m_mutex->Lock();
			m_decodeMode = static_cast<BeAvcdecModeMessage *>(message)->m_request.mode;
			m_mutex->Unlock();
		} else {
			result = false;
		}
		break;
	case BE_MESSAGE_AVCDEC_GET_MODE:
		if (m_mutex != 0) {
			m_mutex->Lock();
			static_cast<BeAvcdecModeMessage *>(message)->m_request.mode = m_decodeMode;
			m_mutex->Unlock();
		} else {
			result = false;
		}
		break;
	default:
		break;
	}
	return result;
}

SceUInt32 BeAvcdec::GetFrameSize(SceUInt32 pitch, SceUInt32 height, SceUInt32 pixelType)
{
	switch (pixelType) {
	case SCE_AVCDEC_PIXEL_RGBA8888:
	case SCE_AVCDEC_PIXEL_BGRA8888:
		return pitch * height * 4;
	case SCE_AVCDEC_PIXEL_YUV420_RASTER:
	case SCE_AVCDEC_PIXEL_YUV420_PACKED_RASTER:
		return pitch * height * 3 / 2;
	default:
		return pitch * height * 4;
	}
}

SceUInt32 BeAvcdec::GetFramePitch(SceUInt32 width, SceUInt32 pixelType)
{
	SceUInt32 alignment = 16;

	if (pixelType == SCE_AVCDEC_PIXEL_YUV420_RASTER)
		alignment = 32;
	return (width + alignment - 1) & ~(alignment - 1);
}

bool BeAvcdec::HandleCommand(BeMessage *message)
{
	BeSeekMessage *seek;
	bool result;
	int id;

	if (message != 0) {
		result = true;
		id = message->GetId();
		switch (id) {
		case BE_COMMAND_PLAY:
			if (m_mutex != 0) {
				if ((m_flags & BE_AVCDEC_PLAYING) == 0) {
					m_mutex->Lock();
					m_flags |= BE_AVCDEC_COMMAND | BE_AVCDEC_PLAY_REQUEST;
					m_mutex->Wait(BE_AVCDEC_COND_PLAYING, 0);
					m_mutex->Unlock();
					if ((m_flags & BE_AVCDEC_PLAYING) == 0) {
						result = false;
						break;
					}
				}
				if (m_outPort == 0 && m_properties != 0) {
					/* the output port: frames of the pixel type, as large as the stream's limits */
					BePropertySet *portProperties = new BePropertySet;
					BePortEvent event;
					BeProperty *portProperty;
					BeProperty *property;
					SceUInt32 pixelType = 0;
					SceUInt32 width;
					SceUInt32 height;
					SceUInt32 frameSize;
					bool created = false;
					bool added = false;

					if (m_properties->Find("vdec-pixeltype") != 0)
						pixelType = m_properties->Find("vdec-pixeltype")->GetValue(0)->value.uint32Value;
					width = m_query.horizontal;
					height = m_query.vertical;
					frameSize = GetFrameSize(GetFramePitch(width, pixelType), height, pixelType);
					do {
						if (portProperties == 0)
							break;
						if (!portProperties->Init())
							break;
						portProperty = new BeMportKindProperty;
						if (portProperty == 0)
							break;
						if (!static_cast<BeMportKindProperty *>(portProperty)->Set(BE_MPORT_KIND_OUTPUT) ||
						    !portProperties->Add(portProperty)) {
							delete portProperty;
							break;
						}
						portProperty = new BeAvDataIdProperty;
						if (portProperty == 0)
							break;
						if (!static_cast<BeAvDataIdProperty *>(portProperty)->Set(BE_AVDATAID_VFRAME) ||
						    !portProperties->Add(portProperty)) {
							delete portProperty;
							break;
						}
						portProperty = new BeMportDataCapProperty;
						if (portProperty == 0)
							break;
						if (!static_cast<BeMportDataCapProperty *>(portProperty)->Set(0) ||
						    !portProperties->Add(portProperty)) {
							delete portProperty;
							break;
						}
						do {
							property = new BeVframebufSizeProperty;
							if (property == 0 ||
							    !static_cast<BeVframebufSizeProperty *>(property)->Set(frameSize) ||
							    !portProperties->Add(property))
								break;
							property = new BeAvcMaxWidthProperty;
							if (property == 0 ||
							    !static_cast<BeAvcMaxWidthProperty *>(property)->Set(width) ||
							    !portProperties->Add(property))
								break;
							property = new BeAvcMaxHeightProperty;
							if (property == 0 ||
							    !static_cast<BeAvcMaxHeightProperty *>(property)->Set(height) ||
							    !portProperties->Add(property))
								break;
							added = true;
						} while (0);
						if (!added) {
							if (property != 0)
								delete property;
							break;
						}
						if (CreatePort(portProperties) != 0 && m_outPort != 0) {
							event.m_data.port = m_outPort;
							event.m_data.descKind = BE_DESC_KIND_VFRAME;
							beComponentSendEvent(this, &event);
							created = true;
						}
					} while (0);
					if (!created) {
						if (m_outPort != 0) {
							delete m_outPort;
							m_outPort = 0;
						}
						result = false;
					}
					if (portProperties != 0)
						delete portProperties;
				}
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_PAUSE:
			if (m_mutex != 0) {
				if (m_flags & BE_AVCDEC_PLAYING) {
					m_mutex->Lock();
					m_flags |= BE_AVCDEC_COMMAND | BE_AVCDEC_PAUSE_REQUEST;
					m_mutex->Wait(BE_AVCDEC_COND_PAUSED, 0);
					m_mutex->Unlock();
					if (m_flags & BE_AVCDEC_PLAYING)
						result = false;
				}
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_PREPARE:
		case BE_COMMAND_DISCARD:
			break;
		case BE_COMMAND_FLUSH:
			if (m_mutex != 0) {
				m_mutex->Lock();
				m_flags |= BE_AVCDEC_COMMAND | BE_AVCDEC_FLUSH_REQUEST;
				m_mutex->Wait(BE_AVCDEC_COND_FLUSHING, 0);
				m_mutex->Unlock();
			} else {
				result = false;
			}
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
			m_keyFound = false;
			break;
		case BE_COMMAND_SEEK:
			seek = static_cast<BeSeekMessage *>(message);
			if ((seek->m_seek.fields & BE_SEEK_HAS_TIME) || (seek->m_seek.fields & BE_SEEK_HAS_OTHER) ||
			    (seek->m_seek.fields & BE_SEEK_HAS_MODE)) {
				if (m_mutex != 0) {
					m_mutex->Lock();
					m_flags |= BE_AVCDEC_COMMAND | BE_AVCDEC_FLUSH_REQUEST;
					m_mutex->Wait(BE_AVCDEC_COND_FLUSHING, 0);
					m_mutex->Unlock();
				} else {
					result = false;
				}
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
				m_keyFound = false;
			}
			break;
		default:
			break;
		}
		if (m_outPort != 0 && result && m_outPort->m_peer != 0)
			result = BePortBase::SendThrough(m_outPort, message->AddRef());
		switch (id) {
		case BE_COMMAND_PLAY:
		case BE_COMMAND_PAUSE:
		case BE_COMMAND_PREPARE:
		case BE_COMMAND_DISCARD:
			break;
		case BE_COMMAND_FLUSH:
			if (m_inPort != 0)
				m_inPort->DropPayload();
			if (m_outPort != 0)
				m_outPort->DropPayload();
			m_keyFound = false;
			if (m_mutex != 0) {
				m_mutex->Lock();
				m_mutex->Signal(BE_AVCDEC_COND_FLUSHED);
				m_mutex->Unlock();
			} else {
				result = false;
			}
			break;
		case BE_COMMAND_SEEK:
			seek = static_cast<BeSeekMessage *>(message);
			if ((seek->m_seek.fields & BE_SEEK_HAS_TIME) || (seek->m_seek.fields & BE_SEEK_HAS_OTHER) ||
			    (seek->m_seek.fields & BE_SEEK_HAS_MODE)) {
				if (m_inPort != 0)
					m_inPort->DropPayload();
				if (m_outPort != 0)
					m_outPort->DropPayload();
				m_keyFound = false;
				if (m_mutex != 0) {
					m_mutex->Lock();
					m_mutex->Signal(BE_AVCDEC_COND_FLUSHED);
					m_mutex->Unlock();
				} else {
					result = false;
				}
				if (seek->m_seek.fields & BE_SEEK_HAS_MODE)
					m_seekMode = seek->m_seek.mode;
			}
			break;
		default:
			break;
		}
	} else {
		result = false;
	}
	return result;
}

static BeAvComponent *beAvcdecCreate(int kind, BePropertySet *properties)
{
	if (g_beAvcdecCapabilities != 0 && kind == BE_KIND_AVCDEC &&
	    g_beAvcdecCapabilities->AcceptsAll(properties))
		return new BeAvcdec;
	return 0;
}

void BeAvcdec::SetSampleAspectRatio(const SceAvcdecPictureForInterlaced *picture, BeVideoFrameData *frame)
{
	if (picture != 0 && frame != 0) {
		if (picture->info.aspectRatioIdc == BE_AVC_ASPECT_RATIO_EXTENDED) {
			frame->sarWidth = picture->info.sarWidth;
			frame->sarHeight = picture->info.sarHeight;
		} else if (picture->info.aspectRatioIdc >=
			   sizeof(g_beAvcSampleAspectRatios) / sizeof(g_beAvcSampleAspectRatios[0])) {
			frame->sarHeight = 0;
			frame->sarWidth = 0;
		} else {
			frame->sarWidth = g_beAvcSampleAspectRatios[picture->info.aspectRatioIdc].width;
			frame->sarHeight = g_beAvcSampleAspectRatios[picture->info.aspectRatioIdc].height;
		}
	}
}

void BeAvcdec::Run()
{
	void *buffer = 0;
	BePayloadOwner *bufferOwner = 0;
	BePayload *payload;
	int freeCount;
	BeComponentDescRegistry *registry;
	SceUInt32 pixelType;
	SceUInt32 width;
	SceUInt32 height;
	SceUInt32 pitch;
	SceUInt32 frameSize;
	int insertWait;
	int waitCount;
	SceUInt64 measureTime;
	SceUInt64 measureBytes;
	bool ended;

	insertWait = BE_AVCDEC_AU_INSERT_WAIT;
	pixelType = 0;
	if (m_properties != 0 && m_properties->Find("vdec-pixeltype") != 0)
		pixelType = m_properties->Find("vdec-pixeltype")->GetValue(0)->value.uint32Value;
	if (m_properties != 0 && m_properties->Find("avc-au-insert-wait") != 0)
		insertWait = m_properties->Find("avc-au-insert-wait")->GetValue(0)->value.int32Value;
	width = m_query.horizontal;
	height = m_query.vertical;
	pitch = GetFramePitch(width, pixelType);
	frameSize = GetFrameSize(pitch, height, pixelType);
	payload = 0;
	measureTime = 0;
	measureBytes = 0;
	registry = g_beComponentDescRegistry;
	waitCount = 0;
	ended = false;
	while ((m_flags & BE_AVCDEC_RUNNING) && registry != 0) {
		m_mutex->Lock();
		if ((m_flags & BE_AVCDEC_COMMAND) == BE_AVCDEC_COMMAND) {
			if (m_flags & BE_AVCDEC_PLAY_REQUEST) {
				m_flags &= ~BE_AVCDEC_PLAY_REQUEST;
				m_flags |= BE_AVCDEC_PLAYING;
				m_keyFound = false;
				m_mutex->Signal(BE_AVCDEC_COND_PLAYING);
			}
			if (m_flags & BE_AVCDEC_FLUSH_REQUEST) {
				m_flags &= ~BE_AVCDEC_FLUSH_REQUEST;
				sceAvcdecDecodeFlush(&m_ctrl);
				m_aus.Empty();
				m_mutex->Signal(BE_AVCDEC_COND_FLUSHING);
				if (payload != 0) {
					delete payload;
					payload = 0;
				}
				m_keyFound = false;
				m_mutex->Wait(BE_AVCDEC_COND_FLUSHED, 0);
				ended = false;
			}
			if (m_flags & BE_AVCDEC_PAUSE_REQUEST) {
				m_flags &= ~(BE_AVCDEC_PAUSE_REQUEST | BE_AVCDEC_PLAYING);
				m_mutex->Signal(BE_AVCDEC_COND_PAUSED);
			}
			m_flags &= ~BE_AVCDEC_COMMAND;
		}
		m_mutex->Unlock();
		beOsSleepMs(1);
		freeCount = 0;
		if (m_outPort != 0 && !m_outPort->GetFreeCount(&freeCount))
			m_outPort->Flush();
		if ((m_flags & BE_AVCDEC_PLAYING) == 0)
			continue;
		if (m_outPort == 0 || !m_outPort->GetFreeCount(&freeCount))
			continue;
		if (buffer == 0 && m_outPort->m_peer != 0 && m_outPort->m_peer->m_component != 0) {
			BeVideoFrameBufferMessage message;

			message.m_request.pitch = pitch;
			message.m_request.width = width;
			message.m_request.height = height;
			message.m_request.buffer = &buffer;
			message.m_request.size = frameSize;
			message.m_request.pixelType = pixelType;
			message.m_request.owner = &bufferOwner;
			BePortBase::SendThrough(m_outPort, &message);
		}
		if (!ended && payload == 0) {
			m_inPort->Fetch();
			if (!m_inPort->m_paused)
				m_inPort->Pull(&payload, 0);
		}
		if (buffer != 0) {
			SceAvcdecAu au;
			SceAvcdecPictureForInterlaced picture;
			SceAvcdecPictureForInterlaced *pictures;
			SceAvcdecArrayPicture arrayPicture;
			SceUInt8 pictureType;

			g_beClibMemset(&au, 0, sizeof(au));
			g_beClibMemset(&picture, 0, sizeof(picture));
			g_beClibMemset(&arrayPicture, 0, sizeof(arrayPicture));
			pictureType = BE_PICTURE_TYPE_UNKNOWN;
			if (payload != 0) {
				BeAuTimes *times = 0;
				bool stopFirst = false;
				bool retry;
				int error;

				if (payload->m_links != 0) {
					BeComponentLink *links = payload->m_links;
					BeComponentLink *pictureLink = links->FindByKind(BE_DESC_KIND_AU_PICTURE);
					BeComponentLink *auLink = links->FindByKind(BE_DESC_KIND_AU);
					BeComponentLink *sequenceLink = links->FindByKind(BE_DESC_KIND_AU_SEQUENCE);
					BeComponentLink *firstLink = links->FindByKind(BE_DESC_KIND_AU_FIRST);

					/* a new sequence, or a unit decoded on its own: what the decoder holds comes out first */
					if (sequenceLink != 0 || firstLink != 0 || m_decodeMode < 0)
						stopFirst = true;
					if (pictureLink != 0 && pictureLink->m_desc != 0)
						pictureType = static_cast<BeAuPictureDesc *>(pictureLink->m_desc)->m_data.pictureType;
					if (auLink != 0 && auLink->m_desc != 0)
						times = &static_cast<BeAuDesc *>(auLink->m_desc)->m_data.times;
					if (links->FindByKind(BE_DESC_KIND_END) != 0)
						ended = true;
				}
				if (times != 0) {
					au.dts.lower = (SceUInt32)times->dts;
					au.dts.upper = (SceUInt32)(times->dts >> 32);
					au.pts.lower = (SceUInt32)times->pts;
					au.pts.upper = (SceUInt32)(times->pts >> 32);
				} else {
					au.dts.lower = SCE_VIDEODEC_VOID_TIMESTAMP;
					au.dts.upper = SCE_VIDEODEC_VOID_TIMESTAMP;
					au.pts.lower = SCE_VIDEODEC_VOID_TIMESTAMP;
					au.pts.upper = SCE_VIDEODEC_VOID_TIMESTAMP;
				}
				au.es.pBuf = payload->m_data;
				au.es.size = payload->m_size;
				picture.size = sizeof(picture);
				picture.frame.pixelType = pixelType;
				picture.frame.framePitch = pitch;
				picture.frame.frameWidth = width;
				picture.frame.frameHeight = height;
				pictures = &picture;
				arrayPicture.numOfOutput = 0;
				arrayPicture.numOfElm = 1;
				arrayPicture.pPicture = (SceAvcdecPicture **)&pictures;
				picture.frame.pPicture[0] = buffer;
				picture.frame.pPicture[1] = 0;
				if (stopFirst) {
					if (sceAvcdecDecodeStop(&m_ctrl, &arrayPicture) < 0) {
						sceAvcdecDecodeFlush(&m_ctrl);
						m_aus.Empty();
						m_keyFound = false;
						stopFirst = false;
					} else if (arrayPicture.numOfOutput == 0) {
						sceAvcdecDecodeFlush(&m_ctrl);
						m_aus.Empty();
						m_keyFound = false;
						stopFirst = false;
					}
				}
				retry = false;
				if (!stopFirst) {
					if ((SceUInt32)sceAvcdecDecodeAvailableSize(&m_ctrl) >= au.es.size) {
						retry = false;
						waitCount = 0;
					} else {
						/* no room for the unit: it is offered again, a limited number of times */
						au.es.pBuf = 0;
						if (++waitCount >= insertWait) {
							retry = false;
							waitCount = 0;
						} else {
							retry = true;
						}
					}
					error = sceAvcdecDecode(&m_ctrl, &au, &arrayPicture);
					if (error == 0) {
						SceUInt64 now = beOsGetTimeUs();

						measureBytes += au.es.size;
						if (now - measureTime > BE_AVCDEC_BITRATE_PERIOD) {
							m_bitrate = measureBytes * 8000000 / (now - measureTime);
							measureTime = now;
							measureBytes = 0;
						}
					}
					if (error < 0 && error != SCE_AVCDEC_ERROR_ES_BUFFER_FULL) {
						BeDecodeErrorEvent event;

						event.m_data.streamKind = BE_STREAM_KIND_AVC;
						event.m_data.error = error;
						event.m_data.payload = payload;
						beComponentSendEvent(this, &event);
						sceAvcdecDecodeFlush(&m_ctrl);
						m_aus.Empty();
						if (payload != 0) {
							delete payload;
							payload = 0;
						}
						m_keyFound = false;
						continue;
					}
					if (m_seekMode < 0 && arrayPicture.numOfOutput == 0 &&
					    sceAvcdecDecodeStop(&m_ctrl, &arrayPicture) < 0) {
						sceAvcdecDecodeFlush(&m_ctrl);
						m_aus.Empty();
						if (payload != 0) {
							delete payload;
							payload = 0;
						}
						m_keyFound = false;
						continue;
					}
				}
				if (arrayPicture.numOfOutput != 0) {
					SceUInt64 outputPts = ((SceUInt64)picture.info.outputPts.upper << 32) |
							      picture.info.outputPts.lower;
					bool interlaced = picture.frame.pPicture[1] != 0;
					BeAvcdecAu *entry = m_aus.Get(0);
					bool output = true;

					/* an I picture of a progressive stream: the units before it never come out */
					if (!interlaced && entry != 0 && entry->m_pictureType == BE_PICTURE_TYPE_I) {
						while (m_aus.Count() > 1 && entry != 0 && entry->m_links != 0 &&
						       entry->m_links->m_desc != 0 &&
						       entry->m_links->FindByKind(BE_DESC_KIND_AU) != 0) {
							BeAuDesc *auDesc = static_cast<BeAuDesc *>(
								entry->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);

							if (auDesc == 0 || auDesc->m_data.times.pts >= outputPts)
								break;
							m_aus.Remove(entry, true);
							entry = m_aus.Get(0);
						}
					}
					/* nothing goes out before the first I picture */
					if (!m_keyFound) {
						if (entry != 0 && entry->m_pictureType == BE_PICTURE_TYPE_I)
							m_keyFound = true;
						else
							output = false;
					}
					if (output) {
						BePayload *out = new BePayload;
						BeComponentLink *link = registry->Create(BE_DESC_KIND_VFRAME);

						if (out != 0 && link != 0 && link->m_desc != 0) {
							BeVideoFrameDesc *frame = static_cast<BeVideoFrameDesc *>(link->m_desc);
							BeComponentLink *crop;
							BeComponentLink *signal;
							BeComponentLink *fields;

							frame->m_data.pitch = picture.frame.framePitch;
							frame->m_data.cropRight = picture.frame.frameCropRightOffset;
							frame->m_data.cropBottom = picture.frame.frameCropBottomOffset;
							frame->m_data.horizontalSize = picture.frame.horizontalSize;
							frame->m_data.verticalSize = picture.frame.verticalSize;
							frame->m_data.numUnitsInTick = picture.info.numUnitsInTick;
							frame->m_data.timeScale = picture.info.timeScale;
							frame->m_data.pixelType = pixelType;
							SetSampleAspectRatio(&picture, &frame->m_data);
							frame->m_data.fieldCount = 1;
							frame->m_data.fieldOrder = BE_FIELD_ORDER_NONE;
							if (interlaced) {
								if (picture.info.ctType & SCE_AVCDEC_CT_TYPE_BIT_ENABLE_PIC_STRUCT) {
									switch (picture.info.picStruct[0]) {
									case 1:
									case 3:
									case 7:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_TOP_FIRST;
										frame->m_data.fieldCount = 2;
										break;
									case 2:
									case 4:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_BOTTOM_FIRST;
										frame->m_data.fieldCount = 2;
										break;
									case 5:
									case 8:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_TOP_FIRST;
										frame->m_data.fieldCount = 3;
										break;
									case 6:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_BOTTOM_FIRST;
										frame->m_data.fieldCount = 3;
										break;
									default:
										break;
									}
								} else if ((picture.info.ctType & SCE_AVCDEC_CT_TYPE_BIT_ENABLE_CT_TYPE) &&
									   (picture.info.ctType & SCE_AVCDEC_CT_TYPE_BIT_CT_TYPE_FIELD) == 1) {
									frame->m_data.fieldCount = 1;
									frame->m_data.fieldOrder = BE_FIELD_ORDER_TOP_FIRST;
								}
							}
							crop = registry->Create(BE_DESC_KIND_VFRAME_CROP);
							if (crop != 0) {
								if (crop->m_desc != 0) {
									BeVideoCropDesc *cropDesc = static_cast<BeVideoCropDesc *>(crop->m_desc);

									cropDesc->m_data.left = picture.frame.frameCropLeftOffset;
									cropDesc->m_data.right = picture.frame.frameCropRightOffset;
									cropDesc->m_data.top = picture.frame.frameCropTopOffset;
									cropDesc->m_data.bottom = picture.frame.frameCropBottomOffset;
								} else {
									registry->Release(crop);
									crop = 0;
								}
							}
							signal = registry->Create(BE_DESC_KIND_VFRAME_SIGNAL);
							fields = 0;
							if (interlaced)
								fields = registry->Create(BE_DESC_KIND_VFRAME_FIELDS);
							if (signal != 0 && signal->m_desc != 0) {
								BeVideoSignalDesc *signalDesc = static_cast<BeVideoSignalDesc *>(signal->m_desc);

								signalDesc->m_data.count = 1;
								signalDesc->m_data.signals[0].pts = outputPts;
								signalDesc->m_data.signals[0].numUnitsInTick = picture.info.numUnitsInTick;
								signalDesc->m_data.signals[0].timeScale = picture.info.timeScale;
								signalDesc->m_data.signals[0].aspectRatioIdc = picture.info.aspectRatioIdc;
								signalDesc->m_data.signals[0].colourPrimaries = picture.info.colourPrimaries;
								signalDesc->m_data.signals[0].transferCharacteristics =
									picture.info.transferCharacteristics;
								signalDesc->m_data.signals[0].matrixCoefficients = picture.info.matrixCoefficients;
								signalDesc->m_data.signals[0].videoFullRange = picture.info.videoFullRangeFlag;
								if (interlaced && fields != 0 && fields->m_desc != 0) {
									BeVideoFieldsDesc *fieldsDesc =
										static_cast<BeVideoFieldsDesc *>(fields->m_desc);

									fieldsDesc->m_data.picStruct[0] = picture.info.picStruct[0];
									fieldsDesc->m_data.picStruct[1] = picture.info.picStruct[1];
									fieldsDesc->m_data.ctType = picture.info.ctType;
								} else {
									if (fields != 0)
										registry->Release(fields);
									fields = 0;
								}
							} else {
								if (signal != 0)
									registry->Release(signal);
								if (fields != 0)
									registry->Release(fields);
								fields = 0;
								signal = 0;
							}
							if (crop != 0)
								link->Append(crop);
							if (signal != 0)
								link->Append(signal);
							if (fields != 0)
								link->Append(fields);
							if (entry != 0 && entry->m_links != 0) {
								/* a field pair's unit takes the time the decoder gives the picture */
								if (interlaced && entry->m_links->m_desc != 0 &&
								    entry->m_links->FindByKind(BE_DESC_KIND_AU) != 0) {
									BeAuDesc *auDesc = static_cast<BeAuDesc *>(
										entry->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);

									if (auDesc != 0)
										auDesc->m_data.times.pts = outputPts;
								}
								link->Append(registry->Duplicate(entry->m_links));
							}
							if (out->Set(buffer, frameSize, BE_PAYLOAD_FLAG_BORROWED, BE_PAYLOAD_TAG_VFRAME,
								     link, bufferOwner) &&
							    m_outPort->Push(out, 0)) {
								m_outPort->Flush();
								buffer = 0;
								/* the caption data that came with the unit goes to the owner now */
								if (out->m_links != 0 && out->m_links->FindByKind(BE_DESC_KIND_CC_DATA) != 0 &&
								    out->m_links->FindByKind(BE_DESC_KIND_CC_DATA)->m_desc != 0) {
									BeCcDataRefDesc *ccData = static_cast<BeCcDataRefDesc *>(
										out->m_links->FindByKind(BE_DESC_KIND_CC_DATA)->m_desc);

									if (ccData->m_data.component != 0 && ccData->m_data.number != 0) {
										BeCcDeliverMessage message;

										message.m_request.number = ccData->m_data.number;
										if (entry != 0 && entry->m_pictureType == BE_PICTURE_TYPE_I)
											message.m_request.age = 1;
										beComponentDeliver(ccData->m_data.component, &message);
									}
								}
							} else {
								delete out;
								registry->Release(link);
							}
						} else {
							if (out != 0)
								delete out;
							if (link != 0)
								registry->Release(link);
						}
					}
					if (entry != 0)
						m_aus.Remove(entry, true);
				}
				if (!retry && !stopFirst) {
					/* the unit went in: it waits, in the order of the times, for its picture */
					BeAvcdecAu *entry = new BeAvcdecAu;

					if (entry != 0) {
						int position = -1;
						int index;
						bool added;

						entry->m_pictureType = pictureType;
						entry->m_links = 0;
						if (payload->m_links != 0)
							entry->m_links = registry->Duplicate(payload->m_links);
						if (times != 0 && times->pts != (SceUInt64)-1) {
							for (index = 0; index < m_aus.Count(); index++) {
								if (m_aus.Get(index) != 0 && m_aus.Get(index)->m_links != 0 &&
								    m_aus.Get(index)->m_links->m_desc != 0 &&
								    m_aus.Get(index)->m_links->FindByKind(BE_DESC_KIND_AU) != 0) {
									BeAuDesc *auDesc = static_cast<BeAuDesc *>(
										m_aus.Get(index)->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);

									if (auDesc != 0 && auDesc->m_data.times.pts > times->pts) {
										position = index;
										break;
									}
								}
							}
						}
						if (position == -1)
							added = m_aus.Add(entry);
						else
							added = m_aus.Insert(position, entry);
						if (!added) {
							if (entry->m_links != 0)
								registry->Release(entry->m_links);
							if (entry != 0)
								delete entry;
						}
					}
					if (payload != 0) {
						delete payload;
						payload = 0;
					}
				}
			} else if (ended) {
				/* the stream is over: the pictures the decoder still holds come out one by one */
				int error;

				picture.size = sizeof(picture);
				picture.frame.pixelType = pixelType;
				picture.frame.framePitch = pitch;
				picture.frame.frameWidth = width;
				picture.frame.frameHeight = height;
				pictures = &picture;
				arrayPicture.numOfOutput = 0;
				arrayPicture.numOfElm = 1;
				arrayPicture.pPicture = (SceAvcdecPicture **)&pictures;
				picture.frame.pPicture[0] = buffer;
				picture.frame.pPicture[1] = 0;
				error = sceAvcdecDecodeStop(&m_ctrl, &arrayPicture);
				if (error >= 0) {
					if (arrayPicture.numOfOutput != 0) {
						SceUInt64 outputPts = ((SceUInt64)picture.info.outputPts.upper << 32) |
								      picture.info.outputPts.lower;
						bool interlaced = picture.frame.pPicture[1] != 0;
						BeAvcdecAu *entry = m_aus.Get(0);
						BePayload *out = new BePayload;
						BeComponentLink *link = registry->Create(BE_DESC_KIND_VFRAME);

						if (out != 0 && link != 0 && link->m_desc != 0) {
							BeVideoFrameDesc *frame = static_cast<BeVideoFrameDesc *>(link->m_desc);
							BeComponentLink *crop;
							BeComponentLink *signal;
							BeComponentLink *fields;

							frame->m_data.pitch = picture.frame.framePitch;
							frame->m_data.cropRight = picture.frame.frameCropRightOffset;
							frame->m_data.cropBottom = picture.frame.frameCropBottomOffset;
							frame->m_data.horizontalSize = picture.frame.horizontalSize;
							frame->m_data.verticalSize = picture.frame.verticalSize;
							frame->m_data.numUnitsInTick = picture.info.numUnitsInTick;
							frame->m_data.timeScale = picture.info.timeScale;
							frame->m_data.pixelType = pixelType;
							SetSampleAspectRatio(&picture, &frame->m_data);
							frame->m_data.fieldCount = 1;
							frame->m_data.fieldOrder = BE_FIELD_ORDER_NONE;
							if (interlaced) {
								if (picture.info.ctType & SCE_AVCDEC_CT_TYPE_BIT_ENABLE_PIC_STRUCT) {
									switch (picture.info.picStruct[0]) {
									case 1:
									case 3:
									case 7:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_TOP_FIRST;
										frame->m_data.fieldCount = 2;
										break;
									case 2:
									case 4:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_BOTTOM_FIRST;
										frame->m_data.fieldCount = 2;
										break;
									case 5:
									case 8:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_TOP_FIRST;
										frame->m_data.fieldCount = 3;
										break;
									case 6:
										frame->m_data.fieldOrder = BE_FIELD_ORDER_BOTTOM_FIRST;
										frame->m_data.fieldCount = 3;
										break;
									default:
										break;
									}
								} else if ((picture.info.ctType & SCE_AVCDEC_CT_TYPE_BIT_ENABLE_CT_TYPE) &&
									   (picture.info.ctType & SCE_AVCDEC_CT_TYPE_BIT_CT_TYPE_FIELD) == 1) {
									frame->m_data.fieldCount = 1;
									frame->m_data.fieldOrder = BE_FIELD_ORDER_TOP_FIRST;
								}
							}
							crop = registry->Create(BE_DESC_KIND_VFRAME_CROP);
							if (crop != 0) {
								if (crop->m_desc != 0) {
									BeVideoCropDesc *cropDesc = static_cast<BeVideoCropDesc *>(crop->m_desc);

									cropDesc->m_data.left = picture.frame.frameCropLeftOffset;
									cropDesc->m_data.right = picture.frame.frameCropRightOffset;
									cropDesc->m_data.top = picture.frame.frameCropTopOffset;
									cropDesc->m_data.bottom = picture.frame.frameCropBottomOffset;
								} else {
									registry->Release(crop);
									crop = 0;
								}
							}
							signal = registry->Create(BE_DESC_KIND_VFRAME_SIGNAL);
							fields = 0;
							if (interlaced)
								fields = registry->Create(BE_DESC_KIND_VFRAME_FIELDS);
							if (signal != 0 && signal->m_desc != 0) {
								BeVideoSignalDesc *signalDesc = static_cast<BeVideoSignalDesc *>(signal->m_desc);

								signalDesc->m_data.count = 1;
								signalDesc->m_data.signals[0].pts = outputPts;
								signalDesc->m_data.signals[0].numUnitsInTick = picture.info.numUnitsInTick;
								signalDesc->m_data.signals[0].timeScale = picture.info.timeScale;
								signalDesc->m_data.signals[0].aspectRatioIdc = picture.info.aspectRatioIdc;
								signalDesc->m_data.signals[0].colourPrimaries = picture.info.colourPrimaries;
								signalDesc->m_data.signals[0].transferCharacteristics =
									picture.info.transferCharacteristics;
								signalDesc->m_data.signals[0].matrixCoefficients = picture.info.matrixCoefficients;
								signalDesc->m_data.signals[0].videoFullRange = picture.info.videoFullRangeFlag;
								if (interlaced && fields != 0 && fields->m_desc != 0) {
									BeVideoFieldsDesc *fieldsDesc =
										static_cast<BeVideoFieldsDesc *>(fields->m_desc);

									fieldsDesc->m_data.picStruct[0] = picture.info.picStruct[0];
									fieldsDesc->m_data.picStruct[1] = picture.info.picStruct[1];
									fieldsDesc->m_data.ctType = picture.info.ctType;
								} else {
									if (fields != 0)
										registry->Release(fields);
									fields = 0;
								}
							} else {
								if (signal != 0)
									registry->Release(signal);
								if (fields != 0)
									registry->Release(fields);
								fields = 0;
								signal = 0;
							}
							if (crop != 0)
								link->Append(crop);
							if (signal != 0)
								link->Append(signal);
							if (fields != 0)
								link->Append(fields);
							if (entry != 0 && entry->m_links != 0) {
								if (interlaced && entry->m_links->m_desc != 0 &&
								    entry->m_links->FindByKind(BE_DESC_KIND_AU) != 0) {
									BeAuDesc *auDesc = static_cast<BeAuDesc *>(
										entry->m_links->FindByKind(BE_DESC_KIND_AU)->m_desc);

									if (auDesc != 0)
										auDesc->m_data.times.pts = outputPts;
								}
								link->Append(registry->Duplicate(entry->m_links));
							}
							if (out->Set(buffer, frameSize, BE_PAYLOAD_FLAG_BORROWED, BE_PAYLOAD_TAG_VFRAME,
								     link, bufferOwner) &&
							    m_outPort->Push(out, 0)) {
								m_outPort->Flush();
								buffer = 0;
								if (out->m_links != 0 && out->m_links->FindByKind(BE_DESC_KIND_CC_DATA) != 0 &&
								    out->m_links->FindByKind(BE_DESC_KIND_CC_DATA)->m_desc != 0) {
									BeCcDataRefDesc *ccData = static_cast<BeCcDataRefDesc *>(
										out->m_links->FindByKind(BE_DESC_KIND_CC_DATA)->m_desc);

									if (ccData->m_data.component != 0 && ccData->m_data.number != 0) {
										BeCcDeliverMessage message;

										message.m_request.number = ccData->m_data.number;
										if (entry != 0 && entry->m_pictureType == BE_PICTURE_TYPE_I)
											message.m_request.age = 1;
										beComponentDeliver(ccData->m_data.component, &message);
									}
								}
							} else {
								delete out;
								registry->Release(link);
							}
						} else {
							if (out != 0)
								delete out;
							if (link != 0)
								registry->Release(link);
						}
						if (entry != 0)
							m_aus.Remove(entry, true);
					}
				} else if (error != SCE_AVCDEC_ERROR_ES_BUFFER_FULL) {
					sceAvcdecDecodeFlush(&m_ctrl);
					m_aus.Empty();
					if (payload != 0) {
						delete payload;
						payload = 0;
					}
					m_keyFound = false;
				}
			}
		}
	}
	if (payload != 0)
		delete payload;
	m_flags = 0;
}

static int beAvcdecThreadEntry(SceSize argSize, void *argBlock)
{
	(*(BeAvcdec **)argBlock)->Run();
	return 0;
}
