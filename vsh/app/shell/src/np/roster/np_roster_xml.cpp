/*
 * np_roster_xml.cpp
 * SceNpRoster XML request builders and SAX response parsers
 * (3.650.011-CEX: 0x81309AD6..0x8130C7E7).
 */
#include "np_roster.h"
#include <libkernel/libkernel.h>
#include <np/np_common.h>
#include <rtc.h>
#include <std/list>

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

static __attribute__((noinline)) void initBufPool(RosterBufPool *pool)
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

static __attribute__((noinline)) int buildDeleteFriendXml(RosterXmlBuilder *b, const SceNpId *npId,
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
 * SAX Parser Framework (0x8130B018..0x8130C6D7)
 * ============================================================================ */

struct SaxAttr {
	const char *ns;
	const char *localName;
	const char *qName;
	SceSize valueLen;
	SceSize reserved;
	const char *value;
};

class RosterSaxParserBase;

struct BxceSaxParserLayout {
	SceUInt8 raw[208];
	RosterSaxParserBase *handler;
	SceUInt8 hasHandler;
};

/* 0x8153CA30 (size 0x14) */
class RosterSaxBuf {
public:
	__attribute__((noinline)) RosterSaxBuf()
		: m_buf(NULL), m_cap(0), m_used(0), m_delegate(NULL) {}
	virtual ~RosterSaxBuf() {}
	virtual void OnWrite(const void *src, SceSize len) { (void)src; (void)len; }

	__attribute__((noinline)) void SetBuffer(void *buf, SceSize cap)
	{
		m_buf = buf;
		m_cap = cap;
	}
	__attribute__((noinline)) void *GetBuffer() const
	{
		if (m_delegate != NULL)
			return m_delegate->GetBuffer();
		return m_buf;
	}
	__attribute__((noinline)) SceSize GetUsed() const
	{
		if (m_delegate != NULL)
			return m_delegate->GetUsed();
		return m_used;
	}
	__attribute__((noinline)) void Clear()
	{
		if (m_delegate != NULL) {
			m_delegate->Clear();
			return;
		}
		m_used = 0;
	}
	__attribute__((noinline)) int Write(const void *src, SceSize len)
	{
		OnWrite(src, len);
		if (m_delegate != NULL)
			return m_delegate->Write(src, len);
		if (src == NULL || len == 0 || m_buf == NULL)
			return -1;
		if (m_used + len > m_cap)
			return -1;
		sce_paf_memcpy(static_cast<SceUInt8 *>(m_buf) + m_used, src, len);
		m_used += len;
		return 0;
	}

	void *m_buf;			/* +0x04 */
	SceSize m_cap;			/* +0x08 */
	SceSize m_used;			/* +0x0C */
	RosterSaxBuf *m_delegate;	/* +0x10 */
};

/* 0x8153CAE0 (size 0x18) */
class RosterListSizeBuf : public RosterSaxBuf {
public:
	RosterListSizeBuf() : m_targetPtr(NULL) {}
	virtual ~RosterListSizeBuf() {}
	virtual void OnWrite(const void *src, SceSize len)
	{
		if (src != NULL && len >= 4 && m_targetPtr != NULL)
			*m_targetPtr = *static_cast<const SceUInt32 *>(src);
	}

	SceUInt32 *m_targetPtr;		/* +0x14 */
};

/* 0x8153CA44 (size 0x0C) */
class RosterAttrHandlerBase {
public:
	__attribute__((noinline)) RosterAttrHandlerBase()
		: m_outBuf(NULL), m_error(0) {}
	virtual ~RosterAttrHandlerBase() {}
	virtual int Handle(const void *attrList) = 0;

	RosterSaxBuf *m_outBuf;		/* +0x04 */
	int m_error;			/* +0x08 */
};

/* 0x8153CB08 */
class ResultAttrHandler : public RosterAttrHandlerBase {
public:
	virtual ~ResultAttrHandler() {}
	__attribute__((noinline)) unsigned int ParseResultHex(const char *str)
	{
		long code = 0;
		if (str != NULL) {
			char *endPtr = NULL;
			code = sce_paf_strtol(str, &endPtr, 16);
			if (endPtr == str) {
				m_error = 2;
			} else if (*endPtr != '\0' || *str != '\0') {
				if (code == 0x4E || code == 0)
					return 0u;
			} else {
				m_error = 2;
				code = 0;
			}
		} else {
			m_error = 2;
		}
		return static_cast<unsigned int>(code) | NP_ROSTER_ERR_RESULT_BASE;
	}
	virtual int Handle(const void *attrList)
	{
		SceSize nameLen = sce_paf_strlen("result");
		const SaxAttr *attr = static_cast<const SaxAttr *>(ScebXCe_2AD8DA26(attrList, "result", nameLen));
		if (attr != NULL) {
			unsigned int val = ParseResultHex(attr->value);
			if (m_outBuf == NULL || m_outBuf->Write(&val, 4) < 0)
				m_error = 2;
			return 0;
		}
		m_error = 2;
		return 0;
	}
};

/* 0x8153CB1C */
class SizeAttrHandler : public RosterAttrHandlerBase {
public:
	virtual ~SizeAttrHandler() {}
	virtual int Handle(const void *attrList)
	{
		SceSize nameLen = sce_paf_strlen("size");
		const SaxAttr *attr = static_cast<const SaxAttr *>(ScebXCe_2AD8DA26(attrList, "size", nameLen));
		if (attr != NULL) {
			long val = sce_paf_atol(attr->value);
			if (m_outBuf == NULL || m_outBuf->Write(&val, 4) < 0)
				m_error = 2;
			return 0;
		}
		m_error = 2;
		return 0;
	}
};

/* 0x8153CB30 */
class TotalAttrHandler : public RosterAttrHandlerBase {
public:
	virtual ~TotalAttrHandler() {}
	virtual int Handle(const void *attrList)
	{
		SceSize nameLen = sce_paf_strlen("total");
		const SaxAttr *attr = static_cast<const SaxAttr *>(ScebXCe_2AD8DA26(attrList, "total", nameLen));
		if (attr != NULL) {
			long val = sce_paf_atol(attr->value);
			if (m_outBuf == NULL || m_outBuf->Write(&val, 4) < 0)
				m_error = 2;
			return 0;
		}
		m_error = 2;
		return 0;
	}
};

/* 0x8153CB44 */
class JidAttrHandler : public RosterAttrHandlerBase {
public:
	virtual ~JidAttrHandler() {}
	virtual int Handle(const void *attrList)
	{
		SceSize nameLen = sce_paf_strlen("jid");
		const SaxAttr *attr = static_cast<const SaxAttr *>(ScebXCe_2AD8DA26(attrList, "jid", nameLen));
		if (attr == NULL) {
			m_error = 2;
			return 0;
		}
		const char *str = attr->value;
		SceSize len = attr->valueLen;
		SceNpId npId;
		sce_paf_memset(&npId, 0, sizeof(npId));
		if (str != NULL && len != 0) {
			SceSize i = 0;
			while (i < len) {
				char ch = str[i];
				if ((sce_paf_look_ctype_table(ch) & 7) == 0 &&
				    ch != '+' && ch != '-' && ch != '_' && ch != '.')
					break;
				i++;
			}
			if (i != 0 && str[i] == '@' && i <= 16) {
				sce_paf_memcpy(npId.handle.data, str, i);
				if (str[i] == '@')
					i++;
				const char *domain = &str[i];
				if ((sce_paf_look_ctype_table(static_cast<unsigned char>(domain[0])) & 7) != 0 &&
				    (sce_paf_look_ctype_table(static_cast<unsigned char>(domain[1])) & 7) != 0 &&
				    domain[2] == '.') {
					npId.opt[0] = static_cast<SceUInt8>(domain[0]);
					npId.opt[1] = static_cast<SceUInt8>(domain[1]);
					if ((sce_paf_look_ctype_table(static_cast<unsigned char>(domain[3])) & 7) != 0 &&
					    (sce_paf_look_ctype_table(static_cast<unsigned char>(domain[4])) & 7) != 0 &&
					    domain[5] == '.') {
						npId.opt[2] = static_cast<SceUInt8>(domain[3]);
						npId.opt[3] = static_cast<SceUInt8>(domain[4]);
						const char *p = domain + 6;
						while (*p != '.' && *p != '\0')
							p++;
						if (*p == '.' && sce_paf_strncmp(p + 1, "playstation.net", 16) == 0) {
							npId.handle.term = 1;
							if (m_outBuf == NULL || m_outBuf->Write(&npId, sizeof(npId)) < 0)
								m_error = 2;
							return 0;
						}
					}
				}
			}
		}
		m_error = 2;
		return 0;
	}
};

/* 0x8153CB58 */
class SubscriptionAttrHandler : public RosterAttrHandlerBase {
public:
	virtual ~SubscriptionAttrHandler() {}
	virtual int Handle(const void *attrList)
	{
		SceSize nameLen = sce_paf_strlen("subscription");
		const SaxAttr *attr = static_cast<const SaxAttr *>(ScebXCe_2AD8DA26(attrList, "subscription", nameLen));
		if (attr != NULL) {
			int val = sce_paf_atoi(attr->value);
			if (m_outBuf == NULL || m_outBuf->Write(&val, 4) < 0)
				m_error = 2;
			return 0;
		}
		m_error = 2;
		return 0;
	}
};

/* 0x8153CAF4 */
class UpdDateAttrHandler : public RosterAttrHandlerBase {
public:
	virtual ~UpdDateAttrHandler() {}
	virtual int Handle(const void *attrList)
	{
		SceSize nameLen = sce_paf_strlen("upd-date");
		const SaxAttr *attr = static_cast<const SaxAttr *>(ScebXCe_2AD8DA26(attrList, "upd-date", nameLen));
		if (attr != NULL) {
			SceRtcTick utc;
			if (sceRtcParseRFC3339(&utc, attr->value) >= 0) {
				if (m_outBuf == NULL || m_outBuf->Write(&utc, sizeof(utc)) < 0)
					m_error = 2;
				return 0;
			}
		}
		m_error = 2;
		return 0;
	}
};

/* 0x8153CB6C */
class MsgFlagAttrHandler : public RosterAttrHandlerBase {
public:
	virtual ~MsgFlagAttrHandler() {}
	virtual int Handle(const void *attrList)
	{
		int val = 0;
		SceSize nameLen = sce_paf_strlen("msg-flag");
		const SaxAttr *attr = static_cast<const SaxAttr *>(ScebXCe_2AD8DA26(attrList, "msg-flag", nameLen));
		if (attr != NULL)
			val = sce_paf_atoi(attr->value);
		if (m_outBuf == NULL || m_outBuf->Write(&val, 4) < 0)
			m_error = 2;
		return 0;
	}
};

/* 0x8153CAB8 (size 0x30) */
class RosterXmlNodeBase {
public:
	__attribute__((noinline)) RosterXmlNodeBase()
		: m_done(1), m_state(0), m_error(0), m_tagName(""), m_outBuf(NULL) {}
	__attribute__((noinline)) virtual ~RosterXmlNodeBase() {}

	__attribute__((noinline)) virtual void Reset()
	{
		m_done = 1;
		m_state = 0;
		m_error = 0;
		if (m_outBuf != NULL)
			m_outBuf->Clear();
		for (paf::list<RosterAttrHandlerBase *>::iterator it = m_reqAttrs.begin();
		     it != m_reqAttrs.end(); ++it) {
			if ((*it)->m_outBuf != NULL)
				(*it)->m_outBuf->Clear();
		}
		for (paf::list<RosterAttrHandlerBase *>::iterator it = m_optAttrs.begin();
		     it != m_optAttrs.end(); ++it) {
			if ((*it)->m_outBuf != NULL)
				(*it)->m_outBuf->Clear();
		}
	}
	virtual int Clear()
	{
		Reset();
		m_tagName = "";
		m_outBuf = NULL;
		return 0;
	}
	virtual void OnText(const char *ch, SceSize len) { (void)ch; (void)len; }
	virtual void OnChildStart(const char *tag, const void *attrList) = 0;
	virtual void OnChildText(const char *ch, SceSize len) { (void)ch; (void)len; }
	virtual void OnChildEnd(const char *tag) = 0;

	__attribute__((noinline)) void ProcessAttrs(const void *attrList)
	{
		for (paf::list<RosterAttrHandlerBase *>::iterator it = m_reqAttrs.begin();
		     it != m_reqAttrs.end(); ++it) {
			(*it)->Handle(attrList);
			if ((*it)->m_error != 0) {
				m_error = (*it)->m_error;
				return;
			}
		}
		for (paf::list<RosterAttrHandlerBase *>::iterator it = m_optAttrs.begin();
		     it != m_optAttrs.end(); ++it) {
			(*it)->Handle(attrList);
			int err = (*it)->m_error;
			if (err == 2) {
				(*it)->m_error = 0;
			} else if (err == 1) {
				m_error = 1;
				return;
			}
		}
	}

	__attribute__((noinline)) void StartElement(const char *tag, const void *attrList)
	{
		if (m_error != 0)
			return;
		if (m_state == 0) {
			if (sce_paf_strcmp(tag, m_tagName) != 0) {
				m_error = 2;
				return;
			}
			ProcessAttrs(attrList);
			m_state = 1;
		} else if (m_state == 1) {
			OnChildStart(tag, attrList);
			m_state = 2;
		} else if (m_state == 2) {
			OnChildStart(tag, attrList);
		} else if (m_state == 3) {
			m_error = 2;
		} else {
			m_error = 1;
		}
	}

	__attribute__((noinline)) void EndElement(const char *tag)
	{
		if (m_error != 0)
			return;
		if (m_state == 1) {
			if (sce_paf_strcmp(tag, m_tagName) != 0) {
				m_error = 2;
				return;
			}
			m_state = 3;
		} else if (m_state == 2) {
			OnChildEnd(tag);
			if (m_done != 0)
				m_state = 1;
		} else if (m_state == 0 || m_state == 3) {
			m_error = 2;
		} else {
			m_error = 1;
		}
	}

	__attribute__((noinline)) void AddRequiredAttr(RosterAttrHandlerBase *h)
	{
		if (h != NULL)
			m_reqAttrs.push_back(h);
	}
	__attribute__((noinline)) void AddOptionalAttr(RosterAttrHandlerBase *h)
	{
		if (h != NULL)
			m_optAttrs.push_back(h);
	}

	SceUInt8 m_done;				/* +0x04 */
	int m_state;					/* +0x08 */
	int m_error;					/* +0x0C */
	const char *m_tagName;				/* +0x10 */
	RosterSaxBuf *m_outBuf;				/* +0x14 */
	paf::list<RosterAttrHandlerBase *> m_reqAttrs;	/* +0x18 */
	paf::list<RosterAttrHandlerBase *> m_optAttrs;	/* +0x24 */
};

/* 0x8153CBA8 (size 0x30) */
class RosterItemNode : public RosterXmlNodeBase {
public:
	__attribute__((noinline)) RosterItemNode()
	{
		m_tagName = "item";
	}
	virtual ~RosterItemNode() {}
	virtual void OnChildStart(const char *tag, const void *attrList) { (void)tag; (void)attrList; }
	virtual void OnChildEnd(const char *tag) { (void)tag; }
};

/* 0x8153CB80 (size 0x60) */
class RosterListNode : public RosterXmlNodeBase {
public:
	__attribute__((noinline)) RosterListNode()
		: m_maxItems(0), m_curItems(0), m_itemNode(NULL)
	{
		m_tagName = "list";
		m_sizeBuf.m_targetPtr = &m_maxItems;
		m_sizeAttr.m_outBuf = &m_sizeBuf;
		AddRequiredAttr(&m_sizeAttr);
	}
	virtual ~RosterListNode() {}

	virtual void Reset()
	{
		RosterXmlNodeBase::Reset();
		m_maxItems = 0;
		m_curItems = 0;
		if (m_itemNode != NULL)
			m_itemNode->Reset();
	}
	virtual int Clear()
	{
		Reset();
		m_tagName = "";
		m_outBuf = NULL;
		m_maxItems = 0;
		m_curItems = 0;
		m_itemNode = NULL;
		return 0;
	}
	virtual void OnChildStart(const char *tag, const void *attrList)
	{
		if (m_error != 0)
			return;
		if (m_itemNode == NULL || m_curItems == m_maxItems) {
			m_error = 2;
			return;
		}
		m_itemNode->StartElement(tag, attrList);
		if (m_itemNode->m_error != 0) {
			m_error = m_itemNode->m_error;
		} else {
			m_done = 0;
		}
	}
	virtual void OnChildEnd(const char *tag)
	{
		if (m_error != 0)
			return;
		if (m_itemNode == NULL || m_curItems == m_maxItems) {
			m_error = 2;
			return;
		}
		m_itemNode->EndElement(tag);
		if (m_itemNode->m_error != 0) {
			m_error = m_itemNode->m_error;
			return;
		}
		m_curItems++;
		if (m_outBuf != NULL) {
			void *src = NULL;
			SceSize len = 0;
			if (m_itemNode->m_outBuf != NULL)
				src = m_itemNode->m_outBuf->GetBuffer();
			if (m_itemNode->m_outBuf != NULL)
				len = m_itemNode->m_outBuf->GetUsed();
			if (m_outBuf->Write(src, len) < 0)
				m_error = 2;
		}
		m_itemNode->Reset();
		if (m_curItems == m_maxItems)
			m_done = 1;
	}

	__attribute__((noinline)) void SetSizeDelegate(RosterSaxBuf *delegate)
	{
		m_sizeBuf.m_delegate = delegate;
	}
	void SetItemNode(RosterXmlNodeBase *node) { m_itemNode = node; }

	SceUInt32 m_maxItems;		/* +0x30 */
	SceUInt32 m_curItems;		/* +0x34 */
	RosterXmlNodeBase *m_itemNode;	/* +0x38 */
	RosterListSizeBuf m_sizeBuf;	/* +0x3C */
	SizeAttrHandler m_sizeAttr;	/* +0x54 */
};

/* bXCe::Sax::DocumentHandler 12-slot base */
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

/* 0x8153CA90 */
class AcceptFriendNode : public RosterXmlNodeBase {
public:
	AcceptFriendNode() : m_pad(0)
	{
		m_resultAttr.m_outBuf = &m_resultBuf;
		m_error = 0;
		m_tagName = "friendlist";
		AddRequiredAttr(&m_resultAttr);
	}
	virtual ~AcceptFriendNode() {}
	virtual void OnChildStart(const char *tag, const void *attrList) { (void)tag; (void)attrList; }
	virtual void OnChildEnd(const char *tag) { (void)tag; }

	int m_pad;			/* +0x30 */
	RosterSaxBuf m_resultBuf;	/* +0x34 */
	ResultAttrHandler m_resultAttr;	/* +0x48 */
};

/* 0x8153CA58 */
class AcceptFriendParser : public RosterSaxParserBase {
public:
	__attribute__((noinline)) AcceptFriendParser() {}
	virtual ~AcceptFriendParser() {}
	__attribute__((noinline)) void SetResultBuf(int *outResult)
	{
		m_outResultBuf.SetBuffer(outResult, 4);
	}
	virtual int startDocument()
	{
		m_node.m_resultBuf.m_delegate = &m_outResultBuf;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri; (void)qName;
		m_node.StartElement(localName, attrs);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri; (void)qName;
		m_node.EndElement(localName);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

	AcceptFriendNode m_node;	/* +0x04 */
	RosterSaxBuf m_outResultBuf;	/* +0x58 */
};

/* 0x8153CC08 */
class DeleteFriendNode : public RosterXmlNodeBase {
public:
	DeleteFriendNode() : m_pad(0)
	{
		m_resultAttr.m_outBuf = &m_resultBuf;
		m_error = 0;
		m_tagName = "friendlist";
		AddRequiredAttr(&m_resultAttr);
	}
	virtual ~DeleteFriendNode() {}
	virtual void OnChildStart(const char *tag, const void *attrList) { (void)tag; (void)attrList; }
	virtual void OnChildEnd(const char *tag) { (void)tag; }

	int m_pad;
	RosterSaxBuf m_resultBuf;
	ResultAttrHandler m_resultAttr;
};

/* 0x8153CBD0 */
class DeleteFriendParser : public RosterSaxParserBase {
public:
	__attribute__((noinline)) DeleteFriendParser() {}
	virtual ~DeleteFriendParser() {}
	void SetResultBuf(int *outResult) { m_outResultBuf.SetBuffer(outResult, 4); }
	virtual int startDocument()
	{
		m_node.m_resultBuf.m_delegate = &m_outResultBuf;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri; (void)qName;
		m_node.StartElement(localName, attrs);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri; (void)qName;
		m_node.EndElement(localName);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

	DeleteFriendNode m_node;
	RosterSaxBuf m_outResultBuf;
};

/* 0x8153CD28 */
class RequestFriendNode : public RosterXmlNodeBase {
public:
	RequestFriendNode() : m_pad(0)
	{
		m_resultAttr.m_outBuf = &m_resultBuf;
		m_error = 0;
		m_tagName = "friendlist";
		AddRequiredAttr(&m_resultAttr);
	}
	virtual ~RequestFriendNode() {}
	virtual void OnChildStart(const char *tag, const void *attrList) { (void)tag; (void)attrList; }
	virtual void OnChildEnd(const char *tag) { (void)tag; }

	int m_pad;
	RosterSaxBuf m_resultBuf;
	ResultAttrHandler m_resultAttr;
};

/* 0x8153CCF0 */
class RequestFriendParser : public RosterSaxParserBase {
public:
	__attribute__((noinline)) RequestFriendParser() {}
	virtual ~RequestFriendParser() {}
	void SetResultBuf(int *outResult) { m_outResultBuf.SetBuffer(outResult, 4); }
	virtual int startDocument()
	{
		m_node.m_resultBuf.m_delegate = &m_outResultBuf;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri; (void)qName;
		m_node.StartElement(localName, attrs);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri; (void)qName;
		m_node.EndElement(localName);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

	RequestFriendNode m_node;
	RosterSaxBuf m_outResultBuf;
};

/* 0x8153CD88 */
class UpdateBlockListNode : public RosterXmlNodeBase {
public:
	UpdateBlockListNode() : m_pad(0)
	{
		m_resultAttr.m_outBuf = &m_resultBuf;
		m_error = 0;
		m_tagName = "blocklist";
		AddRequiredAttr(&m_resultAttr);
	}
	virtual ~UpdateBlockListNode() {}
	virtual void OnChildStart(const char *tag, const void *attrList) { (void)tag; (void)attrList; }
	virtual void OnChildEnd(const char *tag) { (void)tag; }

	int m_pad;
	RosterSaxBuf m_resultBuf;
	ResultAttrHandler m_resultAttr;
};

/* 0x8153CD50 */
class UpdateBlockListParser : public RosterSaxParserBase {
public:
	__attribute__((noinline)) UpdateBlockListParser() {}
	virtual ~UpdateBlockListParser() {}
	void SetResultBuf(int *outResult) { m_outResultBuf.SetBuffer(outResult, 4); }
	virtual int startDocument()
	{
		m_node.m_resultBuf.m_delegate = &m_outResultBuf;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri; (void)qName;
		m_node.StartElement(localName, attrs);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri; (void)qName;
		m_node.EndElement(localName);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

	UpdateBlockListNode m_node;
	RosterSaxBuf m_outResultBuf;
};

/* 0x8153CC68 */
class BlockListRootNode : public RosterXmlNodeBase {
public:
	__attribute__((noinline)) BlockListRootNode() : m_pad(0)
	{
		m_tagName = "blocklist";
		sce_paf_memset(&m_curNpId, 0, sizeof(m_curNpId));
		m_itemNode.AddRequiredAttr(&m_jidAttr);
		if (m_itemNode.m_error != 0) {
			m_error = 1;
			return;
		}
		m_listNode.SetItemNode(&m_itemNode);
		m_listNode.AddRequiredAttr(&m_totalAttr);
		if (m_listNode.m_error != 0) {
			m_error = 1;
			return;
		}
		m_resultAttr.m_outBuf = &m_resultBuf;
		m_totalAttr.m_outBuf = &m_totalBuf;
		m_itemNode.m_outBuf = &m_itemBuf;
		m_jidAttr.m_outBuf = &m_jidBuf;
		m_listNode.m_outBuf = &m_listBuf;
		m_itemBuf.SetBuffer(&m_curNpId, sizeof(m_curNpId));
		m_jidBuf.SetBuffer(&m_curNpId, sizeof(m_curNpId));
		m_error = 0;
		AddRequiredAttr(&m_resultAttr);
	}
	__attribute__((noinline)) virtual ~BlockListRootNode() {}

	virtual void OnChildStart(const char *tag, const void *attrList)
	{
		if (m_pad != 0)
			return;
		if (sce_paf_strcmp(tag, "item") == 0)
			m_itemBuf.Write(&m_curNpId, sizeof(m_curNpId));
		m_done = 0;
		m_listNode.StartElement(tag, attrList);
		if (m_listNode.m_error != 0)
			m_error = m_listNode.m_error;
	}
	virtual void OnChildEnd(const char *tag)
	{
		if (m_pad != 0)
			return;
		m_listNode.EndElement(tag);
		if (m_listNode.m_error != 0)
			m_error = m_listNode.m_error;
		if (sce_paf_strcmp(tag, m_listNode.m_tagName) == 0)
			m_done = 1;
	}

	int m_pad;			/* +0x30 */
	RosterListNode m_listNode;	/* +0x34 */
	SceNpId m_curNpId;		/* +0x94 */
	RosterSaxBuf m_resultBuf;	/* +0xB8 */
	RosterSaxBuf m_totalBuf;	/* +0xCC */
	RosterSaxBuf m_itemBuf;		/* +0xE0 */
	RosterSaxBuf m_jidBuf;		/* +0xF4 */
	RosterSaxBuf m_listBuf;		/* +0x108 */
	RosterSaxBuf m_unusedBuf;	/* +0x11C */
	ResultAttrHandler m_resultAttr;	/* +0x130 */
	TotalAttrHandler m_totalAttr;	/* +0x13C */
	RosterItemNode m_itemNode;	/* +0x148 */
	JidAttrHandler m_jidAttr;	/* +0x178 */
};

/* 0x8153CC30 */
class BlockListParser : public RosterSaxParserBase {
public:
	__attribute__((noinline)) BlockListParser() {}
	virtual ~BlockListParser() {}

	__attribute__((noinline)) void SetResultBuf(int *outResult) { m_outResultBuf.SetBuffer(outResult, 4); }
	__attribute__((noinline)) void SetEntriesBuf(SceNpId *outEntries, SceUInt32 maxCount) { m_outEntriesBuf.SetBuffer(outEntries, sizeof(SceNpId) * maxCount); }
	__attribute__((noinline)) void SetCountBuf(SceUInt32 *outCount) { m_outCountBuf.SetBuffer(outCount, 4); }
	__attribute__((noinline)) void SetTotalBuf(SceUInt32 *outTotal) { m_outTotalBuf.SetBuffer(outTotal, 4); }

	virtual int startDocument()
	{
		m_node.m_resultBuf.m_delegate = &m_outResultBuf;
		m_node.m_listBuf.m_delegate = &m_outEntriesBuf;
		m_node.m_listNode.SetSizeDelegate(&m_outCountBuf);
		m_node.m_totalBuf.m_delegate = &m_outTotalBuf;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri; (void)qName;
		m_node.StartElement(localName, attrs);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri; (void)qName;
		m_node.EndElement(localName);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

	BlockListRootNode m_node;
	RosterSaxBuf m_outResultBuf;
	RosterSaxBuf m_outEntriesBuf;
	RosterSaxBuf m_outCountBuf;
	RosterSaxBuf m_outTotalBuf;
};

/* 0x8153CCC8 */
class FriendListRootNode : public RosterXmlNodeBase {
public:
	__attribute__((noinline)) FriendListRootNode() : m_pad(0)
	{
		m_tagName = "friendlist";
		sce_paf_memset(&m_curItem, 0, sizeof(m_curItem));
		m_itemNode.AddRequiredAttr(&m_jidAttr);
		m_itemNode.AddRequiredAttr(&m_subAttr);
		m_itemNode.AddOptionalAttr(&m_updDateAttr);
		m_itemNode.AddOptionalAttr(&m_msgFlagAttr);
		if (m_itemNode.m_error != 0) {
			m_error = 1;
			return;
		}
		m_listNode.SetItemNode(&m_itemNode);
		m_listNode.AddRequiredAttr(&m_totalAttr);
		if (m_listNode.m_error != 0) {
			m_error = 1;
			return;
		}
		m_resultAttr.m_outBuf = &m_resultBuf;
		m_totalAttr.m_outBuf = &m_totalBuf;
		m_itemNode.m_outBuf = &m_itemBuf;
		m_jidAttr.m_outBuf = &m_jidBuf;
		m_subAttr.m_outBuf = &m_subBuf;
		m_updDateAttr.m_outBuf = &m_updDateBuf;
		m_msgFlagAttr.m_outBuf = &m_msgFlagBuf;
		m_listNode.m_outBuf = &m_listBuf;
		m_itemBuf.SetBuffer(&m_curItem, sizeof(m_curItem));
		m_jidBuf.SetBuffer(&m_curItem.npId, sizeof(m_curItem.npId));
		m_subBuf.SetBuffer(&m_curItem.subscription, 4);
		m_updDateBuf.SetBuffer(&m_curItem.updateDate, 8);
		m_msgFlagBuf.SetBuffer(&m_curItem.msgFlag, 4);
		m_error = 0;
		AddRequiredAttr(&m_resultAttr);
	}
	__attribute__((noinline)) virtual ~FriendListRootNode() {}

	virtual void OnChildStart(const char *tag, const void *attrList)
	{
		if (m_pad != 0)
			return;
		if (sce_paf_strcmp(tag, "item") == 0)
			m_itemBuf.Write(&m_curItem, sizeof(m_curItem));
		m_done = 0;
		m_listNode.StartElement(tag, attrList);
		if (m_listNode.m_error != 0)
			m_error = m_listNode.m_error;
	}
	virtual void OnChildEnd(const char *tag)
	{
		if (m_pad != 0)
			return;
		m_listNode.EndElement(tag);
		if (m_listNode.m_error != 0)
			m_error = m_listNode.m_error;
		if (sce_paf_strcmp(tag, m_listNode.m_tagName) == 0)
			m_done = 1;
	}

	int m_pad;
	RosterListNode m_listNode;
	NpRosterFriendEntry m_curItem;
	RosterSaxBuf m_resultBuf;
	RosterSaxBuf m_totalBuf;
	RosterSaxBuf m_itemBuf;
	RosterSaxBuf m_jidBuf;
	RosterSaxBuf m_subBuf;
	RosterSaxBuf m_updDateBuf;
	RosterSaxBuf m_msgFlagBuf;
	RosterSaxBuf m_listBuf;
	RosterSaxBuf m_unusedBuf;
	ResultAttrHandler m_resultAttr;
	TotalAttrHandler m_totalAttr;
	RosterItemNode m_itemNode;
	JidAttrHandler m_jidAttr;
	SubscriptionAttrHandler m_subAttr;
	UpdDateAttrHandler m_updDateAttr;
	MsgFlagAttrHandler m_msgFlagAttr;
};

/* 0x8153CC90 */
class FriendListParser : public RosterSaxParserBase {
public:
	__attribute__((noinline)) FriendListParser() {}
	virtual ~FriendListParser() {}

	__attribute__((noinline)) void SetResultBuf(int *outResult) { m_outResultBuf.SetBuffer(outResult, 4); }
	__attribute__((noinline)) void SetEntriesBuf(NpRosterFriendEntry *outEntries, SceUInt32 maxCount) { m_outEntriesBuf.SetBuffer(outEntries, sizeof(NpRosterFriendEntry) * maxCount); }
	__attribute__((noinline)) void SetCountBuf(SceUInt32 *outCount) { m_outCountBuf.SetBuffer(outCount, 4); }
	__attribute__((noinline)) void SetTotalBuf(SceUInt32 *outTotal) { m_outTotalBuf.SetBuffer(outTotal, 4); }

	virtual int startDocument()
	{
		m_node.m_resultBuf.m_delegate = &m_outResultBuf;
		m_node.m_listBuf.m_delegate = &m_outEntriesBuf;
		m_node.m_listNode.SetSizeDelegate(&m_outCountBuf);
		m_node.m_totalBuf.m_delegate = &m_outTotalBuf;
		return 0;
	}
	virtual int startElement(const char *uri, const char *localName, const char *qName, const void *attrs)
	{
		(void)uri; (void)qName;
		m_node.StartElement(localName, attrs);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}
	virtual int endElement(const char *uri, const char *localName, const char *qName)
	{
		(void)uri; (void)qName;
		m_node.EndElement(localName);
		return (m_node.m_error != 0) ? NP_ROSTER_ERROR_INVALID_RESPONSE : 0;
	}

	FriendListRootNode m_node;
	RosterSaxBuf m_outResultBuf;
	RosterSaxBuf m_outEntriesBuf;
	RosterSaxBuf m_outCountBuf;
	RosterSaxBuf m_outTotalBuf;
};

/* 0x8130B018..0x8130B14A */
class RosterSaxCtx {
public:
	__attribute__((noinline)) RosterSaxCtx()
		: m_parser(NULL), m_handler(NULL), m_state(SAX_STATE_UNINIT) {}
	__attribute__((noinline)) ~RosterSaxCtx()
	{
		if (m_handler != NULL)
			delete m_handler;
	}
	__attribute__((noinline)) int Open()
	{
		if (m_state != SAX_STATE_UNINIT)
			return NP_ROSTER_ERR_INTERNAL_STATE;
		m_parser = static_cast<BxceSaxParserLayout *>(ScebXCe_B8DDE741(216));
		if (m_parser == NULL)
			return NP_ROSTER_ERROR_OUT_OF_MEMORY;
		if (ScebXCe_C85586BD(m_parser) == 0) {
			m_state = SAX_STATE_IDLE;
			return 0;
		}
		ScebXCe_EC560647(m_parser);
		m_parser = NULL;
		return NP_ROSTER_ERR_INTERNAL_FAIL;
	}
	__attribute__((noinline)) int Close()
	{
		if (m_state == SAX_STATE_UNINIT)
			return NP_ROSTER_ERR_INTERNAL_STATE;
		ScebXCe_928189AB(m_parser);
		if (m_parser != NULL)
			ScebXCe_EC560647(m_parser);
		m_parser = NULL;
		m_state = SAX_STATE_UNINIT;
		return 0;
	}
	__attribute__((noinline)) void Reset()
	{
		ScebXCe_9E06C329(m_parser);
	}
	__attribute__((noinline)) int ParseChunk(const void *chunk, SceSize len, SceUInt8 isFinal)
	{
		if (m_state == SAX_STATE_UNINIT)
			return NP_ROSTER_ERR_INTERNAL_STATE;
		int ret = ScebXCe_4E9A7061(m_parser, chunk, len, isFinal);
		if (ret == SCE_XML_STATUS_NEED_MORE || ret == 0) {
			m_state = (isFinal != 0) ? SAX_STATE_FINISHED : SAX_STATE_PARSING;
			return 0;
		}
		m_state = SAX_STATE_ERROR;
		return NP_ROSTER_ERROR_INVALID_RESPONSE;
	}
	__attribute__((noinline)) int EndParse()
	{
		if (m_state == SAX_STATE_UNINIT)
			return NP_ROSTER_ERR_INTERNAL_STATE;
		if (m_handler != NULL) {
			delete m_handler;
			m_handler = NULL;
		}
		m_parser->handler = NULL;
		m_parser->hasHandler = 0;
		ScebXCe_9E06C329(m_parser);
		m_state = SAX_STATE_IDLE;
		return 0;
	}
	int InstallHandler(RosterSaxParserBase *handler)
	{
		if (handler == NULL)
			return NP_ROSTER_ERROR_OUT_OF_MEMORY;
		m_handler = handler;
		m_parser->handler = handler;
		m_parser->hasHandler = 1;
		m_state = SAX_STATE_READY;
		return 0;
	}

	BxceSaxParserLayout *m_parser;
	RosterSaxParserBase *m_handler;
	SaxState m_state;
};

static RosterSaxCtx s_saxCtx;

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
		ret = s_saxCtx.Open();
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
	s_saxCtx.Close();
	s_xmlInitialized = 0;
}

static __attribute__((noinline)) void freeXmlPtr(char *xmlText)
{
	if (xmlText != NULL)
		ScebXCe_EC560647(xmlText);
}

int npRosterXmlFreeSerialized(char *xmlText)
{
	if (xmlText == NULL)
		return NP_ROSTER_ERR_INTERNAL_ARG;
	freeXmlPtr(xmlText);
	return 0;
}

int npRosterXmlParseChunk(const void *chunk, SceSize chunkLen, SceUInt8 isFinal)
{
	int ret = s_saxCtx.ParseChunk(chunk, chunkLen, isFinal);
	if (ret >= 0)
		return 0;
	if (s_xmlInitialized != 0)
		s_saxCtx.Reset();
	return ret;
}

int npRosterXmlEndParse(void)
{
	return s_saxCtx.EndParse();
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
	if (s_saxCtx.m_state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	RequestFriendParser *p = new RequestFriendParser();
	if (p == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	p->SetResultBuf(outResult);
	return s_saxCtx.InstallHandler(p);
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
	if (s_saxCtx.m_state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	AcceptFriendParser *p = new AcceptFriendParser();
	if (p == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	p->SetResultBuf(outResult);
	return s_saxCtx.InstallHandler(p);
}

int npRosterXmlBuildDeleteFriend(const SceNpId *npId, const char *ticketBase64,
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
	ret = buildDeleteFriendXml(&b, npId, ticketBase64, sce_paf_strlen(ticketBase64),
				   s_envStr, s_protoVersion);
	if (ret >= 0)
		ret = xmlBuilderSerialize(&b, outXml, outLen);
	xmlBuilderClose(&b);
	xmlBuilderDestroy(&b);
	return ret;
}

int npRosterXmlBeginParseDeleteFriend(int *outResult)
{
	if (s_saxCtx.m_state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	DeleteFriendParser *p = new DeleteFriendParser();
	if (p == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	p->SetResultBuf(outResult);
	return s_saxCtx.InstallHandler(p);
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
	if (s_saxCtx.m_state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	BlockListParser *p = new BlockListParser();
	if (p == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	p->SetResultBuf(outResult);
	p->SetEntriesBuf(outEntries, maxCount);
	p->SetCountBuf(outCount);
	p->SetTotalBuf(outTotal);
	return s_saxCtx.InstallHandler(p);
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
	if (s_saxCtx.m_state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	UpdateBlockListParser *p = new UpdateBlockListParser();
	if (p == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	p->SetResultBuf(outResult);
	return s_saxCtx.InstallHandler(p);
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
	if (s_saxCtx.m_state != SAX_STATE_IDLE)
		return NP_ROSTER_ERR_INTERNAL_STATE;
	FriendListParser *p = new FriendListParser();
	if (p == NULL)
		return NP_ROSTER_ERROR_OUT_OF_MEMORY;
	p->SetResultBuf(outResult);
	p->SetEntriesBuf(outEntries, maxCount);
	p->SetCountBuf(outCount);
	p->SetTotalBuf(outTotal);
	return s_saxCtx.InstallHandler(p);
}
