/*
 * Welcome Park GXM shader patcher and .vsd zlib->GXP archive loader
 * (wp/prog/graphics/src/shd_patcher.cpp).
 */
#include "graphics_sys.h"
#include "wp_deflt.h"

#include <cstdlib>
#include <cstring>

namespace wp {

static uint32_t readVsdLE32(const uint8_t *p)
{
	return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void *patcherHostAlloc(void *userData, SceSize size)
{
	(void)userData;
	return std::malloc(size);
}

static void patcherHostFree(void *userData, void *mem)
{
	(void)userData;
	std::free(mem);
}

ShdPatcher::ShdPatcher()
	: mPatcher(NULL), mVertexShaders(NULL), mVertexCount(0U),
	  mFragmentShaders(NULL), mFragmentCount(0U),
	  mVertexVsdCopy(NULL), mFragmentVsdCopy(NULL)
{
	std::memset(&mBufferMem, 0, sizeof(mBufferMem)); mBufferMem.uid = -1;
	std::memset(&mVertexUsseMem, 0, sizeof(mVertexUsseMem)); mVertexUsseMem.uid = -1;
	std::memset(&mFragmentUsseMem, 0, sizeof(mFragmentUsseMem)); mFragmentUsseMem.uid = -1;
}

ShdPatcher::~ShdPatcher()
{
	finalize();
}

bool ShdPatcher::initialize()
{
	if (mPatcher)
		return true;

	if (!VrmAdmin::allocGpu(64U * 1024U, WP_KERNEL_MEMBLOCK_TYPE_USER_RW_UNCACHE, 3U, &mBufferMem) ||
	    !VrmAdmin::allocVertexUsse(64U * 1024U, &mVertexUsseMem) ||
	    !VrmAdmin::allocFragmentUsse(64U * 1024U, &mFragmentUsseMem)) {
		finalize();
		return false;
	}

	WpGxmShaderPatcherParams params;
	std::memset(&params, 0, sizeof(params));
	params.hostAllocCallback = patcherHostAlloc;
	params.hostFreeCallback = patcherHostFree;
	params.bufferMem = mBufferMem.addr;
	params.bufferMemSize = mBufferMem.size;
	params.vertexUsseMem = mVertexUsseMem.addr;
	params.vertexUsseMemSize = mVertexUsseMem.size;
	params.vertexUsseOffset = mVertexUsseMem.usseOffset;
	params.fragmentUsseMem = mFragmentUsseMem.addr;
	params.fragmentUsseMemSize = mFragmentUsseMem.size;
	params.fragmentUsseOffset = mFragmentUsseMem.usseOffset;

	if (sceGxmShaderPatcherCreate(&params, &mPatcher) < 0) {
		finalize();
		return false;
	}
	return true;
}

void ShdPatcher::finalize()
{
	if (mVertexShaders) {
		for (uint32_t i = 0U; i < mVertexCount; ++i) {
			if (mPatcher && mVertexShaders[i].programId)
				sceGxmShaderPatcherUnregisterProgram(mPatcher, mVertexShaders[i].programId);
			std::free(mVertexShaders[i].gxpData);
		}
		std::free(mVertexShaders);
		mVertexShaders = NULL;
		mVertexCount = 0U;
	}
	if (mFragmentShaders) {
		for (uint32_t i = 0U; i < mFragmentCount; ++i) {
			if (mPatcher && mFragmentShaders[i].programId)
				sceGxmShaderPatcherUnregisterProgram(mPatcher, mFragmentShaders[i].programId);
			std::free(mFragmentShaders[i].gxpData);
		}
		std::free(mFragmentShaders);
		mFragmentShaders = NULL;
		mFragmentCount = 0U;
	}
	std::free(mVertexVsdCopy);
	std::free(mFragmentVsdCopy);
	mVertexVsdCopy = NULL;
	mFragmentVsdCopy = NULL;

	if (mPatcher) {
		sceGxmShaderPatcherDestroy(mPatcher);
		mPatcher = NULL;
	}
	VrmAdmin::freeBlock(&mFragmentUsseMem);
	VrmAdmin::freeBlock(&mVertexUsseMem);
	VrmAdmin::freeBlock(&mBufferMem);
}

bool ShdPatcher::loadVsdArchive(const void *vsdData, size_t vsdSize, bool isVertex)
{
	/*
	 * Welcome Park .vsd shader pack format:
	 *   0x00: "VSD\0", 0x04: 0, 0x08: version (0x9300), 0x0C: stage tag
	 *   0x10: shader entry count (148 vertex / 1174 fragment)
	 *   0x14: table offset (0x30)
	 *   table: count * 16 bytes: (key, uncompSize, compSize, dataOffset)
	 *   payload at dataOffset: 4-byte checksum + compSize bytes of zlib -> GXP\0
	 */
	if (!vsdData || vsdSize < 0x30U)
		return false;
	const uint8_t *p = (const uint8_t *)vsdData;
	if (p[0] != 'V' || p[1] != 'S' || p[2] != 'D' || p[3] != 0)
		return false;

	uint32_t count = readVsdLE32(p + 0x10U);
	uint32_t tblOff = readVsdLE32(p + 0x14U);
	if (count == 0U || tblOff < 0x30U || (size_t)tblOff + (size_t)count * 16U > vsdSize)
		return false;

	VsdShaderEntry *entries = (VsdShaderEntry *)std::malloc(count * sizeof(VsdShaderEntry));
	if (!entries)
		return false;
	std::memset(entries, 0, count * sizeof(VsdShaderEntry));

	for (uint32_t i = 0U; i < count; ++i) {
		const uint8_t *row = p + tblOff + i * 16U;
		entries[i].key = readVsdLE32(row + 0U);
		entries[i].uncompressedSize = readVsdLE32(row + 4U);
		entries[i].compressedSize = readVsdLE32(row + 8U);
		entries[i].dataOffset = readVsdLE32(row + 12U);

		if (entries[i].uncompressedSize > 0U && entries[i].compressedSize > 0U &&
		    (size_t)entries[i].dataOffset + 4U + entries[i].compressedSize <= vsdSize) {
			uint8_t *gxp = (uint8_t *)std::malloc(entries[i].uncompressedSize);
			if (gxp) {
				int32_t dec = wpZlibDecompress(
					gxp, entries[i].uncompressedSize,
					p + entries[i].dataOffset + 4U,
					entries[i].compressedSize);
				if (dec > 0 && gxp[0] == 'G' && gxp[1] == 'X' && gxp[2] == 'P') {
					entries[i].gxpData = gxp;
					if (mPatcher && sceGxmProgramCheck((const SceGxmProgram *)gxp) >= 0) {
						sceGxmShaderPatcherRegisterProgram(
							mPatcher, (const SceGxmProgram *)gxp, &entries[i].programId);
					}
				} else {
					std::free(gxp);
				}
			}
		}
	}

	if (isVertex) {
		mVertexShaders = entries;
		mVertexCount = count;
	} else {
		mFragmentShaders = entries;
		mFragmentCount = count;
	}
	return true;
}

SceGxmShaderPatcherId ShdPatcher::findShaderByKey(uint32_t key, bool isVertex) const
{
	const VsdShaderEntry *arr = isVertex ? mVertexShaders : mFragmentShaders;
	uint32_t cnt = isVertex ? mVertexCount : mFragmentCount;
	if (!arr)
		return NULL;
	for (uint32_t i = 0U; i < cnt; ++i) {
		if (arr[i].key == key)
			return arr[i].programId;
	}
	return NULL;
}

} /* namespace wp */
