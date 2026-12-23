#include <std/string.h>
#include "pub_endian.h"
#include "pub_self.h"
#include "zlib.h"

#define SELF_VERSION_PS3	2
#define SELF_VERSION_VITA	3
#define SELF_FLAG_FAKE		0x80
#define SELF_FLAG_LITTLE	0x40
#define SELF_AUTHORITY_NPDRM	8

/* the control information's kinds */
#define SELF_CONTROL_FLAGS	1
#define SELF_CONTROL_DIGEST	2
#define SELF_CONTROL_DIGEST_VITA	4
#define SELF_CONTROL_ATTRIBUTE	6
#define SELF_CONTROL_SIZE_MAX	0x50

#define SELF_COMPRESSION_NONE	1
#define SELF_COMPRESSION_DEFLATE	2
#define SELF_VERSION_ENTRY_PRESENT	1

#define SELF_HEAD_SIZE_MAX	0x2000
#define SELF_BUFFER_SIZE	0x8000
#define SELF_INFLATE_SIZE	0x4000
#define SELF_INFLATE_REST_MIN	0x2000
#define SELF_PATH_SIZE		256
/* the publishing tools' library was compiled with an older zlib.h than it is linked with */
#define SELF_ZLIB_VERSION	"1.2.3"
/* the certificates' areas at the end */
#define SELF_FOOTER_SIZE	0x30
#define SELF_FOOTER_SIZE_VITA	0x40
#define SELF_FOOTER_SIZE_VITA_LARGE	0x200

#define ELF_SEGMENT_LOAD		1
#define ELF_SEGMENT_SCE_RELOCATION	0x60000000
#define ELF_SEGMENT_SCE_COMMENT		0x6fffff00
#define ELF_SEGMENT_SCE_VERSION		0x6fffff01
#define ELF_SEGMENT_PRX_RELOCATION	0x700000a4
#define ELF_SEGMENT_PRX_RELOCATION2	0x700000a8

struct SelfHeader {
	uint8_t magic[4];
	uint32_t version;
	uint8_t flags;
	uint8_t revision;
	uint16_t type;
	uint32_t metadataOffset;
	uint64_t headerSize;
	uint64_t elfSize;
};

/* PlayStation Vita's is longer */
struct SelfHeaderVita {
	SelfHeader common;
	uint64_t fileSize;
	uint64_t padding;
};

struct SelfExtHeader {
	uint64_t version;
	uint64_t authorityOffset;
	uint64_t elfOffset;
	uint64_t segmentOffset;
	uint64_t sectionOffset;
	uint64_t segmentInfoOffset;
	uint64_t versionOffset;
	uint64_t controlOffset;
	uint64_t controlSize;
	uint64_t sectionInfo;
};

struct SelfAuthority {
	uint64_t authorityId;
	uint32_t vendorId;
	uint32_t type;
	uint64_t version;
	uint64_t padding;
};

struct SelfSegmentInfo {
	uint64_t offset;
	uint64_t size;
	uint32_t compression;
	uint32_t padding;
	uint64_t encryption;
};

struct SelfVersionHeader {
	uint32_t version;
	uint32_t num;
	uint32_t padding[2];
};

struct SelfVersionEntry {
	uint16_t section;
	uint16_t isPresent;
	uint32_t padding[3];
	uint64_t offset;
	uint64_t size;
};

struct SelfControl {
	uint32_t type;
	uint32_t size;
	uint64_t next;
	union {
		uint64_t flags[4];
		struct {
			uint8_t key[20];
			uint8_t digest[20];
			uint64_t systemVersion;
		} digest;
		struct {
			uint8_t key[20];
			uint8_t digest[32];
			uint32_t padding;
			uint64_t systemVersion;
		} digestVita;
		uint8_t data[SELF_CONTROL_SIZE_MAX - 16];
	};
};

/* a part of a file: where it is in it and where it is to be */
struct SelfPart {
	uint64_t fileOffset;
	uint64_t fileSize;
	uint64_t offset;
	uint64_t size;
	uint32_t compression;
};

static SelfControl *ConvertControl(SelfControl *control, bool isLittle)
{
	uint32_t type = control->type;
	uint32_t size = control->size;
	uint64_t next = control->next;

	if (isLittle) {
		type = PubSwap32(type);
		size = PubSwap32(size);
		next = PubSwap64(next);
	}
	type = PubSwap32(type);
	control->type = type;
	control->size = PubSwap32(size);
	control->next = PubSwap64(next);
	switch (type) {
	case SELF_CONTROL_FLAGS:
		if (isLittle) {
			for (int i = 0; i < 4; i++)
				control->flags[i] = PubSwap64(control->flags[i]);
		}
		for (int i = 0; i < 4; i++)
			control->flags[i] = PubSwap64(control->flags[i]);
		break;
	case SELF_CONTROL_DIGEST:
		control->digest.systemVersion =
			PubToHost64(control->digest.systemVersion, isLittle);
		break;
	case SELF_CONTROL_DIGEST_VITA:
		control->digestVita.systemVersion =
			PubToHost64(control->digestVita.systemVersion, isLittle);
		break;
	}
	return control;
}

static SelfVersionEntry *ConvertVersionEntry(SelfVersionEntry *entry, bool isLittle)
{
	uint16_t section = entry->section;
	uint16_t isPresent = entry->isPresent;
	uint32_t first = entry->padding[0];
	uint32_t second = entry->padding[1];
	uint32_t third = entry->padding[2];
	uint64_t offset = entry->offset;
	uint64_t size = entry->size;

	if (isLittle) {
		section = PubSwap16(section);
		isPresent = PubSwap16(isPresent);
		first = PubSwap32(first);
		second = PubSwap32(second);
		third = PubSwap32(third);
		offset = PubSwap64(offset);
		size = PubSwap64(size);
	}
	entry->section = PubSwap16(section);
	entry->isPresent = PubSwap16(isPresent);
	entry->padding[0] = PubSwap32(first);
	entry->padding[1] = PubSwap32(second);
	entry->padding[2] = PubSwap32(third);
	entry->offset = PubSwap64(offset);
	entry->size = PubSwap64(size);
	return entry;
}

static SelfVersionHeader *ConvertVersionHeader(SelfVersionHeader *header, bool isLittle)
{
	uint32_t version = header->version;
	uint32_t num = header->num;
	uint32_t first = header->padding[0];
	uint32_t second = header->padding[1];

	if (isLittle) {
		version = PubSwap32(version);
		num = PubSwap32(num);
		first = PubSwap32(first);
		second = PubSwap32(second);
	}
	header->version = PubSwap32(version);
	header->num = PubSwap32(num);
	header->padding[0] = PubSwap32(first);
	header->padding[1] = PubSwap32(second);
	return header;
}

static SelfSegmentInfo *ConvertSegmentInfo(SelfSegmentInfo *info, bool isLittle)
{
	uint64_t offset = info->offset;
	uint64_t size = info->size;
	uint32_t compression = info->compression;
	uint32_t padding = info->padding;
	uint64_t encryption = info->encryption;

	if (isLittle) {
		offset = PubSwap64(offset);
		size = PubSwap64(size);
		compression = PubSwap32(compression);
		padding = PubSwap32(padding);
		encryption = PubSwap64(encryption);
	}
	info->offset = PubSwap64(offset);
	info->size = PubSwap64(size);
	info->compression = PubSwap32(compression);
	info->padding = PubSwap32(padding);
	info->encryption = PubSwap64(encryption);
	return info;
}

static SelfAuthority *ConvertAuthority(SelfAuthority *authority, bool isLittle)
{
	uint64_t authorityId = authority->authorityId;
	uint32_t type = authority->type;
	uint64_t version = authority->version;
	uint64_t padding = authority->padding;

	if (isLittle) {
		authorityId = PubSwap64(authorityId);
		type = PubSwap32(type);
		version = PubSwap64(version);
		padding = PubSwap64(padding);
	}
	authority->authorityId = PubSwap64(authorityId);
	authority->type = PubSwap32(type);
	authority->version = PubSwap64(version);
	authority->padding = PubSwap64(padding);
	return authority;
}

static SelfExtHeader *ConvertExtHeader(SelfExtHeader *header, bool isLittle)
{
	uint64_t version = header->version;
	uint64_t authorityOffset = header->authorityOffset;
	uint64_t elfOffset = header->elfOffset;
	uint64_t segmentOffset = header->segmentOffset;
	uint64_t sectionOffset = header->sectionOffset;
	uint64_t segmentInfoOffset = header->segmentInfoOffset;
	uint64_t versionOffset = header->versionOffset;
	uint64_t controlOffset = header->controlOffset;
	uint64_t controlSize = header->controlSize;
	uint64_t sectionInfo = header->sectionInfo;

	if (isLittle) {
		version = PubSwap64(version);
		authorityOffset = PubSwap64(authorityOffset);
		elfOffset = PubSwap64(elfOffset);
		segmentOffset = PubSwap64(segmentOffset);
		sectionOffset = PubSwap64(sectionOffset);
		segmentInfoOffset = PubSwap64(segmentInfoOffset);
		versionOffset = PubSwap64(versionOffset);
		controlOffset = PubSwap64(controlOffset);
		controlSize = PubSwap64(controlSize);
		sectionInfo = PubSwap64(sectionInfo);
	}
	header->version = PubSwap64(version);
	header->authorityOffset = PubSwap64(authorityOffset);
	header->elfOffset = PubSwap64(elfOffset);
	header->segmentOffset = PubSwap64(segmentOffset);
	header->sectionOffset = PubSwap64(sectionOffset);
	header->segmentInfoOffset = PubSwap64(segmentInfoOffset);
	header->versionOffset = PubSwap64(versionOffset);
	header->controlOffset = PubSwap64(controlOffset);
	header->controlSize = PubSwap64(controlSize);
	header->sectionInfo = PubSwap64(sectionInfo);
	return header;
}

static SelfHeader *ConvertHeader(SelfHeader *header)
{
	bool isLittle = false;
	uint32_t version = header->version;
	uint16_t type = header->type;
	uint32_t metadataOffset = header->metadataOffset;
	uint64_t headerSize = header->headerSize;
	uint64_t elfSize = header->elfSize;

	if (header->flags & SELF_FLAG_LITTLE)
		isLittle = true;
	if (isLittle) {
		version = PubSwap32(version);
		type = PubSwap16(type);
		metadataOffset = PubSwap32(metadataOffset);
		headerSize = PubSwap64(headerSize);
		elfSize = PubSwap64(elfSize);
	}
	version = PubSwap32(version);
	header->version = version;
	header->type = PubSwap16(type);
	header->metadataOffset = PubSwap32(metadataOffset);
	header->headerSize = PubSwap64(headerSize);
	header->elfSize = PubSwap64(elfSize);
	if (version == SELF_VERSION_VITA) {
		SelfHeaderVita *vita = (SelfHeaderVita *)header;

		vita->fileSize = PubToHost64(vita->fileSize, isLittle);
	}
	return header;
}

/* the extended header is after the header, whose size is by the version */
static inline SelfExtHeader *GetExtHeader(char *data, const SelfHeader *header, bool isLittle)
{
	if (header->version == SELF_VERSION_PS3)
		return ConvertExtHeader((SelfExtHeader *)(data + sizeof(SelfHeader)), isLittle);
	return ConvertExtHeader((SelfExtHeader *)(data + sizeof(SelfHeaderVita)), isLittle);
}

CSelfInfo::CSelfInfo(CStream *stream)
	: m_isValid(false), m_isFake(true), m_isLittle(false), m_version(0), m_isNpdrm(false),
	  m_isAuthorityValid(false), m_isAuthoritySpecial(false), m_isCompressed(false),
	  m_hasDigest(false), m_authorityId(0), m_elfOffset(0), m_headerSize(0), m_elfSize(0),
	  m_versionOffset(0), m_versionSize(0), m_attribute(NULL)
{
	sce_paf_memset(m_digest, 0, sizeof(m_digest));
	for (int i = 0; i < 4; i++)
		m_controlFlags[i] = 0;
	if (stream->open() != 0)
		return;

	do {
		char data[128];
		if (stream->read(data, sizeof(data)) != sizeof(data))
			break;
		if (sce_paf_memcmp(data, "SCE", 4) != 0)
			break;

		SelfHeader *header = ConvertHeader((SelfHeader *)data);
		m_isLittle = (header->flags & SELF_FLAG_LITTLE) != 0;
		m_version = header->version;

		SelfExtHeader *ext;
		if (m_version == SELF_VERSION_PS3)
			ext = ConvertExtHeader((SelfExtHeader *)(data + sizeof(SelfHeader)),
					       m_isLittle);
		else if (m_version == SELF_VERSION_VITA)
			ext = ConvertExtHeader((SelfExtHeader *)(data + sizeof(SelfHeaderVita)),
					       m_isLittle);
		else
			break;
		m_isFake = (header->flags & SELF_FLAG_FAKE) != 0;
		m_headerSize = header->headerSize;
		m_elfSize = header->elfSize;
		m_elfOffset = ext->elfOffset;

		union {
			SelfAuthority authority;
			SelfSegmentInfo segment;
			SelfVersionHeader version;
			SelfVersionEntry entry;
		} item;
		if (stream->seek(ext->authorityOffset) != 0)
			break;
		if (stream->read(&item.authority, sizeof(item.authority)) !=
		    sizeof(item.authority))
			break;
		SelfAuthority *authority = ConvertAuthority(&item.authority, m_isLittle);
		m_isNpdrm = authority->type == SELF_AUTHORITY_NPDRM;
		m_authorityId = authority->authorityId;

		uint32_t group = m_authorityId >> 60;
		uint32_t kind = (m_authorityId >> 52) & 0xff;
		uint32_t vendor = (m_authorityId >> 24) & 0xffffff;
		uint32_t program = m_authorityId & 0xffffff;
		if (m_version == SELF_VERSION_PS3) {
			if (group == 1 && kind == 1 && vendor == 1 && program == 3)
				m_isAuthorityValid = true;
			if (((group == 1 && kind == 1 && vendor == 0x400001 && program == 0x401) ||
			     (group == 1 && kind == 1 && vendor == 1 && program == 0x400)) &&
			    !m_isFake)
				m_isAuthorityValid = true;
			if ((group == 1 && kind == 7 && vendor >= 0x1000 && vendor <= 0x10ff &&
			     program == 1) ||
			    (group == 1 && kind == 7 && vendor == 0x56 && program == 1) ||
			    (group == 1 && kind == 7 && vendor == 0x200057 && program == 1)) {
				if (!m_isFake)
					m_isAuthorityValid = true;
				m_isAuthoritySpecial = true;
			}
		} else if (m_version == SELF_VERSION_VITA) {
			if (m_authorityId == 0x2f00000000000001ULL)
				m_isAuthorityValid = true;
			if (m_authorityId == 0x2f00000000000002ULL)
				m_isAuthorityValid = true;
			if (m_authorityId == 0x2800000000000030ULL) {
				if (!m_isFake)
					m_isAuthorityValid = true;
				m_isAuthoritySpecial = true;
			}
		}

		union {
			Elf32Header narrow;
			Elf64Header wide;
			uint8_t data[64];
		} elf;
		if (stream->seek(m_elfOffset) != 0)
			break;
		if (stream->read(&elf, sizeof(elf)) != sizeof(elf))
			break;
		int elfClass = elf.data[ELF_CLASS_INDEX];
		if (sce_paf_memcmp(elf.data, "\x7f" "ELF", 4) != 0)
			break;
		if (elfClass != ELF_CLASS_64 && elfClass != ELF_CLASS_32)
			break;
		int segmentNum;
		if (elfClass == ELF_CLASS_64)
			segmentNum = ConvertElfHeader(&elf.wide)->e_phnum;
		else
			segmentNum = ConvertElfHeader(&elf.narrow)->e_phnum;

		bool isBroken = false;
		if (stream->seek(ext->segmentInfoOffset) != 0)
			break;
		for (int16_t i = 0; i < segmentNum; i++) {
			SelfSegmentInfo info;

			if (stream->read(&info, sizeof(info)) != sizeof(info)) {
				isBroken = true;
				break;
			}
			if (ConvertSegmentInfo(&info, m_isLittle)->compression !=
			    SELF_COMPRESSION_NONE) {
				m_isCompressed = true;
				break;
			}
		}
		if (isBroken)
			break;

		if (ext->versionOffset != 0) {
			if (stream->seek(ext->versionOffset) != 0)
				break;
			if (stream->read(&item.version, sizeof(item.version)) !=
			    sizeof(item.version))
				break;
			int num = ConvertVersionHeader(&item.version, m_isLittle)->num;
			for (int i = 0; i < num; i++) {
				if (stream->read(&item.entry, sizeof(item.entry)) !=
				    sizeof(item.entry)) {
					isBroken = true;
					break;
				}
				SelfVersionEntry *entry =
					ConvertVersionEntry(&item.entry, m_isLittle);
				if (entry->isPresent == SELF_VERSION_ENTRY_PRESENT) {
					m_versionOffset = entry->offset;
					m_versionSize = entry->size;
					break;
				}
			}
			if (isBroken)
				break;
		}

		if (ext->controlOffset != 0) {
			uint64_t offset = ext->controlOffset;

			for (;;) {
				SelfControl control;

				if (stream->seek(offset) != 0 ||
				    stream->read(&control, 16) != 16) {
					isBroken = true;
					break;
				}
				uint32_t size = PubToHost32(control.size, m_isLittle);
				uint64_t next = PubToHost64(control.next, m_isLittle);
				uint32_t type = PubToHost32(control.type, m_isLittle);
				if (size <= sizeof(control)) {
					int rest = size - 16;

					if (stream->read(control.data, rest) != rest) {
						isBroken = true;
						break;
					}
					SelfControl *converted = ConvertControl(&control, m_isLittle);
					switch (converted->type) {
					case SELF_CONTROL_FLAGS:
						m_controlFlags[0] = converted->flags[0];
						m_controlFlags[1] = converted->flags[1];
						m_controlFlags[2] = converted->flags[2];
						m_controlFlags[3] = converted->flags[3];
						break;
					case SELF_CONTROL_DIGEST:
						m_hasDigest = true;
						sce_paf_memcpy(m_digest, converted->digest.digest,
							       sizeof(converted->digest.digest));
						break;
					case SELF_CONTROL_DIGEST_VITA:
						m_hasDigest = true;
						sce_paf_memcpy(m_digest,
							       converted->digestVita.digest,
							       sizeof(converted->digestVita.digest));
						break;
					}
				} else if (type == SELF_CONTROL_ATTRIBUTE &&
					   size == 16 + sizeof(SelfAttribute)) {
					m_attribute = new SelfAttribute;
					if (m_attribute == NULL) {
						isBroken = true;
						break;
					}
					if (stream->read(m_attribute, sizeof(SelfAttribute)) !=
					    sizeof(SelfAttribute)) {
						delete m_attribute;
						m_attribute = NULL;
						isBroken = true;
						break;
					}
				}
				offset += size;
				if (next == 0)
					break;
			}
			if (isBroken)
				break;
		}
		m_isValid = true;
	} while (false);
	stream->close();
}

CSelfInfo::~CSelfInfo()
{
	delete m_attribute;
	m_attribute = NULL;
}

/* whether a program's segment is in the file */
static inline bool IsSegmentStored(uint32_t version, uint32_t type)
{
	if (version == SELF_VERSION_PS3)
		return type == ELF_SEGMENT_LOAD || type == ELF_SEGMENT_PRX_RELOCATION ||
		       type == ELF_SEGMENT_PRX_RELOCATION2;
	if (version == SELF_VERSION_VITA)
		return type == ELF_SEGMENT_LOAD || type == ELF_SEGMENT_SCE_RELOCATION ||
		       type == ELF_SEGMENT_PRX_RELOCATION || type == ELF_SEGMENT_SCE_COMMENT ||
		       type == ELF_SEGMENT_SCE_VERSION;
	return false;
}

/* copies a part of the stream to a file */
static inline int CopyPart(CStream *stream, CTempStorage *storage, int index, char *buffer,
			   uint64_t fileSize, uint64_t size)
{
	if (fileSize != size)
		return -1;
	while (fileSize > 0) {
		int part = fileSize > SELF_BUFFER_SIZE ? SELF_BUFFER_SIZE : (int)fileSize;

		if (stream->read(buffer, part) != part)
			return -2;
		if (storage->write(index, buffer, part) != part)
			return -3;
		fileSize -= part;
	}
	return 0;
}

static voidpf AllocateInflate(voidpf argument, uInt num, uInt size);
static void FreeInflate(voidpf argument, voidpf address);

/* writes a compressed part to a file */
static inline int InflatePart(CStream *stream, CTempStorage *storage, int index, char *buffer,
			      uint64_t fileSize, uint64_t size)
{
	char *input = buffer;
	char *output = buffer + SELF_INFLATE_SIZE;
	int flush = Z_NO_FLUSH;
	z_stream inflater;

	if (fileSize == 0 && size == 0)
		return 0;
	sce_paf_memset(&inflater, 0, sizeof(inflater));
	inflater.zalloc = AllocateInflate;
	inflater.zfree = FreeInflate;
	inflater.opaque = NULL;
	if (inflateInit_(&inflater, SELF_ZLIB_VERSION, sizeof(inflater)) != Z_OK) {
		inflateEnd(&inflater);
		return -1;
	}
	inflater.next_in = (Bytef *)input;
	inflater.avail_in = 0;
	inflater.next_out = (Bytef *)output;
	inflater.avail_out = SELF_INFLATE_SIZE;
	for (;;) {
		if (inflater.avail_in == 0 && fileSize > 0) {
			int part = fileSize > SELF_INFLATE_SIZE ? SELF_INFLATE_SIZE :
								  (int)fileSize;

			if (stream->read(input, part) != part) {
				inflateEnd(&inflater);
				return -2;
			}
			inflater.next_in = (Bytef *)input;
			inflater.avail_in = part;
			fileSize -= part;
			if (fileSize == 0)
				flush = Z_FINISH;
		}

		int ret = inflate(&inflater, flush);
		if (ret != Z_OK && ret != Z_STREAM_END && ret != Z_BUF_ERROR) {
			inflateEnd(&inflater);
			return -3;
		}
		if (inflater.avail_out < SELF_INFLATE_REST_MIN || ret == Z_STREAM_END ||
		    ret == Z_BUF_ERROR) {
			uint32_t part = SELF_INFLATE_SIZE - inflater.avail_out;

			if (part > size ||
			    storage->write(index, output, part) != (int)part) {
				inflateEnd(&inflater);
				return -4;
			}
			inflater.next_out = (Bytef *)output;
			inflater.avail_out = SELF_INFLATE_SIZE;
			size -= (int)part;
		}
		if (ret == Z_STREAM_END)
			break;
	}
	inflateEnd(&inflater);
	if (size != 0)
		return -5;
	return 0;
}

/* where an offset in the file goes; 0 when it is inside of a compressed part */
static inline uint64_t ConvertOffset(const SelfPart *parts, int num, uint64_t offset)
{
	if (num == 0)
		return offset;
	for (int i = 0; i < num; i++) {
		const SelfPart *part = &parts[i];

		if (offset < part->fileOffset) {
			if (i == 0)
				return offset;
			part--;
			return part->offset + part->size +
			       (offset - (part->fileOffset + part->fileSize));
		}
		if (part->fileOffset <= offset && offset < part->fileOffset + part->fileSize) {
			if (part->compression == SELF_COMPRESSION_NONE)
				return offset - part->fileOffset + part->offset;
			return 0;
		}
	}
	const SelfPart *last = &parts[num - 1];
	return last->offset + last->size + (offset - (last->fileOffset + last->fileSize));
}

static inline void PutU64(uint8_t *data, uint64_t value, bool isLittle)
{
	if (isLittle) {
		for (int i = 0; i < 8; i++)
			data[i] = value >> (i * 8);
	} else {
		for (int i = 0; i < 8; i++)
			data[i] = value >> ((7 - i) * 8);
	}
}

static inline void PutU32(uint8_t *data, uint32_t value, bool isLittle)
{
	if (isLittle) {
		for (int i = 0; i < 4; i++)
			data[i] = value >> (i * 8);
	} else {
		for (int i = 0; i < 4; i++)
			data[i] = value >> ((3 - i) * 8);
	}
}

int UnpackSelf(CStream *stream, CTempStorage *storage, bool writesAgain, bool isStrict)
{
	int index;
	int ret = -1;

	if (storage->find(stream->m_path, &index) == 0) {
		if (!writesAgain)
			return 0;
	} else if (storage->add(stream->m_path) != 0) {
		return -1;
	}
	if (storage->find(stream->m_path, &index) != 0)
		return -1;
	if (storage->open(index) != 0)
		return -1;
	if (stream->open() == 0) {
		char *buffer = new char[SELF_BUFFER_SIZE];
		SelfPart *parts = NULL;
		int headSize = SELF_HEAD_SIZE_MAX;
		if (stream->m_state.m_size < SELF_HEAD_SIZE_MAX)
			headSize = stream->m_state.m_size;

		do {
			if (stream->read(buffer, headSize) != headSize)
				break;

			SelfHeader *header = ConvertHeader((SelfHeader *)buffer);
			bool isLittle = false;
			if (header->flags & SELF_FLAG_LITTLE)
				isLittle = true;
			uint32_t version = header->version;
			SelfExtHeader *ext = GetExtHeader(buffer, header, isLittle);
			bool hasSections = false;
			if (ext->sectionInfo != 0)
				hasSections = true;
			if (ext->elfOffset + sizeof(Elf64Header) > (uint32_t)headSize)
				break;

			char *elf = buffer + ext->elfOffset;
			if (sce_paf_memcmp(buffer, "SCE", 4) != 0)
				break;
			if (ext->elfOffset + sizeof(Elf64Header) > (uint32_t)headSize)
				break;
			if (sce_paf_memcmp(elf, "\x7f" "ELF", 4) != 0)
				break;

			bool isWide = false;
			Elf64Header *wide = NULL;
			Elf32Header *narrow = NULL;
			if (elf[ELF_CLASS_INDEX] == ELF_CLASS_64)
				isWide = true;
			if (isWide)
				wide = ConvertElfHeader((Elf64Header *)elf);
			if (!isWide)
				narrow = ConvertElfHeader((Elf32Header *)elf);
			uint16_t segmentNum = isWide ? wide->e_phnum : narrow->e_phnum;
			uint16_t segmentSize = isWide ? wide->e_phentsize : narrow->e_phentsize;
			uint16_t sectionNum = isWide ? wide->e_shnum : narrow->e_shnum;
			uint16_t sectionSize = isWide ? wide->e_shentsize : narrow->e_shentsize;
			char *segments = buffer + ext->segmentOffset;
			if (ext->segmentInfoOffset + (uint32_t)(segmentNum *
								sizeof(SelfSegmentInfo)) >
			    (uint32_t)headSize)
				break;
			if (ext->segmentOffset + segmentNum * segmentSize > (uint32_t)headSize)
				break;
			if (ext->versionOffset + sizeof(SelfVersionHeader) > (uint32_t)headSize)
				break;
			for (uint16_t i = 0; i < segmentNum; i++) {
				char *segment = &segments[i * segmentSize];

				if (isWide)
					ConvertElfProgramHeader((Elf64ProgramHeader *)segment,
								isLittle);
				else
					ConvertElfProgramHeader((Elf32ProgramHeader *)segment,
								isLittle);
				ConvertSegmentInfo(&((SelfSegmentInfo *)(buffer +
									 ext->segmentInfoOffset))[i],
						   isLittle);
			}

			SelfSegmentInfo *infos =
				(SelfSegmentInfo *)(buffer + ext->segmentInfoOffset);
			Elf64ProgramHeader *wideSegments = NULL;
			Elf32ProgramHeader *narrowSegments = NULL;
			if (isWide)
				wideSegments = (Elf64ProgramHeader *)segments;
			if (!isWide)
				narrowSegments = (Elf32ProgramHeader *)segments;

			uint16_t versionSection = 0;
			uint64_t versionOffset = 0;
			uint64_t versionSize = 0;
			if (ext->versionOffset != 0) {
				uint32_t num = ConvertVersionHeader(
						       (SelfVersionHeader *)(buffer +
									     ext->versionOffset),
						       isLittle)
						       ->num;

				if (ext->versionOffset + (uint32_t)(num *
								    sizeof(SelfVersionEntry)) +
					    sizeof(SelfVersionHeader) >
				    (uint32_t)headSize)
					break;
				for (uint32_t i = 0; i < num; i++) {
					SelfVersionEntry *entry = ConvertVersionEntry(
						&((SelfVersionEntry *)(buffer +
								       ext->versionOffset +
								       sizeof(SelfVersionHeader)))[i],
						isLittle);

					if (entry->isPresent == SELF_VERSION_ENTRY_PRESENT) {
						versionSection = entry->section;
						versionOffset = entry->offset;
						versionSize = entry->size;
					}
				}
			}

			/* what the file is made of, in its order */
			uint16_t num = 0;
			for (uint16_t i = 0; i < segmentNum; i++) {
				uint32_t type = isWide ? wideSegments[i].p_type :
							 narrowSegments[i].p_type;

				if (IsSegmentStored(version, type))
					num++;
			}
			if (num == 0)
				break;

			uint64_t fileSize = stream->m_state.m_size;
			uint64_t size = header->headerSize + header->elfSize;
			if (version == SELF_VERSION_PS3) {
				if (versionOffset != 0)
					num++;
				if (ext->sectionOffset != 0)
					num++;
			}
			if (hasSections)
				size += (uint32_t)(sectionNum * sizeof(SelfSegmentInfo));
			parts = (SelfPart *)new char[num * sizeof(SelfPart)];

			uint16_t count = 0;
			for (uint16_t i = 0; i < segmentNum; i++) {
				uint32_t type = isWide ? wideSegments[i].p_type :
							 narrowSegments[i].p_type;

				if (IsSegmentStored(version, type)) {
					SelfPart *part = &parts[count];

					part->fileOffset = infos[i].offset;
					part->fileSize = infos[i].size;
					part->compression = infos[i].compression;
					part->offset = header->headerSize +
						       (isWide ? wideSegments[i].p_offset :
								 narrowSegments[i].p_offset);
					part->size = isWide ? wideSegments[i].p_filesz :
							      narrowSegments[i].p_filesz;
					count++;
				}
			}
			if (version == SELF_VERSION_PS3) {
				if (versionOffset != 0) {
					union {
						Elf32SectionHeader narrow;
						Elf64SectionHeader wide;
					} section;

					if (stream->seek(ext->sectionOffset +
							 (uint32_t)(sectionSize *
								    versionSection)) != 0)
						break;
					if (stream->read(&section, sectionSize) != sectionSize)
						break;

					SelfPart *part = &parts[count++];
					uint64_t offset =
						isWide ? ConvertElfSectionHeader(&section.wide,
										 isLittle)
								 ->sh_offset :
							 ConvertElfSectionHeader(&section.narrow,
										 isLittle)
								 ->sh_offset;
					part->fileOffset = versionOffset;
					part->compression = SELF_COMPRESSION_NONE;
					part->fileSize = versionSize;
					part->offset = header->headerSize + offset;
					part->size = versionSize;
				}
				if (ext->sectionOffset != 0) {
					SelfPart *part = &parts[count++];

					part->fileOffset = ext->sectionOffset;
					part->compression = SELF_COMPRESSION_NONE;
					part->fileSize = (uint32_t)(sectionNum * sectionSize);
					part->offset = header->headerSize +
						       (isWide ? wide->e_shoff : narrow->e_shoff);
					part->size = (uint32_t)(sectionNum * sectionSize);
				}
			}
			if (count != num)
				break;
			for (uint16_t i = 0; i < num - 1; i++) {
				for (uint16_t j = i + 1; j < num; j++) {
					if (parts[i].fileOffset > parts[j].fileOffset) {
						SelfPart part;

						sce_paf_memcpy(&part, &parts[i], sizeof(part));
						sce_paf_memcpy(&parts[i], &parts[j], sizeof(part));
						sce_paf_memcpy(&parts[j], &part, sizeof(part));
					}
				}
			}

			bool isBroken = false;
			for (uint16_t i = 0; i < num; i++) {
				if (i < num - 1) {
					if (parts[i].fileOffset + parts[i].fileSize >
						    parts[i + 1].fileOffset ||
					    parts[i].offset + parts[i].size > parts[i + 1].offset)
						isBroken = true;
				} else {
					if (parts[i].fileOffset + parts[i].fileSize > fileSize ||
					    parts[i].offset + parts[i].size > size)
						isBroken = true;
				}
				if (isBroken)
					break;
			}
			if (isBroken)
				break;
			if (stream->seek(0) != 0)
				break;

			/* the parts and what is between them */
			uint64_t position = 0;
			uint64_t outPosition = 0;
			for (uint16_t i = 0; i < num; i++) {
				SelfPart *part = &parts[i];
				uint64_t gap = part->offset - outPosition;
				uint64_t skip = 0;

				if (CopyPart(stream, storage, index, buffer, gap, gap) != 0) {
					isBroken = true;
					break;
				}
				position += gap;
				outPosition += gap;
				if (version == SELF_VERSION_PS3) {
					if (part->compression == SELF_COMPRESSION_NONE) {
						if (part->fileOffset > position)
							skip = part->fileOffset - position;
						else
							skip = 0;
					} else if (part->compression == SELF_COMPRESSION_DEFLATE) {
						skip = ((position + 15) & ~15) - position;
					} else {
						isBroken = true;
						break;
					}
				} else if (version == SELF_VERSION_VITA) {
					if (part->compression != SELF_COMPRESSION_NONE &&
					    part->compression != SELF_COMPRESSION_DEFLATE) {
						isBroken = true;
						break;
					}
					skip = (uint32_t)(outPosition - position) & 0xf;
				}
				if (skip > 0 && stream->read(buffer, skip) != (int)skip) {
					isBroken = true;
					break;
				}
				position += skip;
				if (position != part->fileOffset || outPosition != part->offset) {
					isBroken = true;
					break;
				}
				if (part->compression == SELF_COMPRESSION_NONE) {
					if (CopyPart(stream, storage, index, buffer, part->fileSize,
						     part->size) != 0) {
						isBroken = true;
						break;
					}
				} else if (part->compression == SELF_COMPRESSION_DEFLATE) {
					if (InflatePart(stream, storage, index, buffer,
							part->fileSize, part->size) != 0) {
						isBroken = true;
						break;
					}
				}
				position += part->fileSize;
				outPosition += part->size;
			}
			if (isBroken)
				break;

			/* the rest, but for what was added to the end */
			uint64_t outRest = size - outPosition;
			uint64_t rest = fileSize - position;
			int paddingSize = 0;
			if (!isStrict && rest != outRest) {
				if (version == SELF_VERSION_PS3) {
					if (((position + outRest + 15) & ~15ULL) +
						    SELF_FOOTER_SIZE ==
					    fileSize)
						rest = outRest;
				} else if (version == SELF_VERSION_VITA) {
					uint64_t end = (position + outRest + 15) & ~15ULL;
					int padding = 16 - ((uint32_t)size & 0xf);

					if (end + SELF_FOOTER_SIZE_VITA == fileSize) {
						rest = outRest;
						paddingSize = padding % 16 + SELF_FOOTER_SIZE_VITA;
					} else if (end + SELF_FOOTER_SIZE_VITA_LARGE == fileSize) {
						rest = outRest;
						paddingSize = padding % 16 +
							      SELF_FOOTER_SIZE_VITA_LARGE;
					}
				}
			}
			if (rest != outRest)
				break;
			while (rest > 0) {
				int part = rest > SELF_BUFFER_SIZE ? SELF_BUFFER_SIZE : (int)rest;

				if (stream->read(buffer, part) != part ||
				    storage->write(index, buffer, part) != part) {
					isBroken = true;
					break;
				}
				rest -= part;
			}
			if (isBroken)
				break;
			if (paddingSize > 0) {
				sce_paf_memset(buffer, 0, paddingSize);
				if (storage->write(index, buffer, paddingSize) != paddingSize)
					break;
			}

			/* the head again: the offsets are others now, and nothing is compressed */
			if (stream->seek(0) != 0)
				break;
			if (stream->read(buffer, headSize) != headSize)
				break;
			header = ConvertHeader((SelfHeader *)buffer);
			ext = GetExtHeader(buffer, header, isLittle);
			elf = buffer + ext->elfOffset;
			wide = NULL;
			narrow = NULL;
			if (isWide)
				wide = ConvertElfHeader((Elf64Header *)elf);
			if (!isWide)
				narrow = ConvertElfHeader((Elf32Header *)elf);
			segments = buffer + ext->segmentOffset;
			for (uint16_t i = 0; i < segmentNum; i++) {
				char *segment = &segments[i * segmentSize];

				if (isWide)
					ConvertElfProgramHeader((Elf64ProgramHeader *)segment,
								isLittle);
				else
					ConvertElfProgramHeader((Elf32ProgramHeader *)segment,
								isLittle);
				ConvertSegmentInfo(&((SelfSegmentInfo *)(buffer +
									 ext->segmentInfoOffset))[i],
						   isLittle);
			}
			infos = (SelfSegmentInfo *)(buffer + ext->segmentInfoOffset);

			uint8_t data[20];
			if (ext->sectionOffset != 0) {
				PutU64(data,
				       header->headerSize +
					       (isWide ? wide->e_shoff : narrow->e_shoff),
				       isLittle);
				if (storage->seek(index, (char *)&ext->sectionOffset - buffer) !=
				    0)
					break;
				if (storage->write(index, data, 8) != 8)
					break;
			}
			PutU64(&data[0], ~0ULL, isLittle);
			PutU64(&data[8], ~0ULL, isLittle);
			PutU32(&data[16], SELF_COMPRESSION_NONE, isLittle);
			for (uint16_t i = 0; i < segmentNum; i++) {
				if (storage->seek(index, (char *)&infos[i] - buffer) != 0 ||
				    storage->write(index, data, sizeof(data)) != sizeof(data)) {
					isBroken = true;
					break;
				}
			}
			if (isBroken)
				break;
			if (ext->versionOffset != 0) {
				uint32_t entryNum =
					ConvertVersionHeader((SelfVersionHeader *)(buffer +
										   ext->versionOffset),
							     isLittle)
						->num;

				for (uint32_t i = 0; i < entryNum; i++) {
					SelfVersionEntry *entry = ConvertVersionEntry(
						&((SelfVersionEntry *)(buffer +
								       ext->versionOffset +
								       sizeof(SelfVersionHeader)))[i],
						isLittle);

					if (entry->isPresent != SELF_VERSION_ENTRY_PRESENT)
						continue;
					PutU64(data, ConvertOffset(parts, num, entry->offset),
					       isLittle);
					if (storage->seek(index,
							  (char *)&entry->offset - buffer) != 0 ||
					    storage->write(index, data, 8) != 8) {
						isBroken = true;
						break;
					}
				}
				if (isBroken)
					break;
			}
			ret = 0;
		} while (false);
		delete[] (char *)parts;
		delete[] buffer;
		stream->close();
	}
	storage->close(index);
	return ret;
}

/* what CProgram is to read of a SELF */
static inline ProgramRange GetProgramRange(const CSelfInfo &info)
{
	ProgramRange range;

	range.headerOffset = info.m_elfOffset;
	range.offset = info.m_headerSize;
	range.size = info.m_elfSize;
	range.isHeaderOnly = !info.m_isFake;
	range.versionOffset = info.m_versionOffset;
	range.versionSize = info.m_versionSize;
	return range;
}

static inline __attribute__((always_inline)) int LoadProgramStubs(CStream *stream, ProgramRange range, uint32_t *sdkVersion,
				   uint32_t *requiredVersion, paf::vector<ProgramStub> *stubs)
{
	CProgram program(stream, NULL, range);

	if (!program.m_isValid)
		return -1;
	*sdkVersion = program.m_detail.m_sdkVersion;
	*requiredVersion = program.m_detail.m_requiredVersion;
	*stubs = program.getDetail().m_stubs;
	return 0;
}

int GetProgramStubs(CStream *stream, CTempStorage *storage, uint32_t *sdkVersion,
		    uint32_t *requiredVersion, paf::vector<ProgramStub> *stubs)
{
	ProgramRange range;
	uint64_t size;
	bool isCompressed;
	bool isFake;

	*requiredVersion = 0;
	*sdkVersion = 0;
	stubs->clear();
	{
		CSelfInfo info(stream);

		if (!info.m_isValid)
			return -1;
		range = GetProgramRange(info);
		size = info.m_headerSize + info.m_elfSize;
		isCompressed = info.m_isCompressed;
		isFake = info.m_isFake;
	}
	if (!isCompressed || !isFake) {
		if (range.offset == 0)
			return -1;
		return LoadProgramStubs(stream, range, sdkVersion, requiredVersion, stubs);
	}

	char *path = new char[SELF_PATH_SIZE];
	int ret = -1;
	if (UnpackSelf(stream, storage, false, false) == 0 &&
	    storage->getPath(stream->m_path, path, SELF_PATH_SIZE) == 0 &&
	    stream->enterTemporary(path, size) == 0) {
		bool isValid;
		{
			CSelfInfo info(stream);

			isValid = info.m_isValid;
			if (isValid)
				range = GetProgramRange(info);
		}
		if (isValid && range.offset != 0)
			ret = LoadProgramStubs(stream, range, sdkVersion, requiredVersion, stubs);
		stream->leaveTemporary();
	}
	delete[] path;
	return ret;
}

static voidpf AllocateInflate(voidpf argument, uInt num, uInt size)
{
	return new char[num * size];
}

static void FreeInflate(voidpf argument, voidpf address)
{
	delete[] (char *)address;
}
