#include "pub_content_checker.h"
#include "pub_self.h"
#include "pub_theme_xml.h"
#include "pub_file_checker.h"
#include "pub_sha1.h"
#include "pub_trophy_archive.h"
#include "pub_trophy_conf.h"

#define PATH_LENGTH_APP		199
#define PATH_LENGTH_ADDITIONAL	182
#define PATH_DEPTH_APP		8
#define PATH_DEPTH_ADDITIONAL	7
#define NAME_LENGTH_MAX		63
#define FILE_SIZE_MAX		0xffffffffLL

#define MANUAL_LANGUAGE_NUM	20
#define MANUAL_PAGE_MAX		1000
/* four characters for each of the manuals */
#define MANUAL_PAGES_LENGTH	84

#define KEYSTONE_SIZE		96

/* the names a content's own files may start with or have */
static const char *s_contentNames[] = {
	"sce_sys", "sce_module", "sce_pfs", "eboot.bin", "eboot2.bin", NULL,
};

static const char *s_forbiddenPrefixes[] = {
	"sce_", "eboot", NULL,
};

/* what a theme's file is, by theme.xml */
struct ThemeFile {
	ThemeFile() : m_name(NULL), m_type(-1)
	{
	}

	const char *m_name;
	int m_type;
};

#define THEME_FILE_NUM		47

uint32_t CContentChecker::checkContent(CDirectory *root, int flags)
{
	int kind = flags & PUB_CONTENT_MASK;
	bool isApp = kind == PUB_CONTENT_APP;
	bool isPatch = kind == PUB_CONTENT_PATCH;
	bool isAdditional = kind == PUB_CONTENT_ADDITIONAL;
	bool isLiveArea = kind == PUB_CONTENT_LIVEAREA;
	bool isTheme = kind == PUB_CONTENT_THEME;
	int mode = flags & PUB_MODE_MASK;
	bool isSource = mode == PUB_MODE_SOURCE;
	bool isPackage = mode == PUB_MODE_PACKAGE;
	bool isVerify = mode == PUB_MODE_VERIFY;
	bool isSubmission = mode == PUB_MODE_SUBMISSION;
	CThemeXml theme;
	ThemeFile themeFiles[THEME_FILE_NUM];
	uint32_t ret = 0;
	uint32_t code;
	int actualType;

	CDirectory *directory = static_cast<CDirectory *>(root->find("sce_sys", false));
	code = CheckDirectoryRequired(m_log,
				      isPatch || isLiveArea || isApp || isTheme || isAdditional,
				      directory, "sce_sys");
	if (code == 0 && directory != NULL)
		code = checkSceSys(directory, flags);
	delete directory;
	KeepWorst(ret, code);

	directory = static_cast<CDirectory *>(root->find("sce_module", false));
	code = CheckDirectoryRequired(m_log, isApp, directory, "sce_module");
	if (code == 0) {
		code = CheckDirectoryOptional(m_log, isPatch, directory, "sce_module");
		if (code == 0) {
			code = CheckMustNotExist(m_log, isTheme || isAdditional || isLiveArea,
						 directory, "sce_module");
			if (code == 0 && directory != NULL)
				code = checkSceModule(directory, flags);
		}
	}
	delete directory;
	KeepWorst(ret, code);

	directory = static_cast<CDirectory *>(root->find("sce_pfs", false));
	code = CheckDirectoryRequired(m_log,
				      (isPackage || isVerify) &&
					      (isPatch || isApp || isTheme || isAdditional),
				      directory, "sce_pfs");
	if (code == 0) {
		code = CheckMustNotExist(m_log,
					 ((isSource || isSubmission) &&
					  (isPatch || isApp || isTheme || isAdditional)) ||
						 isLiveArea,
					 directory, "sce_pfs");
		if (code == 0 && directory != NULL)
			code = checkScePfs(directory, flags);
	}
	delete directory;
	KeepWorst(ret, code);

	CFsEntry *file = root->find("eboot.bin", false);
	code = CheckFileRequired(m_log, isApp, file, "eboot.bin");
	if (code == 0) {
		code = CheckFileOptional(m_log, isPatch, file, "eboot.bin");
		if (code == 0) {
			code = CheckMustNotExist(m_log, isAdditional || isLiveArea || isTheme, file,
						 "eboot.bin");
			if (code == 0 && file != NULL) {
				int type = FILE_PROGRAM_EBOOT;

				if (PubStrcmp(m_context->m_info->category, "gdc") == 0 ||
				    PubStrcmp(m_context->m_info->category, "gpc") == 0)
					type = FILE_PROGRAM_EBOOT_NON_GAME;
				code = checkFile(file, flags, type, &actualType);
				if (!IsFailed(code)) {
					KeepWorst(ret, code);
					code = checkProgramVersions(file);
				}
			}
		}
	}
	delete file;
	KeepWorst(ret, code);

	bool hasBgApp = false;
	if (getText("ptinfo_has_bg") != NULL && PubStrcmp(getText("ptinfo_has_bg"), "1") == 0)
		hasBgApp = true;
	file = root->find("eboot2.bin", false);
	code = CheckFileRequired(m_log, isApp && hasBgApp, file, "eboot2.bin");
	if (code == 0) {
		code = CheckFileOptional(m_log, isPatch && hasBgApp, file, "eboot2.bin");
		if (code == 0) {
			code = CheckMustNotExist(
				m_log, isAdditional || isLiveArea || isTheme || !hasBgApp, file,
				"eboot2.bin");
			if (code == 0 && file != NULL) {
				code = checkFile(file, flags, FILE_PROGRAM_EBOOT_BG, &actualType);
				if (!IsFailed(code)) {
					KeepWorst(ret, code);
					code = checkProgramVersions(file);
				}
			}
		}
	}
	delete file;
	KeepWorst(ret, code);

	if (isTheme) {
		file = root->find("theme.xml", false);
		code = CheckFileRequired(m_log, isTheme, file, "theme.xml");
		if (code == 0 && file != NULL) {
			code = checkFile(file, flags, FILE_THEME_XML, &actualType);
			KeepWorst(ret, code);
			if (theme.load(static_cast<CFile *>(file)) == 0) {
				CThemeInfo *info = theme.m_info;
				ThemeFile *next = themeFiles;

				if (info->m_preview != NULL) {
					next->m_name = info->m_preview;
					next->m_type = FILE_THEME_PREVIEW;
					next++;
				}
				for (int i = 0; i < THEME_BACKGROUND_NUM; i++) {
					if (info->m_backgrounds[i] != NULL) {
						next->m_name = info->m_backgrounds[i];
						next->m_type = FILE_THEME_BACKGROUND;
						next++;
					}
				}
				for (int i = 0; i < THEME_BACKGROUND_NUM; i++) {
					if (info->m_thumbnails[i] != NULL) {
						next->m_name = info->m_thumbnails[i];
						next->m_type = FILE_THEME_THUMBNAIL;
						next++;
					}
				}
				if (info->m_basePage != NULL) {
					next->m_name = info->m_basePage;
					next->m_type = FILE_THEME_PAGE;
					next++;
				}
				if (info->m_currentPage != NULL) {
					next->m_name = info->m_currentPage;
					next->m_type = FILE_THEME_PAGE;
					next++;
				}
				if (info->m_sound != NULL) {
					next->m_name = info->m_sound;
					next->m_type = FILE_THEME_SOUND;
					next++;
				}
				for (int i = 0; i < THEME_ICON_NUM; i++) {
					if (info->m_icons[i] != NULL) {
						next->m_name = info->m_icons[i];
						next->m_type = FILE_THEME_ICON;
						next++;
					}
				}
				if (info->m_noticeIcon != NULL) {
					next->m_name = info->m_noticeIcon;
					next->m_type = FILE_THEME_NOTICE;
					next++;
				}
				if (info->m_newNoticeIcon != NULL) {
					next->m_name = info->m_newNoticeIcon;
					next->m_type = FILE_THEME_NOTICE;
					next++;
				}
				if (info->m_package != NULL) {
					next->m_name = info->m_package;
					next->m_type = FILE_THEME_PACKAGE;
					next++;
				}
				if (info->m_homePreview != NULL) {
					next->m_name = info->m_homePreview;
					next->m_type = FILE_THEME_HOME_PREVIEW;
					next++;
				}
				if (info->m_startPreview != NULL) {
					next->m_name = info->m_startPreview;
					next->m_type = FILE_THEME_START_PREVIEW;
					next++;
				}
			}
		}
		delete file;
		KeepWorst(ret, code);

		for (int i = 0; themeFiles[i].m_name != NULL; i++) {
			const char *name = themeFiles[i].m_name;

			file = root->find(name, false);
			code = CheckFileRequired(m_log, isTheme, file, name);
			if (code == 0 && file != NULL) {
				int length = PubStrlen(name);

				if (!IsValidName(name)) {
					code = m_log->put(PUB_ERROR_FILE_NAME, name, 0, 0);
					KeepWorst(ret, code);
				} else {
					if (length > NAME_LENGTH_MAX)
						KeepWorst(ret, m_log->put(PUB_ERROR_NAME_TOO_LONG,
									  name, 0, 0));
					code = checkFile(file, flags, themeFiles[i].m_type,
							 &actualType);
				}
			}
			delete file;
			KeepWorst(ret, code);
		}
	}

	for (CFsEntry *entry = root->getFirst(); entry != NULL; entry = root->getNext()) {
		bool isKnown = false;

		for (int i = 0; s_contentNames[i] != NULL; i++) {
			if (PubStrcmp(entry->getName(), s_contentNames[i]) == 0) {
				isKnown = true;
				break;
			}
		}
		if (isKnown) {
		} else if (isLiveArea) {
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		} else if (isTheme) {
			if (PubStrncmp(entry->getName(), "theme.xml", 32) != 0) {
				bool isUsed = false;

				for (int i = 0; themeFiles[i].m_name != NULL; i++) {
					if (PubStrncmp(entry->getName(), themeFiles[i].m_name,
						       64) == 0) {
						isUsed = true;
						break;
					}
				}
				if (!isUsed)
					KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST,
								  entry->getName(), 0, 0));
			}
		} else {
			bool isForbidden = false;

			for (int i = 0; s_forbiddenPrefixes[i] != NULL; i++) {
				if (PubStrncmp(entry->getName(), s_forbiddenPrefixes[i],
					       PubStrlen(s_forbiddenPrefixes[i])) == 0) {
					isForbidden = true;
					break;
				}
			}
			if (isForbidden) {
				KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST,
							  entry->getName(), 0, 0));
			} else {
				int depth = 0;
				int lengthMax = 0;

				if (isApp || isPatch) {
					depth = PATH_DEPTH_APP;
					lengthMax = PATH_LENGTH_APP;
				}
				if (isAdditional) {
					depth = PATH_DEPTH_ADDITIONAL;
					lengthMax = PATH_LENGTH_ADDITIONAL;
				}

				int length = PubStrlen(entry->getName());
				if (!IsValidName(entry->getName())) {
					KeepWorst(ret,
						  m_log->put(entry->isFile() ?
								     PUB_ERROR_FILE_NAME :
								     PUB_ERROR_DIRECTORY_NAME,
							     entry->getName(), 0, 0));
				} else if (length > lengthMax) {
					KeepWorst(ret, m_log->put(PUB_ERROR_PATH_TOO_LONG,
								  entry->getName(), 0, 0));
				} else {
					if (length > NAME_LENGTH_MAX)
						KeepWorst(ret, m_log->put(PUB_ERROR_NAME_TOO_LONG,
									  entry->getName(), 0,
									  0));
					if (entry->isFile()) {
						if (static_cast<CFile *>(entry)->getSize() >
						    FILE_SIZE_MAX)
							KeepWorst(ret,
								  m_log->put(
									  PUB_ERROR_FILE_TOO_LARGE,
									  entry->getName(), 0,
									  0));
						code = checkFile(entry, flags, FILE_UNKNOWN,
								 &actualType);
						KeepWorst(ret, code);
						if (actualType == FILE_PROGRAM && !IsFailed(code))
							KeepWorst(ret, checkProgramVersions(entry));
					} else if (depth - 1 > 0) {
						KeepWorst(ret,
							  checkDirectory(
								  static_cast<CDirectory *>(entry),
								  flags, depth - 1,
								  lengthMax - length - 1));
					} else {
						KeepWorst(ret, m_log->put(PUB_ERROR_TOO_DEEP,
									  entry->getName(), 0,
									  0));
					}
				}
			}
		}
		delete entry;
	}
	return ret;
}

uint32_t CContentChecker::checkFile(CFsEntry *file, int flags, int type, int *actualType)
{
	CFileChecker checker(m_log, m_options, m_storage, m_context, m_abort, m_fileLog);

	return checker.check(static_cast<CFile *>(file), flags, type, actualType);
}

uint32_t CContentChecker::compareFile(CFile *parent, CFile *child, int flags, int mode)
{
	char text[128];
	uint32_t ret = 0;

	PubSnprintf(text, sizeof(text), "Comparing %s and %s.", parent->getName(),
		    child->getName());
	m_log->put(PUB_MSG_CHECK, text, 0, 0);

	CStream *parentStream = PubOpenStream(parent, false);
	CStream *childStream = PubOpenStream(child, false);
	if (parentStream != NULL && childStream != NULL) {
		m_fileLog->clear();
		CFileCheck::CompareParam(m_fileLog, m_abort, m_context, m_storage, parentStream,
					 childStream, mode);
		for (int i = 0; i < (int)m_fileLog->m_items.size(); i++) {
			uint32_t code = GetFileLogCode(m_fileLog->m_items[i].m_level);

			m_log->put(code, m_fileLog->m_items[i].m_text, 0, 0);
			KeepWorst(ret, code);
		}
	} else {
		ret = m_log->put(PUB_ERROR_LOGIC, "compareFile()", 0, 0);
	}
	delete childStream;
	delete parentStream;
	return ret;
}

/* the module that a stub library is of */
struct StubProperty {
	const char *stub;
	const char *property;
};

static const StubProperty s_stubProperties[] = {
	{ "libc_stub", "libc_suprx_sdk_ver" },
	{ "libc_stub_weak", "libc_suprx_sdk_ver" },
	{ "libc_stub_01", "libc_suprx_sdk_ver" },
	{ "libc_stub_01_weak", "libc_suprx_sdk_ver" },
	{ "libm_stub", "libc_suprx_sdk_ver" },
	{ "libm_stub_weak", "libc_suprx_sdk_ver" },
	{ "libstdc++_stub", "libc_suprx_sdk_ver" },
	{ "libstdc++_stub_weak", "libc_suprx_sdk_ver" },
	{ "libSceFios2_stub", "libfios2_suprx_sdk_ver" },
	{ "libSceFios2_stub_weak", "libfios2_suprx_sdk_ver" },
	{ "libSceUlt_stub", "libult_suprx_sdk_ver" },
	{ "libSceUlt_stub_weak", "libult_suprx_sdk_ver" },
	{ "libSceSmart_stub", "libsmart_suprx_sdk_ver" },
	{ "libSceSmart_stub_weak", "libsmart_suprx_sdk_ver" },
	{ "libSceFace_stub", "libface_suprx_sdk_ver" },
	{ "libSceFace_stub_weak", "libface_suprx_sdk_ver" },
	{ NULL, NULL },
};

/* the libraries that need nptitle.dat; a star stands for any end */
static const char *s_titleDataStubs[] = {
	"libSceNpWebApi_stub", "libSceNpWebApi_stub_weak", "libSceNpWebApiCommonDialog_stub*",
	NULL,
};

/* "xx.yyy.zzz" */
static inline const char *FormatFullVersion(char *text, uint32_t version)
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
	return text;
}

uint32_t CContentChecker::checkProgramVersions(CFsEntry *file)
{
	paf::vector<ProgramStub> stubs;
	uint32_t sdkVersion;
	uint32_t systemVersion;
	uint32_t ret = 0;

	CStream *stream = PubOpenStream(static_cast<CFile *>(file), true);
	if (stream != NULL &&
	    GetProgramStubs(stream, m_storage, &sdkVersion, &systemVersion, &stubs) == 0) {
		for (uint32_t i = 0; i < stubs.size(); i++) {
			const char *property = NULL;
			int64_t moduleVersion;

			for (int j = 0; s_stubProperties[j].stub != NULL; j++) {
				if (PubStrcmp(stubs[i].m_name, s_stubProperties[j].stub) == 0) {
					property = s_stubProperties[j].property;
					break;
				}
			}
			if (getNumber(property, &moduleVersion) == 0) {
				char text[96];
				char stubText[16];
				char moduleText[16];

				if (stubs[i].m_version <= (int)moduleVersion) {
					PubSnprintf(text, sizeof(text),
						    "%s version (%s) <= suprx version (%s).",
						    stubs[i].m_name,
						    FormatFullVersion(stubText, stubs[i].m_version),
						    FormatFullVersion(moduleText, moduleVersion));
					m_log->put(PUB_MSG_PARAM, text, 0, 0);
				} else {
					PubSnprintf(text, sizeof(text),
						    "%s version (%s) > suprx version (%s).",
						    stubs[i].m_name,
						    FormatFullVersion(stubText, stubs[i].m_version),
						    FormatFullVersion(moduleText, moduleVersion));
					KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
				}
			}
			for (int j = 0; s_titleDataStubs[j] != NULL; j++) {
				int length = PubStrlen(s_titleDataStubs[j]);

				if (PubStrcmp(stubs[i].m_name, s_titleDataStubs[j]) == 0 ||
				    (length > 0 && s_titleDataStubs[j][length - 1] == '*' &&
				     PubStrncmp(stubs[i].m_name, s_titleDataStubs[j],
						length - 1) == 0))
					setText("use_lib_nptitledat", "true");
			}
		}

		/* "version:path|" for each program */
		int size = PubStrlen(stream->m_path) + 11;
		char *item = new char[size];
		if (item != NULL) {
			PubSnprintf(item, size, "%08x:%s|", sdkVersion, stream->m_path);
			appendText("tmp_self_ver_list", item);
			delete[] item;
		} else {
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM,
						  "checkSelfFileConsistency(): no buffer", 0, 0));
		}
	}
	delete stream;
	return ret;
}

/* the modules of the SDK that a program brings */
struct SceModule {
	const char *library;
	const char *name;
	bool isOptional;
	const char *property;
};

static const SceModule s_sceModules[] = {
	{ "libc", "libc.suprx", false, "libc_suprx_sdk_ver" },
	{ "libfios2", "libfios2.suprx", false, "libfios2_suprx_sdk_ver" },
	{ "libult", "libult.suprx", false, "libult_suprx_sdk_ver" },
	{ "libsmart", "libsmart.suprx", true, "libsmart_suprx_sdk_ver" },
	{ "libface", "libface.suprx", true, "libface_suprx_sdk_ver" },
	{ NULL, NULL, false, NULL },
};

uint32_t CContentChecker::checkSceModule(CDirectory *directory, int flags)
{
	uint32_t ret = 0;

	m_log->put(PUB_MSG_CHECK, "Checking sce_module directory.", 0, 0);
	for (int i = 0; s_sceModules[i].library != NULL; i++) {
		const char *name = s_sceModules[i].name;
		CFsEntry *file = directory->find(name, false);
		uint32_t code;

		if (s_sceModules[i].isOptional)
			code = CheckFileOptional(m_log, true, file, name);
		else
			code = CheckFileRequired(m_log, true, file, name);
		if (code == 0) {
			code = CheckMustNotExist(m_log, false, file, name);
			if (code == 0 && file != NULL) {
				int actualType;

				code = checkFile(file, flags, FILE_PROGRAM_SCE_MODULE, &actualType);
				if (!IsFailed(code)) {
					CStream *stream =
						PubOpenStream(static_cast<CFile *>(file), true);
					paf::vector<ProgramStub> stubs;
					uint32_t sdkVersion;
					uint32_t systemVersion;

					if (stream != NULL &&
					    GetProgramStubs(stream, m_storage, &sdkVersion,
							    &systemVersion, &stubs) == 0) {
						for (uint32_t j = 0; j < stubs.size(); j++) {
							if (PubStrcmp(stubs[j].m_name,
								      s_sceModules[i].library) == 0)
								setNumber(s_sceModules[i].property,
									  (uint32_t)stubs[j]
										  .m_version);
						}
					}
					delete stream;
				}
			}
		}
		delete file;
		KeepWorst(ret, code);
	}

	int64_t libcVersion;
	int64_t fiosVersion;
	if (getNumber("libc_suprx_sdk_ver", &libcVersion) == 0 &&
	    getNumber("libfios2_suprx_sdk_ver", &fiosVersion) == 0) {
		char text[80];
		char libcText[16];
		char fiosText[16];

		if ((int)libcVersion <= (int)fiosVersion) {
			PubSnprintf(text, sizeof(text),
				    "libc version (%s) <= libfios2 version (%s).",
				    FormatFullVersion(libcText, libcVersion),
				    FormatFullVersion(fiosText, fiosVersion));
			m_log->put(PUB_MSG_PARAM, text, 0, 0);
		} else {
			PubSnprintf(text, sizeof(text),
				    "libc version (%s) > libfios2 version (%s).",
				    FormatFullVersion(libcText, libcVersion),
				    FormatFullVersion(fiosText, fiosVersion));
			KeepWorst(ret, m_log->put(PUB_ERROR_PARAM, text, 0, 0));
		}
	}

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		bool isKnown = false;

		for (int i = 0; s_sceModules[i].library != NULL; i++) {
			if (PubStrcmp(entry->getName(), s_sceModules[i].name) == 0) {
				isKnown = true;
				break;
			}
		}
		if (!isKnown)
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		delete entry;
	}
	return ret;
}

/* whether a directory's entry is one of the names */
static inline bool IsListed(CFsEntry *entry, const char **names)
{
	for (; *names != NULL; names++) {
		if (PubStrcmp(entry->getName(), *names) == 0)
			return true;
	}
	return false;
}

static const char *s_scePfsNames[] = {
	"unicv.db", "files.db", "pflist", NULL,
};

uint32_t CContentChecker::checkScePfs(CDirectory *directory, int flags)
{
	uint32_t ret = 0;

	m_log->put(PUB_MSG_CHECK, "Checking sce_pfs directory.", 0, 0);

	CFsEntry *file = directory->find("unicv.db", false);
	uint32_t code = CheckFileRequired(m_log, true, file, "unicv.db");
	delete file;
	KeepWorst(ret, code);

	file = directory->find("files.db", false);
	code = CheckFileRequired(m_log, true, file, "files.db");
	delete file;
	KeepWorst(ret, code);

	file = directory->find("pflist", false);
	code = CheckFileOptional(m_log, true, file, "pflist");
	delete file;
	KeepWorst(ret, code);

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsListed(entry, s_scePfsNames))
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		delete entry;
	}
	return ret;
}

static const char *s_sceSysNames[] = {
	"param.sfo", "param2.sfo", "icon0.png", "pic0.png", "nptitle.dat",
	"livearea", "retail", "manual", "changeinfo", "trophy",
	"about", "keystone", "clearsign", "package", "package.bin",
	NULL,
};

/* the languages of incoming_dialog */
static const char *s_languageSuffixes[] = {
	"", "_JP", "_EN", "_FR", "_ES", "_DE", "_IT",
	"_NL", "_PT", "_RU", "_KO", "_ZH_T", "_ZH_S", "_FI",
	"_SV", "_DA", "_NO", "_PL", "_PT_BR", "_EN_GB", NULL,
};

uint32_t CContentChecker::checkSceSys(CDirectory *directory, int flags)
{
	m_log->put(PUB_MSG_CHECK, "Checking sce_sys directory.", 0, 0);

	int kind = flags & PUB_CONTENT_MASK;
	bool isApp = kind == PUB_CONTENT_APP;
	bool isPatch = kind == PUB_CONTENT_PATCH;
	bool isAdditional = kind == PUB_CONTENT_ADDITIONAL;
	bool isLiveArea = kind == PUB_CONTENT_LIVEAREA;
	bool isTheme = kind == PUB_CONTENT_THEME;
	int mode = flags & PUB_MODE_MASK;
	bool isSource = mode == PUB_MODE_SOURCE;
	bool isPackage = mode == PUB_MODE_PACKAGE;
	bool isVerify = mode == PUB_MODE_VERIFY;
	bool isSubmission = mode == PUB_MODE_SUBMISSION;
	uint32_t attribute = 0;
	uint32_t ret = 0;
	int actualType;

	CFile *param = static_cast<CFile *>(directory->find("param.sfo", false));
	uint32_t code = CheckFileRequired(m_log, isApp || isPatch || isAdditional || isTheme, param,
					  "param.sfo");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isLiveArea, param, "param.sfo");
		if (code == 0 && param != NULL) {
			int type;

			if (isApp)
				type = FILE_PARAM_ANY_APP;
			if (isPatch) {
				type = FILE_PARAM_ANY_PATCH;
				if (PubStrcmp(m_context->m_info->category, "gd") == 0)
					type = FILE_PARAM_PATCH;
				if (PubStrcmp(m_context->m_info->category, "gdc") == 0)
					type = FILE_PARAM_NON_GAME_PATCH;
			}
			if (isAdditional)
				type = FILE_PARAM_ADDITIONAL_CONTENT;
			if (isTheme)
				type = FILE_PARAM_THEME;
			code = checkFile(param, flags, type, &actualType);

			CParamLoader loader(param, true);
			if (loader.m_param != NULL) {
				CParamSfo sfo(loader.m_param, true);
				uint32_t number;

				if (sfo.m_valid)
					attribute = sfo.m_attribute;
				if (isApp) {
					if (sfo.find("GC_RO_SIZE") >= 0) {
						sfo.readNumber(sfo.find("GC_RO_SIZE"), &number);
						setNumber("gd_gc_ro_size", number);
					}
					if (sfo.find("GC_RW_SIZE") >= 0) {
						sfo.readNumber(sfo.find("GC_RW_SIZE"), &number);
						setNumber("gd_gc_rw_size", number);
					}
					if (sfo.find("SAVEDATA_MAX_SIZE") >= 0) {
						sfo.readNumber(sfo.find("SAVEDATA_MAX_SIZE"),
							       &number);
						setNumber("gd_sd_max_size", number);
					}
				}
				if (isApp || isPatch) {
					CheckInfo *info = m_context->m_info;

					if (sfo.find("PSP2_SYSTEM_VER") >= 0) {
						sfo.readNumber(sfo.find("PSP2_SYSTEM_VER"),
							       &number);
						info->paramSystemVersion = number;
					}
					if (sfo.find("TITLE_ID") >= 0 && info->titleId[0] == 0)
						sfo.read(sfo.find("TITLE_ID"), info->titleId,
							 sizeof(info->titleId), 0);
					if (sfo.find("CATEGORY") >= 0 && info->category[0] == 0)
						sfo.read(sfo.find("CATEGORY"), info->category,
							 sizeof(info->category), 0);
					if (getText("ptinfo_has_bg") == NULL) {
						char value[32];

						if (sfo.find("PUBTOOLINFO") >= 0 &&
						    sfo.getToolInfo("has_bg", value) == 0)
							setText("ptinfo_has_bg", value);
						else
							setText("ptinfo_has_bg", "0");
					}
				}
				if (isTheme && sfo.find("PSP2_SYSTEM_VER") >= 0) {
					sfo.readNumber(sfo.find("PSP2_SYSTEM_VER"), &number);
					m_context->m_info->paramSystemVersion = number;
				}
			}
			if (isPatch && m_appParam != NULL && !IsFailed(code)) {
				KeepWorst(ret, code);
				code = compareFile(m_appParam, param, flags, COMPARE_PATCH);
			}
		}
	}
	if (isApp && m_appParam == NULL && !IsFailed(code))
		m_appParam = param;
	else
		delete param;
	KeepWorst(ret, code);

	bool hasBgApp = false;
	if (getText("ptinfo_has_bg") != NULL && PubStrcmp(getText("ptinfo_has_bg"), "1") == 0)
		hasBgApp = true;
	CFile *bgParam = static_cast<CFile *>(directory->find("param2.sfo", false));
	code = CheckFileRequired(m_log, (isApp || isPatch) && hasBgApp, bgParam, "param2.sfo");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isAdditional || isTheme || isLiveArea || !hasBgApp,
					 bgParam, "param2.sfo");
		if (code == 0 && bgParam != NULL) {
			int type;

			if (isApp)
				type = FILE_PARAM_BG_APP;
			if (isPatch)
				type = FILE_PARAM_BG_PATCH;
			code = checkFile(bgParam, flags, type, &actualType);
			if (!IsFailed(code)) {
				CFile *appParam =
					static_cast<CFile *>(directory->find("param.sfo", false));

				if (appParam != NULL) {
					if (appParam->isFile()) {
						KeepWorst(ret, code);
						code = compareFile(appParam, bgParam, flags,
								   COMPARE_BG_APP);
					}
					delete appParam;
				}
			}
		}
	}
	delete bgParam;
	KeepWorst(ret, code);

	CFsEntry *file = directory->find("icon0.png", false);
	code = CheckFileRequired(m_log, isApp, file, "icon0.png");
	if (code == 0) {
		code = CheckFileOptional(m_log, isPatch, file, "icon0.png");
		if (code == 0) {
			code = CheckMustNotExist(m_log, isAdditional || isTheme || isLiveArea, file,
						 "icon0.png");
			if (code == 0 && file != NULL)
				code = checkFile(file, flags, FILE_IMAGE_ICON, &actualType);
		}
	}
	delete file;
	KeepWorst(ret, code);

	file = directory->find("pic0.png", false);
	code = CheckFileRequired(m_log, isApp, file, "pic0.png");
	if (code == 0) {
		code = CheckFileOptional(m_log, isPatch, file, "pic0.png");
		if (code == 0) {
			code = CheckMustNotExist(m_log, isAdditional || isTheme || isLiveArea, file,
						 "pic0.png");
			if (code == 0 && file != NULL)
				code = checkFile(file, flags, FILE_IMAGE_SPLASH, &actualType);
		}
	}
	delete file;
	KeepWorst(ret, code);

	file = directory->find("nptitle.dat", false);
	code = CheckFileOptional(m_log, isApp || isPatch, file, "nptitle.dat");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isAdditional || isTheme || isLiveArea, file,
					 "nptitle.dat");
		if (code == 0 && file != NULL)
			code = checkFile(file, flags, FILE_TITLE_DATA, &actualType);
	}
	delete file;
	KeepWorst(ret, code);

	CDirectory *child = static_cast<CDirectory *>(directory->find("livearea", false));
	code = CheckDirectoryRequired(m_log, isApp || isLiveArea, child, "livearea");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isAdditional || isTheme || isPatch, child,
					 "livearea");
		if (code == 0 && child != NULL)
			code = checkLiveArea(child, flags);
	}
	delete child;
	KeepWorst(ret, code);

	bool isUpgradable = (attribute & 0x400) != 0;
	child = static_cast<CDirectory *>(directory->find("retail", false));
	code = CheckDirectoryRequired(m_log, isApp && isUpgradable, child, "retail");
	if (code == 0) {
		code = CheckDirectoryOptional(m_log, isLiveArea, child, "retail");
		if (code == 0) {
			code = CheckMustNotExist(m_log,
						 isAdditional || isTheme || isPatch ||
							 (isApp && !isUpgradable),
						 child, "retail");
			if (code == 0 && child != NULL)
				code = checkRetail(child, flags);
		}
	}
	delete child;
	KeepWorst(ret, code);

	child = static_cast<CDirectory *>(directory->find("manual", false));
	code = CheckDirectoryOptional(m_log, isApp || isPatch, child, "manual");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isAdditional || isTheme || isLiveArea, child,
					 "manual");
		if (code == 0 && child != NULL)
			code = checkManual(child, flags, false);
	}
	delete child;
	KeepWorst(ret, code);

	child = static_cast<CDirectory *>(directory->find("changeinfo", false));
	code = CheckDirectoryRequired(m_log, isPatch, child, "changeinfo");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isApp || isAdditional || isTheme || isLiveArea,
					 child, "changeinfo");
		if (code == 0 && child != NULL)
			code = checkChangeInfo(child, flags);
	}
	delete child;
	KeepWorst(ret, code);

	child = static_cast<CDirectory *>(directory->find("trophy", false));
	code = CheckDirectoryOptional(m_log, isApp || isPatch, child, "trophy");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isAdditional || isTheme || isLiveArea, child,
					 "trophy");
		if (code == 0 && child != NULL)
			code = checkTrophy(child, flags);
	}
	delete child;
	KeepWorst(ret, code);

	child = static_cast<CDirectory *>(directory->find("about", false));
	code = CheckDirectoryRequired(m_log, isApp || isPatch, child, "about");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isAdditional || isTheme || isLiveArea, child,
					 "about");
		if (code == 0 && child != NULL)
			code = checkAbout(child, flags);
	}
	delete child;
	KeepWorst(ret, code);

	CFile *keystone = static_cast<CFile *>(directory->find("keystone", false));
	code = CheckFileRequired(m_log, isApp || isPatch || isAdditional, keystone, "keystone");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isTheme || isLiveArea, keystone, "keystone");
		if (code == 0 && keystone != NULL) {
			code = checkFile(keystone, flags, FILE_KEYSTONE, &actualType);
			if (!IsFailed(code)) {
				uint8_t data[KEYSTONE_SIZE];

				/* all of the contents must have the same */
				if (keystone->open(true, true) == 0 &&
				    keystone->read(data, sizeof(data)) == sizeof(data) &&
				    keystone->close() == 0) {
					CSha1 sha1;
					uint8_t digest[SHA1_DIGEST_SIZE];
					char text[41];

					sha1.update(data, sizeof(data));
					sha1.final(digest);
					PubSnprintf(text, sizeof(text), "%08x%08x%08x%08x%08x",
						    PubGetBigU32(&digest[0]),
						    PubGetBigU32(&digest[4]),
						    PubGetBigU32(&digest[8]),
						    PubGetBigU32(&digest[12]),
						    PubGetBigU32(&digest[16]));
					if (getText("keystone_csum") == NULL)
						setText("keystone_csum", text);
					else if (PubStrcmp(getText("keystone_csum"), text) != 0)
						code = m_log->put(PUB_ERROR_PARAM,
								  "Keystone file mismatch.", 0, 0);
				}
				if (keystone->isOpen())
					keystone->close();
			}
		}
	}
	delete keystone;
	KeepWorst(ret, code);

	file = directory->find("clearsign", false);
	code = CheckFileRequired(m_log, isApp || isPatch || isAdditional || isTheme, file,
				 "clearsign");
	if (code == 0) {
		code = CheckMustNotExist(m_log, isLiveArea, file, "clearsign");
		if (code == 0 && file != NULL)
			code = checkFile(file, flags, FILE_CLEARSIGN, &actualType);
	}
	delete file;
	KeepWorst(ret, code);

	bool hasPackage = false;
	child = static_cast<CDirectory *>(directory->find("package", false));
	code = CheckDirectoryRequired(m_log, isVerify && (isLiveArea || isTheme || isApp || isPatch),
				      child, "package");
	if (code == 0) {
		code = CheckDirectoryOptional(m_log, isVerify && isAdditional, child, "package");
		if (code == 0) {
			code = CheckMustNotExist(m_log,
						 (isSubmission || isSource || isPackage) &&
							 (isApp || isLiveArea || isPatch ||
							  isAdditional || isTheme),
						 child, "package");
			if (code == 0 && child != NULL) {
				hasPackage = true;
				code = checkPackage(child, flags);
			}
		}
	}
	delete child;
	KeepWorst(ret, code);

	/* additional contents may have a file in the directory's place */
	file = directory->find("package.bin", false);
	code = CheckFileRequired(m_log, isVerify && isAdditional && !hasPackage, file,
				 "package.bin");
	if (code == 0) {
		code = CheckMustNotExist(m_log, !isVerify || !isAdditional || hasPackage, file,
					 "package.bin");
		if (code == 0 && file != NULL)
			code = checkFile(file, flags, FILE_PACKAGE, &actualType);
	}
	delete file;
	KeepWorst(ret, code);

	for (int i = 0; s_languageSuffixes[i] != NULL; i++) {
		char name[32];

		PubSnprintf(name, sizeof(name), "%s%s%s", "incoming_dialog", s_languageSuffixes[i],
			    ".xml");
		file = directory->find(name, false);
		code = CheckFileOptional(m_log, isApp || isPatch, file, name);
		if (code == 0) {
			code = CheckMustNotExist(m_log, isAdditional || isLiveArea || isTheme, file,
						 name);
			if (code == 0 && file != NULL)
				code = m_log->put(PUB_WARNING_FILE_NOT_CHECKED, file->getName(), 0,
						  0);
		}
		delete file;
		KeepWorst(ret, code);
	}

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsListed(entry, s_sceSysNames)) {
			bool isDialog = false;

			for (int i = 0; s_languageSuffixes[i] != NULL; i++) {
				char name[32];

				PubSnprintf(name, sizeof(name), "%s%s%s", "incoming_dialog",
					    s_languageSuffixes[i], ".xml");
				if (PubStrcmp(entry->getName(), name) == 0) {
					isDialog = true;
					break;
				}
			}
			if (!isDialog)
				KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST,
							  entry->getName(), 0, 0));
		}
		delete entry;
	}
	return ret;
}

/* a manual's page "nnn.png" or the directory of a language "nn" */
static bool ParseManualName(const char *name, int *number, bool *isPage)
{
	if (name == NULL)
		return false;
	switch (PubStrlen(name)) {
	case 2:
		if (name[0] >= '0' && name[0] <= '9' && name[1] >= '0' && name[1] <= '9') {
			*isPage = false;
			*number = PubStrtoul(name, NULL, 10);
			return true;
		}
		break;
	case 7:
		if (name[0] >= '0' && name[0] <= '9' && name[1] >= '0' && name[1] <= '9' &&
		    name[2] >= '0' && name[2] <= '9' && PubStrcmp(&name[3], ".png") == 0) {
			*isPage = true;
			*number = PubStrtoul(name, NULL, 10);
			return true;
		}
		break;
	}
	return false;
}

uint32_t CContentChecker::checkManual(CDirectory *directory, int flags, bool isLocalized)
{
	bool isApp = (flags & PUB_CONTENT_MASK) == PUB_CONTENT_APP;
	bool isPatch = (flags & PUB_CONTENT_MASK) == PUB_CONTENT_PATCH;
	int language = -1;
	bool hasLanguage[MANUAL_LANGUAGE_NUM];
	uint32_t ret = 0;
	uint32_t code;

	if (isLocalized) {
		char text[48];

		PubSnprintf(text, sizeof(text), "Checking %s/%s directory.", "manual",
			    directory->getName());
		m_log->put(PUB_MSG_CHECK, text, 0, 0);
		language = PubStrtoul(directory->getName(), NULL, 10);
	} else {
		m_log->put(PUB_MSG_CHECK, "Checking manual directory.", 0, 0);
	}
	for (int i = 0; i < MANUAL_LANGUAGE_NUM; i++)
		hasLanguage[i] = false;

	/* a patch's pages may be fewer than the application's */
	int appPageNum = 0;
	if (isPatch && language >= -1 && language < MANUAL_LANGUAGE_NUM)
		appPageNum = PubStrtoul(&getText("gd_man_last_page")[(language + 1) * 4], NULL, 10);

	int lastPage = 0;
	for (int i = 1; i < MANUAL_PAGE_MAX; i++) {
		char name[16];
		int actualType;

		PubSnprintf(name, sizeof(name), "%03d.png", i);
		CFsEntry *file = directory->find(name, false);
		code = CheckFileRequired(m_log, i == 1 && appPageNum == 0, file, name);
		if (code == 0) {
			code = CheckFileOptional(m_log, i > 1 || appPageNum != 0, file, name);
			if (code == 0 && file != NULL) {
				code = checkFile(file, flags, FILE_IMAGE_MANUAL, &actualType);
				lastPage = i;
			}
		}
		delete file;
		KeepWorst(ret, code);
		if (lastPage != i && i > appPageNum)
			break;
	}
	if (isApp && language >= -1 && language < MANUAL_LANGUAGE_NUM &&
	    lastPage >= 0 && lastPage < MANUAL_PAGE_MAX) {
		if (PubStrlen(getText("gd_man_last_page")) == MANUAL_PAGES_LENGTH) {
			char pages[MANUAL_PAGES_LENGTH + 1];

			PubStrncpy(pages, getText("gd_man_last_page"), sizeof(pages));
			PubSnprintf(&pages[(language + 1) * 4], 4, "%03d", lastPage);
			pages[(language + 1) * 4 + 3] = ' ';
			setText("gd_man_last_page", pages);
		}
	}

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		int number;
		bool isPage;

		if (!ParseManualName(entry->getName(), &number, &isPage)) {
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		} else if (isPage && number > 0 && lastPage >= number) {
		} else if (!isPage && number >= 0 && number < MANUAL_LANGUAGE_NUM && !isLocalized) {
			code = CheckDirectoryOptional(m_log, true, entry, entry->getName());
			if (code == 0)
				hasLanguage[number] = true;
			KeepWorst(ret, code);
		} else {
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		}
		delete entry;
	}
	for (int i = 0; i < MANUAL_LANGUAGE_NUM; i++) {
		if (hasLanguage[i]) {
			char name[16];

			PubSnprintf(name, sizeof(name), "%02d", i);
			CDirectory *child = static_cast<CDirectory *>(directory->find(name, false));
			code = CheckDirectoryRequired(m_log, true, child, name);
			if (code == 0 && child != NULL)
				code = checkManual(child, flags, true);
			delete child;
			KeepWorst(ret, code);
		}
	}
	return ret;
}

static const char *s_changeInfoNames[] = {
	"changeinfo.xml", NULL,
};

/* "changeinfo_nn.xml" */
static inline bool IsLocalizedChangeInfo(const char *name)
{
	if (name == NULL)
		return false;

	int prefixLength = PubStrlen("changeinfo_");
	if (PubStrlen(name) != prefixLength + PubStrlen(".xml") + 2)
		return false;
	if (PubStrncmp(name, "changeinfo_", prefixLength) != 0)
		return false;
	if (name[prefixLength] < '0' || name[prefixLength] > '9' || name[prefixLength + 1] < '0' ||
	    name[prefixLength + 1] > '9')
		return false;
	if (PubStrcmp(&name[prefixLength + 2], ".xml") != 0)
		return false;
	int language = PubStrtoul(&name[prefixLength], NULL, 10);
	return language >= 0 && language < CHECK_LANGUAGE_NUM;
}

uint32_t CContentChecker::checkChangeInfo(CDirectory *directory, int flags)
{
	uint32_t ret = 0;
	int actualType;

	m_log->put(PUB_MSG_CHECK, "Checking changeinfo directory.", 0, 0);

	CFsEntry *file = directory->find("changeinfo.xml", false);
	uint32_t code = CheckFileRequired(m_log, true, file, "changeinfo.xml");
	if (code == 0) {
		code = CheckMustNotExist(m_log, false, file, "changeinfo.xml");
		if (code == 0 && file != NULL)
			code = checkFile(file, flags, FILE_CHANGE_INFO, &actualType);
	}
	delete file;
	KeepWorst(ret, code);

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsListed(entry, s_changeInfoNames)) {
			int entryType;

			if (entry->isFile() && IsLocalizedChangeInfo(entry->getName()))
				code = checkFile(entry, flags, FILE_CHANGE_INFO, &entryType);
			else
				code = m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0, 0);
			KeepWorst(ret, code);
		}
		delete entry;
	}
	return ret;
}

static const char *s_aboutNames[] = {
	"right.suprx", NULL,
};

uint32_t CContentChecker::checkAbout(CDirectory *directory, int flags)
{
	uint32_t ret = 0;
	int actualType;

	m_log->put(PUB_MSG_CHECK, "Checking about directory.", 0, 0);

	CFsEntry *file = directory->find("right.suprx", false);
	uint32_t code = CheckFileRequired(m_log, true, file, "right.suprx");
	if (code == 0) {
		code = CheckMustNotExist(m_log, false, file, "right.suprx");
		if (code == 0 && file != NULL)
			code = checkFile(file, flags, FILE_PROGRAM_RIGHT, &actualType);
	}
	delete file;
	KeepWorst(ret, code);

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsListed(entry, s_aboutNames))
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		delete entry;
	}
	return ret;
}

static const char *s_packageNames[] = {
	"head.bin", "body.bin", "tail.bin", "stat.bin", "inst.bin",
	"temp.bin", "work.bin", "comp.bin", NULL,
};

/* a file that the package's installer may have left */
static inline uint32_t CheckPackageFile(CLog *log, CDirectory *directory, const char *name)
{
	CFsEntry *file = directory->find(name, false);
	uint32_t code = CheckFileOptional(log, true, file, name);

	if (code == 0)
		code = CheckMustNotExist(log, false, file, name);
	delete file;
	return code;
}

uint32_t CContentChecker::checkPackage(CDirectory *directory, int flags)
{
	uint32_t ret = 0;
	int actualType;

	m_log->put(PUB_MSG_CHECK, "Checking package directory.", 0, 0);

	CFsEntry *file = directory->find("head.bin", false);
	uint32_t code = CheckFileRequired(m_log, true, file, "head.bin");
	if (code == 0) {
		code = CheckMustNotExist(m_log, false, file, "head.bin");
		if (code == 0 && file != NULL)
			code = checkFile(file, flags, FILE_PACKAGE_HEAD, &actualType);
	}
	delete file;
	KeepWorst(ret, code);
	KeepWorst(ret, CheckPackageFile(m_log, directory, "body.bin"));
	KeepWorst(ret, CheckPackageFile(m_log, directory, "tail.bin"));
	KeepWorst(ret, CheckPackageFile(m_log, directory, "stat.bin"));
	KeepWorst(ret, CheckPackageFile(m_log, directory, "inst.bin"));
	KeepWorst(ret, CheckPackageFile(m_log, directory, "temp.bin"));
	KeepWorst(ret, CheckPackageFile(m_log, directory, "work.bin"));
	KeepWorst(ret, CheckPackageFile(m_log, directory, "comp.bin"));

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsListed(entry, s_packageNames))
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		delete entry;
	}
	return ret;
}

static const char *s_trophyNames[] = {
	"TROPHY.TRP", NULL,
};

uint32_t CContentChecker::checkTrophySet(CDirectory *directory, int flags)
{
	uint32_t ret = 0;
	uint32_t code = 0;
	bool isMisnamed = false;

	m_log->put(PUB_MSG_CHECK, "Checking (NP Comm ID) directory.", 0, 0);
	if (!IsNpCommunicationId(directory->getName())) {
		isMisnamed = true;
		code = m_log->put(PUB_ERROR_TROPHY_DIRECTORY, directory->getName(), 0, 0);
	}
	KeepWorst(ret, code);

	CFile *file = static_cast<CFile *>(directory->find("TROPHY.TRP", false));
	code = CheckFileRequired(m_log, true, file, "TROPHY.TRP");
	if (code == 0) {
		code = CheckMustNotExist(m_log, false, file, "TROPHY.TRP");
		if (code == 0 && file != NULL) {
			int actualType;

			code = checkFile(file, flags, FILE_TROPHY_ARCHIVE, &actualType);
			KeepWorst(ret, code);
			if (!isMisnamed) {
				CStream *stream = PubOpenStream(file, true);

				if (stream != NULL) {
					CTrophyArchive archive(stream);

					/* the directory is named after the set in the archive */
					if (archive.m_valid && archive.m_entryNum > 0 &&
					    stream->enterSection("dum",
								 archive.m_entries[0].m_offset,
								 archive.m_entries[0].m_size) ==
						    0) {
						if (stream->open() == 0) {
							CTrophyConf conf;

							if (conf.load(stream,
								      archive.m_version >= 3 &&
									      (archive.m_flags[0] !=
										       0 ||
									       archive.m_flags[1] !=
										       0)) == 0 &&
							    PubStrcmp(conf.m_npCommunicationId,
								      directory->getName()) !=
								    0) {
								code = m_log->put(
									PUB_ERROR_TROPHY_DIRECTORY,
									directory->getName(), 0,
									0);
								KeepWorst(ret, code);
							}
							stream->close();
						}
						stream->leaveSection();
					}
				}
				delete stream;
			}
		}
	}
	delete file;
	KeepWorst(ret, code);

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		if (!IsListed(entry, s_trophyNames))
			KeepWorst(ret, m_log->put(PUB_ERROR_MUST_NOT_EXIST, entry->getName(), 0,
						  0));
		delete entry;
	}
	return ret;
}

uint32_t CContentChecker::checkTrophy(CDirectory *directory, int flags)
{
	uint32_t ret = 0;
	int num = 0;

	m_log->put(PUB_MSG_CHECK, "Checking trophy directory.", 0, 0);
	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		uint32_t code = CheckDirectoryRequired(m_log, true, entry, NULL);

		if (code == 0) {
			if (num > 0)
				KeepWorst(ret, m_log->put(PUB_WARNING_TWO_TROPHIES,
							  entry->getName(), 0, 0));
			code = checkTrophySet(static_cast<CDirectory *>(entry), flags);
			num++;
		}
		KeepWorst(ret, code);
		delete entry;
	}
	if (num == 0)
		KeepWorst(ret, m_log->put(PUB_ERROR_NO_TROPHY, 0, 0));
	return ret;
}

uint32_t CContentChecker::checkDirectory(CDirectory *directory, int flags, int depth,
					 int nameLengthMax)
{
	uint32_t ret = 0;

	for (CFsEntry *entry = directory->getFirst(); entry != NULL; entry = directory->getNext()) {
		int length = PubStrlen(entry->getName());

		if (!IsValidName(entry->getName())) {
			KeepWorst(ret, m_log->put(entry->isFile() ? PUB_ERROR_FILE_NAME :
								    PUB_ERROR_DIRECTORY_NAME,
						  entry->getName(), 0, 0));
		} else if (length > nameLengthMax) {
			KeepWorst(ret, m_log->put(PUB_ERROR_PATH_TOO_LONG, entry->getName(), 0, 0));
		} else {
			if (length > NAME_LENGTH_MAX)
				KeepWorst(ret, m_log->put(PUB_ERROR_NAME_TOO_LONG,
							  entry->getName(), 0, 0));
			if (entry->isFile()) {
				int actualType;

				if (static_cast<CFile *>(entry)->getSize() > FILE_SIZE_MAX)
					KeepWorst(ret, m_log->put(PUB_ERROR_FILE_TOO_LARGE,
								  entry->getName(), 0, 0));
				uint32_t code = checkFile(entry, flags, FILE_UNKNOWN, &actualType);
				KeepWorst(ret, code);
				if (actualType == FILE_PROGRAM && !IsFailed(code))
					KeepWorst(ret, checkProgramVersions(entry));
			} else if (depth - 1 > 0) {
				KeepWorst(ret, checkDirectory(static_cast<CDirectory *>(entry),
							      flags, depth - 1,
							      nameLengthMax - length - 1));
			} else {
				KeepWorst(ret, m_log->put(PUB_ERROR_TOO_DEEP, entry->getName(), 0,
							  0));
			}
		}
		delete entry;
	}
	return ret;
}
