/*
 * The AU managers' tickets.
 */
#include "be_object_manager.h"
#include "be_au_ticket.h"

BeAuTicketTable *g_beAuTicketTable;

BeAuTicketTable::BeAuTicketTable()
{
	g_beOsClib.memset(m_objectName, 0, sizeof(m_objectName));
	m_interfaceKind = BE_AU_TICKET_TABLE_KIND;
	if (g_beObjectManager != 0)
		g_beObjectManager->Register(BE_AU_TICKET_TABLE_KIND, this);
}

void BeAuTicketTable::Clear()
{
	m_tickets.Term(true);
}

BeAuTicketTable::~BeAuTicketTable()
{
	Clear();
	if (g_beObjectManager != 0)
		g_beObjectManager->Unregister(m_interfaceKind);
}

bool BeAuTicketTable::Init()
{
	return m_tickets.Init(BE_AU_TICKET_TABLE_GROWTH, DeleteTicket);
}

bool BeAuTicketTable::RemoveByOwner(BeObject *owner)
{
	int index = 0;

	while (index < m_tickets.Count()) {
		BeAuTicket *ticket = m_tickets.Get(index);

		if (ticket != 0 && ticket->owner == owner)
			m_tickets.Remove(ticket, true);
		else
			index++;
	}
	return true;
}

bool BeAuTicketTable::RemoveByState(int state)
{
	int index = 0;

	while (index < m_tickets.Count()) {
		BeAuTicket *ticket = m_tickets.Get(index);

		if (ticket != 0 && ticket->state == state)
			m_tickets.Remove(ticket, true);
		else
			index++;
	}
	return true;
}

int BeAuTicketTable::CountByState(int state)
{
	int count = 0;
	int index;

	for (index = 0; index < m_tickets.Count(); index++) {
		BeAuTicket *ticket = m_tickets.Get(index);

		if (ticket != 0 && ticket->state == state)
			count++;
	}
	return count;
}

BeAuTicket *BeAuTicketTable::FindByState(int state)
{
	int index;

	for (index = 0; index < m_tickets.Count(); index++) {
		BeAuTicket *ticket = m_tickets.Get(index);

		if (ticket != 0 && ticket->state == state)
			return ticket;
	}
	return 0;
}

BeAuTicket *BeAuTicketTable::FindById(int id)
{
	int index;

	for (index = 0; index < m_tickets.Count(); index++) {
		BeAuTicket *ticket = m_tickets.Get(index);

		if (ticket != 0 && ticket->id == id)
			return ticket;
	}
	return 0;
}

bool BeAuTicketTable::Add(int request, BeObject *owner, int *id)
{
	BeAuTicket *ticket = (BeAuTicket *)beMalloc(sizeof(BeAuTicket));
	bool result = false;

	*id = -1;
	if (ticket != 0) {
		ticket->request = request;
		ticket->state = BE_AU_TICKET_PENDING;
		ticket->owner = owner;
		if (m_tickets.Last() != 0)
			ticket->id = m_tickets.Last()->id + 1;
		else
			ticket->id = 0;
		if (ticket->id < 0)
			ticket->id = 0;
		result = m_tickets.Add(ticket);
		if (result)
			*id = ticket->id;
		else
			beFree(ticket);
	}
	return result;
}

bool beAuTicketTableCreate(void)
{
	if (g_beAuTicketTable == 0) {
		g_beAuTicketTable = new BeAuTicketTable;
		if (g_beAuTicketTable != 0 && !g_beAuTicketTable->Init()) {
			if (g_beAuTicketTable != 0) {
				delete g_beAuTicketTable;
				g_beAuTicketTable = 0;
			}
		}
	}
	return g_beAuTicketTable != 0;
}
