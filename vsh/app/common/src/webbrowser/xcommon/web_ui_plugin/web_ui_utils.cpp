/*
 * SceWebUIPlugin: URL filename extraction, byte-size formatting, directory
 * helpers, job queue manager, RegMgr helpers, region table, and text-fit.
 */
#include "web_ui_plugin_internal.h"
#include <dir/dir.h>
#include <common/job_call_queue.h>

using namespace paf;
using namespace paf::common;
using namespace paf::job;
using namespace paf::ui;

/* ~WebJobManager frees both of its queue lists in place */
PAF_VECTOR_INLINE_DTOR(paf::job::JobQueue *)
PAF_VECTOR_INLINE_DTOR(paf::common::JobCallQueue *)

/* ========================================================================= */
/* URL / filename extraction                                                 */
/* ========================================================================= */

static int ExtractSubstringBetween(const string &src, string *out, bool fromRight,
				   const string &startDelim, const string &endDelim)
{
	int32_t ret = WEB_UI_ERR_INVALID_ARG;
	int32_t pos;

	if (fromRight) {
		pos = (int32_t)src.rfind(startDelim.c_str(), string::npos, startDelim.length());
	} else {
		pos = (int32_t)src.find(startDelim.c_str(), 0, startDelim.length());
	}

	if (pos >= 0) {
		size_t startPos = (size_t)pos + startDelim.length();
		string tail = src.substr(startPos, src.length() - startPos);
		int32_t endPos = (int32_t)tail.find(endDelim.c_str(), 0, endDelim.length());

		if (endPos >= 0) {
			*out = tail.substr(0, (size_t)endPos);
			ret = 0;
		} else {
			*out = tail;
		}
	}
	return ret;
}

int WebExtractBetween(const string &src, const string &startDelim,
		      const string &endDelim, string *out)
{
	return ExtractSubstringBetween(src, out, true, startDelim, endDelim);
}

static int ExtractUrlFilenameFromPath(const string &url, string *outName)
{
	string startDelim("filename=\"");
	string endDelim("\"&");
	int ret = ExtractSubstringBetween(url, outName, true, startDelim, endDelim);

	if (ret != 0) {
		startDelim = "/";
		endDelim = "?";
		ret = ExtractSubstringBetween(url, outName, true, startDelim, endDelim);
	}
	return ret;
}

int WebExtractUrlFilename(const string &url, string *outName)
{
	int ret = ExtractUrlFilenameFromPath(url, outName);

	if (ret != 0) {
		size_t slashPos = url.rfind('/', string::npos);
		if (slashPos != 0 && slashPos != string::npos) {
			*outName = url.substr(slashPos + 1, string::npos);
			ret = 0;
		}
	}
	return ret;
}

/* ========================================================================= */
/* Byte-size formatting                                                      */
/* ========================================================================= */

static __attribute__((noinline)) int64_t ScaleSizeFromKb(int64_t kb, string *outUnit)
{
	if (kb > 9999) {
		if (kb > 10238976) {
			*outUnit = " GB";
			return (kb + 0xFFFFFLL) / 0x100000LL;
		}
		*outUnit = " MB";
		return (kb + 1023) / 1024;
	}
	*outUnit = " KB";
	return kb;
}

static __attribute__((noinline)) int64_t ScaleSizeFromBytes(int64_t bytes, string *outUnit)
{
	if (bytes > 10238976) {
		*outUnit = " MB";
		return (bytes + 0xFFFFFLL) / 0x100000LL;
	}
	*outUnit = " KB";
	return (bytes + 1023) / 1024;
}

void WebFormatByteSize(string *outText, int64_t bytes)
{
	string unit;
	int64_t value;

	if (bytes / 1024 > 10238976)
		value = ScaleSizeFromKb(bytes / 1024, &unit);
	else
		value = ScaleSizeFromBytes(bytes, &unit);

	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", value);
	*outText = string(buf);
	outText->append(unit.c_str(), unit.length());
}

/* ========================================================================= */
/* Directory helpers                                                         */
/* ========================================================================= */

int WebEnsureDirExists(const char *path)
{
	if (!Dir::IsExist(path))
		return Dir::Create(path);
	return 0;
}

int WebRemoveDirIfExists(const char *path)
{
	if (Dir::IsExist(path))
		return Dir::RemoveRecursive(path);
	return 0;
}

/* ========================================================================= */
/* JobQueue manager                                                          */
/* ========================================================================= */

class WebJobManager {
public:
	WebJobManager() : m_queues(), m_callQueues() {}
	~WebJobManager();

	int Initialize(const WebJobManagerOption &opt);
	void WaitAll();

	vector<JobQueue *> m_queues;
	vector<JobCallQueue *> m_callQueues;
};

static WebJobManager *s_webJobManager = NULL;

int WebJobManager::Initialize(const WebJobManagerOption &opt)
{
	if (opt.queueCount <= 0)
		return WEB_UI_ERR_INVALID_ARG;

	static int32_t s_priorityStep = 4 / opt.queueCount;
	JobQueue::Option queueOpt;
	queueOpt.priority = 0x10000100;

	for (uint32_t i = 0; i < (uint32_t)opt.queueCount; ++i) {
		char queueName[32];
		memset(queueName, 0, sizeof(queueName));

		string fmt = string("SceWebbrowser") + opt.name + string("JobQueue%u");
		sce_paf_snprintf(queueName, sizeof(queueName), fmt.c_str(), i);

		JobQueue *jq = new JobQueue(queueName, &queueOpt);
		JobCallQueue *jcq = new JobCallQueue(string(queueName), jq);

		int32_t nextPrio = queueOpt.priority + s_priorityStep;
		if (nextPrio < 0x10000100)
			nextPrio = 0x10000100;
		if (nextPrio > 0x10000104)
			nextPrio = 0x10000104;
		queueOpt.priority = nextPrio;

		m_queues.push_back(jq);
		m_callQueues.push_back(jcq);
	}
	return 0;
}

void WebJobManager::WaitAll()
{
	for (;;) {
		uint32_t i = 0;
		while (i < m_callQueues.size()) {
			if (m_callQueues[i]->NumItems() != 0)
				break;
			++i;
		}
		if (i >= m_callQueues.size()) {
			uint32_t j = 0;
			while (j < m_queues.size()) {
				if (m_queues[j]->NumItems() != 0)
					break;
				++j;
			}
			if (j >= m_queues.size())
				break;
		}
		thread::Sleep(10);
	}
}

WebJobManager::~WebJobManager()
{
	if (s_webJobManager != NULL)
		s_webJobManager->WaitAll();

	for (uint32_t i = 0; i < m_queues.size(); ++i) {
		if (m_callQueues[i] != NULL)
			delete m_callQueues[i];
		if (m_queues[i] != NULL)
			delete m_queues[i];
	}
}

int WebJobManagerInit(const WebJobManagerOption &opt)
{
	if (s_webJobManager != NULL)
		return WEB_UI_ERR_JOB_INIT;

	s_webJobManager = new WebJobManager();
	if (s_webJobManager != NULL)
		return s_webJobManager->Initialize(opt);
	return WEB_UI_ERR_JOB_INIT;
}

int WebJobManagerTerm()
{
	if (s_webJobManager != NULL) {
		delete s_webJobManager;
		s_webJobManager = NULL;
	}
	return 0;
}

JobQueue *WebJobManagerGetQueue(uint32_t index)
{
	if (s_webJobManager == NULL)
		return NULL;
	if (s_webJobManager->m_queues.size() != 0 && index <= s_webJobManager->m_queues.size())
		return s_webJobManager->m_queues[index];
	return NULL;
}

/* ========================================================================= */
/* RegMgr & Region table                                                     */
/* ========================================================================= */

int WebRegGetDownloadConfirmed(int32_t *outVal)
{
	*outVal = 0;
	return sceRegMgrGetKeyInt("/CONFIG/NP", "download_confirmed", outVal);
}

int WebRegSetDownloadConfirmed(int32_t val)
{
	return sceRegMgrSetKeyInt("/CONFIG/NP", "download_confirmed", val);
}

struct WebRegionEntry {
	int32_t id;
	int32_t regionCodeMin;
	int32_t regionCodeMax;
	string code;
};

static const WebRegionEntry s_webRegions[13] = {
	{ 0,  0, 0, "J1"   },
	{ 1,  0, 0, "UC2"  },
	{ 2,  0, 0, "AU3"  },
	{ 3,  0, 0, "CEK"  },
	{ 4,  0, 0, "CEL"  },
	{ 5,  0, 0, "KR2"  },
	{ 6,  0, 0, "E12"  },
	{ 7,  0, 0, "TW1"  },
	{ 8,  0, 0, "RU3"  },
	{ 9,  0, 0, "MX2"  },
	{ 10, 0, 0, "TOOL" },
	{ 11, 0, 0, "BR2"  },
	{ 12, 0, 0, "CN9"  }
};

int WebGetRegionString(string *outRegion)
{
	int region = 0;
	int ret = sceRegMgrSrvGetRegion(&region);
	if (ret == 0 && region >= 0 && region < 13)
		*outRegion = s_webRegions[region].code;
	return ret;
}

/* ========================================================================= */
/* Auto-fit text font size callback                                          */
/* ========================================================================= */

void WebFitTextWidgetFontSize(int32_t eventType, Handler *self, Event *e, void *userdata)
{
	(void)eventType;
	(void)e;
	(void)userdata;

	Text *text = (Text *)self;
	if (text == NULL)
		return;

	uint32_t lineCount = 0;
	text->GetLineCount(lineCount);

	float fontSize = 0.0f;
	text->GetStyleAttribute(graph::TextStyleAttribute_Point, 0, fontSize);

	if ((fontSize == 24.0f && lineCount <= 2) || fontSize == 18.0f) {
		text->SetMetaAlpha(1.0f, new Timer(100.0f), Widget::ANIM_META_ALPHA, 0, 0.0f,
				   NULL, NULL);
	} else if (fontSize == 24.0f && lineCount > 2) {
		scePafWidgetSetFontSize(text, 18.0f, graph::TextStyleAttribute_Point, 0, 0);
		text->SetLayoutAttribute(graph::TextLayoutAttribute_Ellipsis, true);
	} else if (lineCount > 1) {
		scePafWidgetSetFontSize(text, 24.0f, graph::TextStyleAttribute_Point, 0, 0);
	} else {
		text->SetMetaAlpha(1.0f, new Timer(100.0f), Widget::ANIM_META_ALPHA, 0, 0.0f,
				   NULL, NULL);
	}
}

/* ========================================================================= */
/* Static constructor / destructor array runners                             */
/* ========================================================================= */

extern "C" {
extern void (*__start__Zpreinit_array[])(void);
extern void (*__stop__Zpreinit_array[])(void);
extern void (*__start__Zinit_array[])(void);
extern void (*__stop__Zinit_array[])(void);
}
void *__dso_handle = NULL;

extern "C" void webUiCallInitArray(void)
{
	__dso_handle = &__dso_handle;
	for (void (**ctor)(void) = __start__Zpreinit_array;
	     ctor < __stop__Zpreinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
	for (void (**ctor)(void) = __start__Zinit_array;
	     ctor < __stop__Zinit_array; ++ctor) {
		if (*ctor != NULL)
			(*ctor)();
	}
}

extern "C" void webUiCallFiniArray(void)
{
	__cxa_finalize(&__dso_handle);
}
