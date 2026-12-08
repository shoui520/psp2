/*
 * backup_restore_codec.cpp: the compress, decompress, encrypt and decrypt stage threads
 * (0x81003284-0x8100405C). The image is zlib 1.2.5's deflate stream, cut into 0x8000-byte
 * chunks that each carry a SHA-256 hash and are encrypted with AES-256-CBC by the DMAC5.
 */
#include <stddef.h>
#include <scetypes.h>
#include <libkernel/libkernel.h>
#include <libsha256.h>
#include <ss_mgr/ss_mgr.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <zlib.h>

#include "backup_restore_internal.h"

#define CODEC_CHUNK_SIZE	0x8000
#define CODEC_HASH_SIZE		SCE_SHA256_DIGEST_SIZE
#define CODEC_IV_SIZE		0x10
#define CODEC_FOOTER_SIZE	0x10
#define CODEC_ALIGN		0x40
#define CODEC_DEFLATE_STATE_SIZE	5828	/* zlib 1.2.5's deflate_state */

#define DMAC5_COMMAND_AES_CBC_ENC	9
#define DMAC5_COMMAND_AES_CBC_DEC	10
#define DMAC5_COMMAND_SHA256		0x13
#define DMAC5_HASH_FLAG_FIRST		0x400
#define DMAC5_HASH_FLAG_CONTINUE	0x800
#define BACKUP_KEY_ID			0x10000
#define BACKUP_KEY_ID_ZERO		0x10001

/* the salt hashed after the backup key */
static const char s_keySalt[] = "Sri Jayewardenepura Kotte";

static int s_deflateStateUsed = 0;
static bool s_hashStarted = false;

static char s_outBuf[CODEC_CHUNK_SIZE];
static char s_deflateState[CODEC_DEFLATE_STATE_SIZE];
static char s_copyBuf[CODEC_CHUNK_SIZE];
static char s_inBuf[CODEC_CHUNK_SIZE];
static unsigned char s_aesKey[CODEC_HASH_SIZE];
/* the CBC chaining value the DMAC5 updates, the AES key, its size and its key slot */
static unsigned char s_iv[CODEC_IV_SIZE];
static const void *s_key;
static SceSize s_keyBits;
static int s_keyId;
static SceSblDmac5HashTransformContext s_hashContext;
static SceSblDmac5HashTransformContext s_hashResultContext;
static char s_cryptBufStorage[CODEC_CHUNK_SIZE + CODEC_HASH_SIZE + CODEC_FOOTER_SIZE + CODEC_ALIGN];

static SceSize alignUp(SceSize value, SceSize align)
{
	return (value + align - 1) / align * align;
}

/* the chunk being encrypted or decrypted, 64-byte aligned for the DMAC5 */
static char *s_cryptBuf = (char *)alignUp((SceSize)s_cryptBufStorage, CODEC_ALIGN);


/* a zlib error as one of ours */
static inline int codecZlibError(int err)
{
	switch (err) {
	case Z_OK:
		return 0;
	case Z_ERRNO:
		return SCE_BACKUP_RESTORE_ERROR_ZLIB_ERRNO;
	case Z_STREAM_ERROR:
		return SCE_BACKUP_RESTORE_ERROR_ZLIB_STREAM;
	case Z_DATA_ERROR:
		return SCE_BACKUP_RESTORE_ERROR_ZLIB_DATA;
	case Z_MEM_ERROR:
		return SCE_BACKUP_RESTORE_ERROR_ZLIB_MEM;
	case Z_BUF_ERROR:
		return SCE_BACKUP_RESTORE_ERROR_ZLIB_BUF;
	case Z_VERSION_ERROR:
		return SCE_BACKUP_RESTORE_ERROR_ZLIB_VERSION;
	default:
		return err;
	}
}

static voidpf _zalloc(voidpf opaque, uInt items, uInt size)
{
	(void)opaque;
	if (items == 1 && size == CODEC_DEFLATE_STATE_SIZE) {
		BACKUP_RESTORE_ASSERT(s_deflateStateUsed == 0);
		s_deflateStateUsed = 1;
		return s_deflateState;
	}
	return sce_paf_malloc(items * size);
}

static void _zfree(voidpf opaque, voidpf address)
{
	(void)opaque;
	if (address == s_deflateState) {
		BACKUP_RESTORE_ASSERT(s_deflateStateUsed == 1);
		s_deflateStateUsed = 0;
	} else {
		sce_paf_free(address);
	}
}

int deflateStage(SceSize argSize, void *argp)
{
	int status;
	CodecArg *arg = *(CodecArg **)argp;
	Pipe *in = arg->in;
	Pipe *out = arg->out;
	z_stream strm;
	SceSize readSize;
	int flush;
	int ret;

	(void)argSize;
	strm.zalloc = _zalloc;
	strm.zfree = _zfree;
	strm.opaque = NULL;
	ret = deflateInit(&strm, Z_DEFAULT_COMPRESSION);
	if (ret != Z_OK) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		do {
			ret = in->read2(s_inBuf, CODEC_CHUNK_SIZE, &readSize);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				goto end;
			}
			strm.next_in = (Bytef *)s_inBuf;
			strm.avail_in = readSize;
			flush = readSize != 0 ? Z_NO_FLUSH : Z_FINISH;
			do {
				strm.avail_out = CODEC_CHUNK_SIZE;
				strm.next_out = (Bytef *)s_outBuf;
				ret = deflate(&strm, flush);
				BACKUP_RESTORE_ASSERT(ret != Z_STREAM_ERROR);
				status = out->write2(s_outBuf, CODEC_CHUNK_SIZE - strm.avail_out, NULL);
				if (status != 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					ret = status;
					goto end;
				}
			} while (strm.avail_out == 0);
			BACKUP_RESTORE_ASSERT(strm.avail_in == 0);
		} while (flush != Z_FINISH);
		BACKUP_RESTORE_ASSERT(ret == Z_STREAM_END);
end:
		deflateEnd(&strm);
	}
	if (ret == Z_STREAM_END)
		ret = Z_OK;
	ret = codecZlibError(ret);
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			in->setStatus(PIPE_STATUS_CLOSED, ret);
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

int compressCopyStage(SceSize argSize, void *argp)
{
	int status;
	CodecArg *arg = *(CodecArg **)argp;
	Pipe *in = arg->in;
	Pipe *out = arg->out;
	SceSize readSize;
	int ret;

	(void)argSize;
	while ((ret = in->read(s_copyBuf, CODEC_CHUNK_SIZE, &readSize)) == 0) {
		if (readSize == 0)
			goto end;
		ret = out->write2(s_copyBuf, readSize, NULL);
		if (ret != 0)
			break;
	}
	BACKUP_RESTORE_PRINT_ERROR();
end:
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			in->setStatus(PIPE_STATUS_CLOSED, ret);
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		ret = out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

int Compress(SceSize argSize, void *argp)
{
	CodecArg *arg = *(CodecArg **)argp;

	switch (arg->mode) {
	case CODEC_MODE_ZLIB:
		return deflateStage(argSize, argp);
	case CODEC_MODE_NONE:
		return compressCopyStage(argSize, argp);
	default:
		BACKUP_RESTORE_ASSERT(0);
	}
}

int inflateStage(SceSize argSize, void *argp)
{
	int status;
	CodecArg *arg = *(CodecArg **)argp;
	Pipe *in = arg->in;
	Pipe *out = arg->out;
	z_stream strm;
	SceSize readSize;
	int ret;

	(void)argSize;
	strm.zalloc = _zalloc;
	strm.zfree = _zfree;
	strm.opaque = NULL;
	strm.avail_in = 0;
	strm.next_in = Z_NULL;
	ret = inflateInit(&strm);
	if (ret != Z_OK) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		do {
			ret = in->read(s_inBuf, CODEC_CHUNK_SIZE, &readSize);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				break;
			}
			if (readSize == 0)
				break;
			strm.next_in = (Bytef *)s_inBuf;
			strm.avail_in = readSize;
			do {
				strm.avail_out = CODEC_CHUNK_SIZE;
				strm.next_out = (Bytef *)s_outBuf;
				ret = inflate(&strm, Z_NO_FLUSH);
				BACKUP_RESTORE_ASSERT(ret != Z_STREAM_ERROR);
				switch (ret) {
				case Z_NEED_DICT:
					ret = Z_DATA_ERROR;
					/* fall through */
				case Z_DATA_ERROR:
				case Z_MEM_ERROR:
					BACKUP_RESTORE_PRINT_ERROR();
					goto end;
				}
				ret = out->write2(s_outBuf, CODEC_CHUNK_SIZE - strm.avail_out, NULL);
				if (ret != 0) {
					BACKUP_RESTORE_PRINT_ERROR();
					goto end;
				}
			} while (strm.avail_out == 0);
		} while (ret != Z_STREAM_END);
end:
		inflateEnd(&strm);
	}
	if (ret == Z_STREAM_END)
		ret = Z_OK;
	ret = codecZlibError(ret);
	if (ret == SCE_BACKUP_RESTORE_ERROR_ZLIB_DATA) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
	}
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			in->setStatus(PIPE_STATUS_CLOSED, ret);
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		ret = out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

int decompressCopyStage(SceSize argSize, void *argp)
{
	int status;
	CodecArg *arg = *(CodecArg **)argp;
	Pipe *in = arg->in;
	Pipe *out = arg->out;
	SceSize readSize;
	int ret;

	(void)argSize;
	while ((ret = in->read(s_inBuf, CODEC_CHUNK_SIZE, &readSize)) == 0) {
		if (readSize == 0)
			goto end;
		ret = out->write2(s_inBuf, readSize, NULL);
		if (ret != 0)
			break;
	}
	BACKUP_RESTORE_PRINT_ERROR();
end:
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			in->setStatus(PIPE_STATUS_CLOSED, ret);
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		ret = out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

int Decompress(SceSize argSize, void *argp)
{
	CodecArg *arg = *(CodecArg **)argp;

	switch (arg->mode) {
	case CODEC_MODE_ZLIB:
		return inflateStage(argSize, argp);
	case CODEC_MODE_NONE:
		return decompressCopyStage(argSize, argp);
	default:
		BACKUP_RESTORE_ASSERT(0);
	}
}

/* the AES key: SHA-256 of the backup key and the salt */
static void deriveKey(const void *key, SceSize keySize, const char *salt)
{
	SceSha256Context ctx;

	sceSha256BlockInit(&ctx);
	sceSha256BlockUpdate(&ctx, key, keySize);
	sceSha256BlockUpdate(&ctx, salt, sce_paf_strlen(salt));
	sceSha256BlockResult(&ctx, s_aesKey);
}

/* the cipher state for a new stream under the derived key */
static void codecSetKey(int keyMode)
{
	s_key = s_aesKey;
	s_keyBits = 256;
	sce_paf_memset(s_iv, 0, sizeof(s_iv));
	s_keyId = keyMode == 1 ? BACKUP_KEY_ID_ZERO : BACKUP_KEY_ID;
}

/* AES-256-CBC in place on the DMAC5, chained through s_iv */
static int codecCrypt(char *buf, SceSize size, int command)
{
	SceSblDmac5EncDecParam param;
	int ret;

	BACKUP_RESTORE_ASSERT(((SceUIntPtr)buf & 0xF) == 0);
	BACKUP_RESTORE_ASSERT((size & 0xF) == 0);
	param.src = buf;
	param.dst = buf;
	param.length = size;
	param.key = s_key;
	param.keysize = s_keyBits;
	param.iv = s_iv;
	ret = sceSblDmac5EncDecKeyGen(&param, s_keyId, command);
	if (ret != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

/* the SHA-256 of everything hashed so far, the chunk at data included */
static int codecHash(const void *data, SceSize size, void *digest)
{
	SceSblDmac5HashTransformParam resultParam;
	SceSblDmac5HashTransformParam param;
	char resultBuf[CODEC_HASH_SIZE + 3];
	unsigned char *result = (unsigned char *)(((SceUIntPtr)resultBuf + 3) & ~(SceUIntPtr)3);
	SceUInt32 flags;
	SceUInt32 resultFlags;
	int ret;

	BACKUP_RESTORE_ASSERT(((SceUIntPtr)data & (CODEC_ALIGN - 1)) == 0);
	BACKUP_RESTORE_ASSERT(digest != NULL);
	flags = DMAC5_HASH_FLAG_FIRST | DMAC5_HASH_FLAG_CONTINUE;
	resultFlags = DMAC5_HASH_FLAG_CONTINUE;
	if (!s_hashStarted) {
		s_hashStarted = true;
		flags = DMAC5_HASH_FLAG_FIRST;
		resultFlags = 0;
	}
	sce_paf_memcpy(&s_hashResultContext, &s_hashContext, sizeof(s_hashContext));
	param.length = size;
	param.src = data;
	param.dst = NULL;
	param.key = NULL;
	param.keysize = 0;
	param.ctx = &s_hashContext;
	ret = sceSblDmac5HashTransformForUser(&param, DMAC5_COMMAND_SHA256, flags);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	resultParam.src = data;
	resultParam.dst = result;
	resultParam.length = size;
	resultParam.key = NULL;
	resultParam.keysize = 0;
	resultParam.ctx = &s_hashResultContext;
	ret = sceSblDmac5HashTransformForUser(&resultParam, DMAC5_COMMAND_SHA256, resultFlags);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	sce_paf_memcpy(digest, result, CODEC_HASH_SIZE);
	return 0;
}

int Encrypt(SceSize argSize, void *argp)
{
	int status;
	SceSize readSize;
	int zeroKey = 0;
	CipherArg *arg = *(CipherArg **)argp;
	Pipe *in = arg->in;
	const void *key = arg->key;
	SceSize keySize = arg->keySize;
	void *ivOut = arg->iv;
	Pipe *out = arg->out;
	SceUInt32 padding;
	SceUInt64 totalSize;
	SceUInt64 offset;
	SceSize size;
	char *buf;
	bool last;
	int ret;

	(void)argSize;
	backupRestoreGetBackupKeyMode(&zeroKey);
	s_hashStarted = false;
	if (zeroKey == 1) {
		unsigned char zero[0x100];

		sce_paf_memset(zero, 0, sizeof(zero));
		deriveKey(zero, keySize, s_keySalt);
	} else {
		deriveKey(key, keySize, s_keySalt);
	}
	codecSetKey(zeroKey);

	/* the first block is a random IV, encrypted under the zero one */
	ret = sceKernelGetRandomNumber(s_cryptBuf, CODEC_IV_SIZE);
	BACKUP_RESTORE_ASSERT(ret == 0);
	if (ivOut != NULL)
		sce_paf_memcpy(ivOut, s_cryptBuf, CODEC_IV_SIZE);
	ret = codecCrypt(s_cryptBuf, CODEC_IV_SIZE, DMAC5_COMMAND_AES_CBC_ENC);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto end;
	}
	ret = out->write2(s_cryptBuf, CODEC_IV_SIZE, NULL);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto end;
	}

	/* then each chunk with the running hash after it; the last one padded, with the footer */
	for (offset = CODEC_IV_SIZE; ; offset += size) {
		buf = s_cryptBuf;
		ret = in->read2(buf, CODEC_CHUNK_SIZE, &readSize);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
		if (readSize == 0)
			goto end;
		last = !in->waitData(1);
		ret = codecHash(buf, readSize, s_cryptBuf + readSize);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
		size = readSize + CODEC_HASH_SIZE;
		if (last) {
			buf = s_cryptBuf;
			totalSize = offset;
			padding = 0;
			if ((size & 0xF) != 0) {
				padding = 0x10 - (size & 0xF);
				size += padding;
			}
			sce_paf_memcpy(buf + size, &padding, sizeof(padding));
			totalSize += size + CODEC_FOOTER_SIZE;
			sce_paf_memcpy(buf + size + 8, &totalSize, sizeof(totalSize));
			size += CODEC_FOOTER_SIZE;
		}
		ret = codecCrypt(s_cryptBuf, size, DMAC5_COMMAND_AES_CBC_ENC);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
		ret = out->write2(s_cryptBuf, size, NULL);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
	}
end:
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			in->setStatus(PIPE_STATUS_CLOSED, ret);
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		ret = out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

int Decrypt(SceSize argSize, void *argp)
{
	int status;
	SceSize readSize;
	int zeroKey = 0;
	CipherArg *arg = *(CipherArg **)argp;
	Pipe *in = arg->in;
	const void *key = arg->key;
	SceSize keySize = arg->keySize;
	const void *ivExpected = arg->iv;
	Pipe *out = arg->out;
	SceUInt32 padding;
	SceUInt64 totalSize;
	unsigned char digest[CODEC_HASH_SIZE];
	SceUInt64 offset;
	SceSize request;
	SceSize dataSize;
	const void *hash;
	char *buf;
	bool last;
	int ret;

	(void)argSize;
	backupRestoreGetBackupKeyMode(&zeroKey);
	s_hashStarted = false;
	if (zeroKey == 1) {
		unsigned char zero[0x100];

		sce_paf_memset(zero, 0, sizeof(zero));
		deriveKey(zero, keySize, s_keySalt);
	} else {
		deriveKey(key, keySize, s_keySalt);
	}
	codecSetKey(zeroKey);

	ret = in->read2(s_cryptBuf, CODEC_IV_SIZE, &readSize);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto end;
	}
	offset = readSize;
	ret = codecCrypt(s_cryptBuf, CODEC_IV_SIZE, DMAC5_COMMAND_AES_CBC_DEC);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto end;
	}
	if (ivExpected != NULL && sce_paf_memcmp(ivExpected, s_cryptBuf, CODEC_IV_SIZE) != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
		goto end;
	}
	for (;;) {
		request = CODEC_CHUNK_SIZE + CODEC_HASH_SIZE;
		last = false;
		if (!in->waitData(CODEC_CHUNK_SIZE + CODEC_HASH_SIZE + CODEC_FOOTER_SIZE + 1)) {
			last = true;
			request = CODEC_CHUNK_SIZE + CODEC_HASH_SIZE + CODEC_FOOTER_SIZE;
		}
		ret = in->read2(s_cryptBuf, request, &readSize);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
		offset += readSize;
		if (readSize == 0)
			goto end;
		if ((readSize & 0xF) != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
			goto end;
		}
		ret = codecCrypt(s_cryptBuf, readSize, DMAC5_COMMAND_AES_CBC_DEC);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
		if (last) {
			buf = s_cryptBuf;
			sce_paf_memcpy(&padding, buf + readSize - CODEC_FOOTER_SIZE, sizeof(padding));
			sce_paf_memcpy(&totalSize, buf + readSize - 8, sizeof(totalSize));
			readSize = readSize - padding - CODEC_FOOTER_SIZE;
			if (totalSize != offset) {
				BACKUP_RESTORE_PRINT_ERROR();
				ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
				goto end;
			}
		}
		if (readSize <= CODEC_HASH_SIZE) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
			goto end;
		}
		dataSize = readSize - CODEC_HASH_SIZE;
		buf = s_cryptBuf;
		hash = buf + dataSize;
		ret = codecHash(buf, dataSize, digest);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
		if (sce_paf_memcmp(hash, digest, CODEC_HASH_SIZE) != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = SCE_BACKUP_RESTORE_ERROR_MISMATCH;
			goto end;
		}
		ret = out->write2(buf, dataSize, NULL);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto end;
		}
	}
end:
	if (ret != 0) {
		in->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			in->setStatus(PIPE_STATUS_CLOSED, ret);
		out->getStatus(&status, NULL);
		if (status == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		ret = out->setStatus(PIPE_STATUS_EOF, 0);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}
