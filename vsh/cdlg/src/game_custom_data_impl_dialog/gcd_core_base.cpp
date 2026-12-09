/*
 * SceNpGameCustomDataDlgImpl (vs0:sys/external/libcdlg_game_custom_data_impl.suprx):
 * Out-of-line StreamingJsonParser and GcdRequestBase constructors/destructors.
 */
#include <stddef.h>
#include <scetypes.h>
#include "gcd_core_base.h"

namespace gcd_core {

StreamingJsonParser::~StreamingJsonParser()
{
}

__attribute__((noinline)) GcdRequestBase::GcdRequestBase()
	: m_aborted(false),
	  m_reqId(static_cast<SceInt32>(reinterpret_cast<uintptr_t>(this) & 0x7FFFFFFFu)),
	  m_webReqId(-1),
	  m_core(NULL),
	  m_flags(0),
	  m_sentBytes(0)
{
	m_sendSizeLock.Create("SceGcdCoreSendSizeLock");
}

__attribute__((noinline)) GcdRequestBase::~GcdRequestBase()
{
	CloseRequest();
	m_sendSizeLock.Destroy();
}

__attribute__((noinline)) void GcdRequestBase::CloseRequest()
{
	if (m_webReqId >= 0) {
		sceNpWebApiDeleteRequest(m_webReqId);
		m_webReqId = -1;
	}
}

} /* namespace gcd_core */
