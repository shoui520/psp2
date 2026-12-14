#include <kernel/sysmem/sysclib.h>
#include "update_internal.h"
#include "sbls.h"

int StorageUtilSblsSearchEntry(const SceSlb2Header *header,
		const SceSlb2Entry *entry, const char *name, uint32_t *index,
		uint32_t *sector, uint32_t *size)
{
	uint32_t current, count;
	size_t length;
	int result;

	if (!header || !entry)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!name || !index)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!sector || !size)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	current = 0;
	if (header->magic != SCE_SLB2_MAGIC)
		return SCE_SBL_US_ERROR_BAD_MAGIC;
	length = strnlen(name, 32);
	count = header->entryNum;
	if (length == 32)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (!count)
		return SCE_SBL_US_ERROR_NOT_FOUND;
	do {
		result = memcmp(name, entry->m_file_name, length);
		if (!result) {
			*sector = entry->fileStartSector;
			*size = entry->fileSizeInByte;
			*index = current;
			return result;
		}
		current++;
		entry++;
	} while (current != count);
	return SCE_SBL_US_ERROR_NOT_FOUND;
}

int StorageUtilSblsRename(const SceSlb2Header *header, SceSlb2Entry *entries,
		const char *oldName, const char *newName)
{
	uint32_t index, sector, size;
	char *name;
	size_t length;
	int result;

	if (!header || !entries || !oldName || !newName)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	if (strnlen(oldName, 32) == 32)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	length = strnlen(newName, 32);
	if (length == 32)
		return SCE_SBL_US_ERROR_INVALID_ARGUMENT;
	result = StorageUtilSblsSearchEntry(header, entries, oldName,
		&index, &sector, &size);
	if (!result) {
		name = entries[index].m_file_name;
		memset(name, 0, 32);
		memcpy(name, newName, length);
		result = 0;
	}
	return result;
}
