/*
 * NGP/kermit/src/application/factTest/pupUpdatePreCond.c
 *
 * Pre-condition parser & verifier for check_pre_cond.conf (validating front
 * and rear touch panel vendor/firmware/config/hardware revisions against up to
 * 100 CSV entries) for Sony's SDK 4.00 PlayStation Vita factory test app.
 */

#include "factTest.h"

#define PRECOND_MAX_ENTRIES   100u
#define PRECOND_MAX_FILESIZE  0x1000000u

#define PRECOND_ERR_NOENT     ((int)0x80010002)
#define PRECOND_ERR_IO        ((int)0x80010005)
#define PRECOND_ERR_NOMEM     ((int)0x8001000C)
#define PRECOND_ERR_INVAL     ((int)0x80010016)
#define PRECOND_ERR_OVERFLOW  ((int)0x8001001B)
#define PRECOND_ERR_FORMAT    ((int)0x8001002F)
#define PRECOND_ERR_MISMATCH  ((int)0x80010086)

typedef struct TouchPreCondEntry {
	SceInt32  port;
	SceUInt16 vendorId;
	SceUInt16 firmwareRev;
	SceUInt16 configRev;
	SceUInt8  hwVersion;
	SceUInt8  vendorInfo;
} TouchPreCondEntry;

static TouchPreCondEntry s_preCondEntries[PRECOND_MAX_ENTRIES];
static SceUInt32         s_preCondCount = 0;

static SceSize _boundedStrlen(const char *s, SceSize maxLen)
{
	SceSize n = 0;
	while (n < maxLen && s[n] != '\0')
		n++;
	return n;
}

static char *_getToken(char *cursor, SceSize lineRemain, char *outTok, SceSize *outLen)
{
	SceSize scanLen, tokLen;
	char *comma, *nl, *next;

	memset(outTok, 0, 11);
	if (cursor == SCE_NULL)
		return SCE_NULL;

	scanLen = _boundedStrlen(cursor, lineRemain);
	comma = (char *)memchr(cursor, ',', scanLen);
	nl    = (char *)memchr(cursor, '\n', scanLen);

	if (comma != SCE_NULL && (nl == SCE_NULL || comma < nl)) {
		tokLen = (SceSize)(comma - cursor);
		next   = comma + 1;
	} else if (nl != SCE_NULL) {
		tokLen = (SceSize)(nl - cursor);
		next   = nl + 1;
	} else {
		tokLen = scanLen;
		next   = SCE_NULL;
	}

	pdDbgPrint("%s:%d: debug: %s: len = %d, ret = %s\n",
	           "pupUpdatePreCond.c", 192, "get_token", (int)tokLen, next);

	if (tokLen > 9u) {
		puts("format error");
		return SCE_NULL;
	}

	*outLen = tokLen;
	memcpy(outTok, cursor, tokLen);
	if (tokLen > 0u && outTok[tokLen - 1u] == '\n')
		outTok[tokLen - 1u] = '\0';
	else
		outTok[tokLen] = '\0';
	return next;
}

int pdTestPupCheckPreCond(const char *confPath)
{
	SceIoStat st;
	SceSize fileSize;
	char *buf;
	SceUID fd;
	int ret;
	SceUInt32 offset = 0;
	SceTouchDeviceInfo devInfo[2];
	SceUInt32 i;
	int frontRes, rearRes;

	if (confPath == SCE_NULL) {
		ret = PRECOND_ERR_INVAL;
		pdDbgPrint("%s:%d: error: read conf failure = 0x%x\n", "pupUpdatePreCond.c", 98, ret);
		return ret;
	}

	ret = sceIoGetstat(confPath, &st);
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: sceIoGetStat(%s) failure = 0x%x\n",
		           "pupUpdatePreCond.c", 223, confPath, ret);
		ret = PRECOND_ERR_NOENT;
		pdDbgPrint("%s:%d: error: read conf failure = 0x%x\n", "pupUpdatePreCond.c", 98, ret);
		return ret;
	}

	fileSize = (SceSize)st.st_size;
	if (fileSize > PRECOND_MAX_FILESIZE) {
		ret = PRECOND_ERR_NOMEM;
		pdDbgPrint("%s:%d: error: file size is too large = 0x%x\n", "pupUpdatePreCond.c", 230, ret);
		pdDbgPrint("%s:%d: error: read conf failure = 0x%x\n", "pupUpdatePreCond.c", 98, ret);
		return ret;
	}

	buf = (char *)memalign(4096u, fileSize);
	if (buf == SCE_NULL) {
		ret = PRECOND_ERR_NOMEM;
		pdDbgPrint("%s:%d: error: no memory = 0x%x\n", "pupUpdatePreCond.c", 239, ret);
		pdDbgPrint("%s:%d: error: read conf failure = 0x%x\n", "pupUpdatePreCond.c", 98, ret);
		return ret;
	}

	fd = sceIoOpen(confPath, 1, 0606);
	if (fd < 0) {
		pdDbgPrint("%s:%d: error: open %s failure = 0x%x\n", "pupUpdatePreCond.c", 246, confPath, fd);
		pdDbgPrint("%s:%d: error: read conf failure = 0x%x\n", "pupUpdatePreCond.c", 98, fd);
		free(buf);
		return fd;
	}

	if ((SceSize)sceIoRead(fd, buf, fileSize) != fileSize) {
		ret = PRECOND_ERR_IO;
		pdDbgPrint("%s:%d: error: read %s failure = 0x%x\n", "pupUpdatePreCond.c", 252, confPath, ret);
		sceIoClose(fd);
		pdDbgPrint("%s:%d: error: read conf failure = 0x%x\n", "pupUpdatePreCond.c", 98, ret);
		free(buf);
		return ret;
	}
	sceIoClose(fd);
	pdDbgPrint("%s:%d: debug: read conf success\n", "pupUpdatePreCond.c", 101);

	/* Parse CSV lines */
	s_preCondCount = 0;
	{
		char *line = buf;
		while (offset < fileSize) {
			SceSize remain = fileSize - offset;
			SceSize scan = _boundedStrlen(line, remain);
			char *nl = (char *)memchr(line, '\n', scan);
			SceSize lineLen = (nl != SCE_NULL) ? (SceSize)(nl - line + 1) : scan;

			if (line[0] == '#' || line[0] == '\n') {
				line   += lineLen;
				offset += (SceUInt32)lineLen;
				continue;
			}

			printf("count = %d : len = %d\n", (int)offset, (int)lineLen);
			printf("line: ");
			for (i = 0; i < (SceUInt32)lineLen; ++i)
				putchar(line[i]);
			putchar('\n');

			if (lineLen > 0u) {
				char *tokCursor = line;
				SceUInt32 tokTotal = 0;
				int fieldIdx = 0;
				char tokBuf[16];
				SceSize tokLen = 0;

				while (tokTotal < (SceUInt32)lineLen) {
					tokCursor = _getToken(tokCursor, lineLen - tokTotal, tokBuf, &tokLen);
					pdDbgPrint("%s:%d: debug: token = %s : token_len = %d\n",
					           "pupUpdatePreCond.c", 311, tokBuf, (int)tokLen);

					switch (fieldIdx) {
					case 0:
						if (strncmp("TP", tokBuf, 2) != 0) {
							ret = PRECOND_ERR_FORMAT;
							pdDbgPrint("%s:%d: error: token is invalid\n", "pupUpdatePreCond.c", 316);
							goto parse_fail;
						}
						break;
					case 1:
						if (strncmp(tokBuf, "FRONT", 5) == 0) {
							s_preCondEntries[s_preCondCount].port = 0;
						} else if (strncmp(tokBuf, "REAR", 4) == 0) {
							s_preCondEntries[s_preCondCount].port = 1;
						} else {
							ret = PRECOND_ERR_FORMAT;
							pdDbgPrint("%s:%d: error: token is invalid\n", "pupUpdatePreCond.c", 329);
							goto parse_fail;
						}
						break;
					case 2:
						s_preCondEntries[s_preCondCount].vendorId = (SceUInt16)strtoul(tokBuf, SCE_NULL, 16);
						break;
					case 3:
						s_preCondEntries[s_preCondCount].firmwareRev = (SceUInt16)strtoul(tokBuf, SCE_NULL, 16);
						break;
					case 4:
						s_preCondEntries[s_preCondCount].configRev = (SceUInt16)strtoul(tokBuf, SCE_NULL, 16);
						break;
					case 5:
						s_preCondEntries[s_preCondCount].hwVersion = (SceUInt8)strtoul(tokBuf, SCE_NULL, 16);
						break;
					case 6:
						s_preCondEntries[s_preCondCount].vendorInfo = (SceUInt8)strtoul(tokBuf, SCE_NULL, 16);
						break;
					default:
						break;
					}

					fieldIdx++;
					pdDbgPrint("%s:%d: debug: token_total = %d, len = %d\n",
					           "pupUpdatePreCond.c", 360, (int)tokTotal, (int)lineLen);
					tokTotal += (SceUInt32)tokLen + 1u;
				}
			}

			if (++s_preCondCount > PRECOND_MAX_ENTRIES) {
				ret = PRECOND_ERR_OVERFLOW;
				pdDbgPrint("%s:%d: error: file is too large\n", "pupUpdatePreCond.c", 368);
				goto parse_fail;
			}

			line   = (nl != SCE_NULL) ? (nl + 1) : (line + lineLen);
			offset += (SceUInt32)lineLen;
		}
	}

	pdDbgPrint("%s:%d: debug: parse conf success\n", "pupUpdatePreCond.c", 110);
	for (i = 0; i < s_preCondCount; ++i) {
		pdDbgPrint("%s:%d: debug: [%d] port = %d, vendorID = 0x%x, firmwarRev = 0x%x, "
		           "configRev = 0x%x, hwVersion = 0x%x, vendorInfo = 0x%x\n",
		           "pupUpdatePreCond.c", 410,
		           (int)i,
		           (int)s_preCondEntries[i].port,
		           (unsigned int)s_preCondEntries[i].vendorId,
		           (unsigned int)s_preCondEntries[i].firmwareRev,
		           (unsigned int)s_preCondEntries[i].configRev,
		           (unsigned int)s_preCondEntries[i].hwVersion,
		           (unsigned int)s_preCondEntries[i].vendorInfo);
	}

	for (i = 0; i < 2u; ++i) {
		ret = sceTouchGetDeviceInfo(i, &devInfo[i]);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: sceTouchGetDeviceInfo(%d) failure = 0x%x\n",
			           "pupUpdatePreCond.c", 428, (int)i, ret);
			pdDbgPrint("%s:%d: error: get touch info failure = 0x%x\n",
			           "pupUpdatePreCond.c", 119, ret);
			free(buf);
			return ret;
		}
		if (devInfo[i].hwVersion == 0u)
			devInfo[i].hwVersion = 100u;
		if (devInfo[i].vendorInfo == 0u)
			devInfo[i].vendorInfo = 100u;

		pdDbgPrint("%s:%d: debug: %d: vendorID = 0x%x, firmwareRev = 0x%x, "
		           "configRev = 0x%x, hwVersion = 0x%x, vendorInfo = 0x%x\n",
		           "pupUpdatePreCond.c", 446,
		           (int)i,
		           (unsigned int)devInfo[i].vendorId,
		           (unsigned int)devInfo[i].firmwareRev,
		           (unsigned int)devInfo[i].configRev,
		           (unsigned int)devInfo[i].hwVersion,
		           (unsigned int)devInfo[i].vendorInfo);
	}
	pdDbgPrint("%s:%d: debug: get touch info success\n", "pupUpdatePreCond.c", 122);

	printf("do checking condition(entry = %d)\n", (int)s_preCondCount);
	if (s_preCondCount == 0u) {
		free(buf);
		return PRECOND_ERR_MISMATCH;
	}

	frontRes = PRECOND_ERR_MISMATCH;
	rearRes  = PRECOND_ERR_MISMATCH;
	for (i = 0; i < s_preCondCount; ++i) {
		const TouchPreCondEntry *e = &s_preCondEntries[i];
		if (e->port == 0) {
			if (e->vendorId    == devInfo[0].vendorId &&
			    e->firmwareRev == devInfo[0].firmwareRev &&
			    e->configRev   == devInfo[0].configRev &&
			    e->hwVersion   == devInfo[0].hwVersion &&
			    e->vendorInfo  == devInfo[0].vendorInfo) {
				frontRes = 0;
				pdDbgPrint("%s:%d: debug: front matched\n", "pupUpdatePreCond.c", 135);
			}
		} else if (e->port == 1) {
			if (e->vendorId    == devInfo[1].vendorId &&
			    e->firmwareRev == devInfo[1].firmwareRev &&
			    e->configRev   == devInfo[1].configRev &&
			    e->hwVersion   == devInfo[1].hwVersion &&
			    e->vendorInfo  == devInfo[1].vendorInfo) {
				rearRes = 0;
				pdDbgPrint("%s:%d: debug: TP rear matched\n", "pupUpdatePreCond.c", 144);
			}
		}
	}

	ret = ((frontRes | rearRes) == 0) ? 0 : PRECOND_ERR_MISMATCH;
	free(buf);
	return ret;

parse_fail:
	pdDbgPrint("%s:%d: error: parse conf failure = 0x%x\n", "pupUpdatePreCond.c", 107, ret);
	free(buf);
	return ret;
}
