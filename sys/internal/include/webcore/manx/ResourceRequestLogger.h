#ifndef MANX_RESOURCE_REQUEST_LOGGER_H
#define MANX_RESOURCE_REQUEST_LOGGER_H

#include <rtc.h>
#include <stddef.h>

#ifndef __CURL_CURL_H
enum curl_infotype {
	CURLINFO_TEXT = 0,
	CURLINFO_HEADER_IN,
	CURLINFO_HEADER_OUT,
	CURLINFO_DATA_IN,
	CURLINFO_DATA_OUT,
	CURLINFO_SSL_DATA_IN,
	CURLINFO_SSL_DATA_OUT,
	CURLINFO_END
};
#endif

namespace Manx {

class LogWriter {
public:
	virtual ~LogWriter() = 0;
	virtual void write(const void *data, size_t size) = 0;
};

class FileLogWriter : public LogWriter {
public:
	explicit FileLogWriter(int fd);
	virtual ~FileLogWriter();
	virtual void write(const void *data, size_t size);

private:
	int m_fd;
};

class ResourceRequestEntry {
public:
	explicit ResourceRequestEntry(int id);
	virtual ~ResourceRequestEntry();

	int dump(char *dst, const char *src, size_t size);
	void writeTo(LogWriter *writer);

	void setUrl(const char *url);
	void setRequestHeader(const char *data, size_t size);
	void appendRequestPostData(const char *data, size_t size);
	void appendResponseHeader(const char *data, size_t size);
	void appendMessageBody(const char *data, size_t size);

	int getId();
	bool isClosed();
	void close();
	bool isRequestDone();

private:
	int m_id;
	bool m_requestDone;
	bool m_closed;
	bool m_skipNextCrLf;
	char *m_url;
	size_t m_requestHeaderSize;
	char *m_requestHeader;
	size_t m_postDataSize;
	char *m_postData;
	size_t m_responseHeaderSize;
	char *m_responseHeader;
	size_t m_messageBodySize;
	char *m_messageBody;
	SceRtcTick m_startTick;
	SceRtcTick m_endTick;
};

class ResourceRequestLogger {
public:
	class LogFileManager {
	public:
		LogFileManager();
		~LogFileManager();

		static LogFileManager *getInstance();
		void close();
		int getFD();
		bool makeRootDir(int config);

		static LogFileManager *s_instance;

	private:
		int m_fd;
		int m_fileIndex;
		int m_config;
		SceRtcTick m_dirTick;
	};

	class AdminPage {
	public:
		explicit AdminPage(const char *url);
		virtual ~AdminPage();

		const char *html();
		size_t size();

	private:
		char *m_html;
		size_t m_size;
	};

	ResourceRequestLogger();
	virtual ~ResourceRequestLogger();

	static const char *getRootDir(int config);
	static void startIfEnable(void *curlHandle);
	static void flush();
	static bool isLoggerUrl(const char *url);

	void flushAllEntries();
	void stop(void *curlHandle);
	bool start(void *curlHandle, int config);
	ResourceRequestEntry *getEntry(const void *id);
	void appendMessageBody(const void *id, const char *data, size_t size);
	void appendRequestPostData(const void *id, const char *data, size_t size);
	void appendResponseHeader(const void *id, const char *data, size_t size);
	void setRequestHeader(const void *id, const char *data, size_t size);
	void flushEntry(ResourceRequestEntry *entry);
	ResourceRequestEntry *getNewEntry(const void *id);
	void newRequest(const void *id, const char *url);
	int debugFunction(void *handle, curl_infotype type, char *data, size_t size);
	void closeAllEntries();

	static ResourceRequestLogger *s_instance;

private:
	ResourceRequestEntry **m_entries;
	int m_index;
	int m_config;
	bool m_started;
};

} // namespace Manx

#endif /* MANX_RESOURCE_REQUEST_LOGGER_H */
