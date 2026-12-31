/*
 * signin_ext_http_dtors.cpp: inline destructor emission for HttpClient and
 * HttpConnection.
 */
#define PAF_LIST_NOINLINE_CLEAR
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/list>
#include <std/string.h>
#include <std/string>
#include <std/vector>
#include <common/shared_ptr.h>
#include <job/job.h>
#include <url/url.h>
#include <libhttp.h>
#include "signin_ext_internal.h"

using namespace paf;
using namespace paf::common;
using namespace paf::job;

HttpConnection::~HttpConnection()
{
	if (m_connId >= 0)
		sceHttpDeleteConnection(m_connId);
}

HttpClient::~HttpClient()
{
	m_httpPool.clear();
	m_httpsPool.clear();
}
