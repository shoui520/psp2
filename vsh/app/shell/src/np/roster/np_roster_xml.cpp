/*
 * np_roster_xml.cpp
 * SceNpRoster XML request builders and SAX response parsers
 * (3.650.011-CEX: 0x81309AD6..0x8130C7E7).
 */
#include "np_roster.h"
#include <libkernel/libkernel.h>
#include <np/np_common.h>
#include <rtc.h>

extern "C" {
extern SceSize sce_paf_strlen(const char *s);
extern int sce_paf_strcmp(const char *a, const char *b);
extern int sce_paf_strncmp(const char *a, const char *b, SceSize n);
extern void *sce_paf_memcpy(void *dst, const void *src, SceSize n);
extern void *sce_paf_memset(void *dst, int c, SceSize n);
extern int sce_paf_snprintf(char *dst, SceSize max, const char *fmt, ...);
extern long sce_paf_strtol(const char *s, char **endptr, int base);
extern long sce_paf_atol(const char *s);
extern int sce_paf_atoi(const char *s);
extern void *ScebXCe_B8DDE741(SceSize size);
extern void ScebXCe_EC560647(void *ptr);
extern int ScebXCe_E7C8B20D(void *attr);
extern int ScebXCe_B367042F(void *attr);
extern int ScebXCe_9C2F9897(void *attr);
extern int ScebXCe_3DD761CF(void *attr, const char *name, const char *value);
extern void *ScebXCe_75E1B095(void *builder);
extern void *ScebXCe_AC0E4F67(void *builder, void *parent, const char *name,
			      void *attr, const void *text, SceSize textLen);
extern void ScebXCe_63593407(void *builder);
extern void ScebXCe_6E809E76(void *builder);
extern void ScebXCe_8EA5A077(void *writer);
extern void ScebXCe_D24E80F2(void *writer);
extern int ScebXCe_FAB50608(void *builder, int flag);
extern void ScebXCe_B0891B13(void *builder);
extern int ScebXCe_D7FE96A2(void *writer, void *builder, char **outBuf,
			    SceSize *outLen, int flags);
extern int ScebXCe_C85586BD(void *sax);
extern void ScebXCe_928189AB(void *sax);
extern void ScebXCe_9E06C329(void *sax);
extern int ScebXCe_4E9A7061(void *sax, const void *chunk, SceSize len, SceUInt8 isFinal);
extern void *ScebXCe_2AD8DA26(const void *attrList, const char *name, SceSize nameLen);

extern int sceNpCommonGetNpEnviroment(char *outEnv);
extern void SceNpCommon_0624AE44(char *outVersion);
extern int SceNpCommon_40CC4D15(void *outJid, const SceNpId *npId,
				char *workBuf, SceSize workSize, int *outLen);
extern int SceNpCommon_85699AE2(const void *jid, char *outBuf, SceSize outCap,
				SceUInt8 *outTrunc);
extern int SceNpCommon_C2BF5C1F(char *dst, SceSize dstCap, const char *src,
				SceSize srcLen, SceSize *outLen);
extern void *sceNpCommonMallocNpServerName(SceSize size);
extern void sceNpCommonFreeNpServerName(void *ptr);

extern int sce_paf_look_ctype_table(int ch);
}

#define NP_ROSTER_ERR_INTERNAL_ARG	(-2141880063)	/* 0x80558101 */
#define NP_ROSTER_ERR_INTERNAL_STATE	(-2141880061)	/* 0x80558103 */
#define NP_ROSTER_ERR_INTERNAL_FAIL	(-2141880059)	/* 0x80558105 */
#define NP_ROSTER_ERR_XML_ENCODE	(-2141880058)	/* 0x80558106 */
#define NP_ROSTER_ERR_RESULT_BASE	(0x80550B00u)

#define SCE_XML_STATUS_NEED_MORE	(-2138758912)	/* 0x80852100 */

enum SaxState {
	SAX_STATE_IDLE = 0,
	SAX_STATE_READY = 1,
	SAX_STATE_PARSING = 2,
	SAX_STATE_FINISHED = 3,
	SAX_STATE_ERROR = 4,
	SAX_STATE_UNINIT = 5
};

/* ============================================================================
 * Small Stack/Work Buffer Helpers (0x8130C6D8..0x8130C7E7)
 * ============================================================================ */

struct RosterBufPool {
	void *(*allocFn)(SceSize);
	void (*freeFn)(void *);
	void *extBuf;
	void *allocBuf;
	void *curBuf;
	SceSize curCap;
	int useCount;
	int maxUses;
};

static __attribute__((noinline)) int formatJidToBuf(const SceNpId *npId, char *outBuf, SceSize outCap, SceUInt8 *outTrunc)
{
	char workBuf[0x400];
	int workLen = 0;
	unsigned char jidObj[12];
	int ret = SceNpCommon_40CC4D15(jidObj, npId, workBuf, 256, &workLen);
	if (ret >= 0) {
		jidObj[8] = 0; jidObj[9] = 0; jidObj[10] = 0; jidObj[11] = 0;
		return SceNpCommon_85699AE2(jidObj, outBuf, outCap, outTrunc);
	}
	return ret;
}

static void initBufPool(RosterBufPool *pool)
{
	pool->allocFn = NULL;
	pool->freeFn = NULL;
	pool->extBuf = NULL;
	pool->allocBuf = NULL;
	pool->curBuf = NULL;
	pool->curCap = 0;
	pool->maxUses = 1;
	pool->useCount = 0;
}

static __attribute__((noinline)) int setupBufPool(RosterBufPool *pool, void *extBuf, SceSize cap)
{
	if (pool->useCount != 0)
		return 1;
	pool->curBuf = NULL;
	pool->extBuf = NULL;
	if (pool->allocBuf != NULL) {
		pool->freeFn(pool->allocBuf);
		pool->allocBuf = NULL;
	}
	if (extBuf != NULL) {
		pool->extBuf = extBuf;
		pool->curBuf = extBuf;
	} else if (cap != 0) {
		if (pool->allocFn == NULL || pool->freeFn == NULL)
			return 3;
		void *mem = pool->allocFn(cap);
		pool->allocBuf = mem;
		if (mem == NULL)
			return 4;
		pool->curBuf = mem;
	}
	pool->curCap = cap;
	return 0;
}

static __attribute__((noinline)) int acquireBufPool(RosterBufPool *pool, char **outBuf)
{
	if (outBuf == NULL)
		return 2;
	if (pool->useCount == pool->maxUses)
		return 1;
	if (pool->useCount < 0 || pool->useCount > pool->maxUses)
		return 3;
	*outBuf = static_cast<char *>(pool->curBuf);
	pool->useCount++;
	return 0;
}

static __attribute__((noinline)) void releaseBufPool(RosterBufPool *pool)
{
	pool->useCount--;
}

static __attribute__((noinline)) int formatUInt(char *dst, SceSize cap, SceUInt32 val)
{
	return sce_paf_snprintf(dst, cap, "%u", val);
}

/* ============================================================================
 * XML Document Builder Context (0x8130AEE8..0x8130B00B)
 * ============================================================================ */

struct RosterXmlBuilder {
	SceUInt8 rawBuilder[0x464];	/* +0x000 */
	SceUInt8 opened;		/* +0x464 */
	SceUInt32 rawWriter[2];		/* +0x468 */
	RosterBufPool bufPool;		/* +0x470 */
	char *scratchBuf;		/* +0x490 */
};

static char s_envStr[20];
static char s_protoVersion[12];
static char s_xmlScratch[512];
static SceUInt8 s_xmlInitialized = 0;

static __attribute__((noinline)) void xmlBuilderConstruct(RosterXmlBuilder *b)
{
	ScebXCe_63593407(b->rawBuilder);
	b->opened = 0;
	ScebXCe_8EA5A077(b->rawWriter);
	initBufPool(&b->bufPool);
	b->scratchBuf = NULL;
}

static __attribute__((noinline)) void xmlBuilderDestroy(RosterXmlBuilder *b)
{
	ScebXCe_D24E80F2(b->rawWriter);
	ScebXCe_6E809E76(b->rawBuilder);
}

static __attribute__((noinline)) int xmlBuilderOpen(RosterXmlBuilder *b)
{
	if (b->opened != 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	int ret = setupBufPool(&b->bufPool, s_xmlScratch, sizeof(s_xmlScratch));
	if (ret >= 0 && acquireBufPool(&b->bufPool, &b->scratchBuf) == 0) {
		if (ScebXCe_FAB50608(b->rawBuilder, 1) == 0) {
			b->opened = 1;
			return 0;
		}
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	}
	return ret;
}

static __attribute__((noinline)) int xmlBuilderClose(RosterXmlBuilder *b)
{
	if (b->opened == 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	ScebXCe_B0891B13(b->rawBuilder);
	releaseBufPool(&b->bufPool);
	b->opened = 0;
	b->scratchBuf = NULL;
	return 0;
}

static __attribute__((noinline)) int xmlBuilderSerialize(RosterXmlBuilder *b, char **outXml, SceSize *outLen)
{
	if (b->opened == 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	if (outXml == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	if (ScebXCe_D7FE96A2(b->rawWriter, b->rawBuilder, outXml, NULL, 1) != 0)
		return NP_ROSTER_ERR_XML_ENCODE;
	if (outLen != NULL)
		*outLen = sce_paf_strlen(*outXml);
	return 0;
}

/* ============================================================================
 * XML Request Builders (0x8130A358..0x8130AEE7)
 * ============================================================================ */

static __attribute__((noinline)) int buildSingleItemXml(RosterXmlBuilder *b, const SceNpId *npId,
			      const char *ticket, SceSize ticketLen,
			      const char *env, const char *sv)
{
	if (b->opened == 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	if (npId == NULL)
		return NP_ROSTER_ERROR_INVALID_ARGUMENT;
	void *attr = ScebXCe_B8DDE741(20);
	if (attr == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	int ret = NP_ROSTER_ERR_XML_ENCODE;
	if (ScebXCe_E7C8B20D(attr) != 0) {
		ret = NP_ROSTER_ERROR_OUT_OF_MEMORY;
	} else if (ScebXCe_3DD761CF(attr, "platform", "psp2") == 0 &&
		   ScebXCe_3DD761CF(attr, "sv", sv) == 0) {
		void *doc = ScebXCe_75E1B095(b->rawBuilder);
		void *root = ScebXCe_AC0E4F67(b->rawBuilder, doc, "friendlist", attr, NULL, 0);
		if (root != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "env", NULL, env, sce_paf_strlen(env)) != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "ticket", NULL, ticket, ticketLen) != NULL) {
			SceUInt8 trunc = 0;
			ret = formatJidToBuf(npId, b->scratchBuf, b->bufPool.curCap, &trunc);
			if (ret >= 0) {
				ScebXCe_B367042F(attr);
				if (ScebXCe_3DD761CF(attr, "jid", b->scratchBuf) == 0 &&
				    ScebXCe_AC0E4F67(b->rawBuilder, root, "item", attr, NULL, 0) != NULL) {
					ret = 0;
				} else {
					ret = NP_ROSTER_ERR_XML_ENCODE;
				}
			}
		}
	}
	ScebXCe_9C2F9897(attr);
	ScebXCe_EC560647(attr);
	return ret;
}

static __attribute__((noinline)) int buildRequestFriendXml(RosterXmlBuilder *b, const SceNpId *npId,
				 const char *comment, const char *ticket, SceSize ticketLen,
				 const char *env, const char *sv)
{
	if (b->opened == 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	if (npId == NULL)
		return NP_ROSTER_ERROR_INVALID_ARGUMENT;
	void *attr = ScebXCe_B8DDE741(20);
	if (attr == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	int ret = NP_ROSTER_ERR_XML_ENCODE;
	if (ScebXCe_E7C8B20D(attr) != 0) {
		ret = NP_ROSTER_ERROR_OUT_OF_MEMORY;
	} else if (ScebXCe_3DD761CF(attr, "platform", "psp2") == 0 &&
		   ScebXCe_3DD761CF(attr, "sv", sv) == 0) {
		void *doc = ScebXCe_75E1B095(b->rawBuilder);
		void *root = ScebXCe_AC0E4F67(b->rawBuilder, doc, "friendlist", attr, NULL, 0);
		if (root != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "env", NULL, env, sce_paf_strlen(env)) != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "ticket", NULL, ticket, ticketLen) != NULL) {
			SceUInt8 trunc = 0;
			ret = formatJidToBuf(npId, b->scratchBuf, b->bufPool.curCap, &trunc);
			if (ret >= 0) {
				ScebXCe_B367042F(attr);
				if (ScebXCe_3DD761CF(attr, "jid", b->scratchBuf) == 0) {
					void *item = ScebXCe_AC0E4F67(b->rawBuilder, root, "item", attr, NULL, 0);
					if (item != NULL) {
						ret = 0;
						if (comment != NULL) {
							SceSize cLen = sce_paf_strlen(comment);
							if (cLen != 0) {
								SceSize escLen = 0;
								ret = SceNpCommon_C2BF5C1F(NULL, 0, comment, cLen, &escLen);
								if (ret >= 0) {
									if (escLen - 1 == cLen) {
										if (ScebXCe_AC0E4F67(b->rawBuilder, item, "message", NULL, comment, cLen) == NULL)
											ret = NP_ROSTER_ERR_XML_ENCODE;
									} else {
										char *esc = static_cast<char *>(sceNpCommonMallocNpServerName(escLen));
										if (esc == NULL) {
											ret = NP_ROSTER_ERR_XML_ENCODE;
										} else {
											ret = SceNpCommon_C2BF5C1F(esc, escLen, comment, cLen, NULL);
											if (ret >= 0 && ScebXCe_AC0E4F67(b->rawBuilder, item, "message", NULL, esc, escLen - 1) == NULL)
												ret = NP_ROSTER_ERR_XML_ENCODE;
											sceNpCommonFreeNpServerName(esc);
										}
									}
								}
							}
						}
					} else {
						ret = NP_ROSTER_ERR_XML_ENCODE;
					}
				} else {
					ret = NP_ROSTER_ERR_XML_ENCODE;
				}
			}
		}
	}
	ScebXCe_9C2F9897(attr);
	ScebXCe_EC560647(attr);
	return ret;
}

static __attribute__((noinline)) int buildGetBlockListXml(RosterXmlBuilder *b, SceUInt32 startIndex, SceUInt32 maxCount,
				const char *ticket, SceSize ticketLen,
				const char *env, const char *sv)
{
	if (b->opened == 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	void *attr = ScebXCe_B8DDE741(20);
	if (attr == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	int ret = NP_ROSTER_ERR_XML_ENCODE;
	if (ScebXCe_E7C8B20D(attr) != 0) {
		ret = NP_ROSTER_ERROR_OUT_OF_MEMORY;
	} else if (ScebXCe_3DD761CF(attr, "platform", "psp2") == 0 &&
		   ScebXCe_3DD761CF(attr, "sv", sv) == 0) {
		void *doc = ScebXCe_75E1B095(b->rawBuilder);
		void *root = ScebXCe_AC0E4F67(b->rawBuilder, doc, "blocklist", attr, NULL, 0);
		if (root != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "env", NULL, env, sce_paf_strlen(env)) != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "ticket", NULL, ticket, ticketLen) != NULL) {
			int n = formatUInt(b->scratchBuf, b->bufPool.curCap, startIndex + 1);
			if (n < 0) {
				ret = n;
			} else if (ScebXCe_AC0E4F67(b->rawBuilder, root, "start", NULL, b->scratchBuf, n) != NULL) {
				n = formatUInt(b->scratchBuf, b->bufPool.curCap, maxCount);
				if (n < 0) {
					ret = n;
				} else if (ScebXCe_AC0E4F67(b->rawBuilder, root, "max", NULL, b->scratchBuf, n) != NULL) {
					ret = 0;
				}
			}
		}
	}
	ScebXCe_9C2F9897(attr);
	ScebXCe_EC560647(attr);
	return ret;
}

static __attribute__((noinline)) int buildUpdateBlockListXml(RosterXmlBuilder *b, const NpRosterBlockListEntry *entries,
				   SceSize count, const char *ticket, SceSize ticketLen,
				   const char *env, const char *sv)
{
	if (b->opened == 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	if (entries == NULL)
		return NP_ROSTER_ERROR_INVALID_ARGUMENT;
	void *attr = ScebXCe_B8DDE741(20);
	if (attr == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	int ret = NP_ROSTER_ERR_XML_ENCODE;
	if (ScebXCe_E7C8B20D(attr) != 0) {
		ret = NP_ROSTER_ERROR_OUT_OF_MEMORY;
	} else if (ScebXCe_3DD761CF(attr, "platform", "psp2") == 0 &&
		   ScebXCe_3DD761CF(attr, "sv", sv) == 0) {
		void *doc = ScebXCe_75E1B095(b->rawBuilder);
		void *root = ScebXCe_AC0E4F67(b->rawBuilder, doc, "blocklist", attr, NULL, 0);
		if (root != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "env", NULL, env, sce_paf_strlen(env)) != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "ticket", NULL, ticket, ticketLen) != NULL) {
			ScebXCe_B367042F(attr);
			void *list = ScebXCe_AC0E4F67(b->rawBuilder, root, "list", NULL, NULL, 0);
			if (list != NULL) {
				ret = 0;
				for (SceSize i = 0; i < count; i++) {
					SceUInt8 trunc = 0;
					ret = formatJidToBuf(&entries[i].npId, b->scratchBuf, b->bufPool.curCap, &trunc);
					if (ret < 0)
						break;
					if (ScebXCe_3DD761CF(attr, "jid", b->scratchBuf) != 0) {
						ret = NP_ROSTER_ERR_XML_ENCODE;
						break;
					}
					const char *typeStr = NULL;
					if (entries[i].action == 0)
						typeStr = "add";
					else if (entries[i].action == 1)
						typeStr = "remove";
					else
						break;
					if (ScebXCe_3DD761CF(attr, "type", typeStr) != 0 ||
					    ScebXCe_AC0E4F67(b->rawBuilder, list, "item", attr, NULL, 0) == NULL) {
						ret = NP_ROSTER_ERR_XML_ENCODE;
						break;
					}
					ScebXCe_B367042F(attr);
				}
			}
		}
	}
	ScebXCe_9C2F9897(attr);
	ScebXCe_EC560647(attr);
	return ret;
}

static __attribute__((noinline)) int buildGetFriendListXml(RosterXmlBuilder *b, int optionFlags,
				 const char *ticket, SceSize ticketLen,
				 const char *env, const char *sv)
{
	if (b->opened == 0)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	void *attr = ScebXCe_B8DDE741(20);
	if (attr == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	int ret = NP_ROSTER_ERR_XML_ENCODE;
	if (ScebXCe_E7C8B20D(attr) != 0) {
		ret = NP_ROSTER_ERROR_OUT_OF_MEMORY;
	} else if (ScebXCe_3DD761CF(attr, "platform", "psp2") == 0 &&
		   ScebXCe_3DD761CF(attr, "sv", sv) == 0) {
		void *doc = ScebXCe_75E1B095(b->rawBuilder);
		void *root = ScebXCe_AC0E4F67(b->rawBuilder, doc, "friendlist", attr, NULL, 0);
		if (root != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "env", NULL, env, sce_paf_strlen(env)) != NULL &&
		    ScebXCe_AC0E4F67(b->rawBuilder, root, "ticket", NULL, ticket, ticketLen) != NULL) {
			ret = 0;
			if ((optionFlags & NP_ROSTER_FRIEND_LIST_OPT_UPD_DATE) != 0 &&
			    ScebXCe_AC0E4F67(b->rawBuilder, root, "with-upd-date", NULL, NULL, 0) == NULL)
				ret = NP_ROSTER_ERR_XML_ENCODE;
			if (ret == 0 && (optionFlags & NP_ROSTER_FRIEND_LIST_OPT_MSG_FLAG) != 0 &&
			    ScebXCe_AC0E4F67(b->rawBuilder, root, "with-msg-flag", NULL, NULL, 0) == NULL)
				ret = NP_ROSTER_ERR_XML_ENCODE;
		}
	}
	ScebXCe_9C2F9897(attr);
	ScebXCe_EC560647(attr);
	return ret;
}

/* ============================================================================
 * SAX Parser Framework (0x8130B00C..0x8130C6D7)
 * ============================================================================ */

struct SaxAttr {
	const char *ns;
	const char *localName;
	const char *qName;
	SceSize valueLen;
	SceSize reserved;
	const char *value;
};

struct SaxParserCtx {
	void *parser;
	void *rootHandler;
	SaxState state;
};

static SaxParserCtx s_saxCtx = { NULL, NULL, SAX_STATE_UNINIT };

static void saxCtxInit(void)
{
	s_saxCtx.parser = NULL;
	s_saxCtx.rootHandler = NULL;
	s_saxCtx.state = SAX_STATE_UNINIT;
}

static int saxCtxOpen(void)
{
	if (s_saxCtx.state != SAX_STATE_UNINIT)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	s_saxCtx.parser = ScebXCe_B8DDE741(216);
	if (s_saxCtx.parser == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	if (ScebXCe_C85586BD(s_saxCtx.parser) != 0) {
		ScebXCe_EC560647(s_saxCtx.parser);
		s_saxCtx.parser = NULL;
		return NP_ROSTER_ERR_INTERNAL_FAIL;
	}
	s_saxCtx.state = SAX_STATE_IDLE;
	return 0;
}

static int saxCtxClose(void)
{
	if (s_saxCtx.state == SAX_STATE_UNINIT)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	ScebXCe_928189AB(s_saxCtx.parser);
	if (s_saxCtx.parser != NULL)
		ScebXCe_EC560647(s_saxCtx.parser);
	s_saxCtx.parser = NULL;
	s_saxCtx.state = SAX_STATE_UNINIT;
	return 0;
}

static int saxParseChunk(const void *chunk, SceSize len, SceUInt8 isFinal)
{
	if (s_saxCtx.state == SAX_STATE_UNINIT)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	int ret = ScebXCe_4E9A7061(s_saxCtx.parser, chunk, len, isFinal);
	if (ret == SCE_XML_STATUS_NEED_MORE || ret == 0) {
		s_saxCtx.state = (isFinal != 0) ? SAX_STATE_FINISHED : SAX_STATE_PARSING;
		return 0;
	}
	s_saxCtx.state = SAX_STATE_ERROR;
	return NP_ROSTER_ERROR_INVALID_RESPONSE;
}

static unsigned int parseResultCode(const char *str, int *outError)
{
	if (str == NULL) {
		*outError = 2;
		return NP_ROSTER_ERR_RESULT_BASE;
	}
	char *endPtr = NULL;
	long code = sce_paf_strtol(str, &endPtr, 16);
	if (endPtr == str) {
		*outError = 2;
		return NP_ROSTER_ERR_RESULT_BASE;
	}
	if (*endPtr == '\0' && *str == '\0') {
		*outError = 2;
		return NP_ROSTER_ERR_RESULT_BASE;
	}
	if (code == 0x4E || code == 0)
		return 0;
	return static_cast<unsigned int>(code) | NP_ROSTER_ERR_RESULT_BASE;
}

static int parseJidString(const char *str, SceSize len, SceNpId *outNpId)
{
	sce_paf_memset(outNpId, 0, sizeof(SceNpId));
	if (str == NULL || len == 0)
		return -1;
	SceSize i = 0;
	while (i < len) {
		char ch = str[i];
		if ((sce_paf_look_ctype_table(ch) & 7) == 0 &&
		    ch != '+' && ch != '-' && ch != '_' && ch != '.')
			break;
		i++;
	}
	if (i == 0 || str[i] != '@' || i > 16)
		return -1;
	sce_paf_memcpy(outNpId->handle.data, str, i);
	if (str[i] == '@')
		i++;
	const char *domain = str + i;
	if ((sce_paf_look_ctype_table(static_cast<unsigned char>(domain[0])) & 7) == 0 ||
	    (sce_paf_look_ctype_table(static_cast<unsigned char>(domain[1])) & 7) == 0 ||
	    domain[2] != '.')
		return -1;
	outNpId->opt[0] = static_cast<SceUInt8>(domain[0]);
	outNpId->opt[1] = static_cast<SceUInt8>(domain[1]);
	if ((sce_paf_look_ctype_table(static_cast<unsigned char>(domain[3])) & 7) == 0 ||
	    (sce_paf_look_ctype_table(static_cast<unsigned char>(domain[4])) & 7) == 0 ||
	    domain[5] != '.')
		return -1;
	outNpId->opt[2] = static_cast<SceUInt8>(domain[3]);
	outNpId->opt[3] = static_cast<SceUInt8>(domain[4]);
	const char *p = domain + 6;
	while (*p != '.') {
		if (*p == '\0')
			return -1;
		p++;
	}
	if (sce_paf_strncmp(p + 1, "playstation.net", 16) != 0)
		return -1;
	outNpId->handle.term = 1;
	return 0;
}

/* bXCe::Sax::DocumentHandler 12-slot base (0x8153CA58 / 0x8153CC30 / 0x8153CC90 / 0x8153CD50) */
class RosterSaxParserBase {
public:
	virtual ~RosterSaxParserBase() {}
	virtual int startDocument() { return 0; }
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs) = 0;
	virtual int endDocument() { return 0; }
	virtual int endElement(const char *uri, const char *localName, const char *qName) = 0;
	virtual int characters(const char *ch, SceSize len) { (void)ch; (void)len; return 0; }
	virtual int ignorableWhitespace(const char *ch, SceSize len) { (void)ch; (void)len; return 0; }
	virtual int processingInstruction(const char *target, const char *data) { (void)target; (void)data; return 0; }
	virtual int skippedEntity(const char *name) { (void)name; return 0; }
	virtual void fatalError(void *ctx, int err) { (void)ctx; (void)err; }
	virtual int warning(void *ctx, int err) { (void)ctx; (void)err; return 0; }
};

struct RosterSaxNode {
	void *vtable;
	int reserved;
	int depthState;
	int errorCode;
	const char *expectedTag;
};

/* 0x8130BA04 */
static __attribute__((noinline)) int saxNodeStartElement(RosterSaxNode *node, const char *name, const void *attrs)
{
	(void)attrs;
	if (node->errorCode != 0)
		return 0;
	if (node->depthState == 0) {
		if (sce_paf_strcmp(name, node->expectedTag) != 0) {
			node->errorCode = 2;
			return 2;
		}
		node->depthState = 1;
		return 1;
	}
	if (node->depthState == 1) {
		node->depthState = 2;
		return 2;
	}
	if (node->depthState == 2)
		return 0;
	if (node->depthState == 3) {
		node->errorCode = 2;
		return 2;
	}
	node->errorCode = 1;
	return 1;
}

/* 0x8130BA76 */
static __attribute__((noinline)) int saxNodeEndElement(RosterSaxNode *node, const char *name)
{
	if (node->errorCode != 0)
		return 0;
	if (node->depthState == 1) {
		if (sce_paf_strcmp(name, node->expectedTag) == 0) {
			node->depthState = 3;
			return 3;
		}
		node->errorCode = 2;
		return 2;
	}
	if (node->depthState == 2) {
		node->depthState = 1;
		return 1;
	}
	node->errorCode = 1;
	return 1;
}

class ResultOnlyParser : public RosterSaxParserBase {
public:
	ResultOnlyParser(const char *rootTag, int *outResult)
		: m_outResult(outResult)
	{
		m_node.vtable = NULL;
		m_node.reserved = 0;
		m_node.depthState = 0;
		m_node.errorCode = 0;
		m_node.expectedTag = rootTag;
	}
	virtual ~ResultOnlyParser() {}
	virtual int startDocument() { return 0; }
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri;
		(void)qName;
		saxNodeStartElement(&m_node, localName, attrs);
		return (m_node.errorCode != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri;
		(void)qName;
		saxNodeEndElement(&m_node, localName);
		return (m_node.errorCode != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

private:
	RosterSaxNode m_node;
	int *m_outResult;
};

class BlockListParser : public RosterSaxParserBase {
public:
	BlockListParser(int *outResult, SceNpId *outEntries, SceUInt32 maxCount,
			SceUInt32 *outCount, SceUInt32 *outTotal)
		: m_outResult(outResult)
		, m_outEntries(outEntries)
		, m_maxCount(maxCount)
		, m_outCount(outCount)
		, m_outTotal(outTotal)
	{
		m_node.vtable = NULL;
		m_node.reserved = 0;
		m_node.depthState = 0;
		m_node.errorCode = 0;
		m_node.expectedTag = "blocklist";
	}
	virtual ~BlockListParser() {}
	virtual int startDocument()
	{
		m_node.depthState = 0;
		m_node.errorCode = 0;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri;
		(void)qName;
		saxNodeStartElement(&m_node, localName, attrs);
		return (m_node.errorCode != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri;
		(void)qName;
		saxNodeEndElement(&m_node, localName);
		return (m_node.errorCode != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

private:
	RosterSaxNode m_node;
	int *m_outResult;
	SceNpId *m_outEntries;
	SceUInt32 m_maxCount;
	SceUInt32 *m_outCount;
	SceUInt32 *m_outTotal;
};

class FriendListParser : public RosterSaxParserBase {
public:
	FriendListParser(int *outResult, NpRosterFriendEntry *outEntries, SceUInt32 maxCount,
			 SceUInt32 *outCount, SceUInt32 *outTotal)
		: m_pad(0)
		, m_outResult(outResult)
		, m_outEntries(outEntries)
		, m_maxCount(maxCount)
		, m_outCount(outCount)
		, m_outTotal(outTotal)
	{
		m_node.vtable = NULL;
		m_node.reserved = 0;
		m_node.depthState = 0;
		m_node.errorCode = 0;
		m_node.expectedTag = "friendlist";
	}
	virtual ~FriendListParser() {}
	virtual int startDocument()
	{
		m_node.depthState = 0;
		m_node.errorCode = 0;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri;
		(void)qName;
		saxNodeStartElement(&m_node, localName, attrs);
		return (m_node.errorCode != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri;
		(void)qName;
		saxNodeEndElement(&m_node, localName);
		return (m_node.errorCode != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

private:
	int m_pad;
	RosterSaxNode m_node;
	int *m_outResult;
	NpRosterFriendEntry *m_outEntries;
	SceUInt32 m_maxCount;
	SceUInt32 *m_outCount;
	SceUInt32 *m_outTotal;
};

/* ============================================================================
 * Public Internal Bridge API (0x81309AD6..0x8130A32D)
 * ============================================================================ */

const char *npRosterGetEnvironment(void)
{
	return s_envStr;
}

int npRosterXmlInit(void)
{
	if (s_xmlInitialized == 1)
		return NP_ROSTER_ERROR_ALREADY_INITIALIZED;
	int ret = sceNpCommonGetNpEnviroment(s_envStr);
	if (ret >= 0) {
		saxCtxInit();
		ret = saxCtxOpen();
		if (ret >= 0) {
			SceNpCommon_0624AE44(s_protoVersion);
			s_xmlInitialized = 1;
			return 0;
		}
	}
	return ret;
}

void npRosterXmlTerm(void)
{
	saxCtxClose();
	s_xmlInitialized = 0;
}

int npRosterXmlFreeSerialized(char *xmlText)
{
	if (xmlText == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	ScebXCe_EC560647(xmlText);
	return 0;
}

int npRosterXmlParseChunk(const void *chunk, SceSize chunkLen, SceUInt8 isFinal)
{
	int ret = saxParseChunk(chunk, chunkLen, isFinal);
	if (ret >= 0)
		return 0;
	if (s_xmlInitialized != 0)
		ScebXCe_9E06C329(s_saxCtx.parser);
	return ret;
}

int npRosterXmlEndParse(void)
{
	if (s_saxCtx.state == SAX_STATE_UNINIT || s_saxCtx.state == SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	if (s_saxCtx.rootHandler != NULL) {
		delete static_cast<RosterSaxParserBase *>(s_saxCtx.rootHandler);
		s_saxCtx.rootHandler = NULL;
	}
	ScebXCe_9E06C329(s_saxCtx.parser);
	s_saxCtx.state = SAX_STATE_IDLE;
	return 0;
}

static int installSaxHandler(RosterSaxParserBase *handler)
{
	s_saxCtx.rootHandler = handler;
	s_saxCtx.state = SAX_STATE_READY;
	if (handler == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	return 0;
}

int npRosterXmlBuildRequestFriend(const SceNpId *npId, const char *comment,
				  const char *ticketBase64, char **outXml, SceSize *outLen)
{
	RosterXmlBuilder b;
	xmlBuilderConstruct(&b);
	if (outXml == NULL || ticketBase64 == NULL) {
		xmlBuilderDestroy(&b);
		return NP_ROSTER_ERR_INTERNAL_ARG;
	}
	int ret = xmlBuilderOpen(&b);
	if (ret < 0) {
		xmlBuilderDestroy(&b);
		return ret;
	}
	ret = buildRequestFriendXml(&b, npId, comment, ticketBase64, sce_paf_strlen(ticketBase64),
				    s_envStr, s_protoVersion);
	if (ret >= 0)
		ret = xmlBuilderSerialize(&b, outXml, outLen);
	xmlBuilderClose(&b);
	xmlBuilderDestroy(&b);
	return ret;
}

int npRosterXmlBeginParseRequestFriend(int *outResult)
{
	if (s_saxCtx.state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	return installSaxHandler(new ResultOnlyParser("friendlist", outResult));
}

int npRosterXmlBuildAcceptFriend(const SceNpId *npId, const char *ticketBase64,
				 char **outXml, SceSize *outLen)
{
	RosterXmlBuilder b;
	xmlBuilderConstruct(&b);
	if (outXml == NULL || ticketBase64 == NULL) {
		xmlBuilderDestroy(&b);
		return NP_ROSTER_ERR_INTERNAL_ARG;
	}
	int ret = xmlBuilderOpen(&b);
	if (ret < 0) {
		xmlBuilderDestroy(&b);
		return ret;
	}
	ret = buildSingleItemXml(&b, npId, ticketBase64, sce_paf_strlen(ticketBase64),
				 s_envStr, s_protoVersion);
	if (ret >= 0)
		ret = xmlBuilderSerialize(&b, outXml, outLen);
	xmlBuilderClose(&b);
	xmlBuilderDestroy(&b);
	return ret;
}

int npRosterXmlBeginParseAcceptFriend(int *outResult)
{
	if (s_saxCtx.state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	return installSaxHandler(new ResultOnlyParser("friendlist", outResult));
}

int npRosterXmlBuildDeleteFriend(const SceNpId *npId, const char *ticketBase64,
				 char **outXml, SceSize *outLen)
{
	return npRosterXmlBuildAcceptFriend(npId, ticketBase64, outXml, outLen);
}

int npRosterXmlBeginParseDeleteFriend(int *outResult)
{
	if (s_saxCtx.state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	return installSaxHandler(new ResultOnlyParser("friendlist", outResult));
}

int npRosterXmlBuildGetBlockList(SceUInt32 startIndex, SceUInt32 maxCount,
				 const char *ticketBase64, char **outXml, SceSize *outLen)
{
	RosterXmlBuilder b;
	xmlBuilderConstruct(&b);
	if (outXml == NULL || ticketBase64 == NULL) {
		xmlBuilderDestroy(&b);
		return NP_ROSTER_ERR_INTERNAL_ARG;
	}
	int ret = xmlBuilderOpen(&b);
	if (ret < 0) {
		xmlBuilderDestroy(&b);
		return ret;
	}
	ret = buildGetBlockListXml(&b, startIndex, maxCount, ticketBase64, sce_paf_strlen(ticketBase64),
				   s_envStr, s_protoVersion);
	if (ret >= 0)
		ret = xmlBuilderSerialize(&b, outXml, outLen);
	xmlBuilderClose(&b);
	xmlBuilderDestroy(&b);
	return ret;
}

int npRosterXmlBeginParseGetBlockList(int *outResult, SceNpId *outEntries,
				     SceUInt32 maxCount, SceUInt32 *outCount, SceUInt32 *outTotal)
{
	if (s_saxCtx.state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	return installSaxHandler(new BlockListParser(outResult, outEntries, maxCount, outCount, outTotal));
}

int npRosterXmlBuildUpdateBlockList(const NpRosterBlockListEntry *entries, SceSize count,
				    const char *ticketBase64, char **outXml, SceSize *outLen)
{
	RosterXmlBuilder b;
	xmlBuilderConstruct(&b);
	if (outXml == NULL || ticketBase64 == NULL) {
		xmlBuilderDestroy(&b);
		return NP_ROSTER_ERR_INTERNAL_ARG;
	}
	int ret = xmlBuilderOpen(&b);
	if (ret < 0) {
		xmlBuilderDestroy(&b);
		return ret;
	}
	ret = buildUpdateBlockListXml(&b, entries, count, ticketBase64, sce_paf_strlen(ticketBase64),
				      s_envStr, s_protoVersion);
	if (ret >= 0)
		ret = xmlBuilderSerialize(&b, outXml, outLen);
	xmlBuilderClose(&b);
	xmlBuilderDestroy(&b);
	return ret;
}

int npRosterXmlBeginParseUpdateBlockList(int *outResult)
{
	if (s_saxCtx.state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	return installSaxHandler(new ResultOnlyParser("blocklist", outResult));
}

int npRosterXmlBuildGetFriendList(SceUInt32 maxCount, int optionFlags,
				  const char *ticketBase64, char **outXml, SceSize *outLen)
{
	(void)maxCount;
	RosterXmlBuilder b;
	xmlBuilderConstruct(&b);
	if (outXml == NULL || ticketBase64 == NULL) {
		xmlBuilderDestroy(&b);
		return NP_ROSTER_ERR_INTERNAL_ARG;
	}
	int ret = xmlBuilderOpen(&b);
	if (ret < 0) {
		xmlBuilderDestroy(&b);
		return ret;
	}
	ret = buildGetFriendListXml(&b, optionFlags, ticketBase64, sce_paf_strlen(ticketBase64),
				    s_envStr, s_protoVersion);
	if (ret >= 0)
		ret = xmlBuilderSerialize(&b, outXml, outLen);
	xmlBuilderClose(&b);
	xmlBuilderDestroy(&b);
	return ret;
}

int npRosterXmlBeginParseGetFriendList(int *outResult, NpRosterFriendEntry *outEntries,
				      SceUInt32 maxCount, SceUInt32 *outCount, SceUInt32 *outTotal)
{
	if (s_saxCtx.state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	return installSaxHandler(new FriendListParser(outResult, outEntries, maxCount, outCount, outTotal));
}
