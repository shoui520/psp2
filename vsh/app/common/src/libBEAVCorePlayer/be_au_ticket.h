/*
 * The AU managers' tickets: each AU manager component takes a numbered ticket per request it is
 * handed, marks a ticket used once it serves it, and drops its tickets when it closes. The table
 * is the object manager's under BE_AU_TICKET_TABLE_KIND and is made on first use.
 *
 * Sony's binary names none of these: the class, member, function and constant names are ours.
 */
#ifndef BE_AU_TICKET_H
#define BE_AU_TICKET_H

#include <scetypes.h>
#include "be_object.h"
#include "be_property.h"

#define BE_AU_TICKET_TABLE_KIND		1000998
#define BE_AU_TICKET_TABLE_GROWTH	5

/* A ticket's state. */
#define BE_AU_TICKET_PENDING	0
#define BE_AU_TICKET_USED	1

struct BeAuTicket {
	int id;
	int request;
	int state;
	BeObject *owner;
};

class BeAuTicketTable : public BeNamedObject {
public:
	BeAuTicketTable();
	/* Drops every ticket. */
	void Clear();
	virtual ~BeAuTicketTable();
	bool Init();
	/* Drops the tickets owner holds. */
	bool RemoveByOwner(BeObject *owner);
	/* Drops the tickets in state. */
	bool RemoveByState(int state);
	int CountByState(int state);
	/* The first ticket in state, or 0. */
	BeAuTicket *FindByState(int state);
	BeAuTicket *FindById(int id);
	/* Gives owner a pending ticket for request, numbered one past the last; its number in *id. */
	bool Add(int request, BeObject *owner, int *id);

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_AU_TICKET_TABLE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_AU_TICKET_TABLE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	static void DeleteTicket(BeAuTicket *ticket)
	{
		if (ticket != 0)
			beFree(ticket);
	}

	int m_interfaceKind;
	BeArray<BeAuTicket *> m_tickets;
};

/* The table, 0 before beAuTicketTableCreate. */
extern BeAuTicketTable *g_beAuTicketTable;

/* Makes the table unless it exists. */
bool beAuTicketTableCreate(void);

/* The table, made on first use; 0 when it cannot be made. */
static inline BeAuTicketTable *beAuTicketTableGet(void)
{
	BeAuTicketTable *table = g_beAuTicketTable;

	if (table == 0) {
		beAuTicketTableCreate();
		table = g_beAuTicketTable;
	}
	return table;
}

#endif
