/*
 * What a program's ELF file tells: the SDK's version and the libraries it is linked with. The
 * programs are PlayStation Vita's and PlayStation 3's, for the PPU, the SPU and the RSX.
 */
#ifndef CHECKER_PUB_PROGRAM_H
#define CHECKER_PUB_PROGRAM_H

#include <stdint.h>
#include <std/vector>
#include "pub_stream.h"

/* what an ELF file is for */
struct ProgramKind {
	int clear();

	uint8_t m_isPpu : 1;
	uint8_t m_isSpu : 1;
	uint8_t m_isRsx : 1;
	uint8_t m_isVita : 1;
	uint8_t m_isPrx : 1;
	uint8_t m_isOverlay : 1;
	/* an SPU's dynamic library, and its image that is no ELF file */
	uint8_t m_isSpuLibrary : 1;
	uint8_t m_isRawBinary : 1;
};

/* a library linked to the program, by its .sceversion */
struct ProgramStub {
	char m_name[64];
	int m_version;
	uint8_t m_isPpu : 1;
	uint8_t m_isDebug : 1;
	uint8_t m_isAllowedDebug : 1;
	uint8_t m_isSpecial : 1;
	uint8_t m_isUnallowed : 1;
	uint8_t m_isExceptional : 1;
	uint8_t m_isConflict : 1;
	uint8_t m_isAllowedConflict : 1;
};

/* what .scespuversion has for an SPU program inside, big endian */
struct SpuVersionHeader {
	char magic[4];
	uint32_t size;
	uint32_t formatVersion;
	uint32_t reserved;
	uint8_t guid[8];
	uint16_t isRawBinary;
	uint16_t elfType;
	uint8_t padding[6];
	uint16_t flags;
	uint32_t noteNameSize;
	uint32_t noteSize;
	uint32_t noteType;
	char noteName[8];
	char name[32];
	uint32_t stubSize;
	uint8_t rest[36];
};

struct SpuVersion {
	bool isRawBinary() const;

	SpuVersionHeader m_header;
	int64_t m_offset;
	/* it is in the program too */
	uint8_t m_isFound : 1;
};

/* a PlayStation 3 program's crash dump parameters, big endian */
struct CrashDumpParam {
	uint32_t size;
	uint32_t magic;
	uint32_t version;
	uint32_t reserved;
	uint64_t flags[2];
};

struct ProgramDetail {
	__attribute__((always_inline)) ProgramDetail &operator=(const ProgramDetail &other)
	{
		for (uint32_t i = 0; i < sizeof(m_symbolSection); i++)
			m_symbolSection[i] = other.m_symbolSection[i];
		m_hasVersion = other.m_hasVersion;
		m_hasProcessParam = other.m_hasProcessParam;
		m_hasOverlayParam = other.m_hasOverlayParam;
		m_hasCrashDump = other.m_hasCrashDump;
		m_isStripped = other.m_isStripped;
		m_hasGuid = other.m_hasGuid;
		m_isGuidMisplaced = other.m_isGuidMisplaced;
		for (uint32_t i = 0; i < sizeof(m_name); i++)
			m_name[i] = other.m_name[i];
		m_sdkVersion = other.m_sdkVersion;
		m_requiredVersion = other.m_requiredVersion;
		m_stubs = other.m_stubs;
		m_spuVersions = other.m_spuVersions;
		for (uint32_t i = 0; i < sizeof(m_guid); i++)
			m_guid[i] = other.m_guid[i];
		m_crashDump = other.m_crashDump;
		m_titleId = other.m_titleId;
		return *this;
	}

	int clear();

	/* a section of symbols */
	char m_symbolSection[32];
	uint8_t m_hasVersion : 1;
	uint8_t m_hasProcessParam : 1;
	uint8_t m_hasOverlayParam : 1;
	uint8_t m_hasCrashDump : 1;
	uint8_t m_isStripped : 1;
	uint8_t m_hasGuid : 1;
	uint8_t m_isGuidMisplaced : 1;
	/* an SPU program's or an overlay's */
	char m_name[33];
	uint32_t m_sdkVersion;
	uint32_t m_requiredVersion;
	paf::vector<ProgramStub> m_stubs;
	paf::vector<SpuVersion> m_spuVersions;
	uint8_t m_guid[8];
	CrashDumpParam m_crashDump;
	/* whose libraries are allowed by it */
	const char *m_titleId;
};

/* where a program is in a file */
struct ProgramRange {
	/* the ELF header in a SELF's head, and the program itself */
	int64_t headerOffset;
	int64_t offset;
	int64_t size;
	/* only the header is readable */
	bool isHeaderOnly;
	int64_t versionOffset;
	uint64_t versionSize;
};

class CProgram {
public:
	CProgram(CStream *stream, const char *titleId, ProgramRange range);

	ProgramKind getKind() const
	{
		return m_kind;
	}
	__attribute__((always_inline)) ProgramDetail getDetail() const
	{
		return m_detail;
	}

	bool m_isValid;
	ProgramKind m_kind;
	ProgramDetail m_detail;
};

struct Elf32Header {
	uint8_t e_ident[16];
	uint16_t e_type;
	uint16_t e_machine;
	uint32_t e_version;
	uint32_t e_entry;
	uint32_t e_phoff;
	uint32_t e_shoff;
	uint32_t e_flags;
	uint16_t e_ehsize;
	uint16_t e_phentsize;
	uint16_t e_phnum;
	uint16_t e_shentsize;
	uint16_t e_shnum;
	uint16_t e_shstrndx;
};

struct Elf64Header {
	uint8_t e_ident[16];
	uint16_t e_type;
	uint16_t e_machine;
	uint32_t e_version;
	uint64_t e_entry;
	uint64_t e_phoff;
	uint64_t e_shoff;
	uint32_t e_flags;
	uint16_t e_ehsize;
	uint16_t e_phentsize;
	uint16_t e_phnum;
	uint16_t e_shentsize;
	uint16_t e_shnum;
	uint16_t e_shstrndx;
};

struct Elf32ProgramHeader {
	uint32_t p_type;
	uint32_t p_offset;
	uint32_t p_vaddr;
	uint32_t p_paddr;
	uint32_t p_filesz;
	uint32_t p_memsz;
	uint32_t p_flags;
	uint32_t p_align;
};

struct Elf64ProgramHeader {
	uint32_t p_type;
	uint32_t p_flags;
	uint64_t p_offset;
	uint64_t p_vaddr;
	uint64_t p_paddr;
	uint64_t p_filesz;
	uint64_t p_memsz;
	uint64_t p_align;
};

struct Elf32SectionHeader {
	uint32_t sh_name;
	uint32_t sh_type;
	uint32_t sh_flags;
	uint32_t sh_addr;
	uint32_t sh_offset;
	uint32_t sh_size;
	uint32_t sh_link;
	uint32_t sh_info;
	uint32_t sh_addralign;
	uint32_t sh_entsize;
};

struct Elf64SectionHeader {
	uint32_t sh_name;
	uint32_t sh_type;
	uint64_t sh_flags;
	uint64_t sh_addr;
	uint64_t sh_offset;
	uint64_t sh_size;
	uint32_t sh_link;
	uint32_t sh_info;
	uint64_t sh_addralign;
	uint64_t sh_entsize;
};

#define ELF_CLASS_INDEX		4
#define ELF_DATA_INDEX		5
#define ELF_OS_INDEX		7
#define ELF_CLASS_32		1
#define ELF_CLASS_64		2
#define ELF_DATA_LITTLE		1
#define ELF_DATA_BIG		2

/* the headers in the host's byte order */
Elf32ProgramHeader *ConvertElfProgramHeader(Elf32ProgramHeader *header, bool isLittle);
Elf64ProgramHeader *ConvertElfProgramHeader(Elf64ProgramHeader *header, bool isLittle);
Elf32SectionHeader *ConvertElfSectionHeader(Elf32SectionHeader *header, bool isLittle);
Elf64SectionHeader *ConvertElfSectionHeader(Elf64SectionHeader *header, bool isLittle);
Elf32Header *ConvertElfHeader(Elf32Header *header);
Elf64Header *ConvertElfHeader(Elf64Header *header);

/*
 * Reads a program's ELF file, or what .scespuversion has for an SPU program. 0; 1 for a broken
 * one; 2 for one that is no ELF file. The end is that of the last part of it.
 */
int LoadProgram(CStream *stream, ProgramKind *kind, ProgramDetail *detail, const char *titleId,
		ProgramRange range, SpuVersionHeader *spuHeader, uint64_t *end);

#endif
