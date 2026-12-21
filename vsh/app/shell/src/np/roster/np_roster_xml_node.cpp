/*
 * np_roster_xml_node.cpp: RosterXmlNodeBase out-of-line constructor TU
 * (emits C1Ev 0x8130B7D0 and C2Ev 0x8130B82E on 3.650.011-CEX).
 */
#include "np_roster_xml_node.h"

__attribute__((noinline)) RosterXmlNodeBase::RosterXmlNodeBase()
	: m_done(1), m_state(0), m_error(0), m_tagName(""), m_outBuf(NULL)
{
}
