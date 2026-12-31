#define PAF_LIST_NOINLINE_CLEAR
#include <std/list>
#include <common/shared_ptr.h>
#include "signup_http.h"

using namespace paf;
using namespace paf::common;

SignupHttpClient::~SignupHttpClient()
{
	m_httpPool.clear();
	m_httpsPool.clear();
}
