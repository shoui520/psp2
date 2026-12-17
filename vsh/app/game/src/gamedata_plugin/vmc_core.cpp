/*
 * SceGameDataPlugin: PS1 Virtual Memory Card (.VMP) filesystem & core API
 * (0x810db51c..0x810db8ae, 0x810dbc2c..0x810dcda4).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <string.h>
#include <kernel/iofilemgr.h>

extern int32_t gamedataVmcMemcmp(const void *a, const void *b, SceSize len);

extern "C" {
int32_t gamedataPsvGenSeed(void *outSeed);
int32_t gamedataPsvHmacInit(void *ctx, int32_t mode, const void *seed);
int32_t gamedataPsvHmacUpdate(void *ctx, uint64_t len, const void *buf);
int32_t gamedataPsvHmacFinal(void *ctx, void *outMac);
}

#define VMP_HEADER_SIZE   0x80
#define VMP_CARD_SIZE     0x20000
#define VMP_TOTAL_SIZE    (VMP_HEADER_SIZE + VMP_CARD_SIZE)
#define VMP_MAGIC         0x564D5000u /* "\0PMV" */

#define VMC_ERR_INVALID_ARG   ((int32_t)0x81010002)
#define VMC_ERR_NOT_FOUND     ((int32_t)0x81010006)
#define VMC_ERR_EXISTS        ((int32_t)0x81010014)
#define VMC_ERR_NO_SPACE      ((int32_t)0x81010023)
#define VMC_ERR_UNFORMATTED   ((int32_t)0x8101002F)
#define VMC_ERR_NOT_READY     ((int32_t)0x81018005)

#pragma pack(push, 1)
typedef struct VmcDirEntry {
	uint32_t allocState;
	uint32_t fileSize;
	uint16_t nextBlock;
	char filename[21];
	uint8_t reserved[95];
	uint8_t protectFlag;
	uint8_t checksum;
} VmcDirEntry;
#pragma pack(pop)
typedef char VmcDirEntrySize[sizeof(VmcDirEntry) == 0x80 ? 1 : -1];

typedef struct VmcBadBlockEntry {
	uint32_t words[31];
	uint16_t tailWord;
	uint8_t padByte;
	uint8_t checksum;
} VmcBadBlockEntry;
typedef char VmcBadBlockEntrySize[sizeof(VmcBadBlockEntry) == 0x80 ? 1 : -1];

typedef struct VmcCardSlot {
	uint32_t slotFlags;
	uint32_t reserved[3];
	uint8_t headerSector[0x80];
	VmcDirEntry dirEntries[15];
	VmcBadBlockEntry badBlocks[20];
	uint8_t extraSectors[0x2000 - 0x80 - (15 * 0x80) - (20 * 0x80)];
	uint8_t *cardData;
	uint32_t tailPad;
} VmcCardSlot;
typedef char VmcCardSlotSize[sizeof(VmcCardSlot) == 0x2018 ? 1 : -1];

typedef struct VmpFileHeader {
	uint32_t magic;
	uint32_t headerSize;
	uint32_t flags;
	uint8_t seed[20];
	uint8_t hash[20];
	uint8_t reserved[76];
} VmpFileHeader;
typedef char VmpFileHeaderSize[sizeof(VmpFileHeader) == 0x80 ? 1 : -1];

typedef struct VmcStatInfo {
	uint32_t reserved[4];
	uint32_t size;
	uint16_t mode;
	uint16_t pad;
	char name[32];
} VmcStatInfo;
typedef char VmcStatInfoSize[sizeof(VmcStatInfo) == 0x38 ? 1 : -1];

typedef struct VmcCardInfo {
	uint32_t slotFlags;
	uint32_t isFormatted;
	uint32_t freeBlocks;
} VmcCardInfo;

typedef struct VmcExportEntry {
	uint8_t iconPixels[3][0x100];
	uint8_t header[0x80];
	char name[0x20];
} VmcExportEntry;
typedef char VmcExportEntrySize[sizeof(VmcExportEntry) == 0x3A0 ? 1 : -1];

static uint8_t *s_vmpWorkBuf = NULL;
static int32_t s_vmcNotInit = 0;
static VmcCardSlot s_vmcSlots[5];

static const uint32_t *vmcReadU32(const uint32_t *src, uint32_t *dst)
{
	*dst = *src;
	return src + 1;
}

extern "C" const uint64_t *vmcReadU64(const uint64_t *src, uint64_t *dst)
{
	*dst = *src;
	return src + 1;
}

static const uint16_t *vmcReadU16(const uint16_t *src, uint16_t *dst)
{
	*dst = *src;
	return src + 1;
}

static uint32_t *vmcWriteU32(uint32_t *dst, uint32_t val)
{
	*dst = val;
	return dst + 1;
}

extern "C" uint64_t *vmcWriteU64(uint64_t *dst, uint64_t val)
{
	*dst = val;
	return dst + 1;
}

static uint16_t *vmcWriteU16(uint16_t *dst, uint16_t val)
{
	*dst = val;
	return dst + 1;
}

static char *vmcCopyStr(char *dst, const char *src, int32_t maxLen)
{
	char *p = dst;
	if (maxLen - 1 > 0) {
		*p++ = *src;
		if (src[1] != '\0') {
			int32_t remain = maxLen - 1;
			while (remain > 0) {
				++src;
				--remain;
				*p++ = *src;
				if (src[1] == '\0')
					break;
			}
		}
	}
	*p = '\0';
	return dst;
}

static int32_t vmcCheckInit(void)
{
	return (s_vmcNotInit != 0) ? VMC_ERR_NOT_READY : 0;
}

static int32_t vmcMemWrite(uint32_t slot, const void *src, uint32_t offset, uint32_t len)
{
	if (s_vmcNotInit != 0)
		return VMC_ERR_NOT_READY;
	if (slot > 4 || src == NULL)
		return VMC_ERR_INVALID_ARG;
	if (offset >= 0x840000u)
		return 0;
	uint32_t toCopy = 0x840000u - offset;
	if (len < toCopy)
		toCopy = len;
	memcpy(s_vmcSlots[slot].cardData + offset, src, toCopy);
	return (int32_t)toCopy;
}

static int32_t vmcMemRead(uint32_t slot, void *dst, uint32_t offset, uint32_t len)
{
	if (s_vmcNotInit != 0)
		return VMC_ERR_NOT_READY;
	if (slot > 4 || dst == NULL)
		return VMC_ERR_INVALID_ARG;
	if (offset >= 0x840000u)
		return 0;
	uint32_t toCopy = 0x840000u - offset;
	if (len < toCopy)
		toCopy = len;
	memcpy(dst, s_vmcSlots[slot].cardData + offset, toCopy);
	return (int32_t)toCopy;
}

static int32_t vmcWriteSectors(uint32_t slot, const void *src, uint32_t offset, uint32_t len)
{
	uint32_t count = len >> 7;
	const uint8_t *p = static_cast<const uint8_t *>(src);
	for (uint32_t i = 0; i < count; ++i) {
		int32_t r = vmcMemWrite(slot, p, offset, 0x80);
		if (r < 0)
			return r;
		p += 0x80;
		offset += 0x80;
	}
	return 0;
}

static int32_t vmcReadSectors(uint32_t slot, void *dst, uint32_t offset, uint32_t len)
{
	uint32_t count = len >> 7;
	uint8_t *p = static_cast<uint8_t *>(dst);
	for (uint32_t i = 0; i < count; ++i) {
		int32_t r = vmcMemRead(slot, p, offset, 0x80);
		if (r < 0)
			return r;
		p += 0x80;
		offset += 0x80;
	}
	return 0;
}

static int32_t vmcWriteDirEntry(uint32_t slot, VmcDirEntry *entry)
{
	uint8_t sector[0x80];
	uint32_t *w = vmcWriteU32(reinterpret_cast<uint32_t *>(sector), entry->allocState);
	w = vmcWriteU32(w, entry->fileSize);
	uint16_t *nextPtr = vmcWriteU16(reinterpret_cast<uint16_t *>(w), entry->nextBlock);
	uint8_t *b = reinterpret_cast<uint8_t *>(nextPtr);
	memcpy(b, entry->filename, 21);
	memcpy(b + 21, entry->reserved, 95);
	b[116] = entry->protectFlag;

	uint8_t xsum = 0;
	for (int32_t i = 0; i < 127; ++i)
		xsum ^= sector[i];
	entry->checksum = xsum;
	sector[127] = xsum;

	int32_t idx = (int32_t)(entry - s_vmcSlots[slot].dirEntries);
	return vmcWriteSectors(slot, sector, (uint32_t)((idx + 1) << 7), 0x80);
}

static int32_t vmcCheckMagic(uint32_t slot)
{
	const uint8_t *hdr = s_vmcSlots[slot].headerSector;
	if (hdr[0] == 'M' || hdr[1] == 'C')
		return 0;
	return VMC_ERR_UNFORMATTED;
}

extern "C" int32_t vmcFormatCard(uint32_t slot)
{
	VmcCardSlot *card = &s_vmcSlots[slot];
	memset(card->headerSector, 0, 0x2000);
	card->headerSector[0] = 'M';
	card->headerSector[1] = 'C';
	card->headerSector[127] = 0x0E;
	int32_t r = vmcWriteSectors(slot, card->headerSector, 0, 0x80);
	if (r < 0)
		return r;

	for (int32_t i = 0; i < 15; ++i) {
		card->dirEntries[i].allocState = 0xA0;
		card->dirEntries[i].nextBlock = 0xFFFF;
		card->dirEntries[i].protectFlag = 0;
		r = vmcWriteDirEntry(slot, &card->dirEntries[i]);
		if (r < 0)
			return r;
	}

	for (int32_t i = 0; i < 20; ++i) {
		uint8_t sector[0x80];
		VmcBadBlockEntry *bb = &card->badBlocks[i];
		bb->words[0] = 0xFFFFFFFFu;
		bb->words[2] = 0x0000FFFFu;
		uint32_t *wp = reinterpret_cast<uint32_t *>(sector);
		for (int32_t j = 0; j < 31; ++j)
			wp = vmcWriteU32(wp, bb->words[j]);
		uint8_t *bp = reinterpret_cast<uint8_t *>(wp);
		memcpy(bp, &bb->tailWord, 2);
		bp[2] = bb->padByte;
		uint8_t xsum = 0;
		for (int32_t j = 0; j < 127; ++j)
			xsum ^= sector[j];
		bb->checksum = xsum;
		bp[3] = xsum;
		r = vmcWriteSectors(slot, sector, (uint32_t)((i + 16) << 7), 0x80);
		if (r < 0)
			return r;
	}
	return 0;
}

static int32_t vmcMountCard(uint32_t slot)
{
	VmcCardSlot *card = &s_vmcSlots[slot];
	memset(card->headerSector, 0, 0x2000);
	int32_t r = vmcReadSectors(slot, card->headerSector, 0, 0x80);
	if (r < 0)
		return r;

	for (int32_t i = 0; i < 15; ++i) {
		uint8_t sector[0x80];
		r = vmcReadSectors(slot, sector, (uint32_t)((i + 1) << 7), 0x80);
		if (r < 0)
			return r;
		VmcDirEntry *e = &card->dirEntries[i];
		const uint32_t *rp = vmcReadU32(reinterpret_cast<const uint32_t *>(sector), &e->allocState);
		rp = vmcReadU32(rp, &e->fileSize);
		const uint16_t *rp16 = vmcReadU16(reinterpret_cast<const uint16_t *>(rp), &e->nextBlock);
		const uint8_t *bp = reinterpret_cast<const uint8_t *>(rp16);
		memcpy(e->filename, bp, 21);
		memcpy(e->reserved, bp + 21, 95);
		e->checksum = bp[117];
	}

	for (int32_t i = 0; i < 20; ++i) {
		uint8_t sector[0x80];
		VmcBadBlockEntry *bb = &card->badBlocks[i];
		bb->words[0] = 0xFFFFFFFFu;
		r = vmcReadSectors(slot, sector, (uint32_t)((i + 16) << 7), 0x80);
		if (r < 0)
			return r;
		const uint32_t *rp = reinterpret_cast<const uint32_t *>(sector);
		for (int32_t j = 0; j < 31; ++j)
			rp = vmcReadU32(rp, &bb->words[j]);
		const uint8_t *bp = reinterpret_cast<const uint8_t *>(rp);
		memcpy(&bb->tailWord, bp, 2);
		bb->padByte = bp[2];
		bb->checksum = bp[3];
	}
	return 0;
}

static int32_t vmcFindEntry(uint32_t slot, const char *name, VmcDirEntry **outEntry)
{
	VmcDirEntry *entries = s_vmcSlots[slot].dirEntries;
	for (int32_t i = 0; i < 15; ++i) {
		if ((entries[i].allocState & 0xF0u) == 0x50u) {
			for (int32_t j = 0; j < 257; ++j) {
				uint8_t inChar = (uint8_t)name[j];
				uint8_t entryChar = (uint8_t)entries[i].filename[j];
				if (entryChar != inChar)
					break;
				if (entryChar == 0) {
					*outEntry = &entries[i];
					return VMC_ERR_EXISTS;
				}
			}
		}
	}
	return VMC_ERR_NOT_FOUND;
}

extern "C" int32_t vmcCountFreeBlocks(uint32_t slot, uint32_t *outFree)
{
	if (vmcCheckMagic(slot) != 0) {
		*outFree = 0;
		return VMC_ERR_UNFORMATTED;
	}
	*outFree = 0;
	for (int32_t i = 0; i < 15; ++i) {
		if ((s_vmcSlots[slot].dirEntries[i].allocState & 0xF0u) != 0x50u)
			++(*outFree);
	}
	return 0;
}

static int32_t vmcCountFreeBlocksClear(uint32_t slot, uint32_t *outFree)
{
	if (vmcCheckMagic(slot) != 0) {
		*outFree = 0;
		return VMC_ERR_UNFORMATTED;
	}
	*outFree = 0;
	for (int32_t i = 0; i < 15; ++i) {
		if ((s_vmcSlots[slot].dirEntries[i].allocState & 0xF0u) != 0x50u) {
			s_vmcSlots[slot].dirEntries[i].filename[0] = '\0';
			++(*outFree);
		}
	}
	return 0;
}

static int32_t vmcCreateEntry(uint32_t slot, const char *name)
{
	VmcDirEntry *found = NULL;
	int32_t r = vmcFindEntry(slot, name, &found);
	if (r != VMC_ERR_NOT_FOUND)
		return r;

	VmcDirEntry *entries = s_vmcSlots[slot].dirEntries;
	VmcDirEntry *freeSlot = NULL;
	for (int32_t i = 0; i < 15; ++i) {
		if ((entries[i].allocState & 0xF0u) != 0x50u) {
			freeSlot = &entries[i];
			break;
		}
	}
	if (freeSlot == NULL)
		return VMC_ERR_NO_SPACE;

	freeSlot->allocState = 0x51;
	freeSlot->fileSize = 0x2000;
	freeSlot->nextBlock = 0xFFFF;
	freeSlot->protectFlag = 0;
	vmcCopyStr(freeSlot->filename, name, 21);
	memset(freeSlot->reserved, 0, 95);
	return vmcWriteDirEntry(slot, freeSlot);
}

static int32_t vmcExtendEntry(uint32_t slot, VmcDirEntry *entry, uint32_t newSize)
{
	VmcDirEntry *cur = entry;
	if (cur->fileSize < newSize) {
		cur->fileSize = newSize;
		int32_t r = vmcWriteDirEntry(slot, cur);
		if (r < 0)
			return r;
	}

	uint32_t need = newSize - 0x2000;
	while (cur->nextBlock != 0xFFFF) {
		need -= 0x2000;
		cur = &s_vmcSlots[slot].dirEntries[cur->nextBlock];
	}
	if (need < 0x2000)
		return VMC_ERR_INVALID_ARG;

	if (cur->allocState != 0x51)
		cur->allocState = 0x52;

	VmcDirEntry *entries = s_vmcSlots[slot].dirEntries;
	for (;;) {
		VmcDirEntry *next = NULL;
		for (int32_t i = 0; i < 15; ++i) {
			if ((entries[i].allocState & 0xF0u) != 0x50u) {
				next = &entries[i];
				break;
			}
		}
		if (next == NULL)
			return VMC_ERR_NO_SPACE;

		cur->nextBlock = (uint16_t)(next - entries);
		int32_t r = vmcWriteDirEntry(slot, cur);
		if (r < 0)
			return r;
		need -= 0x2000;
		next->protectFlag = 0;
		if (need == 0) {
			next->allocState = 0x53;
			next->nextBlock = 0xFFFF;
			r = vmcWriteDirEntry(slot, next);
			return (r < 0) ? r : 0;
		}
		next->allocState = 0x52;
		cur = next;
	}
}

static int32_t vmcDeleteEntry(uint32_t slot, const char *name)
{
	VmcDirEntry *cur = NULL;
	int32_t r = vmcFindEntry(slot, name, &cur);
	if (r != VMC_ERR_EXISTS)
		return r;

	for (;;) {
		uint16_t nextIdx = cur->nextBlock;
		cur->allocState = 0xA0;
		cur->fileSize = 0;
		memset(cur->filename, 0, 21);
		cur->protectFlag = 0;
		cur->nextBlock = 0xFFFF;
		r = vmcWriteDirEntry(slot, cur);
		if (r < 0)
			return r;
		if (nextIdx == 0xFFFF)
			return 0;
		cur = &s_vmcSlots[slot].dirEntries[nextIdx];
	}
}

static int32_t vmcListEntries(uint32_t slot, int32_t skip, int32_t maxCount,
			      VmcDirEntry **outList, int32_t *outCount)
{
	VmcDirEntry *entries = s_vmcSlots[slot].dirEntries;
	*outCount = 0;
	for (int32_t i = 0; i < 15; ++i) {
		if (entries[i].allocState != 0x51)
			continue;
		if (maxCount < 0) {
			++(*outCount);
			continue;
		}
		if (skip != 0) {
			--skip;
			continue;
		}
		if (maxCount <= *outCount)
			break;
		outList[*outCount] = &entries[i];
		++(*outCount);
	}
	return 0;
}

static int32_t vmcWriteBlocks(uint32_t slot, VmcDirEntry *entry, const void *src,
			      int32_t offset, uint32_t len)
{
	VmcDirEntry *entries = s_vmcSlots[slot].dirEntries;
	VmcDirEntry *cur = entry;
	int32_t off = offset;
	while (off > 0x1FFF) {
		if (cur->nextBlock == 0xFFFF)
			return 0;
		off -= 0x2000;
		cur = &entries[cur->nextBlock];
	}

	const uint8_t *p = static_cast<const uint8_t *>(src);
	uint32_t remain = len;
	for (;;) {
		uint32_t chunk = (uint32_t)(0x2000 - off);
		if (chunk > remain)
			chunk = remain;
		int32_t blkIdx = (int32_t)(cur - entries) + 1;
		int32_t r = vmcWriteSectors(slot, p, (uint32_t)(off + (blkIdx << 13)), chunk);
		off = 0;
		if (r < 0)
			return r;
		p += chunk;
		remain -= chunk;
		if (remain == 0)
			return (int32_t)len;
		if (cur->nextBlock == 0xFFFF)
			return 0;
		cur = &entries[cur->nextBlock];
	}
}

static int32_t vmcReadBlocks(uint32_t slot, VmcDirEntry *entry, void *dst,
			     int32_t offset, uint32_t len)
{
	VmcDirEntry *entries = s_vmcSlots[slot].dirEntries;
	VmcDirEntry *cur = entry;
	int32_t off = offset;
	while (off > 0x1FFF) {
		if (cur->nextBlock == 0xFFFF)
			return 0;
		off -= 0x2000;
		cur = &entries[cur->nextBlock];
	}

	uint8_t *p = static_cast<uint8_t *>(dst);
	uint32_t remain = len;
	for (;;) {
		uint32_t chunk = (uint32_t)(0x2000 - off);
		if (chunk > remain)
			chunk = remain;
		int32_t blkIdx = (int32_t)(cur - entries) + 1;
		int32_t r = vmcReadSectors(slot, p, (uint32_t)(off + (blkIdx << 13)), chunk);
		off = 0;
		if (r < 0)
			return r;
		p += chunk;
		remain -= chunk;
		if (remain == 0)
			return (int32_t)len;
		if (cur->nextBlock == 0xFFFF)
			return 0;
		cur = &entries[cur->nextBlock];
	}
}

static int32_t vmcDelete(uint32_t slot, const char *name)
{
	int32_t r = vmcCheckInit();
	if (r < 0)
		return r;
	return vmcDeleteEntry(slot, name);
}

static int32_t vmcCreate(uint32_t slot, const char *name)
{
	int32_t r = vmcCheckInit();
	if (r < 0)
		return r;
	if (*name == '/')
		++name;
	return vmcCreateEntry(slot, name);
}

static int32_t vmcRead(uint32_t slot, const char *name, void *dst, uint32_t offset, uint32_t len)
{
	if ((offset & 0x7Fu) != 0 || (len & 0x7Fu) != 0)
		return VMC_ERR_INVALID_ARG;
	int32_t r = vmcCheckInit();
	if (r < 0)
		return r;
	if (*name == '/')
		++name;
	VmcDirEntry *entry = NULL;
	r = vmcFindEntry(slot, name, &entry);
	if (r != VMC_ERR_EXISTS)
		return r;
	if (entry->fileSize <= offset)
		return 0;
	if (entry->fileSize < offset + len)
		len = entry->fileSize - offset;
	return vmcReadBlocks(slot, entry, dst, (int32_t)offset, len);
}

static int32_t vmcWrite(uint32_t slot, const char *name, const void *src,
			uint32_t offset, uint32_t len)
{
	if ((offset & 0x7Fu) != 0 || (len & 0x7Fu) != 0)
		return VMC_ERR_INVALID_ARG;
	int32_t r = vmcCheckInit();
	if (r < 0)
		return r;
	if (*name == '/')
		++name;
	VmcDirEntry *entry = NULL;
	r = vmcFindEntry(slot, name, &entry);
	if (r == VMC_ERR_NOT_FOUND) {
		r = vmcCreateEntry(slot, name);
		if (r < 0)
			return r;
		r = vmcFindEntry(slot, name, &entry);
		if (r < 0)
			return r;
	} else if (r != VMC_ERR_EXISTS) {
		return r;
	}
	if (entry->fileSize < offset)
		return VMC_ERR_INVALID_ARG;
	if (entry->fileSize < offset + len) {
		r = vmcExtendEntry(slot, entry, offset + len);
		if (r < 0)
			return r;
	}
	r = vmcWriteBlocks(slot, entry, src, (int32_t)offset, len);
	return (r < 0) ? r : (int32_t)len;
}

static const char *vmcGetEntryName(uint32_t slot, int32_t index)
{
	VmcDirEntry *e = &s_vmcSlots[slot].dirEntries[index];
	if (e->allocState == 0x51)
		return e->filename;
	return NULL;
}

extern "C" {

int32_t vmcLibInit(void)
{
	return (s_vmcNotInit != 0) ? VMC_ERR_NOT_READY : 0;
}

int32_t vmcLibTerm(void)
{
	return (s_vmcNotInit != 0) ? VMC_ERR_NOT_READY : 0;
}

int32_t vmcLibLock(void)
{
	return (s_vmcNotInit != 0) ? VMC_ERR_NOT_READY : 0;
}

int32_t vmcLibCheckState(void)
{
	return (s_vmcNotInit != 0) ? VMC_ERR_NOT_READY : 0;
}

char *vmcCatStr(char *dst, const char *src, int32_t maxLen)
{
	char *p = dst;
	int32_t curLen = 0;
	for (;;) {
		curLen = (int32_t)(p - dst);
		if (*++p == '\0')
			break;
		if (p == dst + 256) {
			curLen = 256;
			break;
		}
	}
	if (maxLen - curLen - 1 > 0) {
		*p++ = *src;
		if (src[1] != '\0') {
			int32_t rem = maxLen - curLen - 1;
			while (--rem > 0 && src[1] != '\0') {
				*p++ = *++src;
			}
		}
	}
	*p = '\0';
	return dst;
}

int32_t vmcRenameEntry(uint32_t slot, const char *oldName, const char *newName)
{
	VmcDirEntry *entry = NULL;
	int32_t r = vmcFindEntry(slot, newName, &entry);
	if (r != VMC_ERR_NOT_FOUND)
		return r;
	r = vmcFindEntry(slot, oldName, &entry);
	if (r != VMC_ERR_EXISTS)
		return r;
	entry->protectFlag = 0;
	vmcCopyStr(entry->filename, newName, 21);
	return vmcWriteDirEntry(slot, entry);
}

int32_t vmcSetProtect(uint32_t slot, const char *name, uint8_t flag)
{
	VmcDirEntry *entry = NULL;
	int32_t r = vmcFindEntry(slot, name, &entry);
	if (r != VMC_ERR_EXISTS)
		return r;
	entry->protectFlag = flag;
	return vmcWriteDirEntry(slot, entry);
}

int32_t vmcGetCardId(uint32_t slot, uint32_t *outId)
{
	VmcCardSlot *card = &s_vmcSlots[slot];
	if (card->headerSector[0] != 'M' && card->headerSector[1] != 'C')
		return VMC_ERR_UNFORMATTED;
	uint32_t *hdrWords = reinterpret_cast<uint32_t *>(card->headerSector);
	outId[0] = hdrWords[1];
	outId[1] = hdrWords[2];
	return 0;
}

int32_t vmcSetCardId(uint32_t slot, const uint32_t *inId)
{
	VmcCardSlot *card = &s_vmcSlots[slot];
	if (card->headerSector[0] != 'M' && card->headerSector[1] != 'C')
		return VMC_ERR_UNFORMATTED;
	uint32_t *hdrWords = reinterpret_cast<uint32_t *>(card->headerSector);
	hdrWords[1] = inId[0];
	hdrWords[2] = inId[1];
	uint8_t x = 0;
	for (uint32_t k = 0; k < 127; ++k)
		x ^= card->headerSector[k];
	card->headerSector[127] = x;
	return vmcWriteSectors(slot, card->headerSector, 0, 0x80);
}

int32_t vmcFormat(uint32_t slot)
{
	int32_t r = vmcLibCheckState();
	if (r < 0)
		return r;
	return vmcMountCard(slot);
}

int32_t vmcStat(uint32_t slot, const char *path, VmcStatInfo *outInfo)
{
	int32_t r = vmcLibCheckState();
	if (r < 0)
		return r;
	memset(outInfo, 0, sizeof(*outInfo));
	const char *name = path;
	if (*name == '/') {
		if (name[1] == '\0') {
			uint32_t freeBlocks = 0;
			r = vmcCountFreeBlocks(slot, &freeBlocks);
			if (r < 0)
				return r;
			outInfo->size = 15u - freeBlocks;
			outInfo->mode = 0x8427;
			vmcCopyStr(outInfo->name, path, 32);
			return 0;
		}
		++name;
	}
	VmcDirEntry *entry = NULL;
	r = vmcFindEntry(slot, name, &entry);
	if (r != VMC_ERR_EXISTS)
		return r;
	outInfo->size = entry->fileSize;
	outInfo->mode = entry->protectFlag ? 0x9803 : 0x9003;
	vmcCopyStr(outInfo->name, path, 32);
	return 0;
}

int32_t vmcChmod(uint32_t slot, const char *name, uint16_t mode)
{
	int32_t r = vmcLibCheckState();
	if (r < 0)
		return r;
	return vmcSetProtect(slot, name, (mode & 0x0800u) ? 1 : 0);
}

int32_t vmcSetCardIdWrap(uint32_t slot, const uint32_t *inId)
{
	return vmcSetCardId(slot, inId);
}

int32_t vmcGetCardIdWrap(uint32_t slot, uint32_t *outId)
{
	return vmcGetCardId(slot, outId);
}

} /* extern "C" */

static int32_t vmcSignVmp(void *buf)
{
	if (buf == NULL)
		return (int32_t)0x80000000;
	VmpFileHeader *hdr = static_cast<VmpFileHeader *>(buf);
	memset(hdr, 0, sizeof(*hdr));
	hdr->magic = VMP_MAGIC;
	hdr->headerSize = VMP_HEADER_SIZE;
	hdr->flags = 0;

	uint8_t seed[20];
	uint8_t mac[20];
	uint8_t hmacCtx[208];
	int32_t r = gamedataPsvGenSeed(seed);
	if (r < 0)
		return r;
	memcpy(hdr->seed, seed, 20);
	r = gamedataPsvHmacInit(hmacCtx, 0, seed);
	if (r != 0)
		return r;
	r = gamedataPsvHmacUpdate(hmacCtx, VMP_TOTAL_SIZE, buf);
	if (r != 0)
		return r;
	r = gamedataPsvHmacFinal(hmacCtx, mac);
	if (r != 0)
		return r;
	memcpy(hdr->hash, mac, 20);
	return 0;
}

static int32_t vmcVerifyVmp(void *buf, uint32_t *outHeaderSize)
{
	if (buf == NULL || outHeaderSize == NULL)
		return (int32_t)0x80000000;
	*outHeaderSize = 0;
	VmpFileHeader *hdr = static_cast<VmpFileHeader *>(buf);
	if (hdr->magic != VMP_MAGIC)
		return (int32_t)0x80000001;
	if (hdr->flags != 0)
		return (int32_t)0x80000002;

	uint32_t hdrSize = hdr->headerSize;
	uint8_t savedHash[20];
	uint8_t seed[20];
	uint8_t calcHash[20];
	uint8_t hmacCtx[208];

	memcpy(savedHash, hdr->hash, 20);
	memset(hdr->hash, 0, 20);
	memcpy(seed, hdr->seed, 20);

	int32_t r = gamedataPsvHmacInit(hmacCtx, 0, seed);
	if (r < 0)
		return r;
	r = gamedataPsvHmacUpdate(hmacCtx, (uint64_t)hdrSize + VMP_CARD_SIZE, buf);
	if (r != 0)
		return r;
	r = gamedataPsvHmacFinal(hmacCtx, calcHash);
	if (r != 0)
		return r;
	if (gamedataVmcMemcmp(calcHash, savedHash, 20) != 0)
		return (int32_t)0x80000001;
	*outHeaderSize = hdrSize;
	memcpy(hdr->hash, savedHash, 20);
	return 0;
}

static int32_t vmcLoadFile(const char *path)
{
	SceUID fd = sceIoOpen(path, 1, 0);
	if (fd < 0)
		return fd;
	SceSSize nread = sceIoRead(fd, s_vmpWorkBuf, VMP_TOTAL_SIZE);
	sceIoClose(fd);
	if (nread != VMP_TOTAL_SIZE)
		return (int32_t)0x80000001;
	uint32_t hdrSize = 0;
	int32_t r = vmcVerifyVmp(s_vmpWorkBuf, &hdrSize);
	if (r != 0)
		return r;
	return (vmcMountCard(0) < 0) ? (int32_t)0x80000001 : 0;
}

static int32_t vmcSaveFile(const char *path)
{
	SceUID fd = sceIoOpen(path, 2, 0666);
	if (fd < 0)
		return fd;
	SceSSize nwritten = sceIoWrite(fd, s_vmpWorkBuf, VMP_TOTAL_SIZE);
	sceIoClose(fd);
	return (nwritten == VMP_TOTAL_SIZE) ? 0 : (int32_t)0x80000001;
}

extern "C" {

int32_t vmcCoreInit(void *workBuf, uint32_t size)
{
	if (size != VMP_TOTAL_SIZE || ((uintptr_t)workBuf & 0xFu) != 0)
		return (int32_t)0x80010016;
	s_vmpWorkBuf = static_cast<uint8_t *>(workBuf);
	s_vmcSlots[0].cardData = s_vmpWorkBuf + VMP_HEADER_SIZE;
	return 0;
}

int32_t vmcCoreGetEntryCount(void *vmcHandle, uint32_t *outMax, uint32_t *outCount)
{
	const char *path = static_cast<const char *>(vmcHandle);
	int32_t r = vmcLoadFile(path);
	if (r != 0)
		return r;
	uint32_t freeBlocks = 0;
	int32_t count = 0;
	if (vmcCountFreeBlocksClear(0, &freeBlocks) < 0 ||
	    vmcListEntries(0, 0, -1, NULL, &count) < 0)
		return (int32_t)0x80010005;
	*outMax = freeBlocks << 13;
	*outCount = (uint32_t)count;
	return 0;
}

int32_t vmcCoreGetEntries(void *vmcHandle, void *outEntries)
{
	const char *path = static_cast<const char *>(vmcHandle);
	int32_t r = vmcLoadFile(path);
	if (r != 0)
		return r;

	VmcExportEntry *list = static_cast<VmcExportEntry *>(outEntries);
	memset(list, 0, 15 * sizeof(VmcExportEntry));

	int32_t usedBlocks = 0;
	int32_t outIdx = 0;
	for (int32_t i = 0; i < 15; ++i) {
		const char *name = vmcGetEntryName(0, i);
		if (name == NULL || name[0] == '\0')
			continue;
		VmcExportEntry *dst = &list[outIdx];
		memcpy(dst->name, name, 32);
		if (vmcRead(0, name, dst->header, 0, 0x80) < 0)
			return (int32_t)0x80010005;
		int32_t iconFrames = dst->header[2] & 3;
		int32_t blockCount = dst->header[3];
		if (iconFrames == 0 || (15 - usedBlocks) < blockCount)
			return (int32_t)0x80010005;

		uint16_t *clut = reinterpret_cast<uint16_t *>(dst->header + 0x60);
		for (int32_t c = 0; c < 16; ++c) {
			if (clut[c] != 0)
				clut[c] |= 0x8000u;
		}

		for (int32_t frame = 0; frame < iconFrames; ++frame) {
			uint8_t *frameBuf = dst->iconPixels[frame];
			if (vmcRead(0, name, frameBuf + 0x80, (uint32_t)((frame + 1) * 0x80), 0x80) < 0)
				return (int32_t)0x80010005;
			for (int32_t row = 0; row < 16; ++row) {
				uint8_t *srcRow = frameBuf + 0x80 + (row * 8);
				uint8_t *dstRow = frameBuf + (row * 16);
				memcpy(dstRow, srcRow, 8);
				memset(dstRow + 8, 0, 8);
			}
		}
		usedBlocks += blockCount;
		++outIdx;
	}
	return 0;
}

int32_t vmcCoreReadIcon(void *vmcHandle, const char *saveName, void *buf, uint32_t size)
{
	const char *path = static_cast<const char *>(vmcHandle);
	int32_t r = vmcLoadFile(path);
	if (r != 0)
		return r;
	if (vmcRead(0, saveName, buf, 0, size) < 0)
		return (int32_t)0x80010005;
	return 0;
}

int32_t vmcCoreWriteSave(void *vmcHandle, const char *saveName, const void *buf, uint32_t size)
{
	const char *path = static_cast<const char *>(vmcHandle);
	int32_t r = vmcLoadFile(path);
	if (r != 0)
		return r;
	int32_t cr = vmcCreate(0, saveName);
	if ((cr < 0 && cr != VMC_ERR_EXISTS) || vmcWrite(0, saveName, buf, 0, size) < 0)
		return (int32_t)0x80010005;
	r = vmcSignVmp(s_vmpWorkBuf);
	if (r < 0)
		return r;
	return vmcSaveFile(path);
}

int32_t vmcCoreDeleteSave(void *vmcHandle, const char *saveName)
{
	const char *path = static_cast<const char *>(vmcHandle);
	int32_t r = vmcLoadFile(path);
	if (r != 0)
		return r;
	if (vmcDelete(0, saveName) < 0)
		return (int32_t)0x80010005;
	r = vmcSignVmp(s_vmpWorkBuf);
	if (r < 0)
		return r;
	return vmcSaveFile(path);
}

} /* extern "C" */
