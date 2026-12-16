#include <manx/ResourceRequestLogger.h>
#include <kernel/iofilemgr.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <string>

extern "C" {
int sceAppMgrIsDevelopmentMode(void);
int sceRegMgrSystemParamGetInt(int id, int *buf);
int curl_easy_setopt(void *curl, int option, ...);
int curl_easy_getinfo(void *curl, int info, ...);

void ScePsp2Compat_58ABD4B6(void)
{
}
}

namespace {

const int kRegNetLogConfig = 0x008C3860;
const int kMaxEntries = 32;
const int kCurlOptVerbose = 41;
const int kCurlOptDebugData = 10095;
const int kCurlOptDebugFunction = 20094;
const int kCurlInfoEffectiveUrl = 0x00100001;

static int getLoggerConfig()
{
	if (!sceAppMgrIsDevelopmentMode())
		return -1;
	int config = 0;
	int ret = sceRegMgrSystemParamGetInt(kRegNetLogConfig, &config);
	if (ret != 0) {
		printf("[ResourceRequestLogger] ERROR: sceRegMgrSystemParamGetInt failed, ret = %d.\n", ret);
		return -1;
	}
	return config;
}

static int curlDebugCallback(void *handle, curl_infotype type, char *data, size_t size, void *userptr)
{
	if (userptr)
		static_cast<Manx::ResourceRequestLogger *>(userptr)->debugFunction(handle, type, data, size);
	return 0;
}

static void appendDirListing(std::string &html, const char *dir, size_t maxLen)
{
	html.append("<h3>LOG FILES (");
	html.append(dir);
	html.append(")</h3>");

	SceUID dfd = sceIoDopen(dir);
	if (dfd < 0)
		return;

	SceIoDirent dent;
	memset(&dent, 0, sizeof(dent));
	while (sceIoDread(dfd, &dent) > 0) {
		char fullPath[256];
		char line[1024];
		memset(fullPath, 0, 255);
		memset(line, 0, sizeof(line));
		snprintf(fullPath, 255, "%s/%s", dir, dent.d_name);
		if ((dent.d_stat.st_mode & 0xF000) == 0x1000)
			snprintf(line, sizeof(line), "<a href=\"manx://netlog?path=%s\">%s</a> [DIR]<br/>", dent.d_name, fullPath);
		else
			snprintf(line, sizeof(line), "%s (%lld bytes)<br/>", dent.d_name, static_cast<long long>(dent.d_stat.st_size));

		if (html.size() + strlen(line) > maxLen)
			break;
		html.append(line);
		memset(&dent, 0, sizeof(dent));
	}
	sceIoDclose(dfd);
}

#define APPEND_BYTES(p, end, src, len) do { \
	if ((p) + (len) < (end)) { \
		memcpy((p), (src), (len)); \
		(p) += (len); \
	} \
} while (0)

#define APPEND_STR(p, end, str) do { \
	if ((p) + strlen(str) < (end)) { \
		memcpy((p), (str), strlen(str)); \
		(p) += strlen(str); \
	} \
} while (0)

} // namespace

namespace Manx {

ResourceRequestLogger *ResourceRequestLogger::s_instance = 0;
ResourceRequestLogger::LogFileManager *ResourceRequestLogger::LogFileManager::s_instance = 0;

ResourceRequestLogger::LogFileManager::LogFileManager()
	: m_fd(0)
	, m_fileIndex(0)
	, m_config(-1)
{
	m_dirTick.tick = 0;
}

ResourceRequestLogger::LogFileManager::~LogFileManager()
{
	close();
}

ResourceRequestLogger::LogFileManager *ResourceRequestLogger::LogFileManager::getInstance()
{
	if (!s_instance)
		s_instance = new LogFileManager();
	return s_instance;
}

void ResourceRequestLogger::LogFileManager::close()
{
	if (m_fd != 0) {
		sceIoClose(m_fd);
		m_fd = 0;
	}
}

LogWriter::~LogWriter()
{
}

FileLogWriter::FileLogWriter(int fd)
	: m_fd(fd)
{
}

FileLogWriter::~FileLogWriter()
{
}

void FileLogWriter::write(const void *data, size_t size)
{
	if (m_fd >= 0)
		sceIoWrite(m_fd, data, size);
}

int ResourceRequestEntry::dump(char *dst, const char *src, size_t size)
{
	char *line = dst;
	char *hex = dst;
	int col = 0;

	for (int i = 0; static_cast<size_t>(i) < size; ++i) {
		col = i % 16;
		if (col == 0) {
			memset(line, ' ', 71);
			snprintf(line, 5, "%04X", i);
			hex[4] = '|';
			hex += 4;
		}
		int byteVal = static_cast<unsigned char>(src[i]);
		snprintf(hex + 1, 3, "%02X", byteVal);
		hex[3] = ' ';
		hex += 3;
		line[col + 53] = (byteVal >= 0x20 && byteVal < 0x80) ? static_cast<char>(byteVal) : '.';
		if (col == 15) {
			line[52] = '|';
			line[69] = '\r';
			line[70] = '\n';
			line += 71;
			hex = line;
		}
	}

	if (size == 0 || col != 15) {
		line[52] = '|';
		line[69] = '\r';
		line[70] = '\n';
	}
	return static_cast<int>(line - dst) + 71;
}

void ResourceRequestEntry::writeTo(LogWriter *writer)
{
	char *buf = new char[102400];
	memset(buf, 0, 102400);
	char *p = buf;
	char *end = buf + 102399;
	char tmp[300];

	APPEND_BYTES(p, end, "<entry>\r\n", 9);

	if (m_url) {
		APPEND_BYTES(p, end, "<url>", 5);
		APPEND_STR(p, end, m_url);
		APPEND_BYTES(p, end, "</url>\r\n", 8);
	}

	APPEND_BYTES(p, end, "<startedDateTime>", 17);
	memset(tmp, 0, sizeof(tmp));
	sceRtcFormatRFC3339(tmp, &m_startTick, 0);
	APPEND_STR(p, end, tmp);
	APPEND_BYTES(p, end, "</startedDateTime>\r\n", 20);

	SceUInt64 elapsedMs = (m_endTick.tick - m_startTick.tick) / 1000ULL;
	memset(tmp, 0, sizeof(tmp));
	snprintf(tmp, sizeof(tmp), "<time>%lld(msec)</time>\r\n", static_cast<long long>(elapsedMs));
	APPEND_STR(p, end, tmp);

	memset(tmp, 0, sizeof(tmp));
	snprintf(tmp, sizeof(tmp), "<request size=\"%d\">\r\n", static_cast<int>(m_requestHeaderSize));
	APPEND_STR(p, end, tmp);
	APPEND_BYTES(p, end, m_requestHeader, m_requestHeaderSize);

	if (m_postData) {
		memset(tmp, 0, sizeof(tmp));
		snprintf(tmp, sizeof(tmp), "<postData size=\"%d\">\r\n", static_cast<int>(m_postDataSize));
		APPEND_STR(p, end, tmp);
		APPEND_BYTES(p, end, m_postData, m_postDataSize);
		APPEND_BYTES(p, end, "</postData>\r\n", 13);
	}

	APPEND_BYTES(p, end, "</request>\r\n", 12);

	memset(tmp, 0, sizeof(tmp));
	snprintf(tmp, sizeof(tmp), "<response size=\"%d\">\r\n", static_cast<int>(m_responseHeaderSize));
	APPEND_STR(p, end, tmp);
	APPEND_BYTES(p, end, m_responseHeader, m_responseHeaderSize);

	if (m_messageBody) {
		memset(tmp, 0, sizeof(tmp));
		snprintf(tmp, sizeof(tmp), "<messageBody size=\"%d\">\r\n", static_cast<int>(m_messageBodySize));
		APPEND_STR(p, end, tmp);
		memset(tmp, 0, sizeof(tmp));
		dump(tmp, m_messageBody, 0x40);
		APPEND_STR(p, end, tmp);
		APPEND_BYTES(p, end, "</messageBody>\r\n", 16);
	}

	APPEND_BYTES(p, end, "</response>\r\n", 13);
	APPEND_BYTES(p, end, "</entry>\r\n\r\n", 12);

	writer->write(buf, static_cast<size_t>(p - buf));
	delete[] buf;
}

const char *ResourceRequestLogger::getRootDir(int config)
{
	switch (config) {
	case 1:
		return "host0:debug_nwlog";
	case 2:
		return "host0:debug_nwlog";
	case 3:
		return "host0:debug_nwlog";
	default:
		return "";
	}
}

int ResourceRequestLogger::LogFileManager::getFD()
{
	if (m_config <= 0)
		return -1;

	char curDate[64];
	memset(curDate, 0, sizeof(curDate));
	SceRtcTick curTick;
	sceRtcGetCurrentTick(&curTick);
	sceRtcFormatRFC3339LocalTime(curDate, &curTick);

	bool needMkdir = true;
	bool needClose = false;
	SceIoStat stat;
	if (m_fd != 0) {
		char lastDate[64];
		memset(lastDate, 0, sizeof(lastDate));
		sceRtcFormatRFC3339LocalTime(lastDate, &m_dirTick);
		needMkdir = (strncmp(curDate, lastDate, 10) != 0);
		if (sceIoGetstatByFd(m_fd, &stat) == 0 && stat.st_size < 0x100000)
			return m_fd;
		needClose = true;
	}

	if (needClose)
		sceIoClose(m_fd);

	char path[256];
	memset(path, 0, 255);
	curDate[10] = '\0';
	snprintf(path, 255, "%s/%s", ResourceRequestLogger::getRootDir(m_config), curDate);

	if (needMkdir) {
		int ret = sceIoMkdir(path, 0x180);
		if (ret != 0 && ret != static_cast<int>(0x80010011))
			return -1;
		m_dirTick = curTick;
	}

	do {
		snprintf(path, 255, "%s/%s/webcore_netlog_%03d.log",
			ResourceRequestLogger::getRootDir(m_config), curDate, m_fileIndex);
		int st = sceIoGetstat(path, &stat);
		if (st == static_cast<int>(0x80010002)) {
			SceUID fd = sceIoOpen(path, 0x302, 0x180);
			if (fd > 0) {
				printf("[ResourceRequestLogger] INFO: Opened new file: %s.\n", path);
				m_fd = fd;
				return fd;
			}
			printf("[ResourceRequestLogger] ERROR: sceIoOpen(%s) failed, ret = %d\n", path, fd);
		}
		if (st == 0 && stat.st_size < 0x100000) {
			SceUID fd = sceIoOpen(path, 0x102, 0x180);
			if (fd > 0) {
				printf("[ResourceRequestLogger] INFO: Opened file: %s.\n", path);
				m_fd = fd;
				return fd;
			}
			printf("[ResourceRequestLogger] ERROR: sceIoOpen(%s) failed, ret = %d\n", path, fd);
		}
		++m_fileIndex;
	} while (m_fileIndex != 1000);

	return -1;
}

void ResourceRequestLogger::flushAllEntries()
{
	FileLogWriter writer(LogFileManager::getInstance()->getFD());
	for (int i = 0; i < kMaxEntries; ++i) {
		ResourceRequestEntry *entry = m_entries[(i + m_index + 1) % kMaxEntries];
		if (entry)
			entry->writeTo(&writer);
	}
	closeAllEntries();
}

void ResourceRequestLogger::stop(void *curlHandle)
{
	curl_easy_setopt(curlHandle, kCurlOptVerbose, 0);
	curl_easy_setopt(curlHandle, kCurlOptDebugData, 0);
	curl_easy_setopt(curlHandle, kCurlOptDebugFunction, 0);
	if (m_started)
		flushAllEntries();
	LogFileManager::getInstance()->close();
	m_started = false;
}

bool ResourceRequestLogger::LogFileManager::makeRootDir(int config)
{
	int ret = sceIoMkdir(ResourceRequestLogger::getRootDir(config), 0x180);
	bool ok = (ret == 0 || ret == static_cast<int>(0x80010011));
	m_config = ok ? config : -1;
	return ok;
}

bool ResourceRequestLogger::start(void *curlHandle, int config)
{
	if (LogFileManager::getInstance()->makeRootDir(config)) {
		curl_easy_setopt(curlHandle, kCurlOptVerbose, 1);
		curl_easy_setopt(curlHandle, kCurlOptDebugData, s_instance);
		curl_easy_setopt(curlHandle, kCurlOptDebugFunction, curlDebugCallback);
		m_started = true;
		return true;
	}

	printf("[ResourceRequestLogger] ERROR: stopped logging because root directory cannot open. (config = %d)\n", config);
	curl_easy_setopt(curlHandle, kCurlOptVerbose, 0);
	curl_easy_setopt(curlHandle, kCurlOptDebugData, 0);
	curl_easy_setopt(curlHandle, kCurlOptDebugFunction, 0);
	m_started = false;
	return false;
}

ResourceRequestLogger::ResourceRequestLogger()
	: m_index(0)
	, m_config(0)
	, m_started(false)
{
	m_entries = new ResourceRequestEntry *[kMaxEntries];
	for (int i = 0; i < kMaxEntries; ++i)
		m_entries[i] = 0;
}

ResourceRequestLogger::~ResourceRequestLogger()
{
	if (m_entries)
		delete[] m_entries;
}

void ResourceRequestLogger::startIfEnable(void *curlHandle)
{
	int config = getLoggerConfig();
	if (config == -1)
		return;

	if (!s_instance)
		s_instance = new ResourceRequestLogger();

	int prevConfig = s_instance->m_config;
	if (config != prevConfig && config > 0 && prevConfig > 0)
		s_instance->stop(curlHandle);

	if (config != 0)
		s_instance->start(curlHandle, config);
	else if (prevConfig != 0)
		s_instance->stop(curlHandle);

	s_instance->m_config = config;
}

void ResourceRequestLogger::flush()
{
	if (s_instance)
		s_instance->flushAllEntries();
}

bool ResourceRequestLogger::isLoggerUrl(const char *url)
{
	int config = getLoggerConfig();
	if (config == -1 || config == 0)
		return false;
	return strncasecmp(url, "manx://netlog", 13) == 0;
}

void ResourceRequestEntry::appendMessageBody(const char *data, size_t size)
{
	m_requestDone = true;
	if (m_messageBodySize == 0) {
		size_t copyLen = size > 0x40 ? 0x40 : size;
		m_messageBody = new char[copyLen];
		memcpy(m_messageBody, data, copyLen);
	}
	m_messageBodySize += size;
}

int ResourceRequestEntry::getId()
{
	return m_id;
}

bool ResourceRequestEntry::isClosed()
{
	return m_closed;
}

ResourceRequestEntry *ResourceRequestLogger::getEntry(const void *id)
{
	int targetId = reinterpret_cast<int>(id);
	for (int i = 0; i < kMaxEntries; ++i) {
		ResourceRequestEntry *entry = m_entries[i];
		if (entry && !entry->isClosed() && targetId == entry->getId())
			return entry;
	}
	printf("[ResourceRequestLogger] INFO: The entry(id = %d) is NOT FOUND. Ignored following request/response!\n", targetId);
	return 0;
}

void ResourceRequestLogger::appendMessageBody(const void *id, const char *data, size_t size)
{
	ResourceRequestEntry *entry = getEntry(id);
	if (entry)
		entry->appendMessageBody(data, size);
}

void ResourceRequestEntry::appendRequestPostData(const char *data, size_t size)
{
	if (m_skipNextCrLf == true) {
		if (data[0] != '\r' || data[1] != '\n')
			return;
		m_skipNextCrLf = false;
	}

	size_t newSize = m_postDataSize + size;
	char *buf = new char[newSize];
	memcpy(buf, m_postData, m_postDataSize);
	memcpy(buf + m_postDataSize, data, size);
	if (m_postData)
		delete[] m_postData;
	m_postDataSize = newSize;
	m_postData = buf;

	if (size > 4 && data[size - 4] == '\r' && data[size - 3] == '\n'
		&& data[size - 2] == '\r' && data[size - 1] == '\n') {
		m_skipNextCrLf = true;
	}
}

void ResourceRequestLogger::appendRequestPostData(const void *id, const char *data, size_t size)
{
	ResourceRequestEntry *entry = getEntry(id);
	if (entry)
		entry->appendRequestPostData(data, size);
}

void ResourceRequestEntry::appendResponseHeader(const char *data, size_t size)
{
	m_requestDone = true;
	size_t newSize = m_responseHeaderSize + size;
	char *buf = new char[newSize];
	memcpy(buf, m_responseHeader, m_responseHeaderSize);
	memcpy(buf + m_responseHeaderSize, data, size);
	if (m_responseHeader)
		delete[] m_responseHeader;
	m_responseHeader = buf;
	if (strncmp(data, "\r\n", 2) == 0)
		sceRtcGetCurrentTick(&m_endTick);
	m_responseHeaderSize = newSize;
}

void ResourceRequestLogger::appendResponseHeader(const void *id, const char *data, size_t size)
{
	ResourceRequestEntry *entry = getEntry(id);
	if (entry)
		entry->appendResponseHeader(data, size);
}

void ResourceRequestEntry::setRequestHeader(const char *data, size_t size)
{
	if (m_requestHeader)
		delete[] m_requestHeader;
	sceRtcGetCurrentTick(&m_startTick);
	m_requestHeader = new char[size];
	memcpy(m_requestHeader, data, size);
	m_requestHeaderSize = size;
}

void ResourceRequestLogger::setRequestHeader(const void *id, const char *data, size_t size)
{
	ResourceRequestEntry *entry = getEntry(id);
	if (entry)
		entry->setRequestHeader(data, size);
}

void ResourceRequestEntry::setUrl(const char *url)
{
	if (m_url)
		delete[] m_url;
	size_t len = strlen(url);
	m_url = new char[len + 1];
	memcpy(m_url, url, len);
	m_url[len] = '\0';
}

ResourceRequestEntry::ResourceRequestEntry(int id)
	: m_id(id)
	, m_requestDone(false)
	, m_closed(false)
	, m_skipNextCrLf(false)
	, m_url(0)
	, m_requestHeaderSize(0)
	, m_requestHeader(0)
	, m_postDataSize(0)
	, m_postData(0)
	, m_responseHeaderSize(0)
	, m_responseHeader(0)
	, m_messageBodySize(0)
	, m_messageBody(0)
{
}

ResourceRequestEntry::~ResourceRequestEntry()
{
	if (m_url) {
		delete[] m_url;
		m_url = 0;
	}
	if (m_requestHeader)
		delete[] m_requestHeader;
	if (m_postData)
		delete[] m_postData;
	if (m_responseHeader)
		delete[] m_responseHeader;
	if (m_messageBody)
		delete[] m_messageBody;
}

void ResourceRequestLogger::flushEntry(ResourceRequestEntry *entry)
{
	if (!entry)
		return;
	FileLogWriter writer(LogFileManager::getInstance()->getFD());
	entry->writeTo(&writer);
}

void ResourceRequestEntry::close()
{
	m_closed = true;
}

bool ResourceRequestEntry::isRequestDone()
{
	return m_requestDone;
}

ResourceRequestEntry *ResourceRequestLogger::getNewEntry(const void *id)
{
	int targetId = reinterpret_cast<int>(id);
	for (int i = 0; i < kMaxEntries; ++i) {
		ResourceRequestEntry *entry = m_entries[i];
		if (entry && !entry->isClosed() && targetId == entry->getId() && entry->isRequestDone() == true)
			entry->close();
	}

	m_index = (m_index + 1) % kMaxEntries;
	if (m_entries[m_index]) {
		flushEntry(m_entries[m_index]);
		delete m_entries[m_index];
	}
	m_entries[m_index] = new ResourceRequestEntry(targetId);
	return m_entries[m_index];
}

void ResourceRequestLogger::newRequest(const void *id, const char *url)
{
	getNewEntry(id)->setUrl(url);
}

int ResourceRequestLogger::debugFunction(void *handle, curl_infotype type, char *data, size_t size)
{
	switch (type) {
	case CURLINFO_TEXT:
		break;
	case CURLINFO_HEADER_IN:
		appendResponseHeader(handle, data, size);
		break;
	case CURLINFO_HEADER_OUT: {
		char *url;
		curl_easy_getinfo(handle, kCurlInfoEffectiveUrl, &url);
		newRequest(handle, url);
		setRequestHeader(handle, data, size);
		break;
	}
	case CURLINFO_DATA_IN:
		appendMessageBody(handle, data, size);
		break;
	case CURLINFO_DATA_OUT:
		appendRequestPostData(handle, data, size);
		break;
	case CURLINFO_SSL_DATA_IN:
		break;
	case CURLINFO_SSL_DATA_OUT:
		break;
	default:
		break;
	}
	return 0;
}

void ResourceRequestLogger::closeAllEntries()
{
	for (int i = 0; i < kMaxEntries; ++i) {
		if (m_entries[i]) {
			delete m_entries[i];
			m_entries[i] = 0;
		}
	}
	m_index = 0;
}

ResourceRequestLogger::AdminPage::AdminPage(const char *url)
	: m_size(0)
{
	if (!isLoggerUrl(url))
		return;

	if (strncasecmp(url, "manx://netlog?flush", 19) == 0)
		flush();

	std::string html;
	html.reserve(0xFFFF);
	html.append("<html><head><title>Debug Log Admin Page</title>");
	html.append("<meta http-equiv=\"Cache-Control\" content=\"no-cache\">");
	html.append("<meta http-equiv=\"Pragma\" content=\"no-cache\">");
	html.append("<meta http-equiv=\"Expires\" content=\"-1\">");
	html.append("<style type=\"text/css\">");
	html.append("* { font-family: sans-serif }");
	html.append("table { border: 1px White solid; border-collapse: collapse; }");
	html.append("tr:nth-child(odd) { background-color:WhiteSmoke }");
	html.append("tr:nth-child(even) { background-color:White }");
	html.append("th { background-color:Gainsboro }");
	html.append("td { text-align:right; width:20em; padding:2px }");
	html.append("</style>");
	html.append("</head><body>");
	html.append("<a href=\"manx://netlog?flush\">flush log on cache</a><br/>");
	html.append("<hr/>");

	const char *pathParam = strstr(url, "path=");
	if (pathParam) {
		const char *subPath = pathParam + 5;
		char dir[256];
		memset(dir, 0, 255);
		snprintf(dir, 255, "%s/%s", getRootDir(getLoggerConfig()), subPath);
		appendDirListing(html, dir, 0xFFFF);
		html.append("<br/><br/>");
		html.append("<a href=\"manx://netlog\">back to root directory</a><br/>");
	} else {
		appendDirListing(html, getRootDir(getLoggerConfig()), 0xFFFF);
	}

	html.append("</body></html>");

	m_size = html.size();
	m_html = new char[m_size + 1];
	memset(m_html, 0, m_size + 1);
	memcpy(m_html, html.c_str(), m_size);
}

ResourceRequestLogger::AdminPage::~AdminPage()
{
	if (m_size != 0) {
		delete[] m_html;
		m_size = 0;
	}
}

const char *ResourceRequestLogger::AdminPage::html()
{
	return m_size != 0 ? m_html : "";
}

size_t ResourceRequestLogger::AdminPage::size()
{
	return m_size;
}

} // namespace Manx
