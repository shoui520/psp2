/*
 * http_connection_manager.cpp: PAF HTTP GET / multipart POST client with
 * cancellation support (StateCheck) and MultipartFormData container.
 */
#include "corefile_uploader.h"

#include <std/string.h>
#include <file/localfile.h>
#include <http/http.h>

PAF_VECTOR_NOINLINE_PUSH_BACK(MultipartPart, paf::allocator<MultipartPart>)

using namespace paf;

#define CREPO_ERR_INVALID_ARG	((int)0x80010016)
#define CREPO_ERR_NO_MEMORY	((int)0x8001000C)
#define CREPO_ERR_HTTP_LIMIT	((int)0xFF000001)

static const char *const kUserAgent = "CorefileUploader/1.00 libhttp/1.00";
static const char *const kMultipartContentType = "multipart/form-data; boundary=-psvitacorefile";
static const char *const kBoundaryLine = "---psvitacorefile\r\n";
static const char *const kBoundaryEnd = "---psvitacorefile--\r\n";
static const char *const kDispPrefix = "Content-Disposition: form-data; name=\"";
static const char *const kDispFilename = "\"; filename=\"";
static const char *const kDispOctetTail = "\"\r\nContent-Type: application/octet-stream\r\n\r\n";
static const char *const kDispTextTail = "\"\r\nContent-Type: text/plain\r\n\r\n";

MultipartFormData::MultipartFormData()
{
}

int MultipartFormData::AddTextPart(const string &name, const string &filename,
				   const string &text)
{
	MultipartPart part;
	part.type = FORM_PART_TEXT;
	part.name = name;
	part.filename = filename;
	part.value = text;
	m_parts.push_back(part);
	return 0;
}

int MultipartFormData::AddFilePart(const string &name, const string &filename,
				   const string &filePath)
{
	MultipartPart part;
	part.type = FORM_PART_FILE;
	part.name = name;
	part.filename = filename;
	part.value = filePath;
	m_parts.push_back(part);
	return 0;
}

int MultipartFormData::AddBufferPart(const string &name, const string &filename,
				     common::SharedPtr<Buffer> buffer)
{
	MultipartPart part;
	part.type = FORM_PART_BUFFER;
	part.name = name;
	part.filename = filename;
	part.buffer = buffer;
	m_parts.push_back(part);
	return 0;
}

size_t MultipartFormData::GetPartCount() const
{
	return m_parts.size();
}

int MultipartFormData::GetPartType(size_t index, int *outType) const
{
	if (index >= m_parts.size())
		return CREPO_ERR_INVALID_ARG;
	*outType = m_parts[index].type;
	return 0;
}

int MultipartFormData::GetPartName(size_t index, string *outName) const
{
	if (index >= m_parts.size())
		return CREPO_ERR_INVALID_ARG;
	*outName = m_parts[index].name;
	return 0;
}

int MultipartFormData::GetPartFilename(size_t index, string *outFilename) const
{
	if (index >= m_parts.size())
		return CREPO_ERR_INVALID_ARG;
	*outFilename = m_parts[index].filename;
	return 0;
}

int MultipartFormData::GetPartText(size_t index, string *outText) const
{
	if (index >= m_parts.size())
		return CREPO_ERR_INVALID_ARG;
	*outText = m_parts[index].value;
	return 0;
}

int MultipartFormData::GetPartFilePath(size_t index, string *outFilePath) const
{
	if (index >= m_parts.size())
		return CREPO_ERR_INVALID_ARG;
	*outFilePath = m_parts[index].value;
	return 0;
}

int MultipartFormData::GetPartBuffer(size_t index, common::SharedPtr<Buffer> *outBuffer) const
{
	if (index >= m_parts.size())
		return CREPO_ERR_INVALID_ARG;
	*outBuffer = m_parts[index].buffer;
	return 0;
}

HttpConnectionManager::HttpConnectionManager()
	: m_cancelMutex("crepo_connmgr_cancel_mtx", 0), m_canceled(false)
{
}

void HttpConnectionManager::Cancel()
{
	m_cancelMutex.Lock();
	m_canceled = true;
	m_cancelMutex.Unlock();
}

int HttpConnectionManager::IsReady()
{
	m_cancelMutex.Lock();
	int canceled = m_canceled ? 1 : 0;
	m_cancelMutex.Unlock();
	return canceled;
}

static inline int SendAndReport(http::Transaction *tx, IProgressObserver *observer,
			 const void *data, size_t size)
{
	int ret = tx->SendRequest(data, size);
	if (ret == 0)
		observer->OnProgress(size);
	return ret;
}

int HttpConnectionManager::ReceiveBody(void *transaction, int *statusCode,
				       common::SharedPtr<Buffer> *responseBody)
{
	http::Transaction *tx = static_cast<http::Transaction *>(transaction);
	int ret = tx->GetStatusCode(*statusCode);
	if (ret != 0)
		return ret;

	uint64_t contentLen = 0;
	if (tx->GetContentLength(contentLen) == 0 && contentLen > 0x1000)
		return CREPO_ERR_HTTP_LIMIT;

	common::SharedPtr<MallocBuffer> rawBuf = MallocBuffer::Allocate(0x1000);
	if (rawBuf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	uint32_t totalRead = 0;
	for (;;) {
		void *dst = static_cast<uint8_t *>(rawBuf->GetAddr()) + totalRead;
		size_t remain = rawBuf->GetSize() - totalRead;
		common::SharedPtr<Buffer> slice = SubBuffer::Create(dst, remain, rawBuf);
		uint32_t readBytes = 0;
		ret = tx->ReceiveResponse(slice, &readBytes);
		if (ret < 0)
			return ret;
		if (readBytes == 0)
			break;
		totalRead += readBytes;
	}

	*responseBody = SubBuffer::Create(rawBuf->GetAddr(), totalRead, rawBuf);
	return 0;
}

int HttpConnectionManager::Get(const string &url, int *statusCode,
			       common::SharedPtr<Buffer> *responseBody,
			       const char *authHeader)
{
	string userAgent(kUserAgent);
	http::Client::Param param(userAgent);
	param.m_connect_timeout = 30;
	param.m_send_timeout = 30;
	param.m_recv_timeout = 30;

	http::Client client(param);
	http::Transaction tx(client);
	tx.m_ssl_error_mask = 63;

	m_cancelMutex.Lock();
	m_canceled = false;
	m_cancelMutex.Unlock();

	int ret = ScePafMisc_A86A5D0E(&tx, url.c_str(), "GET", this);
	if (ret != 0)
		return ret;

	if (authHeader != NULL) {
		ret = tx.SetRequestHeader("Authorization", authHeader);
		if (ret != 0)
			return ret;
	}

	ret = tx.SendRequest(NULL, 0);
	if (ret != 0)
		return ret;

	return ReceiveBody(&tx, statusCode, responseBody);
}

int HttpConnectionManager::SendBufferPart(void *transaction, IProgressObserver *observer,
					  const string &name, const string &filename,
					  common::SharedPtr<Buffer> buffer)
{
	http::Transaction *tx = static_cast<http::Transaction *>(transaction);
	string prefix(kDispPrefix);
	int ret = SendAndReport(tx, observer, prefix.c_str(), prefix.length());
	if (ret != 0)
		return ret;

	ret = SendAndReport(tx, observer, name.c_str(), name.length());
	if (ret != 0)
		return ret;

	string mid(kDispFilename);
	ret = SendAndReport(tx, observer, mid.c_str(), mid.length());
	if (ret != 0)
		return ret;

	ret = SendAndReport(tx, observer, filename.c_str(), filename.length());
	if (ret != 0)
		return ret;

	string tail(kDispOctetTail);
	ret = SendAndReport(tx, observer, tail.c_str(), tail.length());
	if (ret != 0)
		return ret;

	return SendAndReport(tx, observer, buffer->GetAddr(), buffer->GetSize());
}

int HttpConnectionManager::SendFilePart(void *transaction, IProgressObserver *observer,
					const string &name, const string &filename,
					const string &filePath)
{
	http::Transaction *tx = static_cast<http::Transaction *>(transaction);
	string prefix(kDispPrefix);
	int ret = SendAndReport(tx, observer, prefix.c_str(), prefix.length());
	if (ret != 0)
		return ret;

	ret = SendAndReport(tx, observer, name.c_str(), name.length());
	if (ret != 0)
		return ret;

	string mid(kDispFilename);
	ret = SendAndReport(tx, observer, mid.c_str(), mid.length());
	if (ret != 0)
		return ret;

	ret = SendAndReport(tx, observer, filename.c_str(), filename.length());
	if (ret != 0)
		return ret;

	string tail(kDispOctetTail);
	ret = SendAndReport(tx, observer, tail.c_str(), tail.length());
	if (ret != 0)
		return ret;

	int32_t openErr = 0;
	common::SharedPtr<File> file = LocalFile::Open(filePath.c_str(), 1, 0, &openErr);
	if (openErr != 0)
		return openErr;

	common::SharedPtr<MallocBuffer> chunkBuf = MallocBuffer::Allocate(0x1000);
	if (chunkBuf->GetAddr() == NULL)
		return CREPO_ERR_NO_MEMORY;

	for (;;) {
		int nread = file->Read(chunkBuf->GetAddr(), chunkBuf->GetSize());
		if (nread <= 0)
			break;
		ret = SendAndReport(tx, observer, chunkBuf->GetAddr(), (size_t)nread);
		if (ret != 0)
			return ret;
	}

	return 0;
}

int HttpConnectionManager::SendTextPart(void *transaction, IProgressObserver *observer,
					const string &name, const string &filename,
					const string &text)
{
	http::Transaction *tx = static_cast<http::Transaction *>(transaction);
	string prefix(kDispPrefix);
	int ret = SendAndReport(tx, observer, prefix.c_str(), prefix.length());
	if (ret != 0)
		return ret;

	ret = SendAndReport(tx, observer, name.c_str(), name.length());
	if (ret != 0)
		return ret;

	string mid(kDispFilename);
	ret = SendAndReport(tx, observer, mid.c_str(), mid.length());
	if (ret != 0)
		return ret;

	ret = SendAndReport(tx, observer, filename.c_str(), filename.length());
	if (ret != 0)
		return ret;

	string tail(kDispTextTail);
	ret = SendAndReport(tx, observer, tail.c_str(), tail.length());
	if (ret != 0)
		return ret;

	return SendAndReport(tx, observer, text.c_str(), text.length());
}

int HttpConnectionManager::ComputeMultipartSize(const MultipartFormData &form) const
{
	size_t count = form.GetPartCount();
	int total = 2;

	for (size_t i = 0; i < count; ++i) {
		int type = 0;
		string name;
		string filename;

		int ret = form.GetPartType(i, &type);
		if (ret != 0)
			return ret;
		ret = form.GetPartName(i, &name);
		if (ret != 0)
			return ret;
		ret = form.GetPartFilename(i, &filename);
		if (ret != 0)
			return ret;

		int base = total + (int)name.length() + (int)filename.length();
		if (type == FORM_PART_TEXT) {
			string text;
			ret = form.GetPartText(i, &text);
			if (ret != 0)
				return ret;
			total = base + (int)text.length() + 101;
		} else if (type == FORM_PART_FILE) {
			string path;
			ret = form.GetPartFilePath(i, &path);
			if (ret != 0)
				return ret;
			total = base + 115 + (int)LocalFile::GetFileSize(path.c_str());
		} else if (type == FORM_PART_BUFFER) {
			common::SharedPtr<Buffer> buf;
			ret = form.GetPartBuffer(i, &buf);
			if (ret != 0)
				return ret;
			total = base + 115 + (int)buf->GetSize();
		} else {
			total = base + 70;
		}
		total += 2;
	}

	return total + 21;
}

int HttpConnectionManager::PostMultipart(const string &url, const MultipartFormData &form,
					 IProgressObserver *observer, int *statusCode,
					 common::SharedPtr<Buffer> *responseBody,
					 const char *authHeader)
{
	string userAgent(kUserAgent);
	http::Client::Param param(userAgent);
	param.m_connect_timeout = 30;
	param.m_send_timeout = 30;
	param.m_recv_timeout = 30;

	http::Client client(param);
	http::Transaction tx(client);
	tx.m_ssl_error_mask = 63;

	int contentLength = ComputeMultipartSize(form);

	m_cancelMutex.Lock();
	m_canceled = false;
	m_cancelMutex.Unlock();

	int ret = ScePafMisc_2D83836A(&tx, url.c_str(), "POST", (uint64_t)contentLength, this);
	if (ret != 0)
		return ret;

	if (authHeader != NULL) {
		ret = tx.SetRequestHeader("Authorization", authHeader);
		if (ret != 0)
			return ret;
	}

	ret = tx.SetRequestHeader("Content-Type", kMultipartContentType);
	if (ret != 0)
		return ret;

	size_t count = form.GetPartCount();
	for (size_t i = 0; i < count; ++i) {
		string crlf("\r\n");
		ret = SendAndReport(&tx, observer, crlf.c_str(), crlf.length());
		if (ret != 0)
			return ret;

		string boundary(kBoundaryLine);
		ret = SendAndReport(&tx, observer, boundary.c_str(), boundary.length());
		if (ret != 0)
			return ret;

		int type = 0;
		string name;
		string filename;
		ret = form.GetPartType(i, &type);
		if (ret != 0)
			return ret;
		ret = form.GetPartName(i, &name);
		if (ret != 0)
			return ret;
		ret = form.GetPartFilename(i, &filename);
		if (ret != 0)
			return ret;

		if (type == FORM_PART_TEXT) {
			string text;
			ret = form.GetPartText(i, &text);
			if (ret != 0)
				return ret;
			ret = SendTextPart(&tx, observer, name, filename, text);
			if (ret != 0)
				return ret;
		} else if (type == FORM_PART_FILE) {
			string path;
			ret = form.GetPartFilePath(i, &path);
			if (ret != 0)
				return ret;
			ret = SendFilePart(&tx, observer, name, filename, path);
			if (ret != 0)
				return ret;
		} else if (type == FORM_PART_BUFFER) {
			common::SharedPtr<Buffer> buf;
			ret = form.GetPartBuffer(i, &buf);
			if (ret != 0)
				return ret;
			ret = SendBufferPart(&tx, observer, name, filename, buf);
			if (ret != 0)
				return ret;
		}
	}

	string crlf("\r\n");
	ret = SendAndReport(&tx, observer, crlf.c_str(), crlf.length());
	if (ret != 0)
		return ret;

	string endBoundary(kBoundaryEnd);
	ret = SendAndReport(&tx, observer, endBoundary.c_str(), endBoundary.length());
	if (ret != 0)
		return ret;

	return ReceiveBody(&tx, statusCode, responseBody);
}
