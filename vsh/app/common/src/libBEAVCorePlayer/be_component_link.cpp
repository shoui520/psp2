/*
 * BECore's chains of component descriptors.
 */
#include "be_os.h"
#include "be_component_desc.h"

BeComponentLink *BeComponentLink::FindByKind(int kind)
{
	BeComponentLink *link;

	for (link = this; link != 0; link = link->m_next) {
		if (link->m_desc != 0 && link->m_desc->m_kind == kind)
			return link;
	}
	return 0;
}

void BeComponentLink::SetNext(BeComponentLink *next)
{
	m_next = next;
	if (next != 0 && next->m_desc != 0)
		next->m_desc->m_upstream = m_desc;
}

void BeComponentLink::Append(BeComponentLink *next)
{
	BeComponentLink *last = this;

	while (last->m_next != 0)
		last = last->m_next;
	last->SetNext(next);
}

BeComponentLink::BeComponentLink()
{
	m_desc = 0;
	m_next = 0;
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
}
