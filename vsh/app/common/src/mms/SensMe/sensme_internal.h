/*
 * SceSensMe internal declarations: streams, media readers, SMFMF parser, classifier.
 */
#ifndef SENSME_INTERNAL_H
#define SENSME_INTERNAL_H

#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/ctype.h>
#include <std/math.h>

/* Avoid macro collisions with standard names */
#define SENSME_FOURCC(a, b, c, d) \
	(((uint32_t)(uint8_t)(a) << 24) | ((uint32_t)(uint8_t)(b) << 16) | \
	 ((uint32_t)(uint8_t)(c) << 8)  | ((uint32_t)(uint8_t)(d)))

namespace sensme {

/* Move-transfer ownership pointer (8 bytes: ptr + owned flag) */
template <typename T>
struct OwnPtr {
	T *ptr;
	bool owned;

	OwnPtr(T *p = NULL, bool own = true) : ptr(p), owned(own) {}

	OwnPtr(OwnPtr &other) : ptr(NULL) {
		bool origOwned = owned;
		ptr = other.ptr;
		owned = other.owned;
		other.ptr = NULL;
		other.owned = origOwned;
	}

	~OwnPtr() {
		reset();
	}

	void reset(T *p = NULL, bool own = true) {
		T *old = ptr;
		bool oldOwned = owned;
		ptr = p;
		owned = own;
		if (old != NULL && oldOwned)
			delete old;
	}

	void resetArray(T *p = NULL, bool own = true) {
		if (ptr != p) {
			if (ptr != NULL && owned) {
				T *old = ptr;
				ptr = NULL;
				delete[] old;
			}
			ptr = p;
			owned = own;
		}
	}

	void releaseArray() {
		if (ptr != NULL) {
			if (owned) {
				T *old = ptr;
				ptr = NULL;
				delete[] old;
			}
			ptr = NULL;
			owned = true;
		}
	}

	T *get() const { return ptr; }
};

/* Abstract output stream used by CopyTo / WriteHeader */
class OutputStream {
public:
	virtual ~OutputStream() {}
	virtual int32_t Write(const void *buf, uint32_t size) = 0;
};

/* Abstract input stream */
class InputStream {
public:
	virtual ~InputStream();
	virtual int32_t Read(void *buf, uint32_t size) = 0;
	virtual int32_t Seek(int32_t offset, int32_t origin) = 0;
	virtual int32_t Tell(uint32_t *outPos) = 0;
	virtual int32_t GetSize(uint32_t *outSize) = 0;
	virtual int32_t Close() = 0;
};

/* Buffered 64 KiB wrapper over an InputStream */
class BufferedInputStream : public InputStream {
public:
	BufferedInputStream(OwnPtr<InputStream> &src);
	virtual ~BufferedInputStream();
	virtual int32_t Read(void *buf, uint32_t size);
	virtual int32_t Seek(int32_t offset, int32_t origin);
	virtual int32_t Tell(uint32_t *outPos);
	virtual int32_t GetSize(uint32_t *outSize);
	virtual int32_t Close();

private:
	OwnPtr<InputStream> m_src;
	uint8_t *m_buf;
	uint32_t m_bufPos;
	uint32_t m_bufLen;
};

/* FILE-backed InputStream */
class FileInputStream : public InputStream {
public:
	FileInputStream();
	virtual ~FileInputStream();
	virtual int32_t Read(void *buf, uint32_t size);
	virtual int32_t Seek(int32_t offset, int32_t origin);
	virtual int32_t Tell(uint32_t *outPos);
	virtual int32_t GetSize(uint32_t *outSize);
	virtual int32_t Close();

	int32_t Open(const char *path);

private:
	void *m_fp;
	uint32_t m_size;
};

/* RAII guard restoring an InputStream's position on destruction */
class StreamPosGuard {
public:
	StreamPosGuard();
	~StreamPosGuard();
	int32_t Save(InputStream *stream);
	uint32_t GetPos() const { return m_pos; }

private:
	InputStream *m_stream;
	uint32_t m_pos;
};

int32_t CopyStream(OutputStream *dst, InputStream *src, uint32_t size);
int32_t SensMeSnprintf(char *buf, uint32_t size, const char *fmt, ...);

/* Reader callbacks */
typedef int32_t (*SmfmfCallback)(void *ctx, uint32_t offset, uint32_t size);
typedef int32_t (*PictureCallback)(void *ctx, uint32_t offset, uint32_t size, int32_t picType, int32_t mime);
typedef int32_t (*TagCallback)(void *ctx, const void *data, uint32_t size, int32_t tagId, int32_t encoding);
typedef int32_t (*UfidCallback)(void *ctx, uint32_t offset, uint32_t size);

/* Base media file reader (36 bytes) */
class MediaFileReader {
public:
	MediaFileReader();
	virtual ~MediaFileReader();
	virtual int32_t Close() = 0;
	virtual int32_t Parse() = 0;
	virtual int32_t ReadBytes(uint32_t offset, void *buf, uint32_t size) = 0;

	int32_t SetSmfmfCallback(SmfmfCallback cb, void *ctx);
	int32_t SetPictureCallback(PictureCallback cb, void *ctx);
	int32_t SetTagCallback(TagCallback cb, void *ctx);

protected:
	SmfmfCallback m_smfmfCb;
	void *m_smfmfCtx;
	PictureCallback m_picCb;
	void *m_picCtx;
	TagCallback m_tagCb;
	void *m_tagCtx;
	UfidCallback m_ufidCb;
	void *m_ufidCtx;
};

/* Shared GEOB / SMFMF payload header scanner (in sensme_wma.cpp) */
int32_t ParseSmfmfGeobHeader(InputStream *stream, int32_t availSize, int32_t *outPayloadSize, uint8_t skipDesc);
int32_t ScanSmfmfGeobPayload(InputStream *stream, int32_t availSize, int32_t *outPayloadSize);

/* ==================== ID3 classes ==================== */

class Id3TagHeader {
public:
	Id3TagHeader();
	~Id3TagHeader();
	int32_t Parse(InputStream *stream);
	int32_t GetVersionKind() const;
	uint32_t GetTagSize() const { return m_size; }
	uint32_t GetBodyOffset() const { return m_bodyOffset; }

private:
	uint8_t m_magic[3];
	uint8_t m_pad0;
	uint16_t m_version;
	uint8_t m_flags;
	uint8_t m_pad1;
	uint32_t m_size;
	uint32_t m_bodyOffset;
};

class Id3FrameHeader {
public:
	Id3FrameHeader();
	virtual ~Id3FrameHeader();
	virtual int32_t ReadHeader(InputStream *stream) = 0;
	virtual int32_t WriteHeader(OutputStream *stream, uint32_t size) = 0;
	virtual int32_t GetFrameKind() = 0;
	virtual uint32_t GetHeaderSize() = 0;

	int32_t WriteHeaderDefault(OutputStream *stream);
	uint32_t GetBodyOffset() const { return m_bodyOffset; }
	uint32_t GetBodySize() const { return m_bodySize; }

protected:
	uint32_t m_bodyOffset;
	uint32_t m_bodySize;
};

class Id3v22FrameHeader : public Id3FrameHeader {
public:
	Id3v22FrameHeader();
	virtual ~Id3v22FrameHeader();
	virtual int32_t ReadHeader(InputStream *stream);
	virtual int32_t WriteHeader(OutputStream *stream, uint32_t size);
	virtual int32_t GetFrameKind();
	virtual uint32_t GetHeaderSize();

private:
	uint8_t m_id[3];
};

class Id3v23FrameHeader : public Id3FrameHeader {
public:
	Id3v23FrameHeader();
	virtual ~Id3v23FrameHeader();
	virtual int32_t ReadHeader(InputStream *stream);
	virtual int32_t WriteHeader(OutputStream *stream, uint32_t size);
	virtual int32_t GetFrameKind();
	virtual uint32_t GetHeaderSize();

protected:
	uint8_t m_id[4];
	uint16_t m_flags;
};

class Id3v24FrameHeader : public Id3FrameHeader {
public:
	Id3v24FrameHeader();
	virtual ~Id3v24FrameHeader();
	virtual int32_t ReadHeader(InputStream *stream);
	virtual int32_t WriteHeader(OutputStream *stream, uint32_t size);
	virtual int32_t GetFrameKind();
	virtual uint32_t GetHeaderSize();

private:
	uint8_t m_id[4];
	uint16_t m_flags;
};

class Id3FrameBody {
public:
	Id3FrameBody(OwnPtr<Id3FrameHeader> &header);
	virtual ~Id3FrameBody();
	virtual uint32_t GetTotalSize();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	virtual int32_t Prepare(InputStream *stream);
	virtual int32_t CopyTo(InputStream *inStream, OutputStream *outStream);

protected:
	OwnPtr<Id3FrameHeader> m_header;
};

class Id3PicFrameBase : public Id3FrameBody {
public:
	Id3PicFrameBase(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime);
	virtual ~Id3PicFrameBase();
	uint8_t GetPicType() const { return m_picType; }
	int32_t GetMime() const { return m_mime; }

protected:
	uint8_t m_picType;
	int32_t m_mime;
};

class Id3v22PicFrame : public Id3PicFrameBase {
public:
	Id3v22PicFrame(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime);
	virtual ~Id3v22PicFrame();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class Id3ApicFrame : public Id3PicFrameBase {
public:
	Id3ApicFrame(OwnPtr<Id3FrameHeader> &header, uint8_t picType, int32_t mime);
	virtual ~Id3ApicFrame();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class Id3GeobFrame : public Id3FrameBody {
public:
	Id3GeobFrame(OwnPtr<Id3FrameHeader> &header);
	virtual ~Id3GeobFrame();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class Id3TextFrame : public Id3FrameBody {
public:
	Id3TextFrame(OwnPtr<Id3FrameHeader> &header, int32_t encoding);
	virtual ~Id3TextFrame();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
	int32_t GetEncoding() const { return m_encoding; }

private:
	int32_t m_encoding;
};

class Id3UfidFrame : public Id3FrameBody {
public:
	Id3UfidFrame(OwnPtr<Id3FrameHeader> &header);
	virtual ~Id3UfidFrame();
	virtual int32_t ParseBody(InputStream *stream, uint32_t *outOffset, uint32_t *outSize);
};

class ID3MediaFileReaderBase : public MediaFileReader {
public:
	ID3MediaFileReaderBase();
	virtual ~ID3MediaFileReaderBase();

protected:
	UfidCallback m_geobRawCb;
	void *m_geobRawCtx;
	UfidCallback m_txxxRawCb;
	void *m_txxxRawCtx;
};

class ID3MediaFileReader : public ID3MediaFileReaderBase {
public:
	ID3MediaFileReader(int32_t mode);
	virtual ~ID3MediaFileReader();
	virtual int32_t Close();
	virtual int32_t Parse();
	virtual int32_t ReadBytes(uint32_t offset, void *buf, uint32_t size);

	int32_t Open(OwnPtr<InputStream> &src);
	static int32_t Create(InputStream *stream, MediaFileReader **outReader, bool takeOwnership);

private:
	int32_t HandleUfidFrame(Id3FrameHeader *hdr);
	int32_t HandleTextFrame(Id3FrameHeader *hdr);
	int32_t HandlePicFrame(Id3FrameHeader *hdr);
	int32_t HandleGeobFrame(Id3FrameHeader *hdr);

	OwnPtr<InputStream> m_stream;
	Id3TagHeader m_header;
	int32_t m_mode;
};

int32_t Id3FrameKindToTagId(int32_t frameKind, bool allowSecondaryArtist);

/* ==================== MP4 / M4A / 3GP classes ==================== */

class MP4MediaFileReaderBase : public MediaFileReader {
public:
	MP4MediaFileReaderBase();
	virtual ~MP4MediaFileReaderBase();

protected:
	int32_t (*m_drmsCb)(void *);
	void *m_drmsCtx;
	int32_t (*m_alacCb)(void *);
	void *m_alacCtx;
	int32_t (*m_vmhdCb)(void *);
	void *m_vmhdCtx;
	int32_t (*m_smhdCb)(void *);
	void *m_smhdCtx;
	int32_t (*m_videoEntryCb)(void *, const void *);
	void *m_videoEntryCtx;
	int32_t (*m_audioEntryCb)(void *, const void *);
	void *m_audioEntryCtx;
	int32_t (*m_vprfCb)(void *, const void *);
	void *m_vprfCtx;
	int32_t (*m_aprfCb)(void *, const void *);
	void *m_aprfCtx;
	int32_t (*m_ftypCb)(void *, uint32_t, const uint32_t *, int32_t);
	void *m_ftypCtx;
};

class MP4MediaFileReader : public MP4MediaFileReaderBase {
public:
	MP4MediaFileReader();
	virtual ~MP4MediaFileReader();
	virtual int32_t Close();
	virtual int32_t ReadBytes(uint32_t offset, void *buf, uint32_t size);

	int32_t Open(OwnPtr<InputStream> &src);
	static int32_t Create(InputStream *stream, MediaFileReader **outReader, int32_t format, bool takeOwnership);

protected:
	int32_t ParseFtyp(class Mp4BoxHeader *hdr);
	int32_t ParseMoovTracks(class Mp4BoxHeader *hdr);
	int32_t ParseProfUuid(class Mp4BoxHeader *hdr);
	int32_t ParseProfChild(class Mp4BoxHeader *hdr);
	int32_t ParseVprf(class Mp4BoxHeader *hdr);
	int32_t ParseAprf(class Mp4BoxHeader *hdr);
	int32_t ParseTrak(class Mp4BoxHeader *hdr);
	int32_t ParseMdia(class Mp4BoxHeader *hdr);
	int32_t ParseMinf(class Mp4BoxHeader *hdr);
	int32_t ParseMinfChild(class Mp4BoxHeader *hdr);
	int32_t ParseStsd(class Mp4BoxHeader *hdr);
	int32_t ParseSampleEntry(class Mp4BoxHeader *hdr);
	int32_t ParseVideoSampleEntry(class Mp4BoxHeader *hdr);
	int32_t ParseAudioSampleEntry(class Mp4BoxHeader *hdr);

	OwnPtr<InputStream> m_stream;
	int32_t m_handlerType;
};

/* ==================== WMA / ASF classes ==================== */

class WMAMediaFileReaderBase : public MediaFileReader {
public:
	WMAMediaFileReaderBase();
	virtual ~WMAMediaFileReaderBase();
};

class WMAMediaFileReader : public WMAMediaFileReaderBase {
public:
	WMAMediaFileReader();
	virtual ~WMAMediaFileReader();
	virtual int32_t Close();
	virtual int32_t Parse();
	virtual int32_t ReadBytes(uint32_t offset, void *buf, uint32_t size);

	int32_t Open(OwnPtr<InputStream> &src);
	static int32_t Create(InputStream *stream, MediaFileReader **outReader, bool takeOwnership);

private:
	int32_t HandleHeaderObject(class AsfObjectHeader *obj);
	int32_t HandleContentDescObject(class AsfObjectHeader *obj);
	int32_t HandleExtContentDescObject(class AsfObjectHeader *obj);
	int32_t HandleHeaderExtObject(class AsfObjectHeader *obj);
	int32_t HandleMetaLibObject(class AsfObjectHeader *obj);
	int32_t HandleExtSmfmf(class AsfExtContentDesc *desc);
	int32_t HandleExtPicture(class AsfExtContentDesc *desc);
	int32_t HandleExtTag(class AsfExtContentDesc *desc);
	int32_t HandleMetaLibSmfmf(class AsfMetaLibDesc *desc);
	int32_t HandleMetaLibPicture(class AsfMetaLibDesc *desc);

	OwnPtr<InputStream> m_stream;
};

/* ==================== Classifier & SMFMF structures ==================== */

struct SensMeAnalysisData {
	int32_t bestSabi;       /* [0] */
	int32_t bpm;            /* [1] */
	int32_t stnmFlag;       /* [2] */
	uint32_t stnmValue;     /* [3] */
	int32_t stmo[10];       /* [4..13] */
	int32_t sthf[40];       /* [14..53] */
	int32_t stbf[36];       /* [54..89] */
};

struct SmfmfValidationItem {
	int32_t code;
	uint32_t offset;
	uint32_t param1;
	uint32_t param2;
};

typedef int32_t (*SmfmfReadCallback)(void *ctx, uint8_t *buf, int32_t size, uint32_t offset);

} /* namespace sensme */

#endif /* SENSME_INTERNAL_H */
