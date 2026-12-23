#include <std/string.h>
#include <std/stdio.h>
#include "pub_endian.h"
#include "pub_file_check.h"
#include "pub_self.h"

#define FIND_BLOCK_SIZE		0x800
#define FIND_BUFFER_SIZE	0x1000
#define PROGRAM_NAME_SIZE	32
#define PROGRAM_VERSION_SIZE	8
#define PROGRAM_PATH_SIZE	256
#define EMBEDDED_NAME_SIZE	16
#define ELF_HEADER_SIZE		52

/* versions are compared without their last digits */
#define PS3_VERSION(version)	((uint32_t)(version) & 0xfffffff0)
#define VITA_VERSION(version)	((uint32_t)(version) & 0xfffff000)

#define AUTHORITY_NON_GAME	0x2f00000000000002ULL

/* SelfAttribute's attribute */
#define SELF_ATTRIBUTE_BACKGROUND	1
#define SELF_ATTRIBUTE_NON_GAME		2
#define SELF_ATTRIBUTE_GAME		4

/* programs of these titles that are of another SDK */
static const char *const s_exceptionalTitles[] = {
	"BLJM67001", "BLUS30109", "BLES00246", NULL
};
static const char *const s_exceptionalFiles[] = {
	"fr.self", "gr.self", "it.self", "jp.self", "sp.self", "us.self", NULL
};

/* SPU programs that are known to have no section header */
struct SpuException {
	uint8_t guid[8];
	int sdkVersion;
};

static const SpuException s_spuExceptions[] = {
	{ { 0xbb, 0xde, 0x19, 0x12, 0x6e, 0x00, 0x7a, 0x5c }, 0x310000 },
	{ { 0x9e, 0x7d, 0x95, 0xd8, 0x9b, 0x41, 0xd5, 0xad }, 0x310000 },
	{ { 0xad, 0x1f, 0xd1, 0x78, 0xbe, 0xbc, 0x4c, 0x5d }, 0x310000 }
};

/* the control flags of a program with Mono */
static const uint64_t s_monoFlags[4] = { 0, 0, 0, 0x1000000000ULL };

/* whether a program is what its file's type needs */
static void CheckKind(CCheckLog *log, int type, const char *name, const char *text,
		      const ProgramKind *kind, bool isFake, bool isSelf)
{
	const char *place = "";
	bool isRight = false;

	switch (type) {
	case FILE_PS3_RSX:
		if (kind->m_isRsx && !isSelf)
			isRight = true;
		break;
	case FILE_PS3_EMBEDDED:
		if ((kind->m_isSpu || kind->m_isRsx) && !isSelf)
			isRight = true;
		place = " in SELF";
		break;
	case FILE_PS3_MSELF_RSX:
		if (kind->m_isRsx && !isSelf)
			isRight = true;
		place = " in MSELF";
		break;
	case FILE_PS3_EBOOT:
		if (kind->m_isPpu && !kind->m_isPrx && !kind->m_isOverlay && isSelf)
			isRight = true;
		break;
	case FILE_PS3_SELF:
		if ((kind->m_isPpu || kind->m_isSpu) && isSelf)
			isRight = true;
		break;
	case FILE_PS3_MSELF:
		if ((!isFake &&
		     ((kind->m_isPpu && !kind->m_isPrx && !kind->m_isOverlay) || kind->m_isSpu) &&
		     isSelf) ||
		    (isFake &&
		     ((kind->m_isPpu && (kind->m_isPrx || kind->m_isOverlay)) || kind->m_isSpu) &&
		     isSelf))
			isRight = true;
		place = " in MSELF";
		break;
	case FILE_PROGRAM_EBOOT:
	case FILE_PROGRAM:
	case FILE_PROGRAM_SCE_MODULE:
	case FILE_PROGRAM_EBOOT_NON_GAME:
	case FILE_PROGRAM_EBOOT_BG:
		if (kind->m_isVita && isSelf)
			isRight = true;
		break;
	case FILE_PROGRAM_RIGHT:
		if (kind->m_isVita && isSelf && !isFake)
			isRight = true;
		break;
	}
	if (!isRight)
		log->put(CHECK_LOG_ERROR, "%s: %s file, invalid file type%s.", name, text, place);
}

/* "0x.xxxx" of a PlayStation 3 SDK's version */
static char *FormatPs3Version(char *text, int size, uint32_t version)
{
	int length = size - 1;

	text[length] = 0;
	if (length > 0)
		text[0] = '0';
	if (length > 1)
		text[1] = ((version >> 20) & 0xf) + '0';
	if (length > 2)
		text[2] = '.';
	if (length > 3)
		text[3] = ((version >> 16) & 0xf) + '0';
	if (length > 4)
		text[4] = ((version >> 12) & 0xf) + '0';
	if (length > 5)
		text[5] = ((version >> 8) & 0xf) + '0';
	if (length > 6)
		text[6] = ((version >> 4) & 0xf) + '0';
	if (size > 7)
		text[7] = 0;
	return text;
}

static char *FormatVitaVersion(char *text, int size, uint32_t version)
{
	if (text == NULL || size <= 0)
		return NULL;
	text[0] = 0;
	if (size >= 7) {
		text[0] = (version >> 28) + '0';
		text[1] = ((version >> 24) & 0xf) + '0';
		text[2] = '.';
		text[3] = ((version >> 20) & 0xf) + '0';
		text[4] = ((version >> 16) & 0xf) + '0';
		text[5] = ((version >> 12) & 0xf) + '0';
		text[6] = 0;
	}
	return text;
}

/* "xx.yyy.zzz" */
static inline void FormatStubVersion(char *text, uint32_t version)
{
	text[0] = (version >> 28) + '0';
	text[1] = ((version >> 24) & 0xf) + '0';
	text[2] = '.';
	text[3] = ((version >> 20) & 0xf) + '0';
	text[4] = ((version >> 16) & 0xf) + '0';
	text[5] = ((version >> 12) & 0xf) + '0';
	text[6] = '.';
	text[7] = ((version >> 8) & 0xf) + '0';
	text[8] = ((version >> 4) & 0xf) + '0';
	text[9] = (version & 0xf) + '0';
	text[10] = 0;
}

/* whether an SPU program may be of another SDK than the rest */
static inline bool IsVersionTolerated(uint32_t version, uint32_t expected, uint32_t required)
{
	uint32_t release = PS3_VERSION(version);
	uint32_t other = PS3_VERSION(expected);

	if (other < release)
		return release <= PS3_VERSION(required);
	if (release < 0x93000)
		return false;
	if (other > 0x150000 && release < 0x100000)
		return false;
	if (other >= 0x160000 && release < 0x110000)
		return false;
	return true;
}

static inline bool IsFileExceptional(const char *titleId, const char *name)
{
	for (int i = 0; s_exceptionalTitles[i] != NULL; i++) {
		if (sce_paf_strcmp(titleId, s_exceptionalTitles[i]) != 0)
			continue;
		for (int j = 0; s_exceptionalFiles[j] != NULL; j++) {
			if (sce_paf_strcmp(name, s_exceptionalFiles[j]) == 0)
				return true;
		}
		return false;
	}
	return false;
}

void CFileCheck::checkProgram(CStream *stream, int type, ProgramDetail *detail, ProgramKind *kind,
			      bool isFake, bool isSelf, bool hasMonoFlag)
{
	char text[PROGRAM_NAME_SIZE];
	char versionText[PROGRAM_VERSION_SIZE];

	text[0] = 0;
	if (isSelf && !isFake)
		sce_paf_strncat(text, "Signed ", 7);
	if (kind->m_isPpu) {
		sce_paf_strncat(text, "PPU ", 4);
	} else if (kind->m_isSpu) {
		sce_paf_strncat(text, "SPU ", 4);
		if (kind->m_isSpuLibrary)
			sce_paf_strncat(text, "DLL ", 4);
	} else if (kind->m_isRsx) {
		sce_paf_strncat(text, "RSX ", 4);
	} else if (kind->m_isVita) {
		sce_paf_strncat(text, "PS Vita ", 8);
	} else {
		sce_paf_strncat(text, "Unknown ", 8);
	}
	if (kind->m_isRawBinary) {
		sce_paf_strncat(text, "Raw Binary", 10);
	} else if (kind->m_isPrx) {
		sce_paf_strncat(text, isSelf ? "SPRX" : "PRX", 4);
	} else {
		if (kind->m_isOverlay)
			sce_paf_strncat(text, "OVERLAY ", 8);
		sce_paf_strncat(text, isSelf ? "SELF" : "ELF", 4);
	}
	CheckKind(m_log, type, stream->m_state.m_name, text, kind, isFake, isSelf);
	if (!kind->m_isPpu && !kind->m_isSpu && !kind->m_isVita) {
		m_log->put(CHECK_LOG_NOTICE, "%s: %s file.", stream->m_state.m_name, text, 0);
		return;
	}

	bool isEncrypted = false;
	if (isSelf && !isFake)
		isEncrypted = true;
	bool isPs3 = false;
	if (kind->m_isPpu || kind->m_isSpu)
		isPs3 = true;

	if (!detail->m_hasVersion && !detail->m_hasProcessParam && !detail->m_hasOverlayParam) {
		m_log->put(CHECK_LOG_NOTICE, "%s: %s file, SDK version = unknown.",
			   stream->m_state.m_name, text, 0);
	} else if (isPs3) {
		m_log->put(CHECK_LOG_NOTICE, "%s: %s file, SDK version = %s.",
			   stream->m_state.m_name, text,
			   FormatPs3Version(versionText, sizeof(versionText),
					    detail->m_sdkVersion));
		if (((detail->m_sdkVersion ^ detail->m_requiredVersion) & 0xfffffff0) != 0) {
			m_log->put(CHECK_LOG_WARNING, "%s: Required SDK version = %s.",
				   stream->m_state.m_name,
				   FormatPs3Version(versionText, sizeof(versionText),
						    detail->m_requiredVersion),
				   0);
			if (PS3_VERSION(m_context->m_info->programSystemVersion) <
			    PS3_VERSION(detail->m_requiredVersion))
				m_context->m_info->programSystemVersion =
					detail->m_requiredVersion;
		}
		if (((detail->m_sdkVersion ^ m_context->m_info->programSdkVersion) &
		     0xfffffff0) != 0) {
			bool isTolerated = false;
			bool isExceptional = false;

			if (!kind->m_isPpu)
				isTolerated = IsVersionTolerated(
					detail->m_sdkVersion,
					m_context->m_info->programSdkVersion,
					m_context->m_info->programSystemVersion);
			if (kind->m_isPpu && isEncrypted)
				isExceptional = IsFileExceptional(detail->m_titleId,
								  stream->m_state.m_name);
			if (isExceptional)
				m_log->put(CHECK_LOG_WARNING,
					   "%s: SDK version must be %s, exceptionally regarded as "
					   "WARNING.",
					   stream->m_state.m_name,
					   FormatPs3Version(versionText, sizeof(versionText),
							    m_context->m_info->programSdkVersion),
					   0);
			else
				m_log->put(isTolerated ? CHECK_LOG_WARNING : CHECK_LOG_ERROR,
					   "%s: SDK version %s be %s.", stream->m_state.m_name,
					   isTolerated ? "should" : "must",
					   FormatPs3Version(versionText, sizeof(versionText),
							    m_context->m_info->programSdkVersion));
		}
		if (PS3_VERSION(detail->m_sdkVersion) > PS3_VERSION(detail->m_requiredVersion))
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid Required SDK version %s.",
				   stream->m_state.m_name,
				   FormatPs3Version(versionText, sizeof(versionText),
						    detail->m_requiredVersion),
				   0);
	} else {
		m_log->put(CHECK_LOG_NOTICE, "%s: %s file, SDK version = %s.",
			   stream->m_state.m_name, text,
			   FormatVitaVersion(versionText, sizeof(versionText),
					     detail->m_sdkVersion));
		if (((detail->m_sdkVersion ^ detail->m_requiredVersion) & 0xfffff000) != 0)
			m_log->put(CHECK_LOG_WARNING, "%s: Required SDK version = %s.",
				   stream->m_state.m_name,
				   FormatVitaVersion(versionText, sizeof(versionText),
						     detail->m_requiredVersion),
				   0);
		if (VITA_VERSION(m_context->m_info->programSystemVersion) <
		    VITA_VERSION(detail->m_requiredVersion))
			m_context->m_info->programSystemVersion = detail->m_requiredVersion;
		if (VITA_VERSION(detail->m_sdkVersion) == 0)
			m_log->put(CHECK_LOG_ERROR, "%s: SDK version must not be %s.",
				   stream->m_state.m_name,
				   FormatVitaVersion(versionText, sizeof(versionText), 0), 0);
		if (VITA_VERSION(m_context->m_info->programSdkVersion) == 0 &&
		    VITA_VERSION(detail->m_sdkVersion) != 0)
			m_context->m_info->programSdkVersion = detail->m_sdkVersion;
		if (VITA_VERSION(detail->m_sdkVersion) !=
		    VITA_VERSION(m_context->m_info->programSdkVersion))
			m_log->put(CHECK_LOG_ERROR, "%s: SDK version must be %s.",
				   stream->m_state.m_name,
				   FormatVitaVersion(versionText, sizeof(versionText),
						     m_context->m_info->programSdkVersion),
				   0);
		if (VITA_VERSION(detail->m_sdkVersion) > VITA_VERSION(detail->m_requiredVersion))
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid Required SDK version %s.",
				   stream->m_state.m_name,
				   FormatVitaVersion(versionText, sizeof(versionText),
						     detail->m_requiredVersion),
				   0);
	}

	if (!isEncrypted && (kind->m_isOverlay || kind->m_isSpu) && detail->m_name[0] != 0)
		m_log->put(CHECK_LOG_INFO, "%s: %s name = %s.", stream->m_state.m_name,
			   kind->m_isOverlay ? "Module" : "SPU", detail->m_name);
	if (detail->m_hasGuid) {
		char guid[sizeof(detail->m_guid) * 3 + 1];

		for (uint32_t i = 0; i < sizeof(detail->m_guid); i++)
			sce_paf_snprintf(&guid[i * 3], 4, "%02x ", detail->m_guid[i]);
		guid[sizeof(detail->m_guid) * 3 - 1] = 0;
		m_log->put(CHECK_LOG_INFO, "%s: SPU GUID = %s.", stream->m_state.m_name, guid, 0);
		if (detail->m_isGuidMisplaced)
			m_log->put(CHECK_LOG_WARNING,
				   "%s: SPU GUID is not stored in valid location.",
				   stream->m_state.m_name, 0, 0);
	} else if (kind->m_isSpu) {
		m_log->put(CHECK_LOG_ERROR, "%s: SPU GUID is not found or invalid.",
			   stream->m_state.m_name, 0, 0);
	}
	if (kind->m_isVita) {
		if (!detail->m_isStripped && type != FILE_PROGRAM_RIGHT)
			m_log->put(CHECK_LOG_ERROR, "%s: Contains section headers.",
				   stream->m_state.m_name, 0, 0);
	} else if (detail->m_isStripped && !kind->m_isRawBinary) {
		m_log->put(CHECK_LOG_INFO, "%s: No section headers.", stream->m_state.m_name, 0,
			   0);
	}

	if (detail->m_hasCrashDump) {
		char flags[34];

		sce_paf_snprintf(flags, sizeof(flags), "%016llx/%016llx",
				 PubSwap64(detail->m_crashDump.flags[0]),
				 PubSwap64(detail->m_crashDump.flags[1]));
		flags[sizeof(flags) - 1] = 0;
		m_log->put(CHECK_LOG_INFO,
			   "%s: Crash Dump Generator found, version=%d, flags=%s.",
			   stream->m_state.m_name, PubSwap32(detail->m_crashDump.version), flags);
		if (detail->m_crashDump.flags[0] != 0 || detail->m_crashDump.flags[1] != 0)
			m_log->put(CHECK_LOG_ERROR,
				   "%s: Invalid Crash Dump Generator parameter.",
				   stream->m_state.m_name, 0, 0);
	} else if (detail->m_hasProcessParam) {
		bool isFound = false;

		for (uint32_t i = 0; i < detail->m_stubs.size(); i++) {
			if (sce_paf_strcmp(detail->m_stubs[i].m_name, "libcrashdump_stub") == 0)
				isFound = true;
		}
		if (isFound)
			m_log->put(CHECK_LOG_ERROR,
				   "%s: SYS_PROCESS_CRASH_DUMP_PARAM must exist if "
				   "libcrashdump_stub is linked.",
				   stream->m_state.m_name, 0, 0);
	}

	if (!detail->m_hasVersion &&
	    ((kind->m_isPpu && !kind->m_isPrx && !kind->m_isOverlay) || kind->m_isVita) &&
	    !isEncrypted) {
		if (kind->m_isVita)
			m_log->put(CHECK_LOG_ERROR, "%s: Segment sceversion missing.",
				   stream->m_state.m_name, 0, 0);
		else
			m_log->put(CHECK_LOG_ERROR, "%s: Section sceversion missing.",
				   stream->m_state.m_name, 0, 0);
	}
	if (!isEncrypted) {
		if (kind->m_isPpu && !kind->m_isPrx && !kind->m_isOverlay &&
		    !detail->m_hasProcessParam) {
			int level = CHECK_LOG_WARNING;

			if (PS3_VERSION(m_context->m_info->programSdkVersion) >= 0x130000)
				level = CHECK_LOG_ERROR;
			m_log->put(level, "%s: SYS_PROC_PARAM missing.", stream->m_state.m_name, 0,
				   0);
		}
		if (kind->m_isOverlay && !detail->m_hasOverlayParam) {
			int level = CHECK_LOG_WARNING;

			if (PS3_VERSION(m_context->m_info->programSdkVersion) >= 0x180000)
				level = CHECK_LOG_ERROR;
			m_log->put(level, "%s: SYS_OVERLAY_PARAM missing.",
				   stream->m_state.m_name, 0, 0);
		}
	}
	if (detail->m_symbolSection[0] != 0) {
		int level = CHECK_LOG_WARNING;

		if (PS3_VERSION(m_context->m_info->programSdkVersion) >= 0x160000)
			level = CHECK_LOG_ERROR;
		m_log->put(level, "%s: Symbol found (%s).", stream->m_state.m_name,
			   detail->m_symbolSection, 0);
	}

	bool hasMono = false;
	for (uint32_t i = 0; i < detail->m_stubs.size(); i++) {
		char stubVersion[16];
		const char *name = detail->m_stubs[i].m_name;
		uint32_t version = detail->m_stubs[i].m_version;

		if (isPs3)
			sce_paf_snprintf(stubVersion, 8, "%03x.%03x", (version >> 12) & 0xfff,
					 version & 0xfff);
		else
			FormatStubVersion(stubVersion, version);
		if (isPs3)
			m_log->put(CHECK_LOG_INFO,
				   detail->m_stubs[i].m_isPpu ? "%s: %s (PPU) : %s" :
								"%s: %s (SPU) : %s",
				   stream->m_state.m_name, stubVersion, name);
		else
			m_log->put(CHECK_LOG_INFO, "%s: %s : %s", stream->m_state.m_name,
				   stubVersion, name);
		if (detail->m_stubs[i].m_isDebug)
			m_log->put(CHECK_LOG_ERROR, "%s: Debug library linked (%s).",
				   stream->m_state.m_name, name, 0);
		if (detail->m_stubs[i].m_isAllowedDebug)
			m_log->put(CHECK_LOG_WARNING,
				   "%s: Debug library linked (%s), exceptionally regarded as "
				   "WARNING.",
				   stream->m_state.m_name, name, 0);
		if (detail->m_stubs[i].m_isSpecial)
			m_log->put(CHECK_LOG_WARNING, "%s: Special library linked (%s).",
				   stream->m_state.m_name, name, 0);
		if (detail->m_stubs[i].m_isUnallowed)
			m_log->put(CHECK_LOG_ERROR, "%s: Unallowed library linked (%s, %s).",
				   stream->m_state.m_name, name, stubVersion);
		if (detail->m_stubs[i].m_isExceptional)
			m_log->put(CHECK_LOG_WARNING,
				   "%s: Unallowed library linked (%s, %s), exceptionally regarded "
				   "as WARNING.",
				   stream->m_state.m_name, name, stubVersion);
		if (detail->m_stubs[i].m_isConflict)
			m_log->put(CHECK_LOG_ERROR, "%s: Version conflict error (%s, %s).",
				   stream->m_state.m_name, name, stubVersion);
		if (detail->m_stubs[i].m_isAllowedConflict)
			m_log->put(CHECK_LOG_WARNING, "%s: Version conflict warning (%s, %s).",
				   stream->m_state.m_name, name, stubVersion);
		if (isPs3) {
			if (sce_paf_strcmp(name, "libgem") == 0) {
				if ((m_context->m_info->hasDisc || m_context->m_info->hasGame) &&
				    !(m_context->m_info->attribute & 0x800000))
					m_log->put(CHECK_LOG_ERROR,
						   "%s: PlayStation\xc2\xaeMove param must be "
						   "enabled if %s is used.",
						   stream->m_state.m_name, name, 0);
			}
			if (sce_paf_strcmp(name, "libmono_stub") == 0)
				hasMono = true;
		}
	}
	if (detail->m_hasVersion && kind->m_isVita && detail->m_stubs.size() == 0)
		m_log->put(CHECK_LOG_ERROR, "%s: Segment sceversion does not contain any entry.",
			   stream->m_state.m_name, 0, 0);
	if (isSelf && hasMonoFlag != hasMono)
		m_log->put(CHECK_LOG_ERROR,
			   "%s: Flag conflict error. Mono flag is %s, but libmono_stub is%s "
			   "linked.",
			   stream->m_state.m_name, hasMonoFlag ? "enabled" : "disabled",
			   hasMono ? "" : " not");
}

/* the next header of a SELF or an ELF file; 0 when there is none */
static int FindProgram(CStream *stream, int64_t start, int64_t end, uint64_t *found, char *buffer)
{
	const uint8_t selfMagic[9] = "SCE\0\0\0\0\2";
	const uint8_t elfMagic[4] = { 0x7f, 'E', 'L', 'F' };

	sce_paf_memset(buffer, 0xff, FIND_BUFFER_SIZE);
	*found = 0;
	if (end == start)
		return 0;
	if (stream->seek(start) != 0)
		return -1;

	/* the buffer has two blocks: the one that is searched, and what follows it */
	int offset = start & (FIND_BLOCK_SIZE - 1);
	int size = end - start;
	if ((uint64_t)(end - start) > (uint64_t)(FIND_BLOCK_SIZE - offset))
		size = FIND_BLOCK_SIZE - offset;
	if (stream->read(&buffer[offset], size) != size)
		return -2;
	while (size > 0) {
		int next = end - start - size;
		if ((uint64_t)(end - start - size) > FIND_BLOCK_SIZE)
			next = FIND_BLOCK_SIZE;
		if (next > 0 && stream->read(&buffer[FIND_BLOCK_SIZE], next) != next)
			return -3;

		char *last = &buffer[offset + size];
		for (char *i = &buffer[offset]; i < last; i++) {
			i = (char *)sce_paf_memchr(i, selfMagic[0], last - i);
			if (i == NULL)
				break;
			if (sce_paf_memcmp(i, selfMagic, 8) == 0) {
				*found = start - offset + (i - buffer);
				return 0;
			}
		}
		for (char *i = &buffer[offset]; i < last; i++) {
			i = (char *)sce_paf_memchr(i, elfMagic[0], last - i);
			if (i == NULL)
				break;
			if (sce_paf_memcmp(i, elfMagic, sizeof(elfMagic)) == 0) {
				*found = start - offset + (i - buffer);
				return 0;
			}
		}
		sce_paf_memcpy(buffer, &buffer[FIND_BLOCK_SIZE], FIND_BLOCK_SIZE);
		start += size;
		size = next;
		offset = start & (FIND_BLOCK_SIZE - 1);
	}
	return 0;
}

static inline ProgramRange GetWholeRange(uint64_t offset, uint64_t size)
{
	ProgramRange range;

	range.headerOffset = 0;
	range.offset = offset;
	range.size = size;
	range.isHeaderOnly = false;
	range.versionOffset = 0;
	range.versionSize = 0;
	return range;
}

/* the SPU programs inside of a program */
void CFileCheck::checkEmbedded(CStream *stream, paf::vector<SpuVersion> *versions, bool isSpu,
			       int64_t start, uint64_t end, int *num)
{
	if ((uint64_t)(start + 64) > end)
		return;

	char *buffer = new char[FIND_BUFFER_SIZE];
	uint64_t found = 0;
	uint64_t last = 0;
	*num = 0;
	bool wasOpen = stream->isOpen();
	if (!wasOpen && stream->open() != 0) {
		m_log->put(CHECK_LOG_ERROR, "%s: Open error in searching ELF header.",
			   stream->m_state.m_name, 0, 0);
	} else {
		for (;; start = found + ELF_HEADER_SIZE) {
			if (FindProgram(stream, start, end, &found, buffer) != 0) {
				m_log->put(CHECK_LOG_ERROR,
					   "%s: ELF header search error (ofs=%X).",
					   stream->m_state.m_name, (uint32_t)start, 0);
				break;
			}
			if (found == 0)
				break;

			const char *data = &buffer[found & (FIND_BLOCK_SIZE - 1)];
			if (sce_paf_memcmp(data, "SCE", 4) == 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Embedded SELF found (ofs=%X).",
					   stream->m_state.m_name, (uint32_t)found, 0);
				break;
			}
			if (sce_paf_memcmp(data, "\x7f" "ELF", 4) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: ELF header search error (2).",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			if (last > found || isSpu) {
				uint16_t machine =
					PubSwap16(((const Elf32Header *)data)->e_machine);

				if (machine == 0x15 || machine == 0x17 || machine == 0x528e)
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Embedded ELF overlapped invalidly (ofs=%X, "
						   "prev=%X).",
						   stream->m_state.m_name, (uint32_t)found,
						   (uint32_t)last);
				else
					m_log->put(CHECK_LOG_NOTICE,
						   "%s: Invalid ELF header found, skipped "
						   "(ofs=%X).",
						   stream->m_state.m_name, (uint32_t)found, 0);
				continue;
			}

			ProgramKind kind;
			ProgramDetail detail;
			uint64_t length;
			char name[EMBEDDED_NAME_SIZE];

			m_log->put(CHECK_LOG_INFO, "%s: Embedded ELF found (ofs=%X).",
				   stream->m_state.m_name, (uint32_t)found, 0);
			int ret = LoadProgram(stream, &kind, &detail, m_context->m_info->titleId,
					      GetWholeRange(found, end - found), NULL, &length);
			if (ret == 2) {
				m_log->put(CHECK_LOG_NOTICE,
					   "%s: Invalid ELF header found, skipped (ofs=%X).",
					   stream->m_state.m_name, (uint32_t)found, 0);
				continue;
			}
			if (ret == 0) {
				for (uint32_t i = 0; i < versions->size(); i++) {
					SpuVersion *version = &(*versions)[i];

					if (!version->m_isFound && !version->isRawBinary() &&
					    sce_paf_memcmp(detail.m_guid, version->m_header.guid,
							   sizeof(detail.m_guid)) == 0 &&
					    sce_paf_strncmp(detail.m_name, version->m_header.name,
							    sizeof(version->m_header.name)) == 0) {
						version->m_isFound = 1;
						m_log->put(CHECK_LOG_INFO,
							   "%s: Embedded ELF has section and "
							   "scespuversion (ofs=%X).",
							   stream->m_state.m_name, (uint32_t)found,
							   0);
						break;
					}
				}
				last = length + found;
			} else if (ret == 1 && detail.m_isStripped && detail.m_hasGuid) {
				SpuVersion *version = NULL;

				for (uint32_t i = 0; i < versions->size(); i++) {
					SpuVersion *other = &(*versions)[i];

					if (!other->m_isFound && !other->isRawBinary() &&
					    sce_paf_memcmp(detail.m_guid, other->m_header.guid,
							   sizeof(detail.m_guid)) == 0) {
						other->m_isFound = 1;
						version = other;
						break;
					}
				}
				if (version == NULL) {
					bool isExceptional = false;

					for (uint32_t i = 0; i < sizeof(s_spuExceptions) /
									 sizeof(s_spuExceptions[0]);
					     i++) {
						if (sce_paf_memcmp(s_spuExceptions[i].guid,
								   detail.m_guid,
								   sizeof(detail.m_guid)) == 0 &&
						    ((m_context->m_info->programSdkVersion ^
						      s_spuExceptions[i].sdkVersion) &
						     0xfffffff0) == 0) {
							isExceptional = true;
							break;
						}
					}
					if (isExceptional)
						m_log->put(CHECK_LOG_WARNING,
							   "%s: No section header in SPU, "
							   "exceptionally allowed (ofs=%X).",
							   stream->m_state.m_name, (uint32_t)found,
							   0);
					else
						m_log->put(CHECK_LOG_ERROR,
							   "%s: SPU GUID mismatch (ofs=%X).",
							   stream->m_state.m_name, (uint32_t)found,
							   0);
				} else if (LoadProgram(stream, &kind, &detail,
						       m_context->m_info->titleId,
						       GetWholeRange(found, end - found),
						       &version->m_header, &length) == 0) {
					last = length + found;
				} else {
					m_log->put(CHECK_LOG_ERROR,
						   "%s: Invalid Embedded ELF format (ofs=%X).",
						   stream->m_state.m_name, (uint32_t)found, 0);
				}
			} else {
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Invalid Embedded ELF format (ofs=%X).",
					   stream->m_state.m_name, (uint32_t)found, 0);
			}
			sce_paf_snprintf(name, sizeof(name), "(embedded#%02d)", (*num)++);
			stream->setSuffix(name);
			checkProgram(stream, FILE_PS3_EMBEDDED, &detail, &kind, false, false,
				     false);
			stream->clearSuffix();
		}
	}
	delete[] buffer;
	if (!wasOpen)
		stream->close();
}

void CFileCheck::checkElf(CStream *stream, int type)
{
	ProgramKind kind;
	ProgramDetail detail;

	{
		CProgram program(stream, m_context->m_info->titleId,
				 GetWholeRange(0, stream->m_state.m_size));

		if (!program.m_isValid) {
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid ELF format.",
				   stream->m_state.m_name, 0, 0);
			return;
		}
		kind = program.getKind();
		detail = program.getDetail();
	}
	checkProgram(stream, type, &detail, &kind, false, false, false);
	if (stream->m_state.m_kind == CStream::KIND_PLAIN) {
		int level = CHECK_LOG_WARNING;

		if (PS3_VERSION(m_context->m_info->programSdkVersion) > 0x150000 || kind.m_isPpu)
			level = CHECK_LOG_ERROR;
		m_log->put(level, "%s: Invalid ELF (unencrypted).", stream->m_state.m_name, 0, 0);
	}
}

static inline bool IsZero(const uint8_t *data, int size)
{
	bool isZero = true;

	for (int i = 0; i < size; i++) {
		if (data[i] != 0)
			isZero = false;
	}
	return isZero;
}

static inline bool IsPs3Self(int type)
{
	return type >= 0x200006 && type <= 0x20000b;
}

void CFileCheck::checkSelf(CStream *stream, int type)
{
	ProgramKind kind;
	ProgramDetail detail;
	ProgramRange range;
	int selfVersion;
	bool isCompressed = false;
	bool isFake;
	bool isNpdrm;
	bool hasDigest;
	bool hasMonoFlag = false;
	bool isTemporary = false;
	char *path = NULL;
	uint8_t digest[SELF_DIGEST_SIZE];

	{
		CSelfInfo info(stream);

		selfVersion = info.m_version;
		if (!info.m_isValid) {
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid SELF format.",
				   stream->m_state.m_name, 0, 0);
			return;
		}
		if (type < 0x200006 || type > 0x20000b) {
			if (!info.m_isLittle || selfVersion != 3) {
				m_log->put(CHECK_LOG_ERROR, "%s: Invalid SELF format.",
					   stream->m_state.m_name, 0, 0);
				return;
			}
		} else if (info.m_isLittle || selfVersion != 2) {
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid SELF format.",
				   stream->m_state.m_name, 0, 0);
			return;
		}
		if (!info.m_isAuthorityValid) {
			m_log->put(CHECK_LOG_ERROR, "%s: Invalid PAID for SELF.",
				   stream->m_state.m_name, 0, 0);
			return;
		}
		if (info.m_isCompressed) {
			m_log->put(CHECK_LOG_INFO, "%s: Compressed Segment found.",
				   stream->m_state.m_name, 0, 0);
			isCompressed = true;
		}
		hasDigest = info.m_hasDigest;
		switch (info.m_version) {
		case 2:
			if (!hasDigest) {
				m_log->put(CHECK_LOG_ERROR, "%s: SELF Digest missing.",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			sce_paf_memcpy(digest, info.m_digest, 20);
			if (IsZero(digest, 20))
				m_log->put(CHECK_LOG_ERROR,
					   "%s: SELF digest must not be filled with zero. Refer to "
					   "technote(ID=201205-02).",
					   stream->m_state.m_name, 0, 0);
			break;
		case 3:
			if (!hasDigest) {
				m_log->put(CHECK_LOG_ERROR, "%s: SELF Digest missing.",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			sce_paf_memcpy(digest, info.m_digest, 32);
			if (IsZero(digest, 32))
				m_log->put(CHECK_LOG_ERROR,
					   "%s: SELF digest must not be filled with zero.",
					   stream->m_state.m_name, 0, 0);
			break;
		}
		isNpdrm = info.m_isNpdrm;
		isFake = info.m_isFake;
		range.headerOffset = info.m_elfOffset;
		range.offset = info.m_headerSize;
		range.size = info.m_elfSize;
		range.versionOffset = info.m_versionOffset;
		range.versionSize = info.m_versionSize;
		for (int i = 0; i < 4; i++) {
			if ((info.m_controlFlags[i] & s_monoFlags[i]) != 0)
				hasMonoFlag = true;
		}

		if (type >= 0x500000 && type <= 0x500fff) {
			bool isNonGame = false;
			bool isBackground = false;
			bool isNonGameAuthority = false;

			if (type == FILE_PROGRAM_EBOOT_NON_GAME || type == FILE_PROGRAM_EBOOT_BG)
				isNonGame = true;
			if (type == FILE_PROGRAM_EBOOT_BG)
				isBackground = true;
			if (info.m_authorityId == AUTHORITY_NON_GAME)
				isNonGameAuthority = true;
			if (isNonGame != isNonGameAuthority)
				m_log->put(CHECK_LOG_ERROR, "%s: Unexpected PAID.",
					   stream->m_state.m_name, 0, 0);
			if (info.m_attribute != NULL) {
				const SelfAttribute *data = info.m_attribute;
				uint32_t attribute = PubToHost32(data->attribute, true);
				bool hasNonGame = false;

				if (attribute & SELF_ATTRIBUTE_NON_GAME)
					hasNonGame = true;
				if (isNonGame != hasNonGame ||
				    (attribute & SELF_ATTRIBUTE_BACKGROUND) != isBackground ||
				    ((attribute & SELF_ATTRIBUTE_BACKGROUND) &&
				     (attribute & SELF_ATTRIBUTE_GAME)) ||
				    (attribute & 0xfffffff0) != 0)
					m_log->put(CHECK_LOG_ERROR, "%s: Invalid ATTRIBUTE.",
						   stream->m_state.m_name, 0, 0);
				if (attribute != 0) {
					uint32_t physical;
					uint32_t app;

					m_log->put(CHECK_LOG_INFO, "%s: ATTRIBUTE = 0x%08x.",
						   stream->m_state.m_name, attribute, 0);
					physical = PubToHost32(data->physicalMemorySize, true);
					m_log->put(CHECK_LOG_INFO, "%s: PHY_MEMSIZE = %d.",
						   stream->m_state.m_name, physical, 0);
					app = PubToHost32(data->appMemorySize, true);
					m_log->put(CHECK_LOG_INFO, "%s: APP_MEMSIZE = %d.",
						   stream->m_state.m_name, app, 0);
					if (app < physical)
						m_log->put(CHECK_LOG_ERROR, "%s: Invalid MEMSIZE.",
							   stream->m_state.m_name, 0, 0);
					m_log->put(CHECK_LOG_INFO, "%s: FILE_OPEN_MAX_NUM = %d.",
						   stream->m_state.m_name,
						   PubToHost32(data->fileMax, true), 0);
					m_log->put(CHECK_LOG_INFO,
						   "%s: DIRECTORY_MAX_LEVEL = %d.",
						   stream->m_state.m_name,
						   PubToHost32(data->directoryLevelMax, true), 0);
					m_log->put(CHECK_LOG_INFO,
						   "%s: ENCRYPT_MOUNT_MAX_NUM = %d.",
						   stream->m_state.m_name,
						   PubToHost32(data->encryptMountMax, true), 0);
					m_log->put(CHECK_LOG_INFO,
						   "%s: REDIRECT_MOUNT_MAX_NUM = %d.",
						   stream->m_state.m_name,
						   PubToHost32(data->redirectMountMax, true), 0);
				}
			}
		}
	}

	do {
		if (isCompressed && isFake) {
			path = new char[PROGRAM_PATH_SIZE];
			if (UnpackSelf(stream, m_storage, false, !isNpdrm) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Decompression failed.",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			if (m_storage->getPath(stream->m_path, path, PROGRAM_PATH_SIZE) != 0 ||
			    stream->enterTemporary(path, range.offset + range.size) != 0) {
				m_log->put(CHECK_LOG_ERROR, "%s: Temp directory access error.",
					   stream->m_state.m_name, 0, 0);
				break;
			}

			CSelfInfo info(stream);
			isTemporary = true;
			if (!info.m_isValid) {
				m_log->put(CHECK_LOG_ERROR, "%s: Invalid SELF format.",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			if (info.m_isCompressed) {
				m_log->put(CHECK_LOG_ERROR, "%s: Compressed Segment found.",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			isFake = info.m_isFake;
			range.headerOffset = info.m_elfOffset;
			range.offset = info.m_headerSize;
			range.size = info.m_elfSize;
			range.versionOffset = info.m_versionOffset;
			range.versionSize = info.m_versionSize;
		}
		range.isHeaderOnly = !isFake;

		{
			CProgram program(stream, m_context->m_info->titleId, range);

			if (!program.m_isValid) {
				m_log->put(CHECK_LOG_ERROR, "%s: Invalid ELF format.",
					   stream->m_state.m_name, 0, 0);
				break;
			}
			kind = program.getKind();
			detail = program.getDetail();
		}
		checkProgram(stream, type, &detail, &kind, isFake, true, hasMonoFlag);
		if (stream->m_state.m_kind == CStream::KIND_PLAIN) {
			int level = CHECK_LOG_WARNING;

			if (PS3_VERSION(m_context->m_info->programSdkVersion) > 0x150000 ||
			    kind.m_isPpu)
				level = CHECK_LOG_ERROR;
			m_log->put(level, "%s: Invalid SELF (unencrypted).",
				   stream->m_state.m_name, 0, 0);
		}
		if (hasDigest && m_context->m_program.m_isValid) {
			char text[SELF_DIGEST_SIZE * 3 + 4];
			int digestSize = selfVersion == 2 ? 20 : 32;

			for (int i = 0; i < digestSize; i++)
				sce_paf_snprintf(&text[i * 3], 4, " %02x", digest[i]);
			m_log->put(CHECK_LOG_INFO, "%s: SELF Digest =%.96s.",
				   stream->m_state.m_name, text, 0);
		}

		int num = 0;
		if (IsPs3Self(type) && isFake)
			checkEmbedded(stream, &detail.m_spuVersions, kind.m_isSpu,
				      range.offset + ELF_HEADER_SIZE, stream->m_state.m_size,
				      &num);
		if (IsPs3Self(type)) {
			bool wasOpen = stream->isOpen();

			if (!wasOpen && stream->open() != 0) {
				m_log->put(CHECK_LOG_ERROR,
					   "%s: Open error in searching Embedded SPU.",
					   stream->m_state.m_name, 0, 0);
			} else {
				for (uint32_t i = 0; i < detail.m_spuVersions.size(); i++) {
					if (detail.m_spuVersions[i].m_isFound)
						continue;
					if (detail.m_spuVersions[i].isRawBinary())
						m_log->put(CHECK_LOG_INFO,
							   "%s: Embedded SPU Raw Binary found.",
							   stream->m_state.m_name, 0, 0);
					else
						m_log->put(CHECK_LOG_INFO,
							   "%s: Orphan Embedded SPU found (seems "
							   "stripped).",
							   stream->m_state.m_name, 0, 0);

					ProgramKind spuKind;
					ProgramDetail spuDetail;
					uint64_t length;
					if (LoadProgram(stream, &spuKind, &spuDetail,
							m_context->m_info->titleId,
							GetWholeRange(0, 0),
							&detail.m_spuVersions[i].m_header,
							&length) != 0) {
						m_log->put(CHECK_LOG_ERROR,
							   "%s: Invalid .scespuversion format.",
							   stream->m_state.m_name, 0, 0);
						continue;
					}

					char name[EMBEDDED_NAME_SIZE];
					sce_paf_snprintf(name, sizeof(name), "(embedded#%02d)",
							 num++);
					stream->setSuffix(name);
					checkProgram(stream, FILE_PS3_EMBEDDED, &spuDetail,
						     &spuKind, false, false, false);
					stream->clearSuffix();
				}
			}
			if (!wasOpen)
				stream->close();
		}
	} while (false);
	delete[] path;
	if (isTemporary)
		stream->leaveTemporary();
}
