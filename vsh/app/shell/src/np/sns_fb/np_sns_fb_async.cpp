/*
 * np_sns_fb_async.cpp
 * Async job classes and IPC launchers for SceNpSnsFb server
 * (3.650.011-CEX: 0x8133FBDE..0x813408E6, 0x81341E44..0x813423AC).
 */
#include "../ipc/np_ipc_internal.h"
#include "np_sns_fb_internal.h"

#define NP_SNS_FB_ERROR_INVALID_CTX	(-2141875200)	/* 0x80559400 */
#define NP_SNS_FB_ERROR_MSG_TOO_LONG	(-2141875181)	/* 0x80559413 */

extern int npSnsFbAbortRequest(int reqId);
extern int npSnsFbServerCheckClient(IPMI::Session *session);
extern int npSnsFbServerEnqueueJob(IPMI::Session *session, SceUInt32 ctxId,
				   sce::Np::SnsFb::SnsFbJobBase *job);

extern int npSnsFbReplyAsync03(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync05(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync07(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync09(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync0B(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync0D(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync0F(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync11(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync13(IPMI::Session *session, SceUInt32 reqId, int result, const void *data);
extern int npSnsFbReplyAsync1F(IPMI::Session *session, SceUInt32 reqId, int result,
			       const void *statusData, const void *outData);
extern int npSnsFbReplyAsync21(IPMI::Session *session, SceUInt32 reqId, int result,
			       const void *statusData, const void *outData);

extern int npSnsFbCheckAccountLink(int ctxId, int *outLinked, int *outStatus);
extern int npSnsFbUpdateSession(int ctxId, const char *account, const char *password,
				int *outHttpStatus);
extern int npSnsFbPostFeed(int ctxId, const char *message, const char *link,
			   const char *picture, const char *name, const char *caption,
			   int *outResult);
extern int npSnsFbPostTrophy(int ctxId, int titleId, const char *trophySet, int flag,
			     int trophyId, int grade, int count, int options, int *outHttpStatus);
extern int npSnsFbPostPurchase(int ctxId, int titleId, const char *productId, int rating,
			       int options, int *outHttpStatus);
extern int npSnsFbGetSettings(int ctxId, int flag, const char *keys, void *outBuf,
			      char *errBuf, int errSize, int extra);
extern int npSnsFbSetSettings(int ctxId, const void *params, const char *keys, void *outBuf,
			      char *errBuf, int errSize, int extra);
extern int npSnsFbPostWallMessage(int ctxId, int reqId, int targetId, int flags,
				  void *outBuf, char *errBuf, int errSize, int extra);
extern int npSnsFbPostWallPhoto(int ctxId, int reqId, int targetId, int flags,
				void *outBuf, char *errBuf, int errSize, int extra);

namespace sce {
namespace Np {
namespace SnsFb {

struct SnsFbAsync03Result {
	int result;
	int linked;
	int status;
};

struct SnsFbAsync07Result {
	int result;
	int outStatus;
};

struct SnsFbAsync11Result {
	int result;
	int reserved;
	SceInt64 postId;
	char msg[0x100];
};

struct SnsFbAsync1FResult {
	SceInt64 postId;
	char msg[0x1028];
};

/* Job 02: Check account link (vtable 0x8153CEF4, sizeof 0x38) */
class SnsFbJobCheckLink : public SnsFbJobBase {
public:
	SnsFbJobCheckLink(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId) {}
	virtual ~SnsFbJobCheckLink() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		return npSnsFbCheckAccountLink(static_cast<int>(m_ctxId), &m_linked, &m_status);
	}
	virtual void Finish(int err)
	{
		m_outResult = err;
		npSnsFbReplyAsync03(m_session, m_ipcReqId, err, &m_outResult);
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	int m_outResult;		/* +0x2C */
	int m_linked;			/* +0x30 */
	int m_status;			/* +0x34 */
};

/* Job 04: Update session (vtable 0x8153CF10, sizeof 0x38) */
class SnsFbJobUpdateSession : public SnsFbJobBase {
public:
	SnsFbJobUpdateSession(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			      const char *account, const char *password)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_account(account), m_password(password), m_httpStatus(0) {}
	virtual ~SnsFbJobUpdateSession() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		return npSnsFbUpdateSession(static_cast<int>(m_ctxId), m_account, m_password,
					    &m_httpStatus);
	}
	virtual void Finish(int err)
	{
		npSnsFbReplyAsync05(m_session, m_ipcReqId, err, &err);
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	const char *m_account;		/* +0x2C */
	const char *m_password;		/* +0x30 */
	int m_httpStatus;		/* +0x34 */
};

/* Job 06: Post feed (vtable 0x8153CF2C, sizeof 0x48) */
class SnsFbJobPostFeed : public SnsFbJobBase {
public:
	SnsFbJobPostFeed(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			 const char *message, const char *link, const char *picture,
			 SceInt64 extra)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_message(message), m_link(link), m_picture(picture),
		  m_extra(extra), m_outStatus(0) {}
	virtual ~SnsFbJobPostFeed() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		return npSnsFbPostFeed(static_cast<int>(m_ctxId), m_message, m_link, m_picture,
				       reinterpret_cast<const char *>(static_cast<int>(m_extra)),
				       reinterpret_cast<const char *>(static_cast<int>(m_extra >> 32)),
				       &m_outStatus);
	}
	virtual void Finish(int err)
	{
		SnsFbAsync07Result out;
		out.result = err;
		out.outStatus = m_outStatus;
		npSnsFbReplyAsync07(m_session, m_ipcReqId, err, &out);
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	const char *m_message;		/* +0x2C */
	const char *m_link;		/* +0x30 */
	const char *m_picture;		/* +0x34 */
	SceInt64 m_extra;		/* +0x38 */
	int m_outStatus;		/* +0x40 */
};

/* Job 08: Post trophy (vtable 0x8153CF48, sizeof 0x4C) */
class SnsFbJobPostTrophy : public SnsFbJobBase {
public:
	SnsFbJobPostTrophy(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			   int titleId, const char *trophySet, const char *name,
			   int trophyId, const char *caption, int count, int options)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_titleId(titleId), m_trophySet(trophySet), m_name(name), m_trophyId(trophyId),
		  m_caption(caption), m_count(count), m_options(options), m_httpStatus(0) {}
	virtual ~SnsFbJobPostTrophy() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		return npSnsFbPostTrophy(static_cast<int>(m_ctxId), m_titleId, m_trophySet,
					 reinterpret_cast<int>(m_name), m_trophyId,
					 reinterpret_cast<int>(m_caption), m_count, m_options,
					 &m_httpStatus);
	}
	virtual void Finish(int err)
	{
		SnsFbAsync07Result out;
		out.result = err;
		out.outStatus = m_httpStatus;
		npSnsFbReplyAsync09(m_session, m_ipcReqId, err, &out);
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	int m_titleId;			/* +0x2C */
	const char *m_trophySet;	/* +0x30 */
	const char *m_name;		/* +0x34 */
	int m_trophyId;			/* +0x38 */
	const char *m_caption;		/* +0x3C */
	int m_count;			/* +0x40 */
	int m_options;			/* +0x44 */
	int m_httpStatus;		/* +0x48 */
};

/* Job 0A: Post purchase (vtable 0x8153CF64, sizeof 0x40) */
class SnsFbJobPostPurchase : public SnsFbJobBase {
public:
	SnsFbJobPostPurchase(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			     int titleId, const char *productId, const char *description,
			     int options)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_titleId(titleId), m_productId(productId), m_description(description),
		  m_options(options), m_httpStatus(0) {}
	virtual ~SnsFbJobPostPurchase() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		return npSnsFbPostPurchase(static_cast<int>(m_ctxId), m_titleId, m_productId,
					   reinterpret_cast<int>(m_description), m_options,
					   &m_httpStatus);
	}
	virtual void Finish(int err)
	{
		SnsFbAsync07Result out;
		out.result = err;
		out.outStatus = m_httpStatus;
		npSnsFbReplyAsync0B(m_session, m_ipcReqId, err, &out);
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	int m_titleId;			/* +0x2C */
	const char *m_productId;	/* +0x30 */
	const char *m_description;	/* +0x34 */
	int m_options;			/* +0x38 */
	int m_httpStatus;		/* +0x3C */
};

/* Job 0C: Get settings (vtable 0x8153CF80, sizeof 0x2878) */
class SnsFbJobGetSettings : public SnsFbJobBase {
public:
	SnsFbJobGetSettings(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			    int flag, const void *params, const char *keys)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_flag(flag), m_keys(keys)
	{
		sceClibMemcpy_safe(m_params, params, sizeof(m_params));
	}
	virtual ~SnsFbJobGetSettings() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		char errBuf[0x100];
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		sceClibMemset(errBuf, 0, sizeof(errBuf));
		sceClibMemset(&m_outResult, 0, 0x1814);
		return npSnsFbGetSettings(static_cast<int>(m_ctxId), m_flag, m_keys,
					  m_outData, errBuf, 255, 0);
	}
	virtual void Finish(int err)
	{
		m_outResult = err;
		npSnsFbReplyAsync0D(m_session, m_ipcReqId, err, &m_outResult);
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	int m_flag;			/* +0x2C */
	SceUInt8 m_params[0x1030];	/* +0x30 */
	const char *m_keys;		/* +0x1060 */
	int m_outResult;		/* +0x1064 */
	SceUInt8 m_outData[0x1810];	/* +0x1068 */
};

/* Job 0E: Set settings (vtable 0x8153CF9C, sizeof 0x1270) */
class SnsFbJobSetSettings : public SnsFbJobBase {
public:
	SnsFbJobSetSettings(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			    const void *params, const char *keys)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_reserved(0), m_keys(keys)
	{
		sceClibMemcpy_safe(m_params, params, sizeof(m_params));
	}
	virtual ~SnsFbJobSetSettings() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		char errBuf[0x100];
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		sceClibMemset(errBuf, 0, sizeof(errBuf));
		sceClibMemset(&m_outResult, 0, 0x208);
		return npSnsFbSetSettings(static_cast<int>(m_ctxId), m_params + 8, m_keys,
					  m_outData, errBuf, 255, 0);
	}
	virtual void Finish(int err)
	{
		m_outResult = err;
		npSnsFbReplyAsync0F(m_session, m_ipcReqId, err, &m_outResult);
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	int m_reserved;			/* +0x2C */
	SceUInt8 m_params[0x1030];	/* +0x30 */
	const char *m_keys;		/* +0x1060 */
	int m_outResult;		/* +0x1064 */
	SceUInt8 m_outData[0x204];	/* +0x1068 */
};

/* Job 10/1E: Post wall message (vtable 0x8153CFB8, sizeof 0x1050) */
class SnsFbJobWallMessage : public SnsFbJobBase {
public:
	SnsFbJobWallMessage(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			    int flags, int targetUrl, int msgBuf, int isExtended)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_flags(flags), m_targetUrl(targetUrl), m_msgBuf(msgBuf),
		  m_isExtended(isExtended) {}
	virtual ~SnsFbJobWallMessage() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		char errBuf[0x100];
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		sceClibMemset(errBuf, 0, sizeof(errBuf));
		sceClibMemset(&m_postId, 0, 0x1010);
		return npSnsFbPostWallMessage(static_cast<int>(m_ctxId), static_cast<int>(m_ipcReqId),
					      static_cast<int>(m_ctxId), m_flags, &m_postId,
					      errBuf, 255, 0);
	}
	virtual void Finish(int err)
	{
		int status = err;
		if (m_isExtended != 0) {
			SnsFbAsync1FResult out;
			sceClibMemset(&out, 0, sizeof(out));
			if (status >= 0) {
				out.postId = m_postId;
				sceClibStrncpy(out.msg, m_msg, 0x1000);
			}
			npSnsFbReplyAsync1F(m_session, m_ipcReqId, status, &status, &out);
		} else {
			SnsFbAsync11Result out;
			sceClibMemset(&out, 0, sizeof(out));
			out.result = status;
			if (status >= 0) {
				if (static_cast<int>(sceClibStrnlen(m_msg, 0x1000)) <= 255) {
					sceClibStrncpy(out.msg, m_msg, 0xFF);
					out.postId = m_postId;
				} else {
					status = NP_SNS_FB_ERROR_MSG_TOO_LONG;
					out.result = NP_SNS_FB_ERROR_MSG_TOO_LONG;
				}
			}
			npSnsFbReplyAsync11(m_session, m_ipcReqId, status, &out);
		}
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	int m_flags;			/* +0x2C */
	int m_targetUrl;		/* +0x30 */
	int m_msgBuf;			/* +0x34 */
	int m_isExtended;		/* +0x38 */
	int m_reserved;			/* +0x3C */
	SceInt64 m_postId;		/* +0x40 */
	char m_msg[0x1008];		/* +0x48 */
};

/* Job 12/20: Post wall photo (vtable 0x8153CFD4, sizeof 0x1050) */
class SnsFbJobWallPhoto : public SnsFbJobBase {
public:
	SnsFbJobWallPhoto(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
			  int flags, int targetUrl, int msgBuf, int isExtended)
		: SnsFbJobBase("SceNpSnsFbServerJobItem"), m_session(session), m_ipcReqId(reqId), m_ctxId(ctxId),
		  m_flags(flags), m_targetUrl(targetUrl), m_msgBuf(msgBuf),
		  m_isExtended(isExtended) {}
	virtual ~SnsFbJobWallPhoto() {}
	virtual void OnCancel(int err)
	{
		npSnsFbAbortRequest(static_cast<int>(m_ctxId));
		SnsFbJobBase::Finish(err);
	}
	virtual int Run(void)
	{
		char errBuf[0x100];
		if (static_cast<int>(m_ctxId) <= 0) {
			return NP_SNS_FB_ERROR_INVALID_CTX;
		}
		sceClibMemset(errBuf, 0, sizeof(errBuf));
		sceClibMemset(&m_postId, 0, 0x1010);
		return npSnsFbPostWallPhoto(static_cast<int>(m_ctxId), static_cast<int>(m_ipcReqId),
					    static_cast<int>(m_ctxId), m_flags, &m_postId,
					    errBuf, 255, 0);
	}
	virtual void Finish(int err)
	{
		int status = err;
		if (m_isExtended != 0) {
			SnsFbAsync1FResult out;
			sceClibMemset(&out, 0, sizeof(out));
			if (status >= 0) {
				out.postId = m_postId;
				sceClibStrncpy(out.msg, m_msg, 0x1000);
			}
			npSnsFbReplyAsync21(m_session, m_ipcReqId, status, &status, &out);
		} else {
			SnsFbAsync11Result out;
			sceClibMemset(&out, 0, sizeof(out));
			out.result = status;
			if (status >= 0) {
				if (static_cast<int>(sceClibStrnlen(m_msg, 0x1000)) <= 255) {
					sceClibStrncpy(out.msg, m_msg, 0xFF);
					out.postId = m_postId;
				} else {
					status = NP_SNS_FB_ERROR_MSG_TOO_LONG;
					out.result = NP_SNS_FB_ERROR_MSG_TOO_LONG;
				}
			}
			npSnsFbReplyAsync13(m_session, m_ipcReqId, status, &out);
		}
	}

	IPMI::Session *m_session;	/* +0x20 */
	SceUInt32 m_ipcReqId;		/* +0x24 */
	SceUInt32 m_ctxId;		/* +0x28 */
	int m_flags;			/* +0x2C */
	int m_targetUrl;		/* +0x30 */
	int m_msgBuf;			/* +0x34 */
	int m_isExtended;		/* +0x38 */
	int m_reserved;			/* +0x3C */
	SceInt64 m_postId;		/* +0x40 */
	char m_msg[0x1008];		/* +0x48 */
};

} /* namespace SnsFb */
} /* namespace Np */
} /* namespace sce */

int npSnsFbAsync02(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobCheckLink *job =
		new sce::Np::SnsFb::SnsFbJobCheckLink(session, reqId, ctxId);
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sce::Np::SnsFb::SnsFbAsync03Result out;
	out.result = ret;
	out.linked = 0;
	out.status = 0;
	npSnsFbReplyAsync03(session, reqId, 0, &out);
	return 0;
}

int npSnsFbAsync04(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   const void *account, const void *password)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobUpdateSession *job =
		new sce::Np::SnsFb::SnsFbJobUpdateSession(
			session, reqId, ctxId,
			static_cast<const char *>(account),
			static_cast<const char *>(password));
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	npSnsFbReplyAsync05(session, reqId, 0, &ret);
	return 0;
}

int npSnsFbAsync06(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   const void *message, const void *link, const void *picture,
		   SceUInt32 valueLo, SceUInt32 valueHi)
{
	SceInt64 extra = static_cast<SceInt64>(valueLo) |
			 (static_cast<SceInt64>(valueHi) << 32);
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	const char *msgStr = static_cast<const char *>(message);
	const char *linkStr = static_cast<const char *>(link);
	const char *picStr = static_cast<const char *>(picture);
	if (msgStr != NULL && *msgStr == '\0') {
		msgStr = NULL;
	}
	if (linkStr != NULL && *linkStr == '\0') {
		linkStr = NULL;
	}
	if (picStr != NULL && *picStr == '\0') {
		picStr = NULL;
	}
	sce::Np::SnsFb::SnsFbJobPostFeed *job =
		new sce::Np::SnsFb::SnsFbJobPostFeed(session, reqId, ctxId, msgStr, linkStr, picStr, extra);
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sce::Np::SnsFb::SnsFbAsync07Result out;
	out.result = ret;
	out.outStatus = 0;
	npSnsFbReplyAsync07(session, reqId, 0, &out);
	return 0;
}

int npSnsFbAsync08(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   SceUInt32 titleId, const void *trophySet, const void *name,
		   SceUInt32 trophyId, const void *caption, SceUInt32 count, SceUInt32 options)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	const char *setStr = static_cast<const char *>(trophySet);
	const char *nameStr = static_cast<const char *>(name);
	const char *capStr = static_cast<const char *>(caption);
	if (setStr != NULL && *setStr == '\0') {
		setStr = NULL;
	}
	if (nameStr != NULL && *nameStr == '\0') {
		nameStr = NULL;
	}
	if (capStr != NULL && *capStr == '\0') {
		capStr = NULL;
	}
	sce::Np::SnsFb::SnsFbJobPostTrophy *job =
		new sce::Np::SnsFb::SnsFbJobPostTrophy(session, reqId, ctxId,
						       static_cast<int>(titleId),
						       setStr, nameStr, static_cast<int>(trophyId),
						       capStr, static_cast<int>(count),
						       static_cast<int>(options));
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sce::Np::SnsFb::SnsFbAsync07Result out;
	out.result = ret;
	out.outStatus = 0;
	npSnsFbReplyAsync09(session, reqId, 0, &out);
	return 0;
}

int npSnsFbAsync0A(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   SceUInt32 titleId, const void *productId, const void *description,
		   SceUInt32 options)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	const char *prodStr = static_cast<const char *>(productId);
	const char *descStr = static_cast<const char *>(description);
	if (prodStr != NULL && *prodStr == '\0') {
		prodStr = NULL;
	}
	if (descStr != NULL && *descStr == '\0') {
		descStr = NULL;
	}
	sce::Np::SnsFb::SnsFbJobPostPurchase *job =
		new sce::Np::SnsFb::SnsFbJobPostPurchase(session, reqId, ctxId,
							 static_cast<int>(titleId),
							 prodStr, descStr, static_cast<int>(options));
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	sce::Np::SnsFb::SnsFbAsync07Result out;
	out.result = ret;
	out.outStatus = 0;
	npSnsFbReplyAsync0B(session, reqId, 0, &out);
	return 0;
}

int npSnsFbAsync0C(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   SceUInt32 flag, const void *params, const void *keys)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobGetSettings *job =
		new sce::Np::SnsFb::SnsFbJobGetSettings(session, reqId, ctxId,
							static_cast<int>(flag),
							params,
							static_cast<const char *>(keys));
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	int err = ret;
	npSnsFbReplyAsync0D(session, reqId, 0, &err);
	return 0;
}

int npSnsFbAsync0E(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   const void *params, const void *keys)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobSetSettings *job =
		new sce::Np::SnsFb::SnsFbJobSetSettings(session, reqId, ctxId,
							params,
							static_cast<const char *>(keys));
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	int err = ret;
	npSnsFbReplyAsync0F(session, reqId, 0, &err);
	return 0;
}

int npSnsFbAsync10(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   const void *flags, const void *targetUrl, const void *msgBuf)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobWallMessage *job =
		new sce::Np::SnsFb::SnsFbJobWallMessage(session, reqId, ctxId,
							reinterpret_cast<int>(flags),
							reinterpret_cast<int>(targetUrl),
							reinterpret_cast<int>(msgBuf), 0);
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	int err = ret;
	npSnsFbReplyAsync11(session, reqId, 0, &err);
	return 0;
}

int npSnsFbAsync12(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   const void *flags, const void *targetUrl, const void *msgBuf)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobWallPhoto *job =
		new sce::Np::SnsFb::SnsFbJobWallPhoto(session, reqId, ctxId,
						      reinterpret_cast<int>(flags),
						      reinterpret_cast<int>(targetUrl),
						      reinterpret_cast<int>(msgBuf), 0);
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	int err = ret;
	npSnsFbReplyAsync13(session, reqId, 0, &err);
	return 0;
}

int npSnsFbAsync1E(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   const void *flags, const void *targetUrl, const void *msgBuf)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobWallMessage *job =
		new sce::Np::SnsFb::SnsFbJobWallMessage(session, reqId, ctxId,
							reinterpret_cast<int>(flags),
							reinterpret_cast<int>(targetUrl),
							reinterpret_cast<int>(msgBuf), 1);
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	int err = ret;
	sce::Np::SnsFb::SnsFbAsync1FResult out;
	sceClibMemset(&out, 0, sizeof(out));
	npSnsFbReplyAsync1F(session, reqId, 0, &err, &out);
	return 0;
}

int npSnsFbAsync20(IPMI::Session *session, SceUInt32 reqId, SceUInt32 ctxId,
		   const void *flags, const void *targetUrl, const void *msgBuf)
{
	int ret = npSnsFbServerCheckClient(session);
	if (ret < 0) {
		return ret;
	}
	sce::Np::SnsFb::SnsFbJobWallPhoto *job =
		new sce::Np::SnsFb::SnsFbJobWallPhoto(session, reqId, ctxId,
						      reinterpret_cast<int>(flags),
						      reinterpret_cast<int>(targetUrl),
						      reinterpret_cast<int>(msgBuf), 1);
	if (job != NULL) {
		ret = npSnsFbServerEnqueueJob(session, ctxId, job);
		if (ret >= 0) {
			return 0;
		}
	} else {
		ret = NP_SNS_FB_ERROR_OUT_OF_MEMORY;
	}
	int err = ret;
	sce::Np::SnsFb::SnsFbAsync1FResult out;
	sceClibMemset(&out, 0, sizeof(out));
	npSnsFbReplyAsync21(session, reqId, 0, &err, &out);
	return 0;
}
