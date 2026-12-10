/*
 * SceNpMatching2: the request base. A request remembers the context, server and lobby or room a
 * RequestQuery handed it to, and asks the context for its request id and option parameters.
 */

#include "np_matching2_internal.h"

AbstractRequest::~AbstractRequest()
{
}

Request::~Request()
{
}

bool Request::setCtx(Ctx *ctx)
{
	m_ctx = ctx;
	return true;
}

bool Request::setServer(Server *server)
{
	m_server = server;
	return true;
}

bool Request::setTarget(void *target)
{
	m_target = target;
	return true;
}

Request::Request()
{
	m_internal = NP_MATCHING2_REQUEST_SOURCE_TITLE;
	m_optParam = NULL;
	m_requestId = 0;
	m_ctx = NULL;
	m_target = NULL;
	m_server = NULL;
}

void Request::setupTransaction(AutoPtr<Transaction> &transaction)
{
	m_ctx->setupTransaction(m_optParam, m_internal, &m_requestId, transaction);
}

void Request::resolveOptParam(SceNpMatching2RequestOptParam *optParam)
{
	m_ctx->resolveOptParam(m_optParam, &m_requestId, optParam);
}
