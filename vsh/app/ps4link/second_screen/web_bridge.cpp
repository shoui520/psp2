#include "second_screen.h"
#include "web_bridge_init_js.h"
#include "msg_dialog_util.h"
#include <livespace_db/appinfo_sclient_g.h>
#include <std/string.h>
#include <std/stdio.h>
#include <common/string_util.h>
#include <http/http.h>
#include <kernel/sysmodule_ids.h>
#include <rtc/rtc.h>

extern "C" {
typedef struct SceShellUtilLaunchAppParam {
	const char *cmd;
} SceShellUtilLaunchAppParam;

int sceShellUtilRequestLaunchApp(const SceShellUtilLaunchAppParam *param);
int sceSysmoduleLoadModuleInternal(uint32_t id);
int sceSysmoduleUnloadModuleInternal(uint32_t id);
}

using paf::Url;
using paf::string;
using paf::wstring;
using paf::ui::WebView;
using paf::job::JobItem;
using paf::common::SharedPtr;
using paf::common::Utf8ToUtf16;
using paf::common::Utf16ToUtf8;
using paf::thread::RMutex;

/* ---------- OpenUriTask ---------- */

class AppLaunchJob : public WebBridgeJobItem {
public:
	AppLaunchJob(FinishCallback cb, void *userdata, const string &uri)
		: WebBridgeJobItem("SceSecondScreenAppLaunchJob", cb, userdata), m_uri(uri)
	{
	}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;
		SceShellUtilLaunchAppParam param;
		param.cmd = m_uri.c_str();
		return sceShellUtilRequestLaunchApp(&param);
	}

	string m_uri;
};

class OpenUriTask : public WebBridgeTask {
public:
	OpenUriTask(WebBridge *bridge, WebView *view)
		: WebBridgeTask(bridge, view)
	{
	}

	virtual ~OpenUriTask();
	virtual void Cancel(bool abort);
	bool Start(const string &uri);
	static OpenUriTask *Create(WebBridge *bridge, WebView *view, const string &uri);
	static void OnFinished(WebBridgeJobItem *, void *userdata, int);

	SharedPtr<JobItem> m_job;
};

OpenUriTask::~OpenUriTask()
{
}

void OpenUriTask::Cancel(bool abort)
{
	if (m_job.get() != NULL)
		m_job->Cancel();
	WebBridgeTask::Cancel(abort);
}

bool OpenUriTask::Start(const string &uri)
{
	if (m_bridge->CheckAccess() != 0)
		return false;
	m_job = EnqueueWebBridgeJob(new AppLaunchJob(OnFinished, this, uri));
	return m_job.get() != NULL;
}

__attribute__((noinline)) OpenUriTask *OpenUriTask::Create(WebBridge *bridge, WebView *view, const string &uri)
{
	OpenUriTask *task = new OpenUriTask(bridge, view);
	if (task == NULL)
		return NULL;
	if (task->Start(uri))
		return task;
	delete task;
	return NULL;
}

void OpenUriTask::OnFinished(WebBridgeJobItem *, void *userdata, int)
{
	OpenUriTask *task = static_cast<OpenUriTask *>(userdata);
	if (task != NULL)
		delete task;
}

/* ---------- IsValidUriTask ---------- */

class AppSearchJob : public WebBridgeJobItem {
public:
	AppSearchJob(FinishCallback cb, void *userdata, const string &uri)
		: WebBridgeJobItem("SceSecondScreenAppSearchJob", cb, userdata), m_uri(uri)
	{
	}

	virtual int Run()
	{
		if (IsCanceled())
			return 0;

		int ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		if (ret == 0)
			ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
		if (ret != 0)
			return ret;

		string titleId;
		AppInfoSClientG client;
		ret = client.Initialize();
		if (ret == 0)
			ret = client.GetUriTitle(m_uri.c_str(), &titleId, 1);

		if (ret != 0) {
			if (sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL) == 0)
				sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
			return ret;
		}

		ret = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_DBUTIL);
		if (ret == 0)
			ret = sceSysmoduleUnloadModuleInternal(SCE_SYSMODULE_INTERNAL_SQLITE_VSH);
		return ret;
	}

	string m_uri;
};

class IsValidUriTask : public WebBridgeTask {
public:
	IsValidUriTask(WebBridge *bridge, WebView *view)
		: WebBridgeTask(bridge, view)
	{
	}

	virtual ~IsValidUriTask();
	virtual void Cancel(bool abort);
	void HandleFinish(int result);
	bool Start(const string &uri);
	static IsValidUriTask *Create(WebBridge *bridge, WebView *view, const string &uri);
	static void OnFinished(WebBridgeJobItem *, void *userdata, int result);

	SharedPtr<JobItem> m_job;
};

IsValidUriTask::~IsValidUriTask()
{
}

void IsValidUriTask::Cancel(bool abort)
{
	if (m_job.get() != NULL)
		m_job->Cancel();
	WebBridgeTask::Cancel(abort);
}

void IsValidUriTask::HandleFinish(int result)
{
	if (!IsCanceled()) {
		SendBoolJs(m_view, string("scePsApp2ndScreenEx.setResultForIsValidUri"),
			   result == 0);
	}
	m_job.reset();
	Finish(false);
}

bool IsValidUriTask::Start(const string &uri)
{
	int access = m_bridge->CheckAccess();
	if (access == 0 || access == 3) {
		m_job = EnqueueWebBridgeJob(new AppSearchJob(OnFinished, this, uri));
		if (m_job.get() != NULL)
			return true;
	}
	SendBoolJs(m_view, string("scePsApp2ndScreenEx.setResultForIsValidUri"), false);
	return false;
}

__attribute__((noinline)) IsValidUriTask *IsValidUriTask::Create(WebBridge *bridge, WebView *view, const string &uri)
{
	IsValidUriTask *task = new IsValidUriTask(bridge, view);
	if (task == NULL) {
		SendBoolJs(view, string("scePsApp2ndScreenEx.setResultForIsValidUri"), false);
		return NULL;
	}
	if (task->Start(uri))
		return task;
	delete task;
	return NULL;
}

void IsValidUriTask::OnFinished(WebBridgeJobItem *, void *userdata, int result)
{
	static_cast<IsValidUriTask *>(userdata)->HandleFinish(result);
}

/* ---------- InitializeTask ---------- */

static string FormatInt64String(int value)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)value);
	return string(buf);
}

static string BuildInitScript(const string &host, const string &port)
{
	int language = 0;
	unsigned int dateFormat = 0;
	int timeFormat = 0;
	int timeZone = 0;
	int summerTime = 0;

	const char *sysParamSupported =
		GetCompanionSystemParam(&language, &dateFormat, &timeFormat, &timeZone, &summerTime)
			? "true"
			: "false";

	wstring wSysSupported;
	Utf8ToUtf16(string(sysParamSupported), &wSysSupported, 0);

	wstring wWsSupported;
	Utf8ToUtf16(string("true"), &wWsSupported, 0);

	wstring wServerFmt;
	Utf8ToUtf16(
		string("scePsApp2ndScreenEx['serverSystemServiceParamLanguage']    = %1;"
		       "scePsApp2ndScreenEx['serverSystemServiceParamDateFormat']  = %2;"
		       "scePsApp2ndScreenEx['serverSystemServiceParamTimeFormat']  = %3;"
		       "scePsApp2ndScreenEx['serverSystemServiceParamTimeZone']    = %4;"
		       "scePsApp2ndScreenEx['serverSystemServiceParamSummerTime']  = %5;"
		       "scePsApp2ndScreenEx['serverAddress']\t\t\t\t\t\t= '%6';"
		       "scePsApp2ndScreenEx['serverHttpdPort']\t\t\t\t\t\t= '%7';"),
		&wServerFmt, 0);

	wstring wLang, wDate, wTime, wTz, wDst, wHost, wPort;
	Utf8ToUtf16(FormatInt64String(language), &wLang, 0);
	Utf8ToUtf16(FormatInt64String((int)dateFormat), &wDate, 0);
	Utf8ToUtf16(FormatInt64String(timeFormat), &wTime, 0);
	Utf8ToUtf16(FormatInt64String(timeZone), &wTz, 0);
	Utf8ToUtf16(FormatInt64String(summerTime), &wDst, 0);
	Utf8ToUtf16(host, &wHost, 0);
	Utf8ToUtf16(port, &wPort, 0);

	wServerFmt = MsgDialogFormat(wServerFmt.c_str(), wLang.c_str(), wDate.c_str(),
				     wTime.c_str(), wTz.c_str(), wDst.c_str(),
				     wHost.c_str(), wPort.c_str());

	wstring wTemplate;
	Utf8ToUtf16(string(kSecondScreenInitJsTemplate), &wTemplate, 0);
	wTemplate = MsgDialogFormat(wTemplate.c_str(), wSysSupported.c_str(),
				    wWsSupported.c_str(), wServerFmt.c_str());

	string out;
	Utf16ToUtf8(wTemplate, &out);
	return out;
}

static string BuildInitChunkJs(int index, const string &chunk)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)index);
	return string("javascript:") + "scePsApp2ndScreenExImage" + "[" + string(buf) + "]=\"" +
	       chunk + "\";";
}

class InitializeJob : public WebBridgeJobItem {
public:
	InitializeJob(FinishCallback cb, void *userdata, WebView *view,
		      const string &host, const string &port)
		: WebBridgeJobItem("SceSecondScreenInitialize", cb, userdata),
		  m_view(view), m_host(host), m_port(port)
	{
	}

	void SendArrayInit(WebView *view, int count);
	void SendEvalAndClear(WebView *view);
	virtual int Run();

	WebView *m_view;
	string m_host;
	string m_port;
};

void InitializeJob::SendArrayInit(WebView *view, int count)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)count);
	string js = string("javascript:") + "var " + "scePsApp2ndScreenExImage" +
		    "=new Array(" + string(buf) + ");";
	RMutex::main_thread_mutex.Lock();
	view->LoadUrl(Url(js));
	RMutex::main_thread_mutex.Unlock();
}

void InitializeJob::SendEvalAndClear(WebView *view)
{
	string js = string("javascript:") + "eval(" + "scePsApp2ndScreenExImage" +
		    ".join(''));" + "scePsApp2ndScreenExImage" + "=null;";
	RMutex::main_thread_mutex.Lock();
	view->LoadUrl(Url(js));
	RMutex::main_thread_mutex.Unlock();
}

int InitializeJob::Run()
{
	if (IsCanceled())
		return 0;

	string script = BuildInitScript(m_host, m_port);
	string empty("");
	size_t overhead = BuildInitChunkJs(999, empty).size();
	size_t chunkSize = 2048 - overhead;
	int count = (int)((script.size() + chunkSize - 1) / chunkSize);

	SendArrayInit(m_view, count);
	for (int i = 0; i < count; ++i) {
		string part;
		if (script.size() > chunkSize) {
			part = script.substr(0, chunkSize);
			script = script.substr(chunkSize, string::npos);
		} else {
			part = script;
			script = "";
		}
		string js = BuildInitChunkJs(i, part);
		RMutex::main_thread_mutex.Lock();
		m_view->LoadUrl(Url(js));
		RMutex::main_thread_mutex.Unlock();
	}
	SendEvalAndClear(m_view);
	return 0;
}

class InitializeTask : public WebBridgeTask {
public:
	InitializeTask(WebBridge *bridge, WebView *view)
		: WebBridgeTask(bridge, view)
	{
	}

	virtual ~InitializeTask();
	virtual void Cancel(bool abort);
	bool Start(const string &host, const string &port);
	static InitializeTask *Create(WebBridge *bridge, WebView *view,
				      const string &host, const string &port);
	static void OnFinished(WebBridgeJobItem *, void *userdata, int);

	SharedPtr<JobItem> m_job;
};

InitializeTask::~InitializeTask()
{
	m_job.reset();
}

void InitializeTask::Cancel(bool abort)
{
	if (m_job.get() != NULL)
		m_job->Cancel();
	WebBridgeTask::Cancel(abort);
}

bool InitializeTask::Start(const string &host, const string &port)
{
	int access = m_bridge->CheckAccess();
	if (access != 0 && access != 3)
		return false;
	m_job = EnqueueWebBridgeJob(
		new InitializeJob(OnFinished, this, m_view, host, port));
	return m_job.get() != NULL;
}

__attribute__((noinline)) InitializeTask *InitializeTask::Create(WebBridge *bridge, WebView *view,
								 const string &host, const string &port)
{
	InitializeTask *task = new InitializeTask(bridge, view);
	if (task == NULL)
		return NULL;
	if (task->Start(host, port))
		return task;
	delete task;
	return NULL;
}

void InitializeTask::OnFinished(WebBridgeJobItem *, void *userdata, int)
{
	static_cast<InitializeTask *>(userdata)->Finish(true);
}

/* ---------- WebBridge ---------- */

static __attribute__((noinline)) bool StartsWith(const string &str, const char *prefix)
{
	string p(prefix);
	string sub = str.substr(0, p.size());
	return sub == p;
}

static int ParseIntParam(const string &query, const string &key, int defaultVal)
{
	string eq("=");
	string prefix = key + eq;
	size_t pos = query.find(prefix);
	if (pos == string::npos)
		return defaultVal;
	size_t valStart = pos + key.size() + eq.size();
	size_t endPos = query.find(string("&"), valStart);
	if (endPos == string::npos)
		endPos = query.size();
	string val = query.substr(valStart, endPos - valStart);
	return paf::common::FromString<int>(val.c_str(), val.size());
}

static void ParsePhotoParams(const string &query, bool *reduction, int *maxSize)
{
	*reduction = ParseIntParam(query, string("reduction"), 0) != 0;
	int maxSz = ParseIntParam(query, string("maxSize"), 0);
	if (maxSz < 0)
		maxSz = 0;
	*maxSize = maxSz;
}

__attribute__((noinline)) static WebBridgeTask *HandleSetSleepPrevention(const string &mode)
{
	if (sce_paf_strcmp(mode.c_str(), string("0").c_str()) == 0)
		g_pageManager->SetKeepOledOn(false);
	else if (sce_paf_strcmp(mode.c_str(), string("1").c_str()) == 0)
		g_pageManager->SetKeepOledOn(true);
	return NULL;
}

WebBridge::WebBridge()
	: m_activeTask(NULL), m_initTask(NULL)
{
}

WebBridge::~WebBridge()
{
}

void WebBridge::SetBaseUrl(const Url &url)
{
	m_baseUrl = url.GetBaseUrlString();
	m_url = url;
}

void WebBridge::Reset()
{
	if (m_activeTask != NULL)
		m_activeTask->Cancel(false);
	if (m_initTask != NULL)
		m_initTask->Cancel(false);
	m_baseUrl.assign(NULL, 0);
	m_url = Url(string(""));
}

bool WebBridge::HasActiveTask() const
{
	return m_activeTask != NULL || m_initTask != NULL;
}

void WebBridge::SetUrl(const Url &url)
{
	m_url = url;
}

Url WebBridge::GetUrl() const
{
	return m_url;
}

int WebBridge::CheckAccess()
{
	if (m_baseUrl.empty())
		return 1;
	string curBase = m_url.GetBaseUrlString();
	if (m_baseUrl != curBase)
		return 2;
	if (TopMenuPage::IsBusy())
		return 3;
	return 0;
}

void WebBridge::HandleRequest(WebView *view, const Url &url)
{
	string urlStr = url.GetUrlString();
	if (m_activeTask != NULL || m_initTask != NULL) {
		if (m_initTask != NULL)
			return;
		if (!StartsWith(urlStr, "scepsapp2ndscreenex://initialize"))
			return;
	}
	if (StartsWith(urlStr, "scepsapp2ndscreenex://initialize")) {
		if (m_activeTask != NULL)
			m_activeTask->Cancel(true);
		Url curUrl(m_url);
		string host = curUrl.GetHostString();
		char portBuf[64];
		sce_paf_snprintf(portBuf, sizeof(portBuf), "%lld", (long long)curUrl.GetPort());
		string port(portBuf);
		m_initTask = InitializeTask::Create(this, view, host, port);
	} else if (StartsWith(urlStr, "scepsapp2ndscreenex://isValidUri?uri=")) {
		string prefix("scepsapp2ndscreenex://isValidUri?uri=");
		string uri = urlStr.substr(prefix.size(), string::npos);
		uri = paf::http::url::Decode(uri.c_str());
		m_activeTask = IsValidUriTask::Create(this, view, uri);
	} else if (StartsWith(urlStr, "scepsapp2ndscreenex://openUri?uri=")) {
		string prefix("scepsapp2ndscreenex://openUri?uri=");
		string uri = urlStr.substr(prefix.size(), string::npos);
		uri = paf::http::url::Decode(uri.c_str());
		OpenUriTask::Create(this, view, uri);
	} else if (StartsWith(urlStr, "scepsapp2ndscreenex://takePicture2?")) {
		string prefix("scepsapp2ndscreenex://takePicture2?");
		string query = urlStr.substr(prefix.size(), string::npos);
		bool reduction = false;
		int maxSize = 0;
		ParsePhotoParams(query, &reduction, &maxSize);
		m_activeTask = CreateTakePictureTask(this, view, reduction, maxSize);
	} else if (StartsWith(urlStr, "scepsapp2ndscreenex://selectPhoto2?")) {
		string prefix("scepsapp2ndscreenex://selectPhoto2?");
		string query = urlStr.substr(prefix.size(), string::npos);
		bool reduction = false;
		int maxSize = 0;
		ParsePhotoParams(query, &reduction, &maxSize);
		m_activeTask = CreateSelectPhotoTask(this, view, reduction, maxSize);
	} else if (StartsWith(urlStr, "scepsapp2ndscreenex://setSleepPrevention?mode=")) {
		string prefix("scepsapp2ndscreenex://setSleepPrevention?mode=");
		string mode = urlStr.substr(prefix.size(), string::npos);
		m_activeTask = HandleSetSleepPrevention(mode);
	}
}

void WebBridge::FinishTask(bool isInitTask)
{
	if (isInitTask) {
		delete m_initTask;
		m_initTask = NULL;
	} else {
		delete m_activeTask;
		m_activeTask = NULL;
	}
}

extern "C" SceInt64 SceActivityDb_ADFC2C4C(const char *dt)
{
	paf::rtc::Tick tick = 0;
	paf::rtc::ParseSQLiteDateTime(&tick, dt);
	return (SceInt64)tick;
}
