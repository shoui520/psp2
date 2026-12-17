#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/string.h>
#include <file/localfile.h>

extern "C" {
int32_t gamedataPsvGenSeed(void *outSeed);
int32_t gamedataPsvHmacInit(void *ctx, int32_t mode, const void *seed);
int32_t gamedataPsvHmacUpdate(void *ctx, uint64_t len, const void *buf);
int32_t gamedataPsvHmacFinal(void *ctx, void *outMac);
}

struct PsvHeader {
	uint32_t magic;
	uint32_t version;
	uint8_t seed[20];
	uint8_t hash[20];
	uint32_t signatureType;
	uint32_t saveType;
};

struct PsvMetadata {
	uint32_t metaSize;
	uint32_t saveType;
	uint32_t totalSize;
	uint32_t dataOffset;
	uint32_t dataSize;
};

struct PsvPs1Entry {
	uint32_t fields[14];
};

__attribute__((noinline))
int32_t gamedataPsvParseHeader(void *buf, PsvHeader **outHdr,
			       PsvMetadata **outMeta, PsvPs1Entry **outEntry,
			       uint64_t *outHeaderSize)
{
	if (buf == NULL)
		return (int32_t)0x80AF008F;
	if (outHdr == NULL)
		return (int32_t)0x80AF008F;
	if (outMeta == NULL)
		return (int32_t)0x80AF008F;
	if (outEntry == NULL)
		return (int32_t)0x80AF008F;

	if (outHeaderSize != NULL)
		*outHeaderSize = (*outMeta)->metaSize + 0x70;

	uint8_t *base = static_cast<uint8_t *>(buf);
	*outHdr = reinterpret_cast<PsvHeader *>(base);
	*outMeta = reinterpret_cast<PsvMetadata *>(base + sizeof(PsvHeader));
	*outEntry = reinterpret_cast<PsvPs1Entry *>(base + sizeof(PsvHeader) + (*outMeta)->metaSize);
	return 0;
}

__attribute__((noinline))
int32_t gamedataPsvInitHeaderPointers(void *buf, PsvHeader **outHdr,
				      PsvMetadata **outMeta, PsvPs1Entry **outEntry,
				      uint64_t *outHeaderSize)
{
	if (buf == NULL)
		return (int32_t)0x80AF008F;
	if (outHdr == NULL)
		return (int32_t)0x80AF008F;
	if (outMeta == NULL)
		return (int32_t)0x80AF008F;
	if (outEntry == NULL)
		return (int32_t)0x80AF008F;

	if (outHeaderSize != NULL)
		*outHeaderSize = sizeof(PsvHeader) + sizeof(PsvMetadata) + sizeof(PsvPs1Entry);

	uint8_t *base = static_cast<uint8_t *>(buf);
	*outHdr = reinterpret_cast<PsvHeader *>(base);
	*outMeta = reinterpret_cast<PsvMetadata *>(base + sizeof(PsvHeader));
	*outEntry = reinterpret_cast<PsvPs1Entry *>(base + sizeof(PsvHeader) + sizeof(PsvMetadata));
	return 0;
}

int32_t gamedataPsvSignFile(const char *path, void *workBuf, uint32_t workBufSize,
			    uint8_t typeFlag, void *outHash, uint8_t writeHash)
{
	int32_t hmacMode = (typeFlag != 1) ? 1 : 0;
	uint8_t seed[20];
	uint8_t mac[20];
	uint8_t hmacCtx[208];

	int32_t ret = gamedataPsvGenSeed(seed);
	if (ret != 0)
		return ret;

	int32_t err = 0;
	ret = gamedataPsvHmacInit(hmacCtx, hmacMode, seed);
	if (ret != 0)
		return ret;

	err = 0;
	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 3, 0x186, &err);
	if (err < 0)
		return err;

	paf::LocalFileStat st;
	err = paf::LocalFile::Getstat(path, &st);
	if (err < 0) {
		file->Close();
		return err;
	}

	int64_t seekPos = file->Seek(8, SCE_SEEK_SET);
	if (seekPos < 0) {
		file->Close();
		err = (int32_t)seekPos;
		return (int32_t)seekPos;
	}
	if (seekPos != 8)
		return -3;

	int32_t written = file->Write(seed, sizeof(seed));
	if (written < 0) {
		err = written;
		file->Close();
		return err;
	}
	if (written != (int32_t)sizeof(seed)) {
		file->Close();
		return -4;
	}

	int32_t result = 0;
	seekPos = file->Seek(0, SCE_SEEK_SET);
	if (seekPos < 0) {
		file->Close();
		err = (int32_t)seekPos;
		return (int32_t)seekPos;
	}
	if (seekPos != 0)
		return -5;

	uint32_t chunkSize = (uint32_t)st.st_size;
	if (workBufSize < (uint64_t)st.st_size)
		chunkSize = workBufSize;

	uint64_t totalRead = 0;
	for (;;) {
		int32_t readBytes = file->Read(workBuf, chunkSize);
		if (readBytes < 0) {
			err = readBytes;
			goto cleanup;
		}
		if (readBytes != (int32_t)chunkSize) {
			err = -6;
			goto cleanup;
		}
		err = gamedataPsvHmacUpdate(hmacCtx, (uint64_t)readBytes, workBuf);
		if (err != 0)
			goto cleanup;
		totalRead += (uint64_t)readBytes;
		if (totalRead == (uint64_t)st.st_size)
			break;
		if ((uint64_t)st.st_size - totalRead < (uint64_t)chunkSize)
			chunkSize = (uint32_t)((uint64_t)st.st_size - totalRead);
	}

	err = gamedataPsvHmacFinal(hmacCtx, mac);
	if (err == 0) {
		if (outHash != NULL)
			sce_paf_memcpy(outHash, mac, sizeof(mac));

		if (writeHash == 1) {
			int64_t macPos = file->Seek(28, SCE_SEEK_SET);
			if (macPos < 0) {
				err = (int32_t)macPos;
				goto cleanup;
			}
			if (macPos != 28)
				goto cleanup;
			int32_t macWritten = file->Write(mac, sizeof(mac));
			if (macWritten < 0) {
				err = macWritten;
				goto cleanup;
			}
			if (macWritten != (int32_t)sizeof(mac)) {
				err = -4;
				goto cleanup;
			}
		}
		file->Close();
		return result;
	}

cleanup:
	file->Close();
	return err;
}

int32_t gamedataPsvVerifyFile(const char *path, void *workBuf, uint32_t workBufSize,
			      uint8_t typeFlag)
{
	int32_t hmacMode = (typeFlag != 1) ? 1 : 0;
	int32_t result = 0;
	int32_t err = 0;

	paf::common::SharedPtr<paf::File> file = paf::LocalFile::Open(path, 1, 0, &err);
	if (err < 0)
		return err;

	paf::LocalFileStat st;
	err = paf::LocalFile::Getstat(path, &st);
	if (err < 0) {
		file->Close();
		return err;
	}

	PsvHeader hdr;
	sce_paf_memset(&hdr, 0, sizeof(hdr));
	int32_t readBytes = file->Read(&hdr, sizeof(hdr));
	if (readBytes < 0) {
		err = readBytes;
		goto cleanup;
	}
	if (readBytes != (int32_t)sizeof(hdr)) {
		err = -6;
		goto cleanup;
	}

	uint8_t seed[20];
	uint8_t calcMac[20];
	uint8_t storedMac[20];
	uint8_t hmacCtx[208];

	sce_paf_memcpy(seed, hdr.seed, sizeof(seed));
	sce_paf_memcpy(storedMac, hdr.hash, sizeof(storedMac));
	sce_paf_memset(hdr.hash, 0, sizeof(hdr.hash));

	err = gamedataPsvHmacInit(hmacCtx, hmacMode, seed);
	if (err < 0)
		goto cleanup;

	err = gamedataPsvHmacUpdate(hmacCtx, sizeof(hdr), &hdr);
	if (err != 0)
		goto cleanup;

	uint32_t chunkSize = (uint32_t)(st.st_size - sizeof(hdr));
	if (workBufSize < (uint64_t)(st.st_size - sizeof(hdr)))
		chunkSize = workBufSize;

	uint64_t totalRead = sizeof(hdr);
	for (;;) {
		int32_t n = file->Read(workBuf, chunkSize);
		if (n < 0) {
			err = n;
			goto cleanup;
		}
		if (n != (int32_t)chunkSize) {
			err = -6;
			goto cleanup;
		}
		err = gamedataPsvHmacUpdate(hmacCtx, (uint64_t)n, workBuf);
		if (err != 0)
			goto cleanup;
		totalRead += (uint64_t)n;
		if (totalRead == (uint64_t)st.st_size)
			break;
		if ((uint64_t)st.st_size - totalRead < (uint64_t)(int32_t)chunkSize)
			chunkSize = (uint32_t)((uint64_t)st.st_size - totalRead);
	}

	file->Close();
	err = gamedataPsvHmacFinal(hmacCtx, calcMac);
	if (err != 0)
		return err;

	if (sce_paf_memcmp(calcMac, storedMac, sizeof(calcMac)) != 0)
		return -1;

	return result;

cleanup:
	file->Close();
	return err;
}

int32_t gamedataPsvBuildPs1Header(void *buf, uint32_t bufSize, uint64_t *outHeaderSize)
{
	if (buf == NULL)
		return -1;
	if (bufSize < 0x20000)
		return -1;
	if (outHeaderSize == NULL)
		return -1;

	*outHeaderSize = 0xDC;
	if ((uint64_t)bufSize < *outHeaderSize)
		return -1;

	*outHeaderSize = 0;

	PsvHeader *hdr = NULL;
	PsvMetadata *meta = NULL;
	PsvPs1Entry *entry = NULL;
	gamedataPsvInitHeaderPointers(buf, &hdr, &meta, &entry, outHeaderSize);

	int32_t ret = -1;
	if (hdr != NULL) {
		sce_paf_memset(hdr, 0, sizeof(PsvHeader));
		hdr->magic = 0x50535600;
		hdr->version = 0;
		ret = 0;
	}
	if (ret < 0)
		return ret;

	ret = -1;
	if (meta != NULL) {
		sce_paf_memset(meta, 0, sizeof(PsvMetadata));
		meta->metaSize = sizeof(PsvMetadata);
		meta->saveType = 1;
		meta->totalSize = 0x20000;
		ret = 0;
	}
	if (ret < 0)
		return ret;

	PsvPs1Entry emptyEntry;
	ret = -1;
	if (entry != NULL) {
		sce_paf_memcpy(entry, &emptyEntry, sizeof(PsvPs1Entry));
		ret = 0;
	}
	if (ret < 0)
		return ret;

	ret = -1;
	if (meta != NULL && entry != NULL) {
		meta->dataOffset = 0x84;
		meta->dataSize = 0x200;
		ret = 0;
	}
	if (ret < 0)
		return ret;

	return 0;
}

int32_t gamedataPsvWriteFromSrc(const char *srcPath, const char *dstPath,
				void *workBuf, uint32_t workBufSize,
				uint64_t headerOffset)
{
	int32_t err = 0;
	paf::common::SharedPtr<paf::File> srcFile = paf::LocalFile::Open(srcPath, 1, 0, &err);
	if (err < 0)
		return err;

	uint32_t bufPos = (uint32_t)headerOffset;
	int64_t srcSize = srcFile->GetFileSize();
	uint32_t totalRead = 0;
	uint8_t *bufBytes = static_cast<uint8_t *>(workBuf);

	do {
		if (srcSize == 0)
			break;

		int32_t toRead = (int32_t)(srcSize - totalRead);
		if (workBufSize - bufPos < (uint32_t)toRead)
			toRead = (int32_t)(workBufSize - bufPos);

		int32_t readBytes = srcFile->Read(bufBytes + bufPos, (uint32_t)toRead);
		if (readBytes < 0) {
			srcFile->Close();
			return readBytes;
		}
		if (readBytes != toRead) {
			srcFile->Close();
			return -6;
		}

		totalRead += (uint32_t)readBytes;
		int32_t pad = 4 - (toRead % 4);
		if (toRead % 4 != 4 && pad != 4) {
			sce_paf_memset(bufBytes + bufPos + toRead, 0, (size_t)pad);
			toRead += pad;
		}
		bufPos += (uint32_t)toRead;

		if (bufPos == workBufSize) {
			paf::common::SharedPtr<paf::File> dstFile =
				paf::LocalFile::Open(dstPath, 0x602, 0x186, &err);
			if (err < 0) {
				srcFile->Close();
				return err;
			}
			int32_t written = dstFile->Write(workBuf, bufPos);
			if (written < 0) {
				dstFile->Close();
				srcFile->Close();
				return written;
			}
			if (written != (int32_t)bufPos) {
				dstFile->Close();
				srcFile->Close();
				return -4;
			}
			bufPos = 0;
		}
	} while ((int64_t)totalRead != srcSize);

	srcFile->Close();

	if (bufPos != 0) {
		paf::common::SharedPtr<paf::File> dstFile =
			paf::LocalFile::Open(dstPath, 0x602, 0x186, &err);
		if (err < 0)
			return err;

		int32_t written = dstFile->Write(workBuf, bufPos);
		if (written < 0) {
			dstFile->Close();
			return written;
		}
		if (written != (int32_t)bufPos) {
			dstFile->Close();
			return -4;
		}
	}

	return 0;
}

int32_t gamedataPsvLoadAndVerify(void *buf, uint32_t bufSize,
				 void **outDataPtr, uint32_t *outDataSize,
				 const char *psvPath)
{
	int32_t err = 0;
	int32_t ret = gamedataPsvVerifyFile(psvPath, buf, bufSize, 1);
	if (ret < 0)
		return ret;

	err = ret;
	paf::common::SharedPtr<paf::File> file;
	file = paf::LocalFile::Open(psvPath, 1, 0, &err);
	if (!file.get())
		return err;

	int64_t fileSize = file->GetFileSize();
	if (fileSize < 0) {
		file->Close();
		return (int32_t)fileSize;
	}
	if ((uint64_t)bufSize < (uint64_t)fileSize) {
		file->Close();
		return -6;
	}

	err = file->Read(buf, (uint32_t)fileSize);
	if (err < 0) {
		file->Close();
		return err;
	}
	if (err != (int32_t)fileSize) {
		file->Close();
		return -6;
	}

	file->Close();

	PsvHeader *hdr = NULL;
	PsvMetadata *meta = NULL;
	PsvPs1Entry *entry = NULL;
	err = gamedataPsvParseHeader(buf, &hdr, &meta, &entry, NULL);
	if (err >= 0) {
		*outDataPtr = static_cast<uint8_t *>(buf) + meta->dataOffset;
		*outDataSize = entry->fields[4];
	}
	return err;
}

int32_t gamedataPsvCreateFromFile(void *buf, uint32_t bufSize, int32_t unused,
				  const char *srcPath, const char *dstPath)
{
	(void)unused;
	uint64_t headerSize = 0;
	int32_t ret = gamedataPsvBuildPs1Header(buf, bufSize, &headerSize);
	if (ret < 0)
		return ret;

	ret = gamedataPsvWriteFromSrc(srcPath, dstPath, buf, bufSize, headerSize);
	if (ret < 0)
		return ret;

	return gamedataPsvSignFile(dstPath, buf, bufSize, 1, NULL, 1);
}

int32_t gamedataPsvEncodeSaveName(const char *src, char *dst, uint32_t dstSize)
{
	if (src == NULL)
		return -1;
	if (dst == NULL)
		return -1;

	size_t len = sce_paf_strlen(src);
	int32_t outLen = (int32_t)(2 * len) - 11;
	if (outLen < 0 || dstSize < (uint32_t)outLen)
		return -1;

	const char hexTable[16] = {
		'0', '1', '2', '3', '4', '5', '6', '7',
		'8', '9', 'A', 'B', 'C', 'D', 'E', 'F'
	};

	sce_paf_memcpy(dst, src, 12);
	int32_t pos = 12;
	if (len > 12) {
		const char *p = src + 12;
		char *q = dst + 12;
		size_t rem = len - 12;
		do {
			--rem;
			q[0] = hexTable[((uint8_t)*p) >> 4];
			pos += 2;
			char ch = *p++;
			q[1] = hexTable[ch & 0xF];
			q += 2;
		} while (rem != 0);
	}
	dst[pos] = '\0';
	return 0;
}
