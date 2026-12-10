/*
 * SceNpMatching2: a lobby or room joined on a matching server, with its own connection.
 */

#include "np_matching2_internal.h"
#include "connection.h"

int Session::update(void)
{
	int ret;

	ret = m_connection.update();
	if (ret < 0) {
		detach();
		abort(ret, m_connection.m_errorCause);
		return ret;
	}
	if (m_leaveError != 0) {
		m_connection.close(m_leaveError);
		return m_leaveError;
	}
	return 0;
}

void Session::cancel(void)
{
	m_connection.abort();
}
