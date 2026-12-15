#include "GaikaiHttpVita.h"

#include "GaikaiLog.h"

#include <libhttp.h>
#include <stdio.h>
#include <iomanip>
#include <sstream>

GaikaiHttpVita::GaikaiHttpVita()
	: GaikaiHttpBase(),
	  m_log(GaikaiLog::getLogger(5)),
	  m_initialized(false),
	  m_tmplId(0),
	  m_connId(0),
	  m_reqId(0),
	  m_lastError(0),
	  m_sendTimeoutUs(15000000),
	  m_recvTimeoutUs(15000000),
	  m_connectTimeoutUs(15000000)
{
}

GaikaiHttpVita::~GaikaiHttpVita()
{
	if (m_reqId > 0) {
		m_lastError = sceHttpDeleteRequest(m_reqId);
		if (m_lastError < 0) {
			printf("sceHttpDeleteRequest() error: 0x%08X\n", m_lastError);
		}
		m_reqId = 0;
	}
	if (m_connId > 0) {
		m_lastError = sceHttpDeleteConnection(m_connId);
		if (m_lastError < 0) {
			printf("sceHttpDeleteConnection() error: 0x%08X\n", m_lastError);
		}
		m_connId = 0;
	}
	if (m_tmplId > 0) {
		m_lastError = sceHttpDeleteTemplate(m_tmplId);
		if (m_lastError < 0) {
			printf("sceHttpDeleteTemplate() error: 0x%08X\n", m_lastError);
		}
		m_tmplId = 0;
	}
}

bool GaikaiHttpVita::init()
{
	if (m_initialized) {
		return true;
	}
	m_lastError = sceHttpCreateTemplate("VITA_AGENT", SCE_HTTP_VERSION_1_1, SCE_TRUE);
	if (m_lastError < 0) {
		m_log->error("sceHttpCreateTemplate() error: 0x%08X\n", m_lastError);
		return false;
	}
	m_tmplId = m_lastError;

	m_lastError = sceHttpsSetSslCallback(m_tmplId, sslCallback, reinterpret_cast<void *>(m_tmplId));
	if (m_lastError < 0) {
		m_log->error("sceHttpsSetSslCallback() error: 0x%08X\n", m_lastError);
		return false;
	}
	m_initialized = true;
	return true;
}

std::string GaikaiHttpVita::buildUrl(const std::string &url, const StringMap &params)
{
	if (params.empty()) {
		return url;
	}

	std::stringstream ss;
	m_log->debug("Url: %s", url.c_str());
	ss << url << "?";

	for (StringMap::const_iterator it = params.begin(); it != params.end(); ++it) {
		if (it != params.begin()) {
			ss << "&";
		}

		SceSize keyLen = 0;
		SceSize outLen;
		m_lastError = sceHttpUriEscape(NULL, &keyLen, 0, it->first.c_str());
		if (m_lastError < 0) {
			m_log->error("sceHttpUriEscape() returns %x\n", m_lastError);
			return "";
		}
		char *escapedKey = new char[keyLen];
		m_lastError = sceHttpUriEscape(escapedKey, &outLen, keyLen, it->first.c_str());
		if (m_lastError < 0) {
			m_log->error("sceHttpUriEscape() returns %x\n", m_lastError);
			delete[] escapedKey;
			return "";
		}

		SceSize valLen = 0;
		m_lastError = sceHttpUriEscape(NULL, &valLen, 0, it->second.c_str());
		if (m_lastError < 0) {
			m_log->error("sceHttpUriEscape() returns %x\n", m_lastError);
			delete[] escapedKey;
			return "";
		}
		char *escapedVal = new char[valLen];
		m_lastError = sceHttpUriEscape(escapedVal, &outLen, valLen, it->second.c_str());
		if (m_lastError < 0) {
			m_log->error("sceHttpUriEscape() returns %x\n", m_lastError);
			delete[] escapedKey;
			delete[] escapedVal;
			return "";
		}

		ss << escapedKey << "=" << escapedVal;
		m_log->debug("\tParam: %s : %s", escapedKey, escapedVal);
		delete[] escapedKey;
		delete[] escapedVal;
	}

	return ss.str();
}

int GaikaiHttpVita::sendRequest(
	int method, const std::string &url, const void *body, size_t bodySize, const StringMap &params)
{
	clearBody();

	if (m_reqId > 0) {
		m_lastError = sceHttpDeleteRequest(m_reqId);
		if (m_lastError < 0) {
			printf("sceHttpDeleteRequest() error: 0x%08X\n", m_lastError);
		}
		m_reqId = 0;
	}
	if (m_connId > 0) {
		m_lastError = sceHttpDeleteConnection(m_connId);
		if (m_lastError < 0) {
			printf("sceHttpDeleteConnection() error: 0x%08X\n", m_lastError);
		}
		m_connId = 0;
	}

	std::string fullUrl = buildUrl(url, params);

	int ret = sceHttpCreateConnectionWithURL(m_tmplId, fullUrl.c_str(), SCE_TRUE);
	m_lastError = ret;
	if (ret < 0) {
		m_log->error("sceHttpCreateConnectionWithURL() error: 0x%08X\n", ret);
		return -1;
	}
	m_connId = ret;

	switch (method) {
	case 0:
		ret = sceHttpCreateRequestWithURL(m_connId, SCE_HTTP_METHOD_GET, fullUrl.c_str(), 0);
		m_lastError = ret;
		break;
	case 1:
		ret = sceHttpCreateRequestWithURL(m_connId, SCE_HTTP_METHOD_POST, fullUrl.c_str(), bodySize);
		m_lastError = ret;
		break;
	default:
		break;
	}
	if (ret < 0) {
		m_log->error("sceHttpCreateRequestWithURL() POST error: 0x%08X\n", ret);
		return -1;
	}
	m_reqId = ret;

	sceHttpSetConnectTimeOut(m_reqId, m_connectTimeoutUs);
	sceHttpSetSendTimeOut(m_reqId, m_sendTimeoutUs);
	sceHttpSetRecvTimeOut(m_reqId, m_recvTimeoutUs);

	if (!setHeaders()) {
		m_log->error("setHeaders failed");
		return -1;
	}

	switch (method) {
	case 0:
		m_lastError = sceHttpSendRequest(m_reqId, NULL, 0);
		break;
	case 1:
		m_lastError = sceHttpSendRequest(m_reqId, body, bodySize);
		break;
	default:
		break;
	}

	if (m_lastError < 0) {
		m_log->error("sceHttpSendRequest() error: 0x%08X\n", m_lastError);
		if (m_lastError == static_cast<int>(SCE_HTTP_ERROR_SSL)) {
			int errNum = 0;
			SceUInt32 detail = 0;
			int sslErr = sceHttpsGetSslError(m_reqId, &errNum, &detail);
			if (sslErr < 0) {
				printf("sceHttpsGetSslError error: 0x%08X\n", sslErr);
			} else {
				switch (errNum) {
				case static_cast<int>(SCE_HTTPS_ERROR_CERT):
					if (detail & SCE_HTTPS_ERROR_SSL_INTERNAL) {
						printf("ssl verify error: unexpcted error\n");
					}
					if (detail & SCE_HTTPS_ERROR_SSL_INVALID_CERT) {
						printf("ssl verify error: invalid server cert or CA cert\n");
					}
					if (detail & SCE_HTTPS_ERROR_SSL_CN_CHECK) {
						printf("ssl verify error: invalid server hostname\n");
					}
					if (detail & SCE_HTTPS_ERROR_SSL_NOT_AFTER_CHECK) {
						printf("ssl verify error: server cert or CA cert had expired\n");
					}
					if (detail & SCE_HTTPS_ERROR_SSL_NOT_BEFORE_CHECK) {
						printf("ssl verify error: server cert or CA cert isn't validated yet.\n");
					}
					if (detail & SCE_HTTPS_ERROR_SSL_UNKNOWN_CA) {
						printf("ssl verify error: unknown CA\n");
					}
					break;
				case static_cast<int>(SCE_HTTPS_ERROR_HANDSHAKE):
					printf("ssl error: handshake error\n");
					break;
				case static_cast<int>(SCE_HTTPS_ERROR_IO):
					printf("ssl error: io error\n");
					break;
				case static_cast<int>(SCE_HTTPS_ERROR_INTERNAL):
					printf("ssl error: unexpcted error\n");
					break;
				case static_cast<int>(SCE_HTTP_ERROR_OUT_OF_MEMORY):
					printf("ssl error: out of memory\n");
					break;
				default:
					break;
				}
			}
		}
		return -1;
	}

	SceULong64 contentLength = 0;
	m_lastError = sceHttpGetResponseContentLength(m_reqId, &contentLength);
	if (m_lastError < 0) {
		if (m_lastError == static_cast<int>(SCE_HTTP_ERROR_NO_CONTENT_LENGTH) ||
		    m_lastError == static_cast<int>(SCE_HTTP_ERROR_CHUNK_ENC)) {
			contentLength = 0;
		} else {
			m_log->error("sceHttpGetContentLength() error: 0x%08X\n", m_lastError);
			return -1;
		}
	}
	if (contentLength == 0) {
		contentLength = 2048;
	}

	char *buf = new char[static_cast<size_t>(contentLength)];
	bool done = false;
	while (!done) {
		int readBytes = sceHttpReadData(m_reqId, buf, static_cast<SceSize>(contentLength));
		if (readBytes < 0) {
			m_log->error("error receiving body... (0x%x)", readBytes);
			delete[] buf;
			return -1;
		} else if (readBytes == 0) {
			done = true;
			finalizeBody();
			delete[] buf;
		} else {
			appendBodyChunk(buf, static_cast<size_t>(readBytes));
		}
	}

	m_lastError = sceHttpGetStatusCode(m_reqId, &m_statusCode);
	if (m_lastError < 0) {
		m_log->error("sceHttpGetStatusCode() error: 0x%08X\n", m_lastError);
		return -1;
	}
	return m_statusCode;
}

int GaikaiHttpVita::get(const std::string &url, const StringMap &params)
{
	return sendRequest(0, url, NULL, 0, params);
}

int GaikaiHttpVita::post(const std::string &url, const void *body, size_t bodySize, const StringMap &params)
{
	return sendRequest(1, url, body, bodySize, params);
}

int GaikaiHttpVita::getStatusCode()
{
	return m_statusCode;
}

std::string GaikaiHttpVita::getResponseHeader(std::string name)
{
	const char *fieldValue;
	SceSize valueLen = 0;
	SceSize headerSize = 0;
	char *header = NULL;

	m_lastError = sceHttpGetAllResponseHeaders(m_reqId, &header, &headerSize);
	if (m_lastError < 0) {
		return "";
	}
	m_lastError = sceHttpParseResponseHeader(header, headerSize, name.c_str(), &fieldValue, &valueLen);
	if (m_lastError < 0) {
		return "";
	}
	std::string value(fieldValue, valueLen);
	return value;
}

void GaikaiHttpVita::setConnectTimeout(unsigned int timeoutUs)
{
	m_connectTimeoutUs = timeoutUs;
}

void GaikaiHttpVita::setSendTimeout(unsigned int timeoutUs)
{
	m_sendTimeoutUs = timeoutUs;
}

void GaikaiHttpVita::setRecvTimeout(unsigned int timeoutUs)
{
	m_recvTimeoutUs = timeoutUs;
}

void GaikaiHttpVita::abortImpl()
{
	if (m_reqId != 0) {
		m_lastError = sceHttpAbortRequest(m_reqId);
		if (m_lastError < 0) {
			m_log->error("sceHttpAbortRequest failed 0x%x", m_lastError);
		} else {
			sceHttpDeleteRequest(m_reqId);
			m_reqId = 0;
		}
	}
}

std::string GaikaiHttpVita::getLastErrorString()
{
	std::stringstream ss;
	ss << "(vitaError=0x" << std::setfill('0') << std::setw(8) << std::hex << m_lastError << ")";
	return ss.str();
}

bool GaikaiHttpVita::setHeaders()
{
	for (StringMap::const_iterator it = m_headers.begin(); it != m_headers.end(); ++it) {
		m_lastError = sceHttpAddRequestHeader(
			m_reqId, it->first.c_str(), it->second.c_str(), SCE_HTTP_HEADER_OVERWRITE);
		if (m_lastError < 0) {
			m_log->error("failed to set header... (0x%x)\n\n", m_lastError);
			return false;
		}
		m_log->info("header... (%s: %s)\n\n", it->first.c_str(), it->second.c_str());
	}
	return true;
}

int GaikaiHttpVita::sslCallback(unsigned int verifyErr, void *const sslCert[], int certNum, void *userArg)
{
	(void)verifyErr;
	(void)sslCert;
	(void)certNum;
	(void)userArg;
	return 0;
}
