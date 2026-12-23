/* The checks of a content's files by their types. */
#ifndef CHECKER_PUB_FILE_CHECK_H
#define CHECKER_PUB_FILE_CHECK_H

#include <stdint.h>
#include "pub_check_context.h"
#include "pub_check_log.h"
#include "pub_log.h"
#include "pub_param.h"
#include "pub_program.h"
#include "pub_stream.h"
#include "pub_temp_storage.h"

/* the file types: the top 16 bits are the group */
enum {
	/* one that is not known, and one that has no check */
	FILE_UNKNOWN = -2,
	FILE_OTHER = 3,
	/* a trophy set's archive by its platform, and what is in it */
	FILE_TROPHY_ARCHIVE_PS3 = 0x10000e,
	FILE_TROPHY_ARCHIVE = 0x10000f,
	FILE_TROPHY_CONF = 0x100010,
	FILE_TROPHY_TEXTS = 0x100011,
	FILE_TROPHY_SET_ICON = 0x100012,
	FILE_TROPHY_ICON = 0x100013,
	FILE_TROPHY_ARCHIVE_PS4 = 0x10001d,
	FILE_TROPHY_CONF_ENCRYPTED = 0x10001e,
	FILE_TROPHY_TEXTS_ENCRYPTED = 0x10001f,
	/* packages of a disc, and one to be installed */
	FILE_PACKAGE_DISC = 0x100014,
	FILE_PACKAGE_DISC_EXTRA = 0x100015,
	FILE_PACKAGE_INSTALL = 0x10001c,

	/* PlayStation 3 programs */
	FILE_PS3_RSX = 0x200002,
	FILE_PS3_EMBEDDED = 0x200003,
	FILE_PS3_MSELF_RSX = 0x200004,
	FILE_PS3_EBOOT = 0x200008,
	FILE_PS3_SELF = 0x200009,
	FILE_PS3_MSELF = 0x20000a,

	/* its protected data */
	FILE_PS3_EDATA = 0x300103,
	FILE_PS3_SDATA = 0x300104,

	/* the system's files of a content */
	FILE_IMAGE_ICON = 0x400001,
	FILE_IMAGE_SPLASH = 0x400002,
	FILE_IMAGE_MANUAL = 0x400003,
	FILE_TITLE_DATA = 0x400004,
	FILE_LIVE_AREA_TEMPLATE = 0x400020,
	FILE_LIVE_AREA_IMAGE = 0x400021,
	FILE_CHANGE_INFO = 0x400022,
	FILE_LIVE_AREA_TEMPLATE_PATCH = 0x400023,
	FILE_THEME_XML = 0x400040,
	FILE_THEME_PREVIEW = 0x400041,
	FILE_THEME_HOME_PREVIEW = 0x400042,
	FILE_THEME_START_PREVIEW = 0x400043,
	FILE_THEME_PACKAGE = 0x400044,
	FILE_THEME_SOUND = 0x400045,
	FILE_THEME_BACKGROUND = 0x400046,
	FILE_THEME_THUMBNAIL = 0x400047,
	FILE_THEME_ICON = 0x400048,
	FILE_THEME_PAGE = 0x400049,
	FILE_THEME_NOTICE = 0x40004a,
	FILE_KEYSTONE = 0x400100,
	FILE_CLEARSIGN = 0x400101,
	FILE_PACKAGE = 0x400102,
	FILE_PACKAGE_HEAD = 0x400103,

	/* programs: eboot.bin, others, those of sce_module and right.suprx */
	FILE_PROGRAM_EBOOT = 0x500001,
	FILE_PROGRAM = 0x500002,
	FILE_PROGRAM_SCE_MODULE = 0x500003,
	FILE_PROGRAM_RIGHT = 0x500004,
	FILE_PROGRAM_EBOOT_NON_GAME = 0x500005,
	FILE_PROGRAM_EBOOT_BG = 0x500006,

	/* param.sfo of a PlayStation 3 content, by category */
	FILE_PARAM_PS3_DISC = 0x1000,
	FILE_PARAM_PS3_HDD = 0x2000,
	FILE_PARAM_PS3_GAME_DATA = 0x3000,
	FILE_PARAM_PS3_GAME_DATA_APP = 0x3001,
	FILE_PARAM_PS3_GAME_DATA_PATCH = 0x3002,
	FILE_PARAM_PS3_GAME_DATA_CONTENT = 0x3003,
	FILE_PARAM_PS3_SAVE_DATA = 0x4000,
	FILE_PARAM_PS3_DP = 0x5000,
	FILE_PARAM_PS3_IP = 0x6000,
	FILE_PARAM_PS3_DM = 0x7000,
	FILE_PARAM_PS3_VR = 0x9000,
	FILE_PARAM_PS3_VI = 0xa000,
	FILE_PARAM_PS3_XR = 0xb000,
	FILE_PARAM_PS3_VIDEO = 0xc000,
	FILE_PARAM_PS3_TR = 0xf000,
	FILE_PARAM_PS3_AR = 0x11000,
	FILE_PARAM_PS3_END = 0x11001,
	FILE_PARAM_PS3_MASK = 0xff000,
	/* in XML */
	FILE_PARAM_XML = 0x20,
	/* a disc's own resolutions and sound formats */
	FILE_PARAM_PS3_DISC_BOOT = 0x10,

	/* param.sfo of a PlayStation Vita content */
	FILE_PARAM = 0x50000,
	FILE_PARAM_ANY = 0x50001,
	FILE_PARAM_ANY_APP = 0x50002,
	FILE_PARAM_ANY_PATCH = 0x50003,
	FILE_PARAM_APP = 0x51000,
	FILE_PARAM_SYSTEM_APP = 0x51001,
	FILE_PARAM_NON_GAME_APP = 0x51002,
	FILE_PARAM_BG_APP = 0x51003,
	FILE_PARAM_PATCH = 0x52000,
	FILE_PARAM_NON_GAME_PATCH = 0x52001,
	FILE_PARAM_BG_PATCH = 0x52002,
	FILE_PARAM_ADDITIONAL_CONTENT = 0x53000,
	FILE_PARAM_THEME = 0x53001,
	FILE_PARAM_SAVE_DATA = 0x54000,
	FILE_PARAM_END = 0x54001
};

/* how two param.sfo are compared */
enum {
	COMPARE_PS3_PARENT = 0,
	COMPARE_PS3_CHILD = 1,
	COMPARE_BG_APP = 0x100,
	COMPARE_PATCH = 0x101
};

/* asks whether the check is to stop */
class CCheckAbort {
public:
	CCheckAbort() : m_isAborted(NULL), m_argument(NULL)
	{
	}
	virtual ~CCheckAbort()
	{
	}

	bool isAborted()
	{
		if (m_isAborted != NULL)
			return m_isAborted(m_argument);
		return false;
	}

	bool (*m_isAborted)(void *argument);
	void *m_argument;
};

class CFileCheck {
public:
	CFileCheck(CCheckLog *log, CCheckAbort *abort, CheckContext *context,
		   CTempStorage *storage)
		: m_log(log), m_abort(abort), m_context(context), m_storage(storage)
	{
	}
	virtual ~CFileCheck()
	{
	}

	/* a file by its type */
	void check(CStream *stream, int type);

	static void Check(CCheckLog *log, CCheckAbort *abort, CheckContext *context,
			  CTempStorage *storage, CStream *stream, int type);
	static void CompareParam(CCheckLog *log, CCheckAbort *abort, CheckContext *context,
				 CTempStorage *storage, CStream *parent, CStream *child, int mode);

private:
	bool isAborted()
	{
		return m_abort->isAborted();
	}

	void comparePs3Param(CStream *parent, CStream *child, int mode);
	void compareParam(CStream *parent, CStream *child, int mode);
	void checkParamEntry(const char *name, CParamSfo &param, const char *key, uint16_t format,
			     int area, const void *value, int size);
	void checkParamText(CStream *stream, CParamSfo &param, const char *key, uint32_t size,
			    int lineMax, bool canBeEmpty);
	int getParamVersion(const char *name, CParamSfo &param, const char *key, bool isShort,
			    uint32_t *version);
	void checkPs3Param(CStream *stream, int type);
	void checkParam(CStream *stream, int type);

	void checkProgram(CStream *stream, int type, ProgramDetail *detail, ProgramKind *kind,
			  bool isFake, bool isSelf, bool hasMonoFlag);
	void checkEmbedded(CStream *stream, paf::vector<SpuVersion> *versions, bool isSpu,
			   int64_t start, uint64_t end, int *num);
	void checkElf(CStream *stream, int type);
	void checkSelf(CStream *stream, int type);
	void checkNpd(CStream *stream, int type);
	void checkImage(CStream *stream, int width, int height, int depth, int otherDepth,
			int sizeMax, bool isIndexed, bool isQuiet);
	void checkManualImage(CStream *stream);
	void checkTitleData(CStream *stream);
	void checkLiveAreaTemplate(CStream *stream, bool isPatch);
	void checkLiveAreaImage(CStream *stream);
	void checkChangeInfo(CStream *stream);
	void checkPackage(CStream *stream, int type);
	void checkSize(CStream *stream, int size, bool isBlank);
	void checkTrophyArchive(CStream *stream, int type);

	CCheckLog *m_log;
	CCheckAbort *m_abort;
	CheckContext *m_context;
	CTempStorage *m_storage;
};

/* the code that a file's log goes to the content's with */
inline uint32_t GetFileLogCode(int level)
{
	switch (level) {
	case CHECK_LOG_INFO:
		return PUB_MSG_PARAM;
	case CHECK_LOG_NOTICE:
		return PUB_INFO_PARAM;
	case CHECK_LOG_WARNING:
		return PUB_WARNING_PARAM;
	default:
		return PUB_ERROR_PARAM;
	}
}

/* "AAAAAA-BBBB00000_00-0123456789ABCDEF" */
inline bool IsUpperOrDigit(char character)
{
	return (character >= '0' && character <= '9') || (character >= 'A' && character <= 'Z');
}

inline bool IsContentId(const char *id)
{
	int i;

	for (i = 0; i < 6; i++) {
		if (!IsUpperOrDigit(id[i]))
			return false;
	}
	if (id[6] != '-')
		return false;
	for (i = 7; i < 11; i++) {
		if (id[i] < 'A' || id[i] > 'Z')
			return false;
	}
	for (i = 11; i < 16; i++) {
		if (id[i] < '0' || id[i] > '9')
			return false;
	}
	if (id[16] != '_')
		return false;
	for (i = 17; i < 19; i++) {
		if (!IsUpperOrDigit(id[i]))
			return false;
	}
	if (id[19] != '-')
		return false;
	for (i = 20; i < 36; i++) {
		if (!IsUpperOrDigit(id[i]))
			return false;
	}
	return id[36] == 0;
}

/* "AAAA00000_00" */
inline bool IsNpCommunicationId(const char *id)
{
	int i;

	for (i = 0; i < 4; i++) {
		if (id[i] < 'A' || id[i] > 'Z')
			return false;
	}
	for (i = 4; i < 9; i++) {
		if (id[i] < '0' || id[i] > '9')
			return false;
	}
	if (id[9] != '_')
		return false;
	for (i = 10; i < 12; i++) {
		if (!IsUpperOrDigit(id[i]))
			return false;
	}
	return id[12] == 0;
}

/* "AAAA00000" */
inline bool IsTitleId(const char *id)
{
	int i;

	for (i = 0; i < 4; i++) {
		if (id[i] < 'A' || id[i] > 'Z')
			return false;
	}
	for (i = 4; i < 9; i++) {
		if (id[i] < '0' || id[i] > '9')
			return false;
	}
	return id[9] == 0;
}

#endif
