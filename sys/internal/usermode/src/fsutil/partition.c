/* Storage partition selection and formatting. */

#include <kernel/sysmem/debug.h>
#include <driver/mbr.h>
#include <driver/sdstor.h>
#include <kernel/iofilemgr_driver.h>
#include <stdint.h>
#include <string.h>
#include "partition.h"

/* Sony's debug records retain the source path rather than its basename. */
#undef __FILE_NAME__
#define __FILE_NAME__ "../../../usermode/src/fsutil/partition.c"

typedef struct AppmgrPartitionConf {
	uint8_t code;
	uint8_t type;
	uint8_t reserved[2];
	uint32_t clusterSize;
	uint32_t reservedTail;
} AppmgrPartitionConf;

_Static_assert(sizeof(AppmgrPartitionConf) == 12, "AppmgrPartitionConf");

/* Each configuration contains sixteen SCE partition entries. */
static const SceMbrPartitionEntry gameCardPartitionTables[8][16] = {
	{
		{ 0x40, 0x34ffc0, 9, 7, 1, 0xfff, 0 },
		{ 0x350000, 0x30000, 10, 7, 1, 0xfff, 0 },
		{ 0x380000, 0x8000, 13, 218, 1, 0xfff, 0 },
	},
	{
		{ 0x40, 0x2effc0, 9, 7, 1, 0xfff, 0 },
		{ 0x2f0000, 0x90000, 10, 7, 1, 0xfff, 0 },
		{ 0x380000, 0x8000, 13, 218, 1, 0xfff, 0 },
	},
	{
		{ 0x40, 0x28ffc0, 9, 7, 1, 0xfff, 0 },
		{ 0x290000, 0xf0000, 10, 7, 1, 0xfff, 0 },
		{ 0x380000, 0x8000, 13, 218, 1, 0xfff, 0 },
	},
	{
		{ 0x40, 0x37ffc0, 9, 7, 1, 0xfff, 0 },
		{ 0x380000, 0x8000, 13, 218, 1, 0xfff, 0 },
	},
	{
		{ 0x40, 0x69ffc0, 9, 7, 1, 0xfff, 0 },
		{ 0x6a0000, 0x60000, 10, 7, 1, 0xfff, 0 },
		{ 0x700000, 0x10000, 13, 218, 1, 0xfff, 0 },
	},
	{
		{ 0x40, 0x5dffc0, 9, 7, 1, 0xfff, 0 },
		{ 0x5e0000, 0x120000, 10, 7, 1, 0xfff, 0 },
		{ 0x700000, 0x10000, 13, 218, 1, 0xfff, 0 },
	},
	{
		{ 0x40, 0x51ffc0, 9, 7, 1, 0xfff, 0 },
		{ 0x520000, 0x1e0000, 10, 7, 1, 0xfff, 0 },
		{ 0x700000, 0x10000, 13, 218, 1, 0xfff, 0 },
	},
	{
		{ 0x40, 0x6fffc0, 9, 7, 1, 0xfff, 0 },
		{ 0x700000, 0x10000, 13, 218, 1, 0xfff, 0 },
	},
};

static const AppmgrPartitionConf gameCardPartitionConfiguration[3] = {
	{ .code = 9, .type = 7, .clusterSize = 0x8000 },
	{ .code = 10, .type = 7, .clusterSize = 0x8000 },
	{ .code = 13, .type = 0xda },
};

static const SceMbrPartitionEntry removablePartitionTables[4][16] = {
	{
		{ 0x8000, 0x8000, 13, 218, 1, 0xfff, 0 },
		{ 0x10000, 0, 8, 7, 1, 0xfff, 0 },
	},
	{
		{ 0x8000, 0x8000, 13, 218, 1, 0xfff, 0 },
		{ 0x10000, 0, 8, 7, 1, 0xfff, 0 },
	},
	{
		{ 0x8000, 0x8000, 13, 218, 1, 0xfff, 0 },
		{ 0x10000, 0, 8, 7, 1, 0xfff, 0 },
	},
	{
		{ 0x8000, 0x8000, 13, 218, 1, 0xfff, 0 },
		{ 0x10000, 0, 8, 7, 1, 0xfff, 0 },
	},
};

static const AppmgrPartitionConf removablePartitionConfiguration[2] = {
	{ .code = 8, .type = 7, .clusterSize = 0x8000 },
	{ .code = 13, .type = 0xda },
};

/*
 * Sony's kernel build folds these helpers into their callers; the user
 * library keeps them as functions.
 */
#ifdef __SNC__
#define FSUTIL_HELPER static
#else
#define FSUTIL_HELPER static inline __attribute__((always_inline))
#endif

static inline int _has_prefix(const char *string, const char *prefix)
{
	if (string == NULL || prefix == NULL)
		return 0;
	while (*prefix != 0 && *string == *prefix) {
		string++;
		prefix++;
	}
	return *prefix == 0;
}

/* The size of a device name with its terminator, at most 32 characters. */
static inline int _device_name_size(const char *device, unsigned int *size)
{
	int result = (int)0x80010016;
	unsigned int length = 0;

	while (*device != 0) {
		if (++length >= 32)
			break;
		device++;
	}
	if (*device == 0) {
		*size = length + 1;
		result = 0;
	}
	return result;
}

int _fs_util_get_device_info(const char *blockDeviceName, void *buffer,
			     unsigned int bufferSize)
{
	static const char prefix[] = "sdstor0:";
	int result = (int)0x80010016;
	const char *device;
	unsigned int length;

	if (!_has_prefix(blockDeviceName, prefix)) {
		SCE_DBG_PRINTF_LEVEL(1, 0, 175,
			"%s: unsupported block_device_name(%s)\n", __func__, blockDeviceName);
	} else if (bufferSize != 16) {
		SCE_DBG_PRINTF_LEVEL(1, 0, 178,
			"%s: buf_size(%u) != expected(%u)\n",
			__func__, bufferSize, 16);
	} else {
		device = blockDeviceName + 8;
		result = _device_name_size(device, &length);
		if (result == 0)
			result = sceIoDevctl("sdstor0:", 1, (void *)device, length,
					     buffer, 16);
	}
	return result;
}

int _fs_util_device_format(const char *blockDeviceName)
{
	static const char prefix[] = "sdstor0:";
	int result = (int)0x80010016;
	const char *device;
	unsigned int length;

	if (!_has_prefix(blockDeviceName, prefix)) {
		SCE_DBG_PRINTF_LEVEL(1, 0, 196,
			"%s: unsupported block_device_name(%s)\n", __func__, blockDeviceName);
	} else {
		device = blockDeviceName + 8;
		result = _device_name_size(device, &length);
		if (result == 0)
			result = sceIoDevctl("sdstor0:", 2, (void *)device, length,
					     NULL, 0);
	}
	return result;
}

uint64_t appmgrMbrGetFdiskOffset(const SceSdstorMbr *mbr, unsigned int index)
{
	uint32_t offset = 0;
	const uint8_t *lba;

	if (mbr != NULL && (index & ~3U) == 0) {
		lba = mbr->partitions[index].startLba;
		offset = lba[0];
		offset |= (uint32_t)lba[1] << 8;
		offset |= (uint32_t)lba[2] << 16;
		offset |= (uint32_t)lba[3] << 24;
	}
	return offset;
}

uint64_t appmgrMbrGetFdiskSize(const SceSdstorMbr *mbr, unsigned int index)
{
	uint32_t size = 0;
	const uint8_t *count;

	if (mbr != NULL && (index & ~3U) == 0) {
		count = mbr->partitions[index].sectorCount;
		size = count[0];
		size |= (uint32_t)count[1] << 8;
		size |= (uint32_t)count[2] << 16;
		size |= (uint32_t)count[3] << 24;
	}
	return size;
}

uint64_t appmgrMbrGetPartitionOffset(const SceMbr *mbr, int index)
{
	int valid = mbr != NULL;

	if (index > 15)
		valid = 0;
	if (valid)
		return mbr->partitions[index].offset;
	return 0;
}

uint64_t appmgrMbrGetPartitionSize(const SceMbr *mbr, int index)
{
	int valid = mbr != NULL;

	if (index > 15)
		valid = 0;
	if (valid)
		return mbr->partitions[index].size;
	return 0;
}

unsigned int appmgrMbrGetFormatType(const SceMbr *mbr, int index)
{
	unsigned int type = 0;

	if (mbr != NULL && index < 16) {
		switch (mbr->partitions[index].type) {
		case 1:
			type = 1;
			break;
		case 4:
		case 6:
		case 14:
			type = 2;
			break;
		case 7:
			type = 4;
			break;
		case 11:
		case 12:
			type = 3;
			break;
		default:
			break;
		}
	}
	return type;
}

static inline unsigned int _configured_cluster_size(const AppmgrPartitionConf *configuration,
						    unsigned int count, uint8_t code)
{
	const AppmgrPartitionConf *end;

	if (configuration != NULL) {
		for (end = configuration + count; configuration != end; configuration++) {
			if (configuration->code == code)
				return configuration->clusterSize;
		}
	}
	return 0;
}

unsigned int appmgrMbrGetClusterSize(const SceMbr *mbr, int index)
{
	unsigned int clusterSize = 0;
	uint8_t code;

	if (mbr != NULL && index < 16) {
		code = mbr->partitions[index].code;
		switch (code) {
		case 8:
			clusterSize = _configured_cluster_size(removablePartitionConfiguration, 2, code);
			break;
		case 9:
		case 10:
			clusterSize = _configured_cluster_size(gameCardPartitionConfiguration, 3, code);
			break;
		default:
			break;
		}
	}
	return clusterSize;
}

FSUTIL_HELPER int _entire_partition_id(const char *blockDeviceName)
{
	SceSdstorPartitionInfo info;
	int id = -1;

	switch ((signed char)blockDeviceName[8]) {
	case 'i':
		id = 0;
		break;
	case 'e':
		id = 1;
		break;
	case 'g':
		id = 2;
		break;
	case 'x':
		if (_fs_util_get_device_info("sdstor0:xmc-lp-act-entire", &info,
					     sizeof(info)) == 0)
			id = 3;
		else
			SCE_DBG_PRINTF_LEVEL(1, 0, 231,
				"%s: block_device(%s) is emulation\n",
				__func__, blockDeviceName);
		break;
	default:
		SCE_DBG_PRINTF_LEVEL(1, 0, 235,
			"%s: unexpected (%c), block_device_name(%s)\n",
			__func__, (signed char)blockDeviceName[8], blockDeviceName);
		break;
	}
	return id;
}

int _select_partition_table(int id, uint64_t volumeSize,
			    const SceSdstorPartitionInfo *info,
			    const SceMbrPartitionEntry *table,
			    unsigned int defaultTableSize)
{
	int selected = (int)0x80010016;
	int configuration = 0;
	int found = 0;
	uint64_t selectedSize = 0;
	uint64_t volumeSectors;
	int index;
	uint32_t size;

	switch (id) {
	case 2:
		break;
	case 3:
		break;
	default:
		SCE_DBG_PRINTF_LEVEL(1, 0, 265,
			"%s: unsupported id(%d), default_table_size(%u), configuration_count(%u)\n",
			__func__, id, defaultTableSize, defaultTableSize / 272);
		break;
	}
	volumeSectors = volumeSize >> 9;
	do {
		if (defaultTableSize < 272)
			break;
		for (index = 0; index < 16; index++) {
			switch (id) {
			case 2:
				if (table->code == 9) {
					size = table->size;
					if (volumeSize == 0) {
						if (table->offset + size <= info->sectorCount) {
							selected = configuration;
							found = 1;
						} else {
							SCE_DBG_PRINTF_LEVEL(1, 0, 296,
								"%s: request is any configuration but device size is too small, necessary lba[%#x] > sectorCount[%#x]\n",
								__func__, table->offset + size,
								info->sectorCount);
						}
					} else if (size == volumeSectors) {
						selected = configuration;
						found = 1;
					}
				}
				break;
			case 3:
				if (table->code == 8) {
					size = table->size;
					if (size == 0) {
						selected = configuration;
						found = 1;
					} else if (table->offset + size <= info->sectorCount) {
						if (volumeSize == 0) {
							if (size > selectedSize) {
								selected = configuration;
								selectedSize = table->size;
							}
						} else if (size <= volumeSectors &&
							   size > selectedSize) {
							selected = configuration;
							selectedSize = table->size;
						}
					}
				}
				break;
			default:
				break;
			}
			table++;
		}
		configuration++;
		defaultTableSize -= 272;
	} while (!found);
	return selected;
}

static inline void _set_mbr_signature(SceMbr *mbr)
{
	uint8_t *signature = (uint8_t *)&mbr->signature;

	signature[0] = 0x55;
	signature[1] = 0xaa;
}

FSUTIL_HELPER int _prepare_ngp_mbr(const SceSdstorPartitionInfo *info,
			    const SceMbrPartitionEntry *table, SceMbr *buffer,
			    unsigned int bufferSize)
{
	SceMbrPartitionEntry *partition;
	SceMbrPartitionEntry *end;
	uint32_t sectorCount;

	if (bufferSize != sizeof(*buffer)) {
		SCE_DBG_PRINTF_LEVEL(1, 0, 641,
			"%s: buf_size(%u) != expected(%u)\n",
			__func__, bufferSize, 512);
		return (int)0x80010016;
	}
	memset(buffer, 0, sizeof(*buffer));
	memcpy(buffer->magic, SCE_MBR_MAGIC, sizeof(buffer->magic));
	buffer->size = info->sectorCount;
	buffer->version = 3;
	memcpy(buffer->partitions, table, sizeof(buffer->partitions));
	sectorCount = info->sectorCount;
	end = buffer->partitions + 16;
	for (partition = buffer->partitions; partition != end; partition++) {
		if (partition->offset == 0)
			break;
		if (partition->size == 0)
			partition->size = sectorCount - partition->offset;
	}
	_set_mbr_signature(buffer);
	return 0;
}

FSUTIL_HELPER void _set_fdisk_partition(SceSdstorMbrPartition *fdisk,
				 const SceMbrPartitionEntry *partition)
{
	uint32_t offset;
	uint32_t size;

	fdisk->bootFlag = 0;
	fdisk->systemId = partition->type;
	offset = partition->offset;
	size = partition->size;
	fdisk->startLba[0] = offset;
	fdisk->startLba[1] = offset >> 8;
	fdisk->startLba[2] = offset >> 16;
	fdisk->startLba[3] = offset >> 24;
	fdisk->sectorCount[0] = size;
	fdisk->sectorCount[1] = size >> 8;
	fdisk->sectorCount[2] = size >> 16;
	fdisk->sectorCount[3] = size >> 24;
}

FSUTIL_HELPER int _set_fdisk_partitions(SceMbr *mbr)
{
	int result = 0;
	const SceMbrPartitionEntry *partition = mbr->partitions;
	int index;
	int count = 0;

	for (index = 0; index < 16; index++, partition++) {
		if (partition->offset == 0)
			break;
		switch (partition->code) {
		case 8:
		case 9:
		case 10:
			if (partition->type == 7) {
				if (count >= 4) {
					result = (int)0x8001001c;
					goto out;
				}
				_set_fdisk_partition(&mbr->fdiskPartitions[count], partition);
				count++;
			}
			break;
		default:
			break;
		}
	}
out:
	return result;
}

static inline int _compare_bytes(const void *left, const void *right,
				 unsigned int size)
{
	const uint8_t *leftByte = left;
	const uint8_t *rightByte = right;

	for (; size != 0; size--) {
		if (*leftByte != *rightByte)
			return *leftByte - *rightByte;
		leftByte++;
		rightByte++;
	}
	return 0;
}

static inline int _is_valid_mbr(const SceMbr *mbr, const SceSdstorPartitionInfo *info,
				unsigned int sectorSize)
{
	const SceMbrPartitionEntry *partition;
	const SceMbrPartitionEntry *end;
	unsigned int index;
	unsigned int alignment;
	uint32_t sectorCount;
	uint32_t size;

	if (mbr->signature != 0xaa55)
		return 0;
	if (_compare_bytes(mbr->magic, SCE_MBR_MAGIC, sizeof(mbr->magic)) != 0)
		return 0;
	if (mbr->version != 3)
		return 0;
	for (index = 0; index < sizeof(mbr->padding); index++) {
		if (mbr->padding[index] != 0)
			break;
	}
	if (index != sizeof(mbr->padding))
		return 0;
	if (info->eraseBlockCount % sectorSize != 0)
		return 0;
	sectorCount = info->sectorCount;
	if (mbr->size > sectorCount)
		return 0;
	partition = mbr->partitions;
	end = mbr->partitions + 16;
	alignment = info->eraseBlockCount / sectorSize;
	for (; partition != end; partition++) {
		size = partition->size;
		if (size != 0 &&
		    ((uint64_t)partition->offset + size > sectorCount ||
		     (info->startSector + partition->offset) % alignment != 0))
			break;
	}
	return partition == end;
}

int _fs_util_prepare_rm_mbr(const char *blockDeviceName, SceUID file,
			    uint64_t volumeSize, unsigned int sectorSize,
			    SceMbr *buffer, unsigned int bufferSize)
{
	SceSdstorPartitionInfo info;
	SceMbr *scratch;
	int result;
	int readResult;
	int configuration;

	result = _fs_util_get_device_info(blockDeviceName, &info, sizeof(info));
	if (result == 0) {
		scratch = buffer;
		if (bufferSize >= 1024)
			scratch = buffer + 1;
		readResult = sceIoPread(file, scratch, sizeof(*scratch), 0);
		if (readResult < 0) {
			SCE_DBG_PRINTF_LEVEL(1, 0, 783,
				"%s: sceIoPread failed[%#x]\n", __func__, readResult);
			result = readResult;
		}
		if (result == 0) {
			if (_is_valid_mbr(scratch, &info, sectorSize)) {
				if (bufferSize >= 1024)
					memcpy(buffer, scratch, sizeof(*buffer));
			} else if (bufferSize < 1024) {
				configuration = _select_partition_table(
					_entire_partition_id(blockDeviceName), volumeSize,
					&info, removablePartitionTables[0],
					sizeof(removablePartitionTables));
				if (configuration >= 0)
					configuration = _prepare_ngp_mbr(&info,
						removablePartitionTables[configuration], buffer,
						sizeof(*buffer));
				if (configuration == 0)
					configuration = _set_fdisk_partitions(buffer);
				result = configuration;
			}
		}
	}
	return result;
}

static inline int _prepare_mbr(const SceSdstorPartitionInfo *info,
			       unsigned char systemId, SceMbr *buffer,
			       unsigned int bufferSize)
{

	if (bufferSize != sizeof(*buffer)) {
		SCE_DBG_PRINTF_LEVEL(1, 0, 617,
			"%s: buf_size(%u) != expected(%u)\n",
			__func__, bufferSize, 512);
		return (int)0x80010016;
	}
	SceMbrPartitionEntry partition;

	memset(buffer, 0, bufferSize);
	memset(&partition, 0, sizeof(partition));
	partition.type = systemId;
	partition.offset = info->eraseBlockCount >> 9;
	partition.size = info->sectorCount - (info->eraseBlockCount >> 9);
	_set_fdisk_partition(&buffer->fdiskPartitions[0], &partition);
	_set_mbr_signature(buffer);
	return 0;
}

int _fs_util_prepare_mbr(const char *blockDeviceName, unsigned char systemId,
			 SceMbr *buffer, unsigned int bufferSize,
			 uint64_t volumeSize)
{
	SceSdstorPartitionInfo info;
	uint64_t necessarySectors;
	int result;
	int configuration;
	int id;

	result = _fs_util_get_device_info(blockDeviceName, &info, sizeof(info));
	if (result == 0) {
		id = _entire_partition_id(blockDeviceName);
		switch (id) {
		case 0:
			result = (int)0x80010086;
			break;
		case 1:
			if (volumeSize == 0) {
				result = _prepare_mbr(&info, systemId, buffer, bufferSize);
			} else {
				necessarySectors = (volumeSize >> 9) +
						   (info.eraseBlockCount >> 9);
				if (info.sectorCount >= necessarySectors) {
					info.sectorCount = necessarySectors;
					result = _prepare_mbr(&info, systemId, buffer,
							      bufferSize);
					if (result < 0)
						SCE_DBG_PRINTF_LEVEL(1, 0, 853,
							"%s: _prepare_mbr for SD failed[%#x], volume_size[%#llx], device_sectorCount[%#x], device_blockSize[%#x]\n",
							__func__, result, volumeSize,
							info.sectorCount, info.eraseBlockCount);
				} else {
					result = (int)0x8001001c;
					SCE_DBG_PRINTF_LEVEL(1, 0, 857,
						"%s: _prepare_mbr for SD failed[%#x], volume_size[%#llx], device_sectorCount[%#x], device_blockSize[%#x], necessary_sectors[%#llx]\n",
						__func__, result, volumeSize,
						info.sectorCount, info.eraseBlockCount,
						necessarySectors);
				}
			}
			break;
		case 2:
			result = _select_partition_table(id, volumeSize, &info,
							 gameCardPartitionTables[0],
							 sizeof(gameCardPartitionTables));
			if (result < 0) {
				SCE_DBG_PRINTF_LEVEL(1, 0, 868,
					"%s: _select_partition_table for game card failed[%#x], volume_size[%#llx], device_sectorCount[%#x], device_blockSize[%#x]\n",
					__func__, result, volumeSize,
					info.sectorCount, info.eraseBlockCount);
			} else {
				result = _prepare_ngp_mbr(&info,
							  gameCardPartitionTables[result],
							  buffer, bufferSize);
				if (result < 0)
					SCE_DBG_PRINTF_LEVEL(1, 0, 872,
						"%s: _prepare_ngp_mbr for game card failed[%#x], volume_size[%#llx], device_sectorCount[%#x], device_blockSize[%#x]\n",
						__func__, result, volumeSize,
						info.sectorCount, info.eraseBlockCount);
			}
			if (result == 0) {
				result = _set_fdisk_partitions(buffer);
				if (result < 0)
					SCE_DBG_PRINTF_LEVEL(1, 0, 878,
						"%s: _set_fdisk_partitions for game card failed[%#x], volume_size[%#llx], device_sectorCount[%#x], device_blockSize[%#x]\n",
						__func__, result, volumeSize,
						info.sectorCount, info.eraseBlockCount);
			}
			break;
		case 3:
			configuration = _select_partition_table(id, volumeSize, &info,
							removablePartitionTables[0],
							sizeof(removablePartitionTables));
			if (configuration >= 0)
				configuration = _prepare_ngp_mbr(&info,
						removablePartitionTables[configuration],
						buffer, bufferSize);
			if (configuration == 0)
				configuration = _set_fdisk_partitions(buffer);
			result = configuration;
			break;
		default:
			SCE_DBG_PRINTF_LEVEL(1, 0, 890,
				"%s: invalid id(%d)\n", __func__, id);
			result = (int)0x80010016;
			break;
		}
	} else {
		SCE_DBG_PRINTF_LEVEL(1, 0, 908,
			"%s: _fs_util_get_device_info for (%s) failed[%#x]\n",
			__func__, blockDeviceName, result);
	}
	return result;
}
