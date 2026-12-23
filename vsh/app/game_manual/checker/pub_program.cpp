#include <std/string.h>
#include "pub_endian.h"
#include "pub_program.h"

#define ELF_OS_LV2		0x66
#define ELF_TYPE_DYN		3
#define ELF_TYPE_PRX		0xffa4
#define ELF_MACHINE_PPC64	0x15
#define ELF_MACHINE_SPU		0x17
#define ELF_MACHINE_ARM		0x28
#define ELF_MACHINE_RSX		0x528e
#define ELF_SECTION_STRTAB	3
#define ELF_SECTION_NOBITS	8

#define ELF_SEGMENT_LOAD	1
#define ELF_SEGMENT_DYNAMIC	2
#define ELF_SEGMENT_NOTE	4
#define ELF_SEGMENT_TLS		7
#define ELF_SEGMENT_PROC_PARAM	0x60000001
#define ELF_SEGMENT_SCE_VERSION	0x6fffff01
#define ELF_SEGMENT_EXECUTABLE	1

/* where an overlay and an application of a PlayStation 3 are */
#define OVERLAY_START		0x30000000ULL
#define OVERLAY_END		0x40000000ULL
#define PROGRAM_START		0x10000ULL
#define PROGRAM_END		0x10000000ULL

#define PROC_PARAM_MAGIC		0x13bcc5f6
#define PROC_PARAM_VERSION		0x9000
#define PROC_PARAM_VERSION_3_30		0x330000
#define PROC_PARAM_SIZE			32
#define PROC_PARAM_SIZE_3_30		36
#define OVERLAY_PARAM_MAGIC		0x4f564c4d
#define OVERLAY_PARAM_VERSION		0x17000
#define CRASH_DUMP_MAGIC		0x64756d70

#define SPU_MEMORY_SIZE		0x40000
#define SPU_LOAD_MAX		4
#define SPU_GUID_CODE_SIZE	16

/* .scespuversion's flags */
#define SPU_VERSION_NO_GUID		1
#define SPU_VERSION_GUID_MISPLACED	2
#define SPU_VERSION_NO_STUBS		8
#define SPU_VERSION_NO_NAME		0x10

/* a stub is "name:p310000" in .sceversion; p is for the PPU, s for the SPU */
#define STUB_VERSION_LENGTH	8
#define STUB_TEXT_SIZE		256
#define STUB_NAME_SIZE		64

/* versions are compared without their last digits */
#define PS3_VERSION(version)	((uint32_t)(version) & 0xfffffff0)
#define VITA_VERSION(version)	((uint32_t)(version) & 0xfffff000)

/* a library of another version that a program of the version may have; "*" is for any title */
struct AllowedVersion {
	uint32_t first;
	uint32_t last;
	uint32_t version;
	const char *library;
	const char *titleId;
};

struct AllowedLibrary {
	const char *library;
	const char *titleId;
};

/* a library whose versions of a range may not be linked, or only exceptionally */
struct LibraryVersion {
	const char *library;
	int first;
	int last;
	bool isExceptional;
	bool isExact;
};

/* a PlayStation 3 program's process parameters and an overlay's, big endian */
struct ProgramParam {
	uint32_t size;
	uint32_t magic;
	uint32_t version;
	uint32_t sdkVersion;
	union {
		struct {
			uint32_t priority;
			uint32_t stackSize;
			uint32_t pageSize;
			uint32_t codeSegment;
			uint32_t crashDump;
		} process;
		char name[80];
	};
};

/* the flags that a PlayStation 3 program's segments may have */
static const uint32_t s_segmentFlags[] = {
	0x5, 0x400004, 0x6, 0x600006, 0x6600006, 0x400005, 0x4, 0
};
static const uint32_t s_prxSegmentFlags[] = {
	0x400005, 0x4, 0x6, 0x600006, 0x6600006, 0
};
static const uint32_t s_overlaySegmentFlags[] = {
	0x400005, 0x4, 0x6, 0x600006, 0
};

static const AllowedVersion s_allowedVersions[] = {
	{ 0x150000, 0x150000, 0x154000, "libmstreamSPURS", "*" },
	{ 0x192000, 0x192000, 0x194000, "libgcm_sys_stub", "*" },
	{ 0x93000, 0x190000, 0x192000, "libio_stub", "*" },
	{ 0x250000, 0x250000, 0x260000, "libbd_media_id_stub", "*" },
	{ 0x310000, 0x310000, 0x320000, "libgem_stub", "*" },
	{ 0x310000, 0x310000, 0x320000, "libfios", "*" },
	{ 0x310000, 0x310000, 0x320000, "libsysutil_avconf_ext_stub", "*" },
	{ 0x310000, 0x310000, 0x320000, "libio_stub", "*" },
	{ 0x310000, 0x310000, 0x320000, "libsysmodule_stub_05", "*" },
	{ 0x310000, 0x310000, 0x320000, "libsysutil_np_sns_stub", "*" },
	{ 0x310000, 0x310000, 0x320000, "libsysutil_np_eula_stub_03", "*" },
	{ 0x310000, 0x310000, 0x316000, "libfs_stub_05", "*" },
	{ 0x310000, 0x310000, 0x316000, "libfs_utility_mini", "*" },
	{ 0x310000, 0x310000, 0x316000, "libsysutil_avconf_ext_stub_03", "*" },
	{ 0x310000, 0x310000, 0x316000, "libsysutil_stub_05", "*" },
	{ 0x310000, 0x310000, 0x316000, "libvdec_stub_05", "*" },
	{ 0x310000, 0x310000, 0x316000, "libsysmodule_stub_03", "*" },
	{ 0x310000, 0x310000, 0x316000, "libsysutil_authdialog_stub", "*" },
	{ 0x102000, 0x102000, 0x330000, "libsysutil_avconf_ext_stub", "BLJS10001" },
	{ 0x102000, 0x102000, 0x330000, "libsysutil_avconf_ext_stub", "BLUS20001" },
	{ 0x102000, 0x102000, 0x330000, "libsysutil_avconf_ext_stub", "BCAS20001" },
	{ 0x132000, 0x132000, 0x330000, "libsysutil_avconf_ext_stub", "BCES00009" },
	{ 0x132000, 0x132000, 0x330000, "libsysutil_avconf_ext_stub", "BCKS10001" },
	{ 0x340000, 0x340000, 0x341000, "libgem_stub", "*" },
};

static const char *const s_symbolSections[] = {
	".symtab",
	".strtab",
	".debug_aranges",
	".debug_pubnames",
	".debug_info",
	".debug_abbrev",
	".debug_line",
	".debug_frame",
	".debug_str",
	".debug_loc",
	".debug_ranges",
	".debug_libgenfunc",
	".debug_scespuversion",
	NULL
};

static const char *const s_debugLibraries[] = {
	"libperf",
	"libdbg*",
	"liblv2dbg",
	"libgcm_pm",
	"libgcm_cmddbg",
	"libgcm_hud",
	"librsxdebug",
	"libresc_hud",
	"libftp",
	"libperf_stub",
	"liblv2dbg_stub",
	"libgcm_pm_stub",
	"libgcm_cmddbg_stub",
	"libgcm_hud_stub",
	"libgcm_gpad_stub",
	"librsxdebug_stub",
	"libresc_hud_stub",
	"libftp_stub",
	"libcapture",
	"libcapture-icerender",
	NULL
};

static const char *const s_vitaDebugLibraries[] = {
	"libSceDbg_stub",
	"libSceDbg_stub_weak",
	"libSceDbgFont",
	"libSceDeci4p_stub",
	"libSceDTrace_stub",
	"libScePerf_stub",
	"libScePerf_stub_weak",
	"libSceRazorCapture_stub",
	"libSceRazorCapture_stub_weak",
	"libSceRazorHud_stub",
	"libSceRazorHud_stub_weak",
	"libSceCodecEnginePerf_stub",
	"libSceCodecEnginePerf_stub_weak",
	"libSceSulpha_stub",
	"libSceSulpha_stub_weak",
	"drti",
	"libSceNetDebug_stub",
	"libSceNetDebug_stub_weak",
	"libSceDeci4p_stub_weak",
	"libSceDTrace_stub_weak",
	NULL
};

static const char *const s_specialLibraries[] = {
	"libps2disc_stub",
	"libsysutil_licensearea_stub",
	"libbd_media_id_stub",
	NULL
};

static const AllowedLibrary s_allowedDebugLibraries[] = {
	{ "liblv2dbg_stub", "BLJX94005" },
	{ "liblv2dbg_stub", "BLJM67005" },
	{ "libgcm_pm", "BLJM67005" },
	{ "liblv2dbg_stub", "MRTC00003" },
	{ "libgcm_pm", "MRTC00003" },
	{ "liblv2dbg_stub", "BLJM67008" },
	{ "libgcm_pm", "BLJM67008" },
	{ "liblv2dbg_stub", "BLJM60382" },
	{ "libgcm_pm", "BLJM60382" },
	{ "liblv2dbg_stub", "BLUS30776" },
	{ "libgcm_pm", "BLUS30776" },
	{ "liblv2dbg_stub", "BLES01269" },
	{ "libgcm_pm", "BLES01269" },
	{ "liblv2dbg_stub", "BCAS20196" },
	{ "libgcm_pm", "BCAS20196" },
	{ NULL, NULL }
};

static const LibraryVersion s_vitaLibraryVersions[] = {
	{ "libSceAppUtilAppEventUserDefined_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceAppUtilCache_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceAppUtilDevice_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceAppUtilLaunchApp_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceAppUtilLaunchApp_stub_02_weak", 0x3000061, 0x3000061, false, true },
	{ "libSceAppUtilUmass_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceAppUtilWebBrowserCBLimited_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceCamera_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceCommonGui", 0x3000061, 0x3000061, false, true },
	{ "libSceCommonGui_Development", 0x3000061, 0x3000061, false, true },
	{ "libSceLiveAreaBgApp_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceLiveAreaBgApp_stub_02_weak", 0x3000061, 0x3000061, false, true },
	{ "libSceNetCtl_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceNetCtl_stub_02_weak", 0x3000061, 0x3000061, false, true },
	{ "libSceNotification_stub", 0x3000061, 0x3000061, false, true },
	{ "libSceNotification_stub_weak", 0x3000061, 0x3000061, false, true },
	{ "libSceNotificationBgApp_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceNotificationBgApp_stub_02_weak", 0x3000061, 0x3000061, false, true },
	{ "libSceNotificationProgress_stub_02", 0x3000061, 0x3000061, false, true },
	{ "libSceNotificationProgress_stub_02_weak", 0x3000061, 0x3000061, false, true },
	{ "libScePaf", 0x3000061, 0x3000061, false, true },
	{ "libScePaf_Development", 0x3000061, 0x3000061, false, true },
	{ NULL, 0, 0, false, false }
};

static const LibraryVersion s_libraryVersions[] = {
	{ "libmstreamThreadMP3", 0x180000, 0x189000, false, false },
	{ "libmstreamSPURSMP3", 0x180000, 0x189000, false, false },
	{ "libcgc", 0x270000, 0x999999, false, false },
	{ "libgem", 0x300000, 0x300000, true, false },
	{ "libgem", 0x0, 0x329000, false, false },
};

Elf32ProgramHeader *ConvertElfProgramHeader(Elf32ProgramHeader *header, bool isLittle)
{
	uint32_t p_type = header->p_type;
	uint32_t p_offset = header->p_offset;
	uint32_t p_vaddr = header->p_vaddr;
	uint32_t p_paddr = header->p_paddr;
	uint32_t p_filesz = header->p_filesz;
	uint32_t p_memsz = header->p_memsz;
	uint32_t p_flags = header->p_flags;
	uint32_t p_align = header->p_align;

	if (isLittle) {
		p_type = PubSwap32(p_type);
		p_offset = PubSwap32(p_offset);
		p_vaddr = PubSwap32(p_vaddr);
		p_paddr = PubSwap32(p_paddr);
		p_filesz = PubSwap32(p_filesz);
		p_memsz = PubSwap32(p_memsz);
		p_flags = PubSwap32(p_flags);
		p_align = PubSwap32(p_align);
	}
	header->p_type = PubSwap32(p_type);
	header->p_offset = PubSwap32(p_offset);
	header->p_vaddr = PubSwap32(p_vaddr);
	header->p_paddr = PubSwap32(p_paddr);
	header->p_filesz = PubSwap32(p_filesz);
	header->p_memsz = PubSwap32(p_memsz);
	header->p_flags = PubSwap32(p_flags);
	header->p_align = PubSwap32(p_align);
	return header;
}

static int LoadVitaStubs(CStream *stream, ProgramDetail *detail, Elf32Header *header,
			 uint64_t base)
{
	int num = header->e_phnum;
	uint32_t offset = 0;
	uint32_t size = 0;

	if (header->e_phentsize != sizeof(Elf32ProgramHeader))
		return 1;
	if (num <= 0)
		return 1;
	if (stream->seek(base + header->e_phoff) != 0)
		return 1;
	for (int16_t i = 0; i < num; i++) {
		Elf32ProgramHeader segment;
		bool isLittle = false;

		if (stream->read(&segment, sizeof(segment)) != sizeof(segment))
			return 1;
		if (header->e_ident[ELF_DATA_INDEX] == ELF_DATA_LITTLE)
			isLittle = true;

		Elf32ProgramHeader *converted = ConvertElfProgramHeader(&segment, isLittle);
		if (converted->p_type == ELF_SEGMENT_SCE_VERSION) {
			offset = converted->p_offset;
			size = converted->p_filesz;
		}
	}
	if (offset == 0 || size == 0)
		return 0;

	detail->m_hasVersion = 1;
	if (stream->seek(base + offset) != 0)
		return 1;
	detail->m_stubs.clear();
	while (size != 0) {
		/* a length, "name:" and a big endian version */
		uint8_t length;
		uint8_t text[STUB_TEXT_SIZE];

		if (stream->read(&length, 1) != 1)
			return 1;
		if ((uint32_t)length + 1 > size)
			return 1;
		if (length == 0)
			break;
		if (stream->read(text, length) != length)
			return 1;
		size -= length + 1;
		if (length < 6)
			return 1;
		if (text[length - 5] != ':')
			return 1;
		text[length - 5] = 0;

		int version = (((text[length - 4] << 8) | text[length - 3]) << 16) |
			      ((text[length - 2] << 8) | text[length - 1]);
		bool isKnown = false;
		for (uint32_t i = 0; i < detail->m_stubs.size(); i++) {
			if (sce_paf_strcmp((const char *)text, detail->m_stubs[i].m_name) == 0 &&
			    detail->m_stubs[i].m_version == version) {
				isKnown = true;
				break;
			}
		}
		if (isKnown)
			continue;

		ProgramStub stub;
		sce_paf_memset(&stub, 0, sizeof(stub));
		sce_paf_strncpy(stub.m_name, (const char *)text, sizeof(stub.m_name));
		stub.m_name[sizeof(stub.m_name) - 1] = 0;
		stub.m_version = version;
		stub.m_isPpu = 0;
		stub.m_isDebug = 0;
		stub.m_isAllowedDebug = 0;
		stub.m_isSpecial = 0;
		stub.m_isUnallowed = 0;
		stub.m_isExceptional = 0;
		stub.m_isConflict = 0;
		stub.m_isAllowedConflict = 0;
		for (int i = 0; s_vitaDebugLibraries[i] != NULL; i++) {
			if (sce_paf_strcmp(stub.m_name, s_vitaDebugLibraries[i]) == 0)
				stub.m_isDebug = 1;
		}
		if (detail->m_sdkVersion == 0) {
			detail->m_sdkVersion = version;
			detail->m_requiredVersion = version;
		} else if (((detail->m_sdkVersion ^ version) & 0xfffff000) != 0) {
			stub.m_isConflict = 1;
		}
		/* the last bit is set in a library that may be used */
		if (!(version & 1)) {
			if (detail->m_titleId != NULL &&
			    sce_paf_strcmp(detail->m_titleId, "PCSC80003") == 0)
				stub.m_isExceptional = 1;
			else
				stub.m_isUnallowed = 1;
		}
		for (const LibraryVersion *i = s_vitaLibraryVersions; i->library != NULL; i++) {
			if (sce_paf_strcmp(stub.m_name, i->library) != 0 &&
			    sce_paf_strcmp("*", i->library) != 0)
				continue;
			if (i->isExact) {
				if (i->first <= version && version <= i->last) {
					if (i->isExceptional)
						stub.m_isExceptional = 1;
					else
						stub.m_isUnallowed = 1;
				}
			} else {
				int release = VITA_VERSION(version);

				if (i->first <= release && release <= i->last) {
					if (i->isExceptional)
						stub.m_isExceptional = 1;
					else
						stub.m_isUnallowed = 1;
				}
			}
		}
		detail->m_stubs.push_back(stub);
	}
	return 0;
}

Elf32Header *ConvertElfHeader(Elf32Header *header)
{
	uint16_t e_type = header->e_type;
	uint16_t e_machine = header->e_machine;
	uint32_t e_version = header->e_version;
	uint32_t e_entry = header->e_entry;
	uint32_t e_phoff = header->e_phoff;
	uint32_t e_shoff = header->e_shoff;
	uint32_t e_flags = header->e_flags;
	uint16_t e_ehsize = header->e_ehsize;
	uint16_t e_phentsize = header->e_phentsize;
	uint16_t e_phnum = header->e_phnum;
	uint16_t e_shentsize = header->e_shentsize;
	uint16_t e_shnum = header->e_shnum;
	uint16_t e_shstrndx = header->e_shstrndx;

	if (header->e_ident[ELF_DATA_INDEX] == ELF_DATA_LITTLE) {
		e_type = PubSwap16(e_type);
		e_machine = PubSwap16(e_machine);
		e_version = PubSwap32(e_version);
		e_entry = PubSwap32(e_entry);
		e_phoff = PubSwap32(e_phoff);
		e_shoff = PubSwap32(e_shoff);
		e_flags = PubSwap32(e_flags);
		e_ehsize = PubSwap16(e_ehsize);
		e_phentsize = PubSwap16(e_phentsize);
		e_phnum = PubSwap16(e_phnum);
		e_shentsize = PubSwap16(e_shentsize);
		e_shnum = PubSwap16(e_shnum);
		e_shstrndx = PubSwap16(e_shstrndx);
	}
	header->e_type = PubSwap16(e_type);
	header->e_machine = PubSwap16(e_machine);
	header->e_version = PubSwap32(e_version);
	header->e_entry = PubSwap32(e_entry);
	header->e_phoff = PubSwap32(e_phoff);
	header->e_shoff = PubSwap32(e_shoff);
	header->e_flags = PubSwap32(e_flags);
	header->e_ehsize = PubSwap16(e_ehsize);
	header->e_phentsize = PubSwap16(e_phentsize);
	header->e_phnum = PubSwap16(e_phnum);
	header->e_shentsize = PubSwap16(e_shentsize);
	header->e_shnum = PubSwap16(e_shnum);
	header->e_shstrndx = PubSwap16(e_shstrndx);
	return header;
}

static bool IsVersionAllowed(uint32_t sdkVersion, uint32_t version, const char *library, bool isPpu,
			     const char *titleId)
{
	for (int i = 0; i < (int)(sizeof(s_allowedVersions) / sizeof(s_allowedVersions[0])); i++) {
		const AllowedVersion *allowed = &s_allowedVersions[i];

		if (PS3_VERSION(allowed->first) <= PS3_VERSION(sdkVersion) &&
		    PS3_VERSION(sdkVersion) <= PS3_VERSION(allowed->last) &&
		    ((version ^ allowed->version) & 0xfffffff0) == 0 && isPpu &&
		    sce_paf_strcmp(library, allowed->library) == 0 &&
		    (sce_paf_strcmp(allowed->titleId, "*") == 0 ||
		     (titleId != NULL && sce_paf_strcmp(titleId, allowed->titleId) == 0)))
			return true;
	}
	return false;
}

static inline bool IsDigit(char character)
{
	return character >= '0' && character <= '9';
}

/* adds a stub unless it is known */
static inline void AddStub(ProgramKind *kind, ProgramDetail *detail, char *name, char *colon,
			   uint32_t version)
{
	int length = colon - name;

	for (uint32_t i = 0; i < detail->m_stubs.size(); i++) {
		if (length == (int)sce_paf_strlen(detail->m_stubs[i].m_name) &&
		    sce_paf_strncmp(name, detail->m_stubs[i].m_name, length) == 0 &&
		    version == (uint32_t)detail->m_stubs[i].m_version)
			return;
	}

	ProgramStub stub;
	sce_paf_memset(&stub, 0, sizeof(stub));
	sce_paf_strncpy(stub.m_name, name,
			length <= STUB_NAME_SIZE ? length : STUB_NAME_SIZE);
	stub.m_version = version;
	stub.m_name[sizeof(stub.m_name) - 1] = 0;
	stub.m_isPpu = colon[1] == 'p';

	for (int i = 0; s_debugLibraries[i] != NULL; i++) {
		int librarySize = sce_paf_strlen(s_debugLibraries[i]);

		if ((length == librarySize &&
		     sce_paf_strncmp(name, s_debugLibraries[i], length) == 0) ||
		    (librarySize > 0 && s_debugLibraries[i][librarySize - 1] == '*' &&
		     sce_paf_strncmp(name, s_debugLibraries[i], librarySize - 1) == 0)) {
			bool isAllowed = false;

			for (int j = 0; s_allowedDebugLibraries[j].library != NULL; j++) {
				if (sce_paf_strcmp(s_debugLibraries[i],
						   s_allowedDebugLibraries[j].library) == 0 &&
				    detail->m_titleId != NULL &&
				    sce_paf_strcmp(detail->m_titleId,
						   s_allowedDebugLibraries[j].titleId) == 0)
					isAllowed = true;
			}
			if (isAllowed)
				stub.m_isAllowedDebug = 1;
			else
				stub.m_isDebug = 1;
			break;
		}
	}
	for (int i = 0; s_specialLibraries[i] != NULL; i++) {
		if (length == (int)sce_paf_strlen(s_specialLibraries[i]) &&
		    sce_paf_strncmp(name, s_specialLibraries[i], length) == 0) {
			stub.m_isSpecial = 1;
			break;
		}
	}

	char character = *colon;
	*colon = 0;
	if (detail->m_sdkVersion == 0) {
		detail->m_sdkVersion = version;
		detail->m_requiredVersion = version;
	} else if (((detail->m_sdkVersion ^ version) & 0xfffffff0) != 0) {
		bool isAllowed = IsVersionAllowed(detail->m_sdkVersion, version, name,
						  kind->m_isPpu, detail->m_titleId);

		if (isAllowed)
			stub.m_isAllowedConflict = 1;
		else
			stub.m_isConflict = 1;
		if (isAllowed && (int)detail->m_requiredVersion < (int)version)
			detail->m_requiredVersion = version;
	}

	/* the last digit is not 0 in a library that may be used */
	int release = PS3_VERSION(stub.m_version);
	bool isRight = true;
	bool isExceptional = false;
	if (stub.m_version == release) {
		isRight = false;
	} else {
		for (int i = 0;
		     i < (int)(sizeof(s_libraryVersions) / sizeof(s_libraryVersions[0])); i++) {
			if (sce_paf_strcmp(s_libraryVersions[i].library, stub.m_name) == 0 &&
			    s_libraryVersions[i].first <= release &&
			    release <= s_libraryVersions[i].last) {
				if (s_libraryVersions[i].isExceptional)
					isExceptional = true;
				isRight = false;
				break;
			}
		}
	}
	if (!isRight) {
		if (isExceptional)
			stub.m_isExceptional = 1;
		else
			stub.m_isUnallowed = 1;
	}
	detail->m_stubs.push_back(stub);
	*colon = character;
}

/* .sceversion, or the same for an SPU program */
static int LoadStubs(CStream *stream, ProgramKind *kind, ProgramDetail *detail, int64_t offset,
		     uint64_t size)
{
	char text[STUB_TEXT_SIZE + 1];
	uint64_t rest = size;
	int used = 0;

	if (stream->seek(offset) != 0)
		return 1;
	detail->m_stubs.clear();
	text[STUB_TEXT_SIZE] = 0;
	while (rest > 0 || used > 0) {
		int part = rest;
		if (rest > (uint64_t)(int64_t)(STUB_TEXT_SIZE - used))
			part = STUB_TEXT_SIZE - used;
		if (part != 0 && stream->read(&text[used], part) != part)
			return 1;
		text[used + part] = 0;
		rest -= part;

		char *name = text;
		for (;;) {
			char *colon = sce_paf_strchr(name, ':');
			if (colon == NULL)
				break;

			char *next = colon + STUB_VERSION_LENGTH;
			if (next >= &text[STUB_TEXT_SIZE])
				break;
			if ((colon[1] != 'p' && colon[1] != 's') || !IsDigit(colon[2]) ||
			    !IsDigit(colon[3]) || !IsDigit(colon[4]) || !IsDigit(colon[5]) ||
			    !IsDigit(colon[6]) || !IsDigit(colon[7]))
				return 1;
			AddStub(kind, detail, name, colon,
				((colon[2] - '0') << 20) | ((colon[3] - '0') << 16) |
					((colon[4] - '0') << 12) | ((colon[5] - '0') << 8) |
					((colon[6] - '0') << 4) | (colon[7] - '0'));
			name = next;
		}
		if (name == text)
			return 1;

		used = &text[used + part] - name;
		sce_paf_memmove(text, name, used);
		text[used] = 0;
	}
	return 0;
}

/* what an SPU program without sections is, by .scespuversion of the program it is in */
static int LoadSpuVersion(CStream *stream, ProgramKind *kind, ProgramDetail *detail,
			  SpuVersionHeader *header, bool hasGuid)
{
	if (header == NULL)
		return 1;
	if (!detail->m_isStripped)
		return 1;

	int flags = PubSwap16(header->flags);
	if (sce_paf_strncmp(header->magic, "SPUV", sizeof(header->magic)) != 0)
		return 1;
	if (PubSwap32(header->formatVersion) != 1)
		return 1;
	if (!(flags & SPU_VERSION_NO_NAME)) {
		if (PubSwap32(header->noteNameSize) != sizeof(header->noteName))
			return 1;
		if (PubSwap32(header->noteSize) != sizeof(header->name))
			return 1;
		if (PubSwap32(header->noteType) != 1)
			return 1;
		if (sce_paf_strcmp(header->noteName, "SPUNAME") != 0)
			return 1;
	}
	if (hasGuid) {
		if ((flags & SPU_VERSION_NO_GUID) || !detail->m_hasGuid ||
		    sce_paf_memcmp(header->guid, detail->m_guid, sizeof(header->guid)) != 0)
			return 1;
	} else if (!(flags & SPU_VERSION_NO_GUID)) {
		sce_paf_memcpy(detail->m_guid, header->guid, sizeof(detail->m_guid));
		detail->m_hasGuid = 1;
	}
	if (flags & SPU_VERSION_GUID_MISPLACED)
		detail->m_isGuidMisplaced = 1;
	if (!(flags & SPU_VERSION_NO_NAME))
		sce_paf_memcpy(detail->m_name, header->name, sizeof(header->name));
	if (!(flags & SPU_VERSION_NO_STUBS)) {
		if (LoadStubs(stream, kind, detail,
			      ((SpuVersion *)header)->m_offset + sizeof(SpuVersionHeader),
			      PubSwap32(header->stubSize)) != 0)
			return 1;
		detail->m_hasVersion = 1;
	}
	return 0;
}

/* .scespuversion: a header and stubs for each SPU program inside */
static int LoadSpuVersions(CStream *stream, paf::vector<SpuVersion> *versions, int64_t offset,
			   uint64_t size)
{
	versions->clear();
	while (size > 0) {
		SpuVersion version;

		if (size < sizeof(version.m_header))
			return 1;
		if (stream->seek(offset) != 0)
			return 1;
		if (stream->read(&version.m_header, sizeof(version.m_header)) !=
		    sizeof(version.m_header))
			return 1;
		if (sce_paf_strncmp(version.m_header.magic, "SPUV",
				    sizeof(version.m_header.magic)) != 0)
			return 1;

		uint64_t versionSize = PubSwap32(version.m_header.size);
		if (size < versionSize)
			return 1;
		version.m_offset = offset;
		version.m_isFound = 0;
		versions->push_back(version);
		offset += versionSize;
		size -= versionSize;
	}
	return 0;
}

/* an ELF file's section header, of either size */
struct Section {
	uint32_t name;
	uint32_t type;
	uint64_t offset;
	uint64_t size;
};

union ElfSectionHeader {
	Elf32SectionHeader narrow;
	Elf64SectionHeader wide;
};

static inline void GetSection(Section *section, const ElfSectionHeader *header, bool isWide)
{
	if (isWide) {
		section->name = PubSwap32(header->wide.sh_name);
		section->type = PubSwap32(header->wide.sh_type);
		section->offset = PubSwap64(header->wide.sh_offset);
		section->size = PubSwap64(header->wide.sh_size);
	} else {
		section->name = PubSwap32(header->narrow.sh_name);
		section->type = PubSwap32(header->narrow.sh_type);
		section->offset = PubSwap32(header->narrow.sh_offset);
		section->size = PubSwap32(header->narrow.sh_size);
	}
}

union ElfHeader {
	Elf32Header narrow;
	Elf64Header wide;
	uint8_t data[64];
};

/* the sections of a PlayStation 3 program; true for a broken one */
static bool LoadSections(CStream *stream, ProgramKind *kind, ProgramDetail *detail,
			 const ElfHeader *header, int64_t base, int64_t versionOffset,
			 uint64_t versionSize, uint64_t *end)
{
	bool isWide = kind->m_isPpu;
	uint64_t offset = isWide ? PubSwap64(header->wide.e_shoff) :
				   PubSwap32(header->narrow.e_shoff);
	int headerSize = PubSwap16(isWide ? header->wide.e_shentsize :
					    header->narrow.e_shentsize);
	int num = PubSwap16(isWide ? header->wide.e_shnum : header->narrow.e_shnum);
	int nameIndex = PubSwap16(isWide ? header->wide.e_shstrndx : header->narrow.e_shstrndx);
	uint64_t versionStart = 0;
	uint64_t versionLength = 0;
	uint64_t spuVersionStart = 0;
	uint64_t spuVersionLength = 0;
	uint64_t noteStart = 0;
	uint64_t noteLength = 0;
	ElfSectionHeader data;
	Section section;

	*end = 0;
	if (headerSize != (int)(isWide ? sizeof(Elf64SectionHeader) : sizeof(Elf32SectionHeader)))
		return true;
	if (num == 0) {
		detail->m_isStripped = 1;
		return false;
	}
	if (nameIndex == 0)
		return true;
	if (stream->seek(base + offset + headerSize * nameIndex) != 0)
		return true;
	if (stream->read(&data, headerSize) != headerSize)
		return true;
	GetSection(&section, &data, isWide);
	if (section.type != ELF_SECTION_STRTAB || section.size == 0 || section.offset == 0)
		return true;

	char *names = new char[section.size + 1];
	int namesSize = section.size;
	if (stream->seek(base + section.offset) != 0) {
		delete[] names;
		return true;
	}
	if (stream->read(names, namesSize) != namesSize) {
		delete[] names;
		return true;
	}
	names[section.size] = 0;
	for (const char *name = names; name < names + section.size;
	     name += sce_paf_strlen(name) + 1) {
		for (uint16_t i = 0; s_symbolSections[i] != NULL; i++) {
			if (sce_paf_private_strtok(name, s_symbolSections[i]) != NULL) {
				sce_paf_strncpy(detail->m_symbolSection, name,
						sizeof(detail->m_symbolSection));
				detail->m_symbolSection[sizeof(detail->m_symbolSection) - 1] = 0;
			}
			if (detail->m_symbolSection[0] != 0)
				break;
		}
		if (detail->m_symbolSection[0] != 0)
			break;
	}

	if (stream->seek(base + offset) != 0) {
		delete[] names;
		return true;
	}
	if (*end < offset + num * headerSize)
		*end = offset + num * headerSize;
	for (uint16_t i = 0; i < num; i++) {
		if (stream->read(&data, headerSize) != headerSize) {
			delete[] names;
			return true;
		}
		GetSection(&section, &data, isWide);

		const char *name = names + section.name;
		if (section.type != ELF_SECTION_NOBITS && *end < section.offset + section.size)
			*end = section.offset + section.size;
		if (sce_paf_strcmp(name, ".sceversion") == 0) {
			versionStart = section.offset;
			versionLength = section.size;
		}
		if (sce_paf_strcmp(name, ".scespuversion") == 0) {
			spuVersionStart = section.offset;
			spuVersionLength = section.size;
		}
		if (sce_paf_strcmp(name, ".note.spu_name") == 0) {
			noteStart = section.offset;
			noteLength = section.size;
		}
	}
	delete[] names;

	if (noteStart != 0 && noteLength != 0) {
		struct {
			uint32_t nameSize;
			uint32_t size;
			uint32_t type;
			char noteName[8];
			char name[44];
		} note;
		int noteSize = noteLength < sizeof(note) ? noteLength : sizeof(note);

		if (stream->seek(base + noteStart) == 0 &&
		    stream->read(&note, noteSize) == noteSize) {
			sce_paf_memcpy(detail->m_name, note.name, sizeof(detail->m_name));
			detail->m_name[sizeof(detail->m_name) - 1] = 0;
		}
	}
	if (versionOffset != 0 &&
	    (versionOffset != (int64_t)(base + versionStart) || versionSize != versionLength))
		return true;
	if (versionStart != 0) {
		if (LoadStubs(stream, kind, detail, base + versionStart, versionLength) != 0)
			return true;
		detail->m_hasVersion = 1;
	}
	if (spuVersionStart != 0 &&
	    LoadSpuVersions(stream, &detail->m_spuVersions, base + spuVersionStart,
			    spuVersionLength) != 0)
		return true;
	return false;
}

/* an ELF file's program header, of either size */
struct Segment {
	uint32_t type;
	uint32_t flags;
	uint64_t offset;
	uint64_t address;
	uint64_t fileSize;
	uint64_t memorySize;
};

union ElfProgramHeader {
	Elf32ProgramHeader narrow;
	Elf64ProgramHeader wide;
};

static inline void GetSegment(Segment *segment, const ElfProgramHeader *header, bool isWide)
{
	if (isWide) {
		segment->type = PubSwap32(header->wide.p_type);
		segment->flags = PubSwap32(header->wide.p_flags);
		segment->offset = PubSwap64(header->wide.p_offset);
		segment->address = PubSwap64(header->wide.p_vaddr);
		segment->fileSize = PubSwap64(header->wide.p_filesz);
		segment->memorySize = PubSwap64(header->wide.p_memsz);
	} else {
		segment->type = PubSwap32(header->narrow.p_type);
		segment->flags = PubSwap32(header->narrow.p_flags);
		segment->offset = PubSwap32(header->narrow.p_offset);
		segment->address = PubSwap32(header->narrow.p_vaddr);
		segment->fileSize = PubSwap32(header->narrow.p_filesz);
		segment->memorySize = PubSwap32(header->narrow.p_memsz);
	}
}

/* four instructions "ila" with a GUID's parts, the first two and the last two to one register */
static inline bool IsGuidCode(const uint8_t *code)
{
	return (code[0] & 0xfe) == 0x42 && !(code[2] & 1) && code[3] == 2 &&
	       (code[4] & 0xfe) == 0x42 && !(code[6] & 1) && code[7] == 0x82 &&
	       (code[8] & 0xfe) == 0x42 && (code[10] & 1) && code[11] == 2 &&
	       (code[12] & 0xfe) == 0x42 && (code[14] & 1) && code[15] == 0x82;
}

/* the segments of a PlayStation 3 program */
static int LoadSegments(CStream *stream, ProgramKind *kind, ProgramDetail *detail,
			const ElfHeader *header, int64_t base, uint64_t *end)
{
	bool isWide = kind->m_isPpu;
	uint64_t offset = isWide ? PubSwap64(header->wide.e_phoff) :
				   PubSwap32(header->narrow.e_phoff);
	int num = PubSwap16(isWide ? header->wide.e_phnum : header->narrow.e_phnum);
	int headerSize = PubSwap16(isWide ? header->wide.e_phentsize :
					    header->narrow.e_phentsize);
	int loadNum = 0;
	int noteNum = 0;
	int usedNum = 0;
	int memoryNum = 0;
	int dynamicNum = 0;
	int segmentNum = 0;
	uint64_t paramOffset = 0;
	uint64_t loadOffsets[SPU_LOAD_MAX];
	uint64_t loadSizes[SPU_LOAD_MAX];
	ElfProgramHeader data;
	Segment segment;

	*end = 0;
	if (headerSize != (int)(isWide ? sizeof(Elf64ProgramHeader) : sizeof(Elf32ProgramHeader)))
		return 1;
	if (num <= 0)
		return 1;
	if (stream->seek(base + offset) != 0)
		return 1;

	uint64_t headersEnd = offset + num * headerSize;
	if (*end < headersEnd)
		*end = headersEnd;
	for (int i = 0; i < num; i++) {
		if (stream->read(&data, headerSize) != headerSize)
			return 1;
		GetSegment(&segment, &data, isWide);
		if (*end < segment.offset + segment.fileSize)
			*end = segment.offset + segment.fileSize;
		segmentNum++;
		switch (segment.type) {
		case ELF_SEGMENT_LOAD:
			if (loadNum < SPU_LOAD_MAX) {
				loadOffsets[loadNum] = segment.offset;
				loadSizes[loadNum] = segment.fileSize;
			}
			loadNum++;
			if (segment.fileSize != 0)
				usedNum++;
			if (segment.memorySize != 0)
				memoryNum++;
			if (kind->m_isSpu &&
			    ((segment.fileSize & 0xf) != 0 || (segment.memorySize & 0xf) != 0 ||
			     (segment.offset & 0xf) != 0 || segment.fileSize > SPU_MEMORY_SIZE ||
			     segment.memorySize > SPU_MEMORY_SIZE ||
			     segment.fileSize > segment.memorySize))
				return 1;
			if (kind->m_isPpu && segment.memorySize != 0) {
				const uint32_t *flags = s_segmentFlags;
				bool isRight = false;

				if (kind->m_isPrx)
					flags = s_prxSegmentFlags;
				if (kind->m_isOverlay)
					flags = s_overlaySegmentFlags;
				for (; *flags != 0; flags++) {
					if (segment.flags == *flags) {
						isRight = true;
						break;
					}
				}
				if (!isRight)
					return 1;
			}
			break;
		case ELF_SEGMENT_DYNAMIC:
			dynamicNum++;
			break;
		case ELF_SEGMENT_NOTE:
			noteNum++;
			break;
		case ELF_SEGMENT_TLS:
			if (kind->m_isOverlay &&
			    (segment.address != 0 || segment.memorySize != 0 ||
			     segment.fileSize != 0))
				return 1;
			break;
		case ELF_SEGMENT_PROC_PARAM:
			if (paramOffset == 0)
				paramOffset = segment.offset;
			if (paramOffset != 0) {
				uint32_t size = 0;

				if (kind->m_isPpu && !kind->m_isPrx && !kind->m_isOverlay)
					size = PROC_PARAM_SIZE;
				if (kind->m_isOverlay)
					size = sizeof(ProgramParam);
				if (segment.memorySize < size ||
				    segment.fileSize != segment.memorySize)
					return 1;
			}
			break;
		}
	}
	if (kind->m_isOverlay && memoryNum > SPU_LOAD_MAX)
		return 1;
	if (kind->m_isSpu) {
		if (usedNum <= 0)
			return 1;
		if (noteNum > 1)
			return 1;
		if (loadNum + noteNum + dynamicNum != segmentNum)
			return 1;
	}

	bool isProcess = false;
	bool isOverlay = false;
	if (kind->m_isPpu && !kind->m_isPrx && !kind->m_isOverlay)
		isProcess = true;
	if (kind->m_isOverlay)
		isOverlay = true;
	detail->m_hasProcessParam = isProcess && paramOffset != 0;
	detail->m_hasOverlayParam = isOverlay && paramOffset != 0;
	if (paramOffset != 0 && !isProcess && !isOverlay)
		return 1;
	if (paramOffset != 0) {
		ProgramParam param;
		int size = isProcess ? PROC_PARAM_SIZE_3_30 : sizeof(ProgramParam);
		uint32_t crashDump = 0;

		if (stream->seek(base + paramOffset) != 0)
			return 1;
		if (stream->read(&param, size) != size)
			return 1;

		uint32_t sdkVersion = PubSwap32(param.sdkVersion);
		if (isProcess) {
			if (PubSwap32(param.magic) != PROC_PARAM_MAGIC)
				return 1;
			if (PS3_VERSION(sdkVersion) < PROC_PARAM_VERSION_3_30) {
				if (PubSwap32(param.size) != PROC_PARAM_SIZE ||
				    PubSwap32(param.version) != PROC_PARAM_VERSION)
					return 1;
			} else {
				if (PubSwap32(param.size) != PROC_PARAM_SIZE_3_30 ||
				    PubSwap32(param.version) != PROC_PARAM_VERSION_3_30)
					return 1;
				crashDump = PubSwap32(param.process.crashDump);
			}
		}
		if (isOverlay && (PubSwap32(param.size) != sizeof(ProgramParam) ||
				  PubSwap32(param.magic) != OVERLAY_PARAM_MAGIC ||
				  PubSwap32(param.version) != OVERLAY_PARAM_VERSION))
			return 1;
		if (sdkVersion == 0 || detail->m_sdkVersion != 0)
			return 1;
		detail->m_sdkVersion = sdkVersion;
		detail->m_requiredVersion = sdkVersion;
		if (isOverlay)
			sce_paf_memcpy(detail->m_name, param.name, sizeof(detail->m_name));
		detail->m_name[sizeof(detail->m_name) - 1] = 0;

		if (crashDump != 0) {
			detail->m_hasCrashDump = 0;
			if (stream->seek(base + offset) != 0)
				return 1;
			for (int i = 0; i < num; i++) {
				if (stream->read(&data, headerSize) != headerSize)
					return 1;
				if (PubSwap32(data.wide.p_type) != ELF_SEGMENT_LOAD)
					continue;

				uint64_t address = PubSwap64(data.wide.p_vaddr);
				uint64_t fileSize = PubSwap64(data.wide.p_filesz);
				if (address > crashDump ||
				    (uint64_t)(crashDump + sizeof(CrashDumpParam)) >
					    fileSize + address)
					continue;
				if (stream->seek(base + PubSwap64(data.wide.p_offset) + crashDump -
						 address) != 0)
					return 1;
				if (stream->read(&detail->m_crashDump, sizeof(CrashDumpParam)) !=
				    sizeof(CrashDumpParam))
					return 1;
				if (PubSwap32(detail->m_crashDump.size) != sizeof(CrashDumpParam))
					return 1;
				if (PubSwap32(detail->m_crashDump.magic) != CRASH_DUMP_MAGIC)
					return 1;
				if (PubSwap32(detail->m_crashDump.version) != 1)
					return 1;
				if (PubSwap32(detail->m_crashDump.reserved) != 0)
					return 1;
				detail->m_hasCrashDump = 1;
				break;
			}
			if (!detail->m_hasCrashDump)
				return 1;
		}
	}

	if (kind->m_isSpu) {
		/* the GUID is what the code of one of the segments loads */
		for (int i = 0; i < loadNum && i < SPU_LOAD_MAX; i++) {
			uint8_t code[SPU_GUID_CODE_SIZE];
			int position = 0;
			bool isFound = false;

			if (stream->seek(base + loadOffsets[i]) != 0)
				return 1;
			for (; loadSizes[i] >= sizeof(code); loadSizes[i] -= sizeof(code)) {
				if (stream->read(code, sizeof(code)) != sizeof(code))
					return 1;
				sce_paf_memset(detail->m_guid, 0, sizeof(detail->m_guid));
				if (IsGuidCode(code)) {
					isFound = true;
					break;
				}
				position++;
			}
			if (!isFound)
				continue;
			for (int j = 0; j < SPU_GUID_CODE_SIZE; j += 4) {
				detail->m_guid[j / 2] = ((code[j] & 1) << 7) | (code[j + 1] >> 1);
				detail->m_guid[j / 2 + 1] =
					((code[j + 1] & 1) << 7) | (code[j + 2] >> 1);
			}
			detail->m_hasGuid = 1;
			if (kind->m_isSpuLibrary) {
				bool isMisplaced = false;

				if (loadOffsets[i] + position * SPU_GUID_CODE_SIZE !=
				    (headersEnd + 127) / 128 * 128)
					isMisplaced = true;
				detail->m_isGuidMisplaced = isMisplaced;
			} else {
				bool isMisplaced = false;

				if (i != 0 || position != 0)
					isMisplaced = true;
				detail->m_isGuidMisplaced = isMisplaced;
			}
			break;
		}
	}
	return 0;
}

bool SpuVersion::isRawBinary() const
{
	return PubSwap16(m_header.isRawBinary) == 1;
}

int ProgramKind::clear()
{
	sce_paf_memset(this, 0, sizeof(*this));
	return 0;
}

int ProgramDetail::clear()
{
	sce_paf_memset(m_symbolSection, 0, sizeof(m_symbolSection));
	m_hasVersion = 0;
	m_hasProcessParam = 0;
	m_hasOverlayParam = 0;
	m_hasCrashDump = 0;
	m_isStripped = 0;
	m_hasGuid = 0;
	m_isGuidMisplaced = 0;
	sce_paf_memset(m_name, 0, sizeof(m_name));
	m_sdkVersion = 0;
	m_requiredVersion = 0;
	m_stubs.clear();
	m_spuVersions.clear();
	sce_paf_memset(m_guid, 0, sizeof(m_guid));
	sce_paf_memset(&m_crashDump, 0, sizeof(m_crashDump));
	m_titleId = NULL;
	return 0;
}

/* whether a PlayStation 3 program is an overlay, by the address of its code */
static int FindOverlay(CStream *stream, const Elf64Header *header, int64_t base, bool *isOverlay)
{
	uint16_t num = PubSwap16(header->e_phnum);

	if (stream->seek(base + PubSwap64(header->e_phoff)) != 0)
		return 1;
	for (uint16_t i = 0; i < num; i++) {
		Elf64ProgramHeader data;

		if (stream->read(&data, sizeof(data)) != sizeof(data))
			return 1;

		uint32_t type = PubSwap32(data.p_type);
		uint32_t flags = PubSwap32(data.p_flags);
		uint64_t address = PubSwap64(data.p_vaddr);
		uint64_t size = PubSwap64(data.p_memsz);
		if (type != ELF_SEGMENT_LOAD || !(flags & ELF_SEGMENT_EXECUTABLE))
			continue;
		if (address >= OVERLAY_START && address + size <= OVERLAY_END) {
			*isOverlay = true;
			return 0;
		}
		if (address >= PROGRAM_START && address + size <= PROGRAM_END) {
			*isOverlay = false;
			return 0;
		}
		return 1;
	}
	return 1;
}

int LoadProgram(CStream *stream, ProgramKind *kind, ProgramDetail *detail, const char *titleId,
		ProgramRange range, SpuVersionHeader *spuHeader, uint64_t *end)
{
	ElfHeader header;

	kind->clear();
	detail->clear();
	detail->m_titleId = titleId;
	*end = 0;
	if (range.offset == 0 && range.size == 0 && spuHeader != NULL) {
		kind->m_isSpu = 1;
		if (PubSwap16(spuHeader->elfType) == ELF_TYPE_DYN)
			kind->m_isSpuLibrary = 1;
		if (PubSwap16(spuHeader->isRawBinary) == 1)
			kind->m_isRawBinary = 1;
		detail->m_isStripped = 1;
		if (LoadSpuVersion(stream, kind, detail, spuHeader, false) != 0)
			return 1;
		return 0;
	}

	if (stream->seek(range.isHeaderOnly ? range.headerOffset : range.offset) != 0)
		return 1;
	if (stream->read(&header, sizeof(header)) != sizeof(header))
		return 1;

	int elfClass = header.data[ELF_CLASS_INDEX];
	int order = header.data[ELF_DATA_INDEX];
	int os = header.data[ELF_OS_INDEX];
	if (sce_paf_memcmp(header.data, "\x7f" "ELF", 4) != 0)
		return 2;
	if (elfClass != ELF_CLASS_64 && elfClass != ELF_CLASS_32)
		return 2;
	if (order != ELF_DATA_LITTLE && order != ELF_DATA_BIG)
		return 2;

	uint16_t machine = PubToHost16(header.narrow.e_machine, order == ELF_DATA_LITTLE);
	if (machine == ELF_MACHINE_PPC64) {
		kind->m_isPpu = 1;
		if (elfClass != ELF_CLASS_64)
			return 1;
		if (order != ELF_DATA_BIG)
			return 1;
		if (os != ELF_OS_LV2)
			return 1;

		bool isOverlay = false;
		if (!range.isHeaderOnly) {
			if (PubSwap16(header.wide.e_type) == ELF_TYPE_PRX)
				kind->m_isPrx = 1;
			else if (FindOverlay(stream, &header.wide, range.offset, &isOverlay) != 0)
				return 1;
			kind->m_isOverlay = isOverlay ? 1 : 0;
		}
	} else if (machine == ELF_MACHINE_SPU) {
		kind->m_isSpu = 1;
		if (elfClass != ELF_CLASS_32)
			return 1;
		if (order != ELF_DATA_BIG)
			return 1;
		if (os != 0)
			return 1;
		if (PubSwap16(header.narrow.e_type) == ELF_TYPE_DYN)
			kind->m_isSpuLibrary = 1;
	} else if (machine == ELF_MACHINE_RSX) {
		kind->m_isRsx = 1;
	} else if (machine == ELF_MACHINE_ARM) {
		kind->m_isVita = 1;
		if (elfClass != ELF_CLASS_32)
			return 1;
		if (order != ELF_DATA_LITTLE)
			return 1;
		if (os != 0)
			return 1;
	} else if (elfClass == ELF_CLASS_32) {
		if (PubToHost16(header.narrow.e_ehsize, order == ELF_DATA_LITTLE) !=
		    sizeof(Elf32Header))
			return 2;
	} else if (elfClass == ELF_CLASS_64) {
		if (PubToHost16(header.wide.e_ehsize, order == ELF_DATA_LITTLE) !=
		    sizeof(Elf64Header))
			return 2;
	} else {
		return 2;
	}

	if (kind->m_isPpu || kind->m_isSpu) {
		if (range.isHeaderOnly) {
			if (range.versionOffset != 0) {
				if (LoadStubs(stream, kind, detail, range.versionOffset,
					      range.versionSize) != 0)
					return 1;
				detail->m_hasVersion = 1;

				uint64_t versionEnd = range.versionOffset - range.offset +
						      range.versionSize;
				if (*end < versionEnd)
					*end = versionEnd;
			}
		} else {
			uint64_t segmentEnd;
			uint64_t sectionEnd;

			if (LoadSegments(stream, kind, detail, &header, range.offset,
					 &segmentEnd) != 0)
				return 1;
			if (*end < segmentEnd)
				*end = segmentEnd;
			if (LoadSections(stream, kind, detail, &header, range.offset,
					 range.versionOffset, range.versionSize, &sectionEnd))
				return 1;
			if (detail->m_isStripped) {
				if (!kind->m_isSpu || spuHeader == NULL ||
				    LoadSpuVersion(stream, kind, detail, spuHeader, true) != 0)
					return 1;
				return 0;
			}
			if (*end < sectionEnd)
				*end = sectionEnd;
		}
	}
	if (kind->m_isVita && !range.isHeaderOnly) {
		Elf32Header *converted = ConvertElfHeader(&header.narrow);

		if (LoadVitaStubs(stream, detail, converted, range.offset) != 0)
			return 1;
		if (converted->e_shnum == 0)
			detail->m_isStripped = 1;
	}
	return 0;
}

CProgram::CProgram(CStream *stream, const char *titleId, ProgramRange range) : m_isValid(false)
{
	uint64_t end;

	m_kind.clear();
	m_detail.clear();
	if (stream->open() != 0)
		return;
	m_isValid = LoadProgram(stream, &m_kind, &m_detail, titleId, range, NULL, &end) == 0;
	stream->close();
}

Elf64Header *ConvertElfHeader(Elf64Header *header)
{
	uint16_t e_type = header->e_type;
	uint16_t e_machine = header->e_machine;
	uint32_t e_version = header->e_version;
	uint64_t e_entry = header->e_entry;
	uint64_t e_phoff = header->e_phoff;
	uint64_t e_shoff = header->e_shoff;
	uint32_t e_flags = header->e_flags;
	uint16_t e_ehsize = header->e_ehsize;
	uint16_t e_phentsize = header->e_phentsize;
	uint16_t e_phnum = header->e_phnum;
	uint16_t e_shentsize = header->e_shentsize;
	uint16_t e_shnum = header->e_shnum;
	uint16_t e_shstrndx = header->e_shstrndx;

	if (header->e_ident[ELF_DATA_INDEX] == ELF_DATA_LITTLE) {
		e_type = PubSwap16(e_type);
		e_machine = PubSwap16(e_machine);
		e_version = PubSwap32(e_version);
		e_entry = PubSwap64(e_entry);
		e_phoff = PubSwap64(e_phoff);
		e_shoff = PubSwap64(e_shoff);
		e_flags = PubSwap32(e_flags);
		e_ehsize = PubSwap16(e_ehsize);
		e_phentsize = PubSwap16(e_phentsize);
		e_phnum = PubSwap16(e_phnum);
		e_shentsize = PubSwap16(e_shentsize);
		e_shnum = PubSwap16(e_shnum);
		e_shstrndx = PubSwap16(e_shstrndx);
	}
	header->e_type = PubSwap16(e_type);
	header->e_machine = PubSwap16(e_machine);
	header->e_version = PubSwap32(e_version);
	header->e_entry = PubSwap64(e_entry);
	header->e_phoff = PubSwap64(e_phoff);
	header->e_shoff = PubSwap64(e_shoff);
	header->e_flags = PubSwap32(e_flags);
	header->e_ehsize = PubSwap16(e_ehsize);
	header->e_phentsize = PubSwap16(e_phentsize);
	header->e_phnum = PubSwap16(e_phnum);
	header->e_shentsize = PubSwap16(e_shentsize);
	header->e_shnum = PubSwap16(e_shnum);
	header->e_shstrndx = PubSwap16(e_shstrndx);
	return header;
}

Elf64ProgramHeader *ConvertElfProgramHeader(Elf64ProgramHeader *header, bool isLittle)
{
	uint32_t p_type = header->p_type;
	uint32_t p_flags = header->p_flags;
	uint64_t p_offset = header->p_offset;
	uint64_t p_vaddr = header->p_vaddr;
	uint64_t p_paddr = header->p_paddr;
	uint64_t p_filesz = header->p_filesz;
	uint64_t p_memsz = header->p_memsz;
	uint64_t p_align = header->p_align;

	if (isLittle) {
		p_type = PubSwap32(p_type);
		p_flags = PubSwap32(p_flags);
		p_offset = PubSwap64(p_offset);
		p_vaddr = PubSwap64(p_vaddr);
		p_paddr = PubSwap64(p_paddr);
		p_filesz = PubSwap64(p_filesz);
		p_memsz = PubSwap64(p_memsz);
		p_align = PubSwap64(p_align);
	}
	header->p_type = PubSwap32(p_type);
	header->p_flags = PubSwap32(p_flags);
	header->p_offset = PubSwap64(p_offset);
	header->p_vaddr = PubSwap64(p_vaddr);
	header->p_paddr = PubSwap64(p_paddr);
	header->p_filesz = PubSwap64(p_filesz);
	header->p_memsz = PubSwap64(p_memsz);
	header->p_align = PubSwap64(p_align);
	return header;
}

Elf32SectionHeader *ConvertElfSectionHeader(Elf32SectionHeader *header, bool isLittle)
{
	uint32_t sh_name = header->sh_name;
	uint32_t sh_type = header->sh_type;
	uint32_t sh_flags = header->sh_flags;
	uint32_t sh_addr = header->sh_addr;
	uint32_t sh_offset = header->sh_offset;
	uint32_t sh_size = header->sh_size;
	uint32_t sh_link = header->sh_link;
	uint32_t sh_info = header->sh_info;
	uint32_t sh_addralign = header->sh_addralign;
	uint32_t sh_entsize = header->sh_entsize;

	if (isLittle) {
		sh_name = PubSwap32(sh_name);
		sh_type = PubSwap32(sh_type);
		sh_flags = PubSwap32(sh_flags);
		sh_addr = PubSwap32(sh_addr);
		sh_offset = PubSwap32(sh_offset);
		sh_size = PubSwap32(sh_size);
		sh_link = PubSwap32(sh_link);
		sh_info = PubSwap32(sh_info);
		sh_addralign = PubSwap32(sh_addralign);
		sh_entsize = PubSwap32(sh_entsize);
	}
	header->sh_name = PubSwap32(sh_name);
	header->sh_type = PubSwap32(sh_type);
	header->sh_flags = PubSwap32(sh_flags);
	header->sh_addr = PubSwap32(sh_addr);
	header->sh_offset = PubSwap32(sh_offset);
	header->sh_size = PubSwap32(sh_size);
	header->sh_link = PubSwap32(sh_link);
	header->sh_info = PubSwap32(sh_info);
	header->sh_addralign = PubSwap32(sh_addralign);
	header->sh_entsize = PubSwap32(sh_entsize);
	return header;
}

Elf64SectionHeader *ConvertElfSectionHeader(Elf64SectionHeader *header, bool isLittle)
{
	uint32_t sh_name = header->sh_name;
	uint32_t sh_type = header->sh_type;
	uint64_t sh_flags = header->sh_flags;
	uint64_t sh_addr = header->sh_addr;
	uint64_t sh_offset = header->sh_offset;
	uint64_t sh_size = header->sh_size;
	uint32_t sh_link = header->sh_link;
	uint32_t sh_info = header->sh_info;
	uint64_t sh_addralign = header->sh_addralign;
	uint64_t sh_entsize = header->sh_entsize;

	if (isLittle) {
		sh_name = PubSwap32(sh_name);
		sh_type = PubSwap32(sh_type);
		sh_flags = PubSwap64(sh_flags);
		sh_addr = PubSwap64(sh_addr);
		sh_offset = PubSwap64(sh_offset);
		sh_size = PubSwap64(sh_size);
		sh_link = PubSwap32(sh_link);
		sh_info = PubSwap32(sh_info);
		sh_addralign = PubSwap64(sh_addralign);
		sh_entsize = PubSwap64(sh_entsize);
	}
	header->sh_name = PubSwap32(sh_name);
	header->sh_type = PubSwap32(sh_type);
	header->sh_flags = PubSwap64(sh_flags);
	header->sh_addr = PubSwap64(sh_addr);
	header->sh_offset = PubSwap64(sh_offset);
	header->sh_size = PubSwap64(sh_size);
	header->sh_link = PubSwap32(sh_link);
	header->sh_info = PubSwap32(sh_info);
	header->sh_addralign = PubSwap64(sh_addralign);
	header->sh_entsize = PubSwap64(sh_entsize);
	return header;
}
