#include <std/stdlib.h>
#include <std/string.h>
#include "pub_content_checker.h"
#include "pub_file_checker.h"

#define PROPERTY_TEXT_MAX	0x400000
#define PROPERTY_CAPACITY_MIN	16
#define CONTENT_TEXT_SIZE	128
#define CONTENT_MANUAL_NUM	21

/* a system software version without its patch number */
#define VERSION_MASK		0xfffff000

CContentChecker::CContentChecker(CLog *log, int options)
	: m_log(log), m_options(options), m_storage(NULL), m_context(NULL), m_abort(NULL),
	  m_fileLog(NULL), m_properties(NULL), m_contents(NULL), m_appParam(NULL)
{
	m_storage = new CTempStorage(false);
	m_context = new CheckContext;
	m_abort = new CCheckAbort;
	m_fileLog = new CCheckLog(FILE_LOG_MAX, FILE_LOG_LENGTH, CHECK_LOG_INFO);
}

CContentChecker::Property::~Property()
{
	Property *property = m_next;

	while (property != NULL) {
		Property *next = property->m_next;

		property->m_next = NULL;
		delete m_next;
		m_next = next;
		property = next;
	}
	delete[] m_name;
	m_name = NULL;
	delete[] m_text;
	m_text = NULL;
}

CContentChecker::~CContentChecker()
{
	delete m_appParam;
	m_appParam = NULL;
	delete m_properties;
	m_properties = NULL;
	delete m_fileLog;
	delete m_abort;
	delete m_context;
	delete m_storage;

	Content *content = m_contents;
	while (content != NULL) {
		Content *next = content->m_next;

		delete content;
		content = next;
	}
}

void CContentChecker::setText(const char *name, const char *text)
{
	if (name == NULL || text == NULL)
		return;

	int length = PubStrlen(text);
	if (length + 1 > PROPERTY_TEXT_MAX)
		return;
	for (Property *i = m_properties; i != NULL; i = i->m_next) {
		if (PubStrcmp(name, i->m_name) == 0) {
			if (!i->m_isNumber && length + 1 <= i->m_capacity) {
				PubStrncpy(i->m_text, text, length + 1);
			} else {
				delete[] i->m_text;
				i->m_isNumber = false;
				i->m_text = NULL;
				i->m_capacity = PROPERTY_CAPACITY_MIN;
				while (i->m_capacity <= length)
					i->m_capacity *= 2;
				i->m_text = new char[i->m_capacity];
				PubStrncpy(i->m_text, text, i->m_capacity);
			}
			return;
		}
	}

	Property *property = new Property;
	PubDuplicate(&property->m_name, name);
	property->m_isNumber = false;
	property->m_capacity = PROPERTY_CAPACITY_MIN;
	while (property->m_capacity <= length)
		property->m_capacity *= 2;
	property->m_text = new char[property->m_capacity];
	PubStrncpy(property->m_text, text, property->m_capacity);
	property->m_next = m_properties;
	m_properties = property;
}

void CContentChecker::appendText(const char *name, const char *text)
{
	if (name == NULL || text == NULL)
		return;
	for (Property *i = m_properties; i != NULL; i = i->m_next) {
		if (PubStrcmp(name, i->m_name) == 0) {
			if (i->m_isNumber)
				break;

			int addedLength = PubStrlen(text);
			int length = PubStrlen(i->m_text);
			if (length + addedLength + 1 > PROPERTY_TEXT_MAX)
				return;
			if (length + addedLength + 1 <= i->m_capacity) {
				PubStrncpy(&i->m_text[length], text, addedLength + 1);
			} else {
				char *old = i->m_text;

				while (i->m_capacity <= length + addedLength)
					i->m_capacity *= 2;
				i->m_text = new char[i->m_capacity];
				PubStrncpy(i->m_text, old, length);
				PubStrncpy(&i->m_text[length], text, addedLength + 1);
				delete[] old;
			}
			return;
		}
	}
	setText(name, text);
}

void CContentChecker::setNumber(const char *name, int64_t number)
{
	if (name == NULL)
		return;
	for (Property *i = m_properties; i != NULL; i = i->m_next) {
		if (PubStrcmp(name, i->m_name) == 0) {
			delete[] i->m_text;
			i->m_capacity = 0;
			i->m_text = NULL;
			i->m_isNumber = true;
			i->m_number = number;
			return;
		}
	}

	Property *property = new Property;
	PubDuplicate(&property->m_name, name);
	property->m_number = number;
	property->m_isNumber = true;
	property->m_next = m_properties;
	m_properties = property;
}

const char *CContentChecker::getText(const char *name)
{
	if (name == NULL)
		return NULL;
	for (Property *i = m_properties; i != NULL; i = i->m_next) {
		if (PubStrcmp(name, i->m_name) == 0)
			return i->m_text;
	}
	return NULL;
}

int CContentChecker::getNumber(const char *name, int64_t *number)
{
	if (name == NULL)
		return -1;
	for (Property *i = m_properties; i != NULL; i = i->m_next) {
		if (PubStrcmp(name, i->m_name) == 0) {
			*number = i->m_number;
			return 0;
		}
	}
	return -1;
}

void CContentChecker::removeProperty(const char *name)
{
	if (name == NULL)
		return;
	for (Property *i = m_properties; i != NULL; i = i->m_next) {
		if (PubStrcmp(name, i->m_name) == 0) {
			if (m_properties == i) {
				m_properties = i->m_next;
				i->m_next = NULL;
				delete i;
			} else {
				Property *previous = m_properties;

				while (previous->m_next != i)
					previous = previous->m_next;
				previous->m_next = i->m_next;
				i->m_next = NULL;
				delete i;
			}
			return;
		}
	}
}

/* in the order of their kinds */
void CContentChecker::addContent(CFsEntry *directory, int flags)
{
	Content *content = new Content;

	content->m_next = NULL;
	content->m_directory = static_cast<CDirectory *>(directory);
	content->m_flags = flags;
	if (m_contents == NULL) {
		m_contents = content;
	} else if ((uint32_t)(m_contents->m_flags & PUB_CONTENT_MASK) >
		   (uint32_t)(flags & PUB_CONTENT_MASK)) {
		content->m_next = m_contents;
		m_contents = content;
	} else {
		Content *previous = m_contents;

		while (previous->m_next != NULL) {
			if ((uint32_t)(previous->m_next->m_flags & PUB_CONTENT_MASK) >
			    (uint32_t)(flags & PUB_CONTENT_MASK)) {
				content->m_next = previous->m_next;
				break;
			}
			previous = previous->m_next;
		}
		previous->m_next = content;
	}
}

uint32_t CContentChecker::countContents(int *num, int *appNum, int *patchNum, int *additionalNum)
{
	int liveAreaNum = 0;
	Content *first = m_contents;

	*num = 0;
	*additionalNum = 0;
	*patchNum = 0;
	*appNum = 0;
	if (first == NULL)
		return m_log->put(PUB_ERROR_LOGIC, "invalid params", 0, 0);
	for (Content *i = first; i != NULL; i = i->m_next) {
		bool isFirst = *num == 0;
		bool isLast = i->m_next == NULL;

		switch (i->m_flags & PUB_CONTENT_MASK) {
		case PUB_CONTENT_APP:
			if (!isFirst)
				return m_log->put(PUB_ERROR_NOT_IMPLEMENTED,
						  "checking two or more applications at a time", 0,
						  0);
			(*appNum)++;
			break;
		case PUB_CONTENT_PATCH:
			if (*additionalNum > 0 || liveAreaNum > 0)
				return m_log->put(PUB_ERROR_LOGIC,
						  "checking patch must be prior to ac/la.", 0, 0);
			(*patchNum)++;
			break;
		case PUB_CONTENT_ADDITIONAL:
			if (liveAreaNum > 0)
				return m_log->put(PUB_ERROR_LOGIC,
						  "checking ac must be prior to la.", 0, 0);
			(*additionalNum)++;
			break;
		case PUB_CONTENT_LIVEAREA:
			if (!isFirst || !isLast)
				return m_log->put(PUB_ERROR_NOT_IMPLEMENTED,
						  "checking LiveArea(TM) content with other "
						  "contents at a time",
						  0, 0);
			liveAreaNum++;
			break;
		case PUB_CONTENT_THEME:
			if (!isFirst || !isLast)
				return m_log->put(PUB_ERROR_NOT_IMPLEMENTED,
						  "checking theme content with other contents at "
						  "a time",
						  0, 0);
			break;
		default:
			return m_log->put(PUB_ERROR_NOT_IMPLEMENTED, "unsupported mode", 0, 0);
		}
		switch (i->m_flags & PUB_MODE_MASK) {
		case PUB_MODE_SOURCE:
		case PUB_MODE_PACKAGE:
		case PUB_MODE_VERIFY:
		case PUB_MODE_SUBMISSION:
			break;
		default:
			return m_log->put(PUB_ERROR_NOT_IMPLEMENTED, "unsupported condition", 0,
					  0);
		}
		if (((i->m_flags ^ first->m_flags) & PUB_MODE_MASK) != 0)
			return m_log->put(PUB_ERROR_LOGIC, "not a single condition", 0, 0);
		if (i->m_directory == NULL)
			return m_log->put(PUB_ERROR_INITIALIZE,
					  "application is in use or not found", 0, 0);
		(*num)++;
	}
	return 0;
}

uint32_t CContentChecker::run()
{
	int num;
	int appNum;
	int patchNum;
	int additionalNum;
	char text[256];
	uint32_t ret = 0;
	uint32_t code;

	m_log->put(PUB_MSG_CHECK_START, 0, 0);
	if ((code = countContents(&num, &appNum, &patchNum, &additionalNum)) != 0) {
		ret = code;
	} else if ((code = printSystem()) != 0) {
		ret = code;
	} else if ((code = printTarget()) != 0) {
		ret = code;
	} else {
		m_log->put(PUB_MSG_LOGS_START, 0, 0);
		if (num > 1) {
			PubSnprintf(text, CONTENT_TEXT_SIZE,
				    "Checking %d contents. (%d app, %d patch, %d addcont)", num,
				    appNum, patchNum, additionalNum);
			m_log->put(PUB_MSG_CHECK, text, 0, 0);
		}
		m_context->m_info->highestSdkVersion = 0;
		m_context->m_info->highestSystemVersion = 0;
		setNumber("used_app_size", 0);
		setNumber("used_patch_size", 0);
		setNumber("used_ac_size", 0);
		setNumber("used_inst_size", 0);
		setNumber("used_gc_ro_fs_sys_size", 0);
		setNumber("used_gc_rw_fs_sys_size", 0);
		/* the last page of the manual and of each language's */
		for (int i = 0; i < CONTENT_MANUAL_NUM; i++)
			PubStrncpy(&text[i * 4], appNum > 0 ? "000 " : "999 ", 5);
		setText("gd_man_last_page", text);

		int index = 0;
		for (Content *i = m_contents; i != NULL; i = i->m_next) {
			const char *kind = "unknown";

			switch (i->m_flags & PUB_CONTENT_MASK) {
			case PUB_CONTENT_APP:
				kind = "app";
				break;
			case PUB_CONTENT_PATCH:
				kind = "patch";
				break;
			case PUB_CONTENT_ADDITIONAL:
				kind = "addcont";
				break;
			case PUB_CONTENT_LIVEAREA:
				kind = "larea";
				break;
			case PUB_CONTENT_THEME:
				kind = "theme";
				break;
			}
			m_log->put(PUB_MSG_LOG_START, index, kind);
			if (num > 1) {
				PubSnprintf(text, CONTENT_TEXT_SIZE, "Checking content #%03d (%s).",
					    index, kind);
				m_log->put(PUB_MSG_CHECK, text, 0, 0);
			} else {
				switch (m_contents->m_flags & PUB_CONTENT_MASK) {
				case PUB_CONTENT_APP:
					m_log->put(PUB_MSG_CHECK, "Checking single application.",
						   0, 0);
					break;
				case PUB_CONTENT_PATCH:
					m_log->put(PUB_MSG_CHECK, "Checking single patch.", 0, 0);
					break;
				case PUB_CONTENT_ADDITIONAL:
					m_log->put(PUB_MSG_CHECK,
						   "Checking single additional content.", 0, 0);
					break;
				case PUB_CONTENT_LIVEAREA:
					m_log->put(PUB_MSG_CHECK,
						   "Checking single LiveArea(TM) content.", 0, 0);
					break;
				case PUB_CONTENT_THEME:
					m_log->put(PUB_MSG_CHECK, "Checking single theme content.",
						   0, 0);
					break;
				}
			}

			CheckInfo *info = m_context->m_info;
			info->programSdkVersion = 0;
			info->programSystemVersion = 0;
			info->trophySystemVersion = 0;
			info->paramSystemVersion = 0;
			removeProperty("libc_suprx_sdk_ver");
			removeProperty("libfios2_suprx_sdk_ver");
			removeProperty("libult_suprx_sdk_ver");
			removeProperty("libsmart_suprx_sdk_ver");
			removeProperty("libface_suprx_sdk_ver");
			i->m_directory->setBase();
			removeProperty("tmp_self_ver_list");
			removeProperty("use_lib_nptitledat");

			m_log->put(PUB_MSG_CHECK, "Checking directory tree.", 0, 0);
			KeepWorst(ret, checkContent(i->m_directory, i->m_flags));
			m_log->put(PUB_MSG_CHECK, "Checking capacity.", 0, 0);
			KeepWorst(ret, checkCapacity(i->m_directory, i->m_flags));
			m_log->put(PUB_MSG_CHECK, "Checking consistency.", 0, 0);
			KeepWorst(ret, checkConsistency(i->m_directory, i->m_flags));

			/* the next content is to need no less than this one */
			info = m_context->m_info;
			if (info->highestSdkVersion < info->programSdkVersion)
				info->highestSdkVersion = info->programSdkVersion;
			int version = info->highestSystemVersion;
			if (version < info->highestSdkVersion)
				version = info->highestSdkVersion;
			if (version < info->programSystemVersion)
				version = info->programSystemVersion;
			if (version < info->paramSystemVersion)
				version = info->paramSystemVersion;
			info->highestSystemVersion = version & VERSION_MASK;

			i->m_directory->closeFind();
			m_storage->clear();
			m_log->put(PUB_MSG_LOG_END, 0, 0);
			index++;
		}
		m_log->put(PUB_MSG_LOGS_END, 0, 0);
		KeepWorst(ret, printCapacity());
		if ((code = printResult()) != 0)
			ret = code;
	}
	m_log->put(PUB_MSG_CHECK_END, 0, 0);
	return ret;
}

uint32_t CheckFileRequired(CLog *log, bool isRequired, CFsEntry *entry, const char *name)
{
	if (isRequired) {
		if (entry == NULL)
			return log->put(PUB_ERROR_NO_FILE, name, 0, 0);
		if (!entry->isFile())
			return log->put(PUB_ERROR_NAME_IS_FILE, name, 0, 0);
	}
	return 0;
}

uint32_t CheckDirectoryRequired(CLog *log, bool isRequired, CFsEntry *entry, const char *name)
{
	if (isRequired) {
		if (entry == NULL)
			return log->put(PUB_ERROR_NO_DIRECTORY, name, 0, 0);
		if (entry->isFile())
			return log->put(PUB_ERROR_NAME_IS_DIRECTORY, name, 0, 0);
	}
	return 0;
}

uint32_t CheckFileOptional(CLog *log, bool isAllowed, CFsEntry *entry, const char *name)
{
	if (isAllowed && entry != NULL && !entry->isFile())
		return log->put(PUB_ERROR_NAME_IS_FILE, name, 0, 0);
	return 0;
}

uint32_t CheckDirectoryOptional(CLog *log, bool isAllowed, CFsEntry *entry, const char *name)
{
	if (isAllowed && entry != NULL && entry->isFile())
		return log->put(PUB_ERROR_NAME_IS_DIRECTORY, name, 0, 0);
	return 0;
}

uint32_t CheckMustNotExist(CLog *log, bool isForbidden, CFsEntry *entry, const char *name)
{
	if (isForbidden && entry != NULL)
		return log->put(PUB_ERROR_MUST_NOT_EXIST, name, 0, 0);
	return 0;
}

bool IsValidName(const char *name)
{
	if (name == NULL)
		return false;

	int length = PubStrlen(name);
	if (length <= 0)
		return false;
	for (int i = 0; i < length; i++) {
		if (name[i] < ' ' || name[i] >= 0x7f || name[i] == '*' || name[i] == ':' ||
		    name[i] == ';' || name[i] == '?' || name[i] == '"' || name[i] == '<' ||
		    name[i] == '>' || name[i] == '|' || name[i] == '/' || name[i] == '\\')
			return false;
	}
	return true;
}

uint32_t CContentChecker::printSystem()
{
	m_log->put(PUB_MSG_SYSTEM_START, 0, 0);
	m_log->put(PUB_MSG_CONTENT, "Program : PlayStation(R)Vita System Software", 0, 0);
	m_log->put(PUB_MSG_CONTENT, "Checker Version : 2.31", 0, 0);
	m_log->put(PUB_MSG_SYSTEM_END, 0, 0);
	return 0;
}

uint32_t CContentChecker::printTarget()
{
	int appNum = 0;
	int patchNum = 0;
	int additionalNum = 0;
	int themeNum = 0;
	int num = 0;
	uint32_t ret = 0;
	char text[CONTENT_TEXT_SIZE];

	for (Content *i = m_contents; i != NULL; i = i->m_next) {
		switch (i->m_flags & PUB_CONTENT_MASK) {
		case PUB_CONTENT_APP:
			appNum++;
			break;
		case PUB_CONTENT_PATCH:
			patchNum++;
			break;
		case PUB_CONTENT_ADDITIONAL:
			additionalNum++;
			break;
		case PUB_CONTENT_LIVEAREA:
			break;
		case PUB_CONTENT_THEME:
			themeNum++;
			break;
		}
		num++;
	}
	m_log->put(PUB_MSG_TARGET_START, 0, 0);
	if (num > 1) {
		PubSnprintf(text, sizeof(text),
			    "Checked Contents : %d (%d app, %d patch, %d addcont)", num, appNum,
			    patchNum, additionalNum);
		m_log->put(PUB_MSG_CONTENT, text, 0, 0);
	} else {
		switch (m_contents->m_flags & PUB_CONTENT_MASK) {
		case PUB_CONTENT_APP:
			m_log->put(PUB_MSG_CONTENT, "Checked Contents : 1 (app)", 0, 0);
			break;
		case PUB_CONTENT_PATCH:
			m_log->put(PUB_MSG_CONTENT, "Checked Contents : 1 (patch)", 0, 0);
			break;
		case PUB_CONTENT_ADDITIONAL:
			m_log->put(PUB_MSG_CONTENT, "Checked Contents : 1 (addcont)", 0, 0);
			break;
		case PUB_CONTENT_LIVEAREA:
			m_log->put(PUB_MSG_CONTENT, "Checked Contents : 1 (larea)", 0, 0);
			break;
		case PUB_CONTENT_THEME:
			m_log->put(PUB_MSG_CONTENT, "Checked Contents : 1 (theme)", 0, 0);
			break;
		default:
			m_log->put(PUB_MSG_CONTENT, "Checked Contents : 1 (unknown)", 0, 0);
			break;
		}
	}

	if ((num == 1 && (appNum > 0 || patchNum > 0 || additionalNum > 0 || themeNum > 0)) ||
	    (m_contents->m_flags & PUB_CONTENT_MASK) == PUB_CONTENT_APP) {
		CDirectory *directory =
			static_cast<CDirectory *>(m_contents->m_directory->find("sce_sys", false));

		if (directory != NULL) {
			if (!directory->isFile()) {
				CFile *file = static_cast<CFile *>(
					directory->find("param.sfo", false));

				if (file != NULL) {
					if (file->isFile()) {
						CStream *stream = PubOpenStream(file, true);

						if (stream != NULL) {
							CParamSfo param(stream, true);

							if (param.find("TITLE_ID") >= 0) {
								char id[64];

								param.read(param.find("TITLE_ID"),
									   id, sizeof(id), 0);
								PubSnprintf(text, 64,
									    "Title ID : %s", id);
								m_log->put(PUB_MSG_CONTENT, text,
									   0, 0);
							}
						}
						delete stream;
					}
					delete file;
				}
			}
			delete directory;
		}
	}
	m_log->put(PUB_MSG_TARGET_END, 0, 0);
	return ret;
}

uint32_t CContentChecker::printResult()
{
	int errorNum = 0;
	int warningNum = 0;
	int num = 0;
	bool isInside = false;
	char text[64];

	for (CLog::Node *i = m_log->m_messages; i != NULL; i = i->m_next) {
		uint32_t code = i->m_message->m_code;

		if (code == PUB_MSG_LOGS_START || code == PUB_MSG_CAPACITY_START)
			isInside = true;
		if (isInside) {
			num++;
			if (PUB_LEVEL(code) == PUB_LEVEL_WARNING)
				warningNum++;
			if (PUB_LEVEL(code) == PUB_LEVEL_ERROR ||
			    PUB_LEVEL(code) == PUB_LEVEL_FATAL)
				errorNum++;
		}
		if (code == PUB_MSG_LOGS_END || code == PUB_MSG_CAPACITY_END)
			isInside = false;
	}
	if (num > 0 && !isInside) {
		m_log->put(PUB_MSG_RESULT_START, 0, 0);
		PubSnprintf(text, sizeof(text), "Number of Error(s) : %d", errorNum);
		m_log->put(errorNum > 0 ? PUB_ERROR_CONTENT : PUB_MSG_CONTENT, text, 0, 0);
		PubSnprintf(text, sizeof(text), "Number of Warning(s) : %d", warningNum);
		m_log->put(warningNum > 0 ? PUB_WARNING_CONTENT : PUB_MSG_CONTENT, text, 0, 0);
		if (errorNum > 0)
			m_log->put(PUB_ERROR_CONTENT, "Result : ERROR", 0, 0);
		else if (warningNum > 0)
			m_log->put(PUB_WARNING_CONTENT, "Result : WARNING", 0, 0);
		else
			m_log->put(PUB_INFO_CONTENT, "Result : OK", 0, 0);
		m_log->put(PUB_MSG_RESULT_END, 0, 0);
	}
	return 0;
}
