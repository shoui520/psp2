#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_stat.h>
#include <livespace_db/lsdb_keys.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include "checker.h"
#include "pub_content_checker.h"
#include "pub_param.h"

using namespace paf;

#define CHECKER_TEXT_SIZE	0x10000
/* a text stops growing when less than this is left */
#define CHECKER_TEXT_MARGIN	0x400
#define CHECKER_LOG_DIRECTORY	"ux0:data/check"
#define CHECKER_THEME_PREFIX	"theme:"
#define CHECKER_LOG_MODE	0x186

/* a content to check */
struct CheckTarget {
	CheckTarget() : next(NULL), fs(NULL), directory(NULL)
	{
	}

	CheckTarget *next;
	CFileSystem *fs;
	CFsEntry *directory;
};

Checker::Checker(CheckerApp *app)
	: m_app(app), m_info(new LsdbAppInfo), m_text(NULL), m_log(NULL)
{
	m_text = new char[CHECKER_TEXT_SIZE];
	if (m_text != NULL)
		sce_paf_memset(m_text, 0, CHECKER_TEXT_SIZE);
	m_log = new CFileLog;
}

Checker::~Checker()
{
	delete m_log;
	delete[] m_text;
}

int32_t Checker::Check(job::JobItem *job, const string &name, bool theme)
{
	CFileLog *log = m_log;

	{
		string path;
		CheckTarget *targets = NULL;
		{
			CContentChecker checker(log, 0);
			uint32_t ret = 0;
			bool isFile;

			m_logs.clear();
			m_logs.push_back(LOG_SUMMARY);

			path = CHECKER_LOG_DIRECTORY;
			if (CNativeFs::exists(path.c_str(), &isFile)) {
				if (isFile)
					ret = log->put(PUB_ERROR_INITIALIZE,
						       "Log directory not found", 0, 0);
			} else {
				if (CNativeFs::createDir(path.c_str()) != 0)
					ret = log->put(PUB_ERROR_INITIALIZE,
						       "Log directory creation failed", 0, 0);
			}
			if (ret == 0) {
				PubTime time;
				char date[20];

				PubGetLocalTime(&time);
				sce_paf_snprintf(date, sizeof(date), "%04d%02d%02d_%02d%02d%02d",
						 time.year, time.month, time.day, time.hour,
						 time.minute, time.second);
				path.append("/verify_");
				path.append(name);
				path.append("_");
				path.append(date);
				path.append(".log");
				log->setPath(path.c_str());
			}

			if (!theme) {
				string contentName(name);

				if (ret == 0) {
					path = "ux0:app/";
					path.append(name);
					path.append("/sce_sys/param.sfo");
					CFile *file = CNativeFs::openFile(path.c_str(), true);
					{
						CParamLoader loader(file, true);

						if (loader.m_param != NULL) {
							CParamSfo param(loader.m_param, true);

							if (param.find("INSTALL_DIR_ADDCONT") >= 0) {
								char directory[12];

								if (param.read(
									    param.find("INSTALL_DIR_ADDCONT"),
									    directory,
									    sizeof(directory), 0) == 0)
									contentName = directory;
							}
						}
						delete file;
					}

					path = "ux0:app/";
					path.append(name);
					CheckTarget *target = new CheckTarget;
					if (target != NULL &&
					    (target->fs = CNativeFs::create(path.c_str())) != NULL &&
					    (target->directory = target->fs->getRoot()) != NULL) {
						targets = target;
						checker.addContent(target->directory,
								   PUB_CONTENT_APP | PUB_MODE_VERIFY);
						m_logs.push_back(LOG_APP);
					} else {
						ret = log->put(PUB_ERROR_INITIALIZE,
							       "Application is in use or not found",
							       0, 0);
					}

					if (ret == 0) {
						CheckTarget *last = targets;

						path = "ux0:patch/";
						path.append(name);
						target = new CheckTarget;
						if (target != NULL &&
						    (target->fs = CNativeFs::create(path.c_str())) !=
							    NULL &&
						    (target->directory = target->fs->getRoot()) !=
							    NULL) {
							targets->next = target;
							last = target;
							checker.addContent(target->directory,
									   PUB_CONTENT_PATCH |
										   PUB_MODE_VERIFY);
							m_logs.push_back(LOG_PATCH);
						} else if (target != NULL) {
							delete target->directory;
							delete target->fs;
						}

						path = "ux0:addcont/";
						path.append(contentName);
						CFileSystem *fs = CNativeFs::create(path.c_str());
						if (fs != NULL) {
							CFsEntry *root = fs->getRoot();

							if (root != NULL) {
								CFsEntry *entry = fs->getFirst(root);
								bool used = false;

								while (entry != NULL) {
									if (!entry->isFile() &&
									    sce_paf_strncmp(entry->getName(),
											    "sce_", 4) != 0) {
										target = new CheckTarget;
										if (target == NULL)
											break;
										target->fs = NULL;
										target->directory = entry;
										last->next = target;
										last = target;
										checker.addContent(
											target->directory,
											PUB_CONTENT_ADDITIONAL |
												PUB_MODE_VERIFY);
										m_logs.push_back(
											LOG_ADDITIONAL_CONTENT);
										used = true;
									} else {
										delete entry;
									}
									entry = fs->getNext(root);
								}
								if (used) {
									last->fs = fs;
									delete root;
								} else {
									delete root;
									delete fs;
								}
							} else {
								delete fs;
							}
						}
					}
				}
			} else if (ret == 0) {
				path = "ux0:theme/";
				path.append(name);
				CheckTarget *target = new CheckTarget;
				if (target != NULL &&
				    (target->fs = CNativeFs::create(path.c_str())) != NULL &&
				    (target->directory = target->fs->getRoot()) != NULL) {
					targets = target;
					checker.addContent(target->directory,
							   PUB_CONTENT_THEME | PUB_MODE_VERIFY);
					m_logs.push_back(LOG_THEME);
				} else {
					ret = log->put(PUB_ERROR_INITIALIZE,
						       "Theme is in use or not found", 0, 0);
				}
			}

			if (ret == 0)
				checker.run();
		}

		while (targets != NULL) {
			delete targets->directory;
			delete targets->fs;

			CheckTarget *next = targets->next;
			delete targets;
			targets = next;
		}

		/* each log's most severe message */
		uint32_t logNum = 0;
		uint32_t index = 0;
		for (CLog::Node *node = m_log->m_messages; node != NULL; node = node->m_next) {
			uint32_t code = node->m_message->m_code;

			if (code == PUB_MSG_LOG_START)
				index = ++logNum;
			if (index < m_logs.size()) {
				if ((int)PUB_LEVEL(code) > (m_logs[index] & LOG_LEVEL_MASK))
					m_logs[index] = (m_logs[index] & ~LOG_LEVEL_MASK) |
							PUB_LEVEL(code);
			}
			if (code == PUB_MSG_LOG_END)
				index = 0;
		}
		log->flush();
	}

	SceIoStat stat;
	stat.st_mode = CHECKER_LOG_MODE;
	sceIoChstat(CHECKER_LOG_DIRECTORY, &stat, 1);
	return 0;
}

int32_t Checker::Run(job::JobItem *job, int32_t event)
{
	int32_t ret = 0;

	if (m_info.get() == NULL) {
		ret = CHECKER_ERROR_NO_MEMORY;
	} else {
		switch (event) {
		case CHECKER_EVENT_START:
			break;
		case CHECKER_EVENT_DELETE_LOGS:
			break;
		case CHECKER_EVENT_CHECK:
			if (sce_paf_strncmp(m_app->m_argument.c_str(), CHECKER_THEME_PREFIX,
					    sce_paf_strlen(CHECKER_THEME_PREFIX)) == 0)
				ret = Check(job,
					    m_app->m_argument.substr(
						    sce_paf_strlen(CHECKER_THEME_PREFIX),
						    string::npos),
					    true);
			else
				ret = Check(job, m_app->m_argument, false);
			break;
		}
	}
	if (job != NULL && job->IsCanceled())
		return CHECKER_ERROR_CANCELED;
	return ret;
}

int32_t Checker::GetLogNum() const
{
	return m_logs.size();
}

int32_t Checker::GetLogName(int32_t index, wstring &name, uint32_t *color)
{
	wchar_t text[16];

	if (index < 0 || index >= (int32_t)m_logs.size())
		return -1;

	uint16_t log = m_logs[index];
	switch (log & LOG_TYPE_MASK) {
	case LOG_SUMMARY:
		name = L"Overview";
		break;
	case LOG_APP:
		sce_paf_swprintf(text, 16, L"#%03d (app)", index - 1);
		name = text;
		break;
	case LOG_PATCH:
		sce_paf_swprintf(text, 16, L"#%03d (patch)", index - 1);
		name = text;
		break;
	case LOG_ADDITIONAL_CONTENT:
		sce_paf_swprintf(text, 16, L"#%03d (ac)", index - 1);
		name = text;
		break;
	case LOG_THEME:
		sce_paf_swprintf(text, 16, L"#%03d (theme)", index - 1);
		name = text;
		break;
	default:
		name = L"???";
		break;
	}

	switch (log & LOG_LEVEL_MASK) {
	case PUB_LEVEL_DEBUG:
	case PUB_LEVEL_INFO:
		*color = 0xffffffff;
		break;
	case PUB_LEVEL_WARNING:
		*color = 0xff00ffff;
		break;
	default:
		*color = 0xff0000ff;
		break;
	}
	return 0;
}

/* a message as a line of rich text; its length */
int32_t Checker::WriteMessage(CLogMessage *message, char *text, int32_t size)
{
	const char *color = NULL;
	int32_t written = 0;

	switch (PUB_LEVEL(message->m_code)) {
	case PUB_LEVEL_DEBUG:
		color = "gray";
		if (message->m_code == PUB_MSG_SYSTEM_START ||
		    message->m_code == PUB_MSG_TARGET_START ||
		    message->m_code == PUB_MSG_LOGS_START ||
		    message->m_code == PUB_MSG_LOG_START ||
		    message->m_code == PUB_MSG_CAPACITY_START ||
		    message->m_code == PUB_MSG_RESULT_START)
			color = NULL;
		break;
	case PUB_LEVEL_INFO:
		break;
	case PUB_LEVEL_WARNING:
		color = "yellow";
		break;
	default:
		color = "red";
		break;
	}

	if (color != NULL) {
		written = sce_paf_snprintf(text, size, "<font color=\"%s\">", color);
		size -= written;
		text += written;
		if (size <= 0)
			return written;
	}

	int32_t length = message->write(CLogMessage::STYLE_XML, text, size);
	size -= length;
	text += length;
	written += length;
	if (size > 0)
		written += sce_paf_snprintf(text, size, "%s<br/>\n", color != NULL ? "</font>" : "");
	return written;
}

const char *Checker::GetLogText(int32_t index)
{
	if (index < 0 || index >= (int32_t)m_logs.size())
		return "Unexpected call";

	char *text = m_text;
	if (text == NULL)
		return "No memory";

	int32_t left = CHECKER_TEXT_SIZE;
	int32_t logNum = 0;
	int32_t current = 0;
	bool referred = false;

	/* the summary starts with the result */
	if (index == 0) {
		bool result = false;

		for (CLog::Node *node = m_log->m_messages; node != NULL; node = node->m_next) {
			uint32_t code = node->m_message->m_code;

			if (code == PUB_MSG_RESULT_START)
				result = true;
			if (result) {
				int32_t length = WriteMessage(node->m_message, text, left);

				text += length;
				left -= length;
			}
			if (left <= CHECKER_TEXT_MARGIN)
				break;
			if (code == PUB_MSG_RESULT_END)
				break;
		}
		if (left <= CHECKER_TEXT_MARGIN)
			return m_text;
	}

	bool result = false;
	for (CLog::Node *node = m_log->m_messages; node != NULL; node = node->m_next) {
		uint32_t code = node->m_message->m_code;

		if (code == PUB_MSG_CHECK_START || code == PUB_MSG_CHECK_END)
			continue;
		if (code == PUB_MSG_LOG_START)
			current = ++logNum;
		if (code == PUB_MSG_RESULT_START) {
			result = true;
		} else if (!result) {
			if (current == index) {
				int32_t length = WriteMessage(node->m_message, text, left);

				text += length;
				left -= length;
			} else if (index == 0 && !referred) {
				CLogMessage message(PUB_MSG_CHECK, "Refer to individual logs.", 0, 0);
				int32_t length = WriteMessage(&message, text, left);

				referred = true;
				left -= length;
				text += length;
			}
		}
		if (left <= CHECKER_TEXT_MARGIN)
			break;
		if (code == PUB_MSG_RESULT_END)
			result = false;
		if (code == PUB_MSG_LOG_END)
			current = 0;
	}
	return m_text;
}
