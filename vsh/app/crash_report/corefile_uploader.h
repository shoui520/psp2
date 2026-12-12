/*
 * corefile_uploader.h: CorefileUploader subsystem interfaces and internal types.
 */
#ifndef COREFILE_UPLOADER_H
#define COREFILE_UPLOADER_H

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <buffer/buffer.h>
#include <common/shared_ptr.h>
#include <common/state_check.h>
#include <file/file.h>
#include <thread/thread.h>

enum UploadState {
	UPLOAD_STATE_IDLE = 0,
	UPLOAD_STATE_UPLOADING = 1,
	UPLOAD_STATE_ERROR = 2,
	UPLOAD_STATE_DONE = 3
};

struct UploadRequest {
	const char *corefilePath;
	const char *titleId;
	const char *comment;
};

struct UploadStatus {
	UploadStatus();

	int state;
	int errorCode;
	int progress;
	uint32_t remainingSec;
};

class ICorefileUploader {
public:
	ICorefileUploader();
	virtual ~ICorefileUploader();
	virtual int Start(const UploadRequest *request) = 0;
	virtual int Cancel() = 0;
	virtual void GetStatus(UploadStatus *status) = 0;
};

ICorefileUploader *CreateCorefileUploader(int uploaderType);

class IUploaderTask {
public:
	virtual ~IUploaderTask() {}
	virtual void Execute() = 0;
};

class IProgressObserver {
public:
	virtual ~IProgressObserver() {}
	virtual void OnProgress(uint32_t bytesSent) = 0;
};

/* CAF binary header and segment descriptors */
struct CafHeader {
	uint64_t magic;
	uint64_t version;
	uint64_t keySelect;
	uint64_t segmentCount;
	uint64_t headerSize;
	uint64_t totalDataSize;
};

struct CafSegmentInfo {
	uint64_t index;
	uint64_t offset;
	uint64_t size;
	uint64_t flags;
	uint64_t cipherMode;
	uint8_t iv[16];
	uint8_t reserved[8];
};

struct CafSegmentHash {
	uint64_t reserved;
	uint8_t digest[32];
	uint8_t pad[8];
};

class CafCryptoHelper {
public:
	CafCryptoHelper();
	~CafCryptoHelper();

	int EncryptBuffer(paf::common::SharedPtr<paf::Buffer> src,
			  paf::common::SharedPtr<paf::Buffer> dst,
			  int cipherMode, const void *iv);
	int BuildSingleSegmentCaf(paf::common::SharedPtr<paf::Buffer> plain,
				  paf::common::SharedPtr<paf::Buffer> *outCaf,
				  uint32_t keySelect, int cipherMode, const void *iv);
	int DecryptSegmentCore(paf::common::SharedPtr<paf::Buffer> src,
			       paf::common::SharedPtr<paf::Buffer> dst,
			       int keySelect, int cipherMode, const void *iv,
			       bool verifyDigest, const void *expectedDigest);
	int DecryptBuffer(paf::common::SharedPtr<paf::Buffer> src,
			  paf::common::SharedPtr<paf::Buffer> dst,
			  int keySelect, int cipherMode, const void *iv);
	int DecryptAndVerifySegment(paf::common::SharedPtr<paf::Buffer> src,
				    paf::common::SharedPtr<paf::Buffer> dst,
				    int keySelect, int cipherMode, const void *iv,
				    const void *expectedDigest);
	int VerifyHeader1(const CafHeader *header, const CafSegmentInfo *seg0,
			  const CafSegmentHash *hash0, const void *expectedMac);
	int ParseHeader1(paf::common::SharedPtr<paf::Buffer> buf,
			 CafHeader *header, CafSegmentInfo *seg0, CafSegmentHash *hash0);
	int VerifyHeader2(const CafHeader *header, const CafSegmentInfo *seg0,
			  const CafSegmentInfo *seg1, const CafSegmentHash *hash0,
			  const CafSegmentHash *hash1, const void *expectedMac);
	int ParseHeader2(paf::common::SharedPtr<paf::Buffer> buf,
			 CafHeader *header, CafSegmentInfo *seg0, CafSegmentHash *hash0,
			 CafSegmentInfo *seg1, CafSegmentHash *hash1);
};

namespace PathUtil {
int ExtractFileName(const paf::string &path, paf::string &outName);
int ReplaceExtension(const paf::string &name, const paf::string &newExt, paf::string &outName);
}

/* Multipart form-data builder */
enum FormPartType {
	FORM_PART_TEXT = 0,
	FORM_PART_FILE = 1,
	FORM_PART_BUFFER = 2
};

struct MultipartPart {
	MultipartPart() : type(FORM_PART_TEXT) {}

	int type;
	paf::string name;
	paf::string filename;
	paf::string value;
	paf::common::SharedPtr<paf::Buffer> buffer;
};

class MultipartFormData {
public:
	MultipartFormData();

	int AddTextPart(const paf::string &name, const paf::string &filename,
			const paf::string &text);
	int AddFilePart(const paf::string &name, const paf::string &filename,
			const paf::string &filePath);
	int AddBufferPart(const paf::string &name, const paf::string &filename,
			  paf::common::SharedPtr<paf::Buffer> buffer);

	size_t GetPartCount() const;
	int GetPartType(size_t index, int *outType) const;
	int GetPartName(size_t index, paf::string *outName) const;
	int GetPartFilename(size_t index, paf::string *outFilename) const;
	int GetPartText(size_t index, paf::string *outText) const;
	int GetPartFilePath(size_t index, paf::string *outFilePath) const;
	int GetPartBuffer(size_t index, paf::common::SharedPtr<paf::Buffer> *outBuffer) const;

private:
	paf::vector<MultipartPart> m_parts;
};

/* HTTP client wrapper supporting cancellation via StateCheck */
class HttpConnectionManager : public StateCheck {
public:
	HttpConnectionManager();
	virtual ~HttpConnectionManager() {}
	virtual int IsReady();

	void Cancel();
	int ComputeMultipartSize(const MultipartFormData &form) const;
	int Get(const paf::string &url, int *statusCode,
		paf::common::SharedPtr<paf::Buffer> *responseBody, const char *authHeader);
	int PostMultipart(const paf::string &url, const MultipartFormData &form,
			  IProgressObserver *observer, int *statusCode,
			  paf::common::SharedPtr<paf::Buffer> *responseBody,
			  const char *authHeader);

private:
	int ReceiveBody(void *transaction, int *statusCode,
			paf::common::SharedPtr<paf::Buffer> *responseBody);
	int SendBufferPart(void *transaction, IProgressObserver *observer,
			   const paf::string &name, const paf::string &filename,
			   paf::common::SharedPtr<paf::Buffer> buffer);
	int SendFilePart(void *transaction, IProgressObserver *observer,
			 const paf::string &name, const paf::string &filename,
			 const paf::string &filePath);
	int SendTextPart(void *transaction, IProgressObserver *observer,
			 const paf::string &name, const paf::string &filename,
			 const paf::string &text);

	paf::thread::Mutex m_cancelMutex;
	bool m_canceled;
};

/* Crash summary and CDN/RCR configuration filter */
class CrashSummary {
public:
	CrashSummary();

	int DecryptFromBuffer(paf::common::SharedPtr<paf::Buffer> encrypted,
			      CafCryptoHelper *crypto, int keySelect, int cipherMode,
			      const void *iv, const void *expectedDigest);
	int EncodeQueryParam(CafCryptoHelper *crypto, int cipherMode, const void *iv,
			     paf::string *outHex);

	uint32_t m_magic;
	uint32_t m_version;
	uint32_t m_fwVersion;
	uint32_t m_appVersion;
	uint32_t m_stopReason;
	uint64_t m_pc;
	uint64_t m_lr;
	uint8_t m_pcModuleFingerprint[20];
	uint8_t m_lrModuleFingerprint[20];
	uint32_t m_extraFlags;
};

class HostnameResolver {
public:
	int ResolveCdnHostname(CafCryptoHelper *crypto, paf::string *outHostname);
	int ResolveRcrHostname(CafCryptoHelper *crypto, paf::string *outHostname);
};

class ConfigFilter {
public:
	static int ShouldSkipUpload(paf::common::SharedPtr<paf::Buffer> configBuf,
				    CafCryptoHelper *crypto, const CrashSummary &summary,
				    const paf::string &titleId);
};

/* Background uploader thread and base uploader */
class UploaderThread : public paf::thread::Thread {
public:
	UploaderThread(IUploaderTask *task);
	virtual ~UploaderThread() {}
	virtual void EntryFunction();

private:
	IUploaderTask *m_task;
};

class UploaderBase : public ICorefileUploader, protected IUploaderTask, protected IProgressObserver {
public:
	UploaderBase();
	virtual ~UploaderBase();

	virtual int Start(const UploadRequest *request);
	virtual int Cancel();
	virtual void GetStatus(UploadStatus *status);

protected:
	void BeginProgress(uint32_t totalBytes);
	void AdvanceProgress(uint32_t deltaBytes);
	void SetDone();
	void SetError(int errorCode);
	static uint32_t GetCurrentTimeSec();

	paf::string m_corefilePath;
	paf::string m_titleId;
	paf::string m_comment;
	HttpConnectionManager m_http;
	UploaderThread *m_thread;
	UploadStatus m_status;
	paf::thread::Mutex m_statusMutex;
	uint32_t m_totalBytes;
	uint32_t m_sentBytes;
	uint32_t m_startTimeSec;
};

class DevCorefileUploader : public UploaderBase {
public:
	DevCorefileUploader();
	virtual ~DevCorefileUploader();

	virtual int Start(const UploadRequest *request);

protected:
	virtual void Execute();
	virtual void OnProgress(uint32_t bytesSent);

private:
	int DoUpload();
};

class RetailCorefileUploader : public UploaderBase {
public:
	RetailCorefileUploader();
	virtual ~RetailCorefileUploader();

	virtual int Start(const UploadRequest *request);

protected:
	virtual void Execute();
	virtual void OnProgress(uint32_t bytesSent);

private:
	int DoUpload();
	int LoadCrashReportCaf(CafCryptoHelper *crypto);
	int ReadCafHeader1(paf::common::SharedPtr<paf::File> file, CafCryptoHelper *crypto,
			   CafHeader *header, CafSegmentInfo *seg0, CafSegmentHash *hash0);
	int ReadCafHeader2(paf::common::SharedPtr<paf::File> file, CafCryptoHelper *crypto,
			   CafHeader *header, CafSegmentInfo *seg0, CafSegmentHash *hash0,
			   CafSegmentInfo *seg1, CafSegmentHash *hash1);
	int ReadCrashSummary(paf::common::SharedPtr<paf::File> file, uint64_t offset,
			     uint32_t size, CafCryptoHelper *crypto, int keySelect,
			     int cipherMode, const void *iv, const void *expectedDigest,
			     CrashSummary *outSummary);
	int BuildUploadForm(CafCryptoHelper *crypto, MultipartFormData *form,
			    uint32_t keySelect, int cipherMode, const void *iv);
	int FetchConfig(const paf::string &cdnHost, const paf::string &logParam,
			int *statusCode, paf::common::SharedPtr<paf::Buffer> *configBody);
	int RequestPermission(const paf::string &rcrHost, CafCryptoHelper *crypto,
			      int *statusCode);
	int UploadCorefile(const paf::string &rcrHost, const paf::string &logParam,
			   const MultipartFormData &form, bool isProduct, int *statusCode);
};

#endif
