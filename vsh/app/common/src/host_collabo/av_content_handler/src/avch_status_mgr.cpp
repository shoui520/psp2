/*
 * SceAvContentHandler: the status of a running call (HostAvchStatusMgr). The file name is ours;
 * Sony's code for it lies between 0x81018A5C and 0x8101BFC4. Only what its users have needed so
 * far is written.
 */

#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include "avch_internal.h"

/* how many items the next register step (state 25) covers */
void HostAvchStatusMgr::setRegisterCount(int count)
{
	m_registerCount = count;
}

void HostAvchStatusMgr::setBeginTransaction(bool on)
{
	if (on == true)
		m_beginTransaction = true;
	else
		m_beginTransaction = false;
}

bool HostAvchStatusMgr::isBeginTransaction()
{
	return m_beginTransaction;
}

void HostAvchStatusMgr::setCommitTransaction(bool on)
{
	if (on == true)
		m_commitTransaction = true;
	else
		m_commitTransaction = false;
}

bool HostAvchStatusMgr::isCommitTransaction()
{
	return m_commitTransaction;
}

void HostAvchStatusMgr::setInTransaction(bool on)
{
	if (on == true)
		m_inTransaction = true;
	else
		m_inTransaction = false;
}

bool HostAvchStatusMgr::isInTransaction()
{
	return m_inTransaction;
}
