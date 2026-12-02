/*
 * AuthView base class: dot vector storage and idle timeout management
 * (0x81001964..0x81001A58).
 */
#include <stddef.h>
#include <stdint.h>
#include "auth_plugin.h"

using namespace paf;
using namespace paf::ui;

extern const int32_t kAuthViewReopenResult = 5;

AuthView::AuthView(float timeout) : m_listener(NULL), m_timeout(timeout)
{
}

AuthView::~AuthView()
{
}

void AuthView::SetListener(AuthViewListener *listener)
{
	m_listener = listener;
}

uint32_t AuthView::GetMaxLength()
{
	return 4;
}

void AuthView::StartTimer(Handler *handler)
{
	if (m_timeout > 0.0f)
		handler->SetTimeoutEvent(0, m_timeout, OnTimerCallback, this);
}

void AuthView::StopTimer(Handler *handler)
{
	if (m_timeout > 0.0f)
		handler->KillTimeoutEvent(0);
}

void AuthView::OnTimerCallback(int32_t type, Handler *self, Event *e, void *data)
{
	if (data != NULL)
		static_cast<AuthView *>(data)->OnTimeout(type, self, e);
}
